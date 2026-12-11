// env:with_child: the pads, and the volume knob, come from a second ESP32 on
// the guitar (env:child) over a one-way serial line. See pad_link.h.
#include <Arduino.h>

#include "child_pads.h"
#include "knob.h"
#include "pads.h"
#include "pins.h"

namespace {

HardwareSerial& from_child = Serial2;
ChildPads       child;

// Set on the audio core, read by the UI core: one aligned word, no lock.
volatile int knob_counts = LINK_KNOB_MAX;

// A steady count means a noisy cable, or the child on another baud rate.
void logTrouble(uint32_t now_ms) {
  static uint32_t logged_rejected = 0, logged_dropped = 0, logged_ms = 0;
  if (now_ms - logged_ms < 1000) return;
  if (child.rejected() != logged_rejected) {
    Serial.printf("guitar: %u garbled line(s) from the child so far\n", (unsigned)child.rejected());
    logged_rejected = child.rejected();
    logged_ms       = now_ms;
  }
  if (child.dropped() != logged_dropped) {
    Serial.printf("guitar: %u hit(s) from the child dropped, queue full\n", (unsigned)child.dropped());
    logged_dropped = child.dropped();
    logged_ms      = now_ms;
  }
}

}  // namespace

bool pads::begin(PressMode, uint16_t) {
  // The child decides what's a hit and what's a hold, with the same 600 ms.
  from_child.setRxBufferSize(512);
  // Receive only: IO23 carries KEY4, and the pedal never drives the cable.
  from_child.begin(CHILD_LINK_BAUD, SERIAL_8N1, PIN_CHILD_RX, -1);
  Serial.printf("guitar: listening for the child ESP32 on IO%d at %ld baud\n", PIN_CHILD_RX, CHILD_LINK_BAUD);
  return true;
}

void pads::poll(uint32_t now_ms, PressEvent out[COUNT], uint8_t velocity[COUNT]) {
  uint8_t buf[64];
  while (int n = from_child.available()) {
    size_t got = from_child.read(buf, n < (int)sizeof buf ? n : sizeof buf);
    if (got == 0) break;
    child.feed(buf, got, now_ms);
  }
  child.poll(now_ms, out, velocity);
  knob_counts = child.knob();

  bool connected;
  if (child.takeConnectionChange(connected))
    Serial.println(connected ? "guitar: child ESP32 connected" : "guitar: lost the child ESP32 — check the cable");
  logTrouble(now_ms);
}

const char* pads::source() { return "FSRs via the child ESP32 (velocity) on IO23 (serial)"; }

void knob::begin() {}

int knob::counts() { return knob_counts; }
