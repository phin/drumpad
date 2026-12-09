#include <Arduino.h>
#include <driver/gpio.h>

#include "guitar_pads.h"
#include "i2c_bitbang.h"
#include "pads.h"
#include "pins.h"
#include "velocity.h"
#include "velocity_pads.h"

namespace {

// Open-drain GPIO with input enabled, so a line can be read back while
// released. The pull-ups on the breadboard do the real work; the
// internal ones only keep an unplugged bus from floating.
class Esp32Lines : public OpenDrainLines {
public:
  Esp32Lines(int sda, int scl) : sda_((gpio_num_t)sda), scl_((gpio_num_t)scl) {}

  void begin() {
    for (gpio_num_t p : {sda_, scl_}) {
      gpio_set_level(p, 1);
      gpio_set_direction(p, GPIO_MODE_INPUT_OUTPUT_OD);
      gpio_set_pull_mode(p, GPIO_PULLUP_ONLY);
    }
  }

  void sda(bool release) override { gpio_set_level(sda_, release); }
  void scl(bool release) override { gpio_set_level(scl_, release); }
  bool readSda() override { return gpio_get_level(sda_); }
  bool readScl() override { return gpio_get_level(scl_); }
  void wait() override { delayMicroseconds(5); }  // ≤ 100 kHz, gentle on a long cable

private:
  gpio_num_t sda_, scl_;
};

Esp32Lines lines(PIN_GUITAR_SDA, PIN_GUITAR_SCL);
BitBangI2c bus(lines);

// The ADS1115 path. A pad is read every ~9 ms (three conversions in turn), so
// polling from loop(), which runs only every ~12 ms during playback, would
// miss short taps and their peaks. A task on core 0 reads them instead, above
// the UI task's priority, and hands hits to loop() through a queue. It sleeps
// a tick between polls, so the UI still gets most of the core.
constexpr UBaseType_t READER_PRIORITY = 2;  // the UI task is 1
constexpr int         QUEUE_DEPTH     = 16;

struct PadMsg {
  uint8_t    pad;
  PressEvent event;
  uint8_t    velocity;
};

VelocityPads  velocity_pads;
QueueHandle_t hits = nullptr;

// The PCF8575 path: on/off, read straight from loop().
GuitarPads onoff_pads;
bool       use_ads = false;

void logConnection(bool connected, const char* chip, uint8_t addr) {
  Serial.printf(connected ? "guitar: connected (%s at 0x%02X)\n"
                          : "guitar: lost the %s at 0x%02X — check the cable\n",
                chip, addr);
}

void readerTask(void*) {
  PressEvent ev[pads::COUNT];
  uint8_t    vel[pads::COUNT];
  for (;;) {
    velocity_pads.poll(micros(), ev, vel);
    for (int i = 0; i < pads::COUNT; ++i) {
      if (ev[i] == PressEvent::None) continue;
      PadMsg m{(uint8_t)i, ev[i], vel[i]};
      if (xQueueSend(hits, &m, 0) != pdTRUE) Serial.println("guitar: hit queue full, dropped a hit");
    }
    bool connected;
    if (velocity_pads.takeConnectionChange(connected)) logConnection(connected, "ADS1115", ADS_ADDR);
    vTaskDelay(1);
  }
}

bool probe(uint8_t addr) {
  uint8_t b[2];
  return bus.read(addr, b, 2);
}

bool beginVelocity(uint16_t long_press_ms) {
  velocity_pads.begin(bus, ADS_ADDR, ADS_PAD_CHANNELS, long_press_ms * 1000UL);
  hits = xQueueCreate(QUEUE_DEPTH, sizeof(PadMsg));
  return hits && xTaskCreatePinnedToCore(readerTask, "pads", 3072, nullptr, READER_PRIORITY, nullptr,
                                         /*core=*/0) == pdPASS;
}

// One event per pad per call, as the interface promises: a second event for
// a pad already given one waits in the queue for the next loop().
void pollVelocity(PressEvent out[pads::COUNT], uint8_t velocity[pads::COUNT]) {
  PadMsg m;
  while (xQueuePeek(hits, &m, 0) == pdTRUE && out[m.pad] == PressEvent::None) {
    xQueueReceive(hits, &m, 0);
    out[m.pad]      = m.event;
    velocity[m.pad] = m.velocity;
  }
}

void pollOnOff(uint32_t now_ms, PressEvent out[pads::COUNT]) {
  onoff_pads.poll(now_ms, out);
  bool connected;
  if (onoff_pads.takeConnectionChange(connected)) logConnection(connected, "PCF8575", GUITAR_ADDR);
}

}  // namespace

bool pads::begin(PressMode mode, uint16_t long_press_ms) {
  lines.begin();
  bool ok = bus.begin();
  if (!ok) Serial.println("guitar: IO23/IO18 stuck low — check the cable, the pull-ups, and KEY4/KEY5");

  // Detected once, at boot: plug the guitar in before powering up.
  use_ads = ok && probe(ADS_ADDR);
  if (use_ads) {
    Serial.printf("guitar: ADS1115 answering at 0x%02X, pads sense how hard they're hit\n", ADS_ADDR);
    if (!beginVelocity(long_press_ms)) {
      Serial.println("guitar: couldn't start the pad reader task");
      return false;
    }
    return true;
  }

  onoff_pads.begin(bus, GUITAR_ADDR, GUITAR_PAD_BITS, mode, long_press_ms);
  if (probe(GUITAR_ADDR)) Serial.printf("guitar: PCF8575 answering at 0x%02X, pads are on/off\n", GUITAR_ADDR);
  else Serial.printf("guitar: no ADS1115 at 0x%02X or PCF8575 at 0x%02X yet — on/off pads wake up when the PCF8575 answers\n",
                     ADS_ADDR, GUITAR_ADDR);
  return ok;
}

void pads::poll(uint32_t now_ms, PressEvent out[COUNT], uint8_t velocity[COUNT]) {
  for (int i = 0; i < COUNT; ++i) {
    out[i]      = PressEvent::None;
    velocity[i] = FULL_VELOCITY;
  }
  if (use_ads) pollVelocity(out, velocity);
  else pollOnOff(now_ms, out);
}

const char* pads::source() {
  return use_ads ? "FSRs via ADS1115 (velocity) on IO23 (SDA) / IO18 (SCL)"
                 : "FSRs via PCF8575 (on/off) on IO23 (SDA) / IO18 (SCL)";
}
