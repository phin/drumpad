#include "ui.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <math.h>

#include "display.h"
#include "level_meter.h"
#include "pins.h"
#include "statusled.h"
#include "volume.h"

namespace {

constexpr int      FRAME_MS       = 40;      // 25 Hz redraw
constexpr float    POT_ALPHA      = 0.15f;   // EMA over a noisy 12-bit read
constexpr float    POT_DEADBAND   = 0.008f;  // ignore sub-1% wobble
constexpr uint32_t VOL_OVERLAY_MS = 1200;    // how long the pot owns the bar
constexpr uint32_t SMP_OVERLAY_MS = 1800;    // longer — there is a name to read

// Bring-up aid: the pot's only feedback is the OLED overlay and the volume
// itself, so with no panel a dead knob and a dead codec look identical. Report
// the raw ADC alongside the filtered value that actually reaches the codec.
constexpr bool LOG_POT      = true;
constexpr int  POT_LOG_STEP = 2;  // percent of travel before it's worth a line

// Bring-up aid, like the pot's: shows on serial whether LINE IN carries
// anything, which tells a wrong input pair apart from a wrong mixer route.
constexpr bool     LOG_INPUT_LEVEL   = true;
constexpr float    INPUT_LOG_STEP_DB = 6.0f;
constexpr uint32_t INPUT_LOG_MS      = 250;

// The codec's I2S port (audio-tools' default port_no). Its RX and TX sides
// have separate locks in the IDF driver, so reading here never stalls the
// audio core's writes.
constexpr i2s_port_t INPUT_PORT = I2S_NUM_0;

portMUX_TYPE     mux = portMUX_INITIALIZER_UNLOCKED;
UiSnapshot       shared;
ui::VolumeSink   sink    = nullptr;
float            pot_ema = 0.0f;

volatile int   pot_counts  = 0;     // for ui::pot()
volatile float pot_applied = 0.0f;

float readPot() { return scaleVolume(analogRead(PIN_POT)); }

int16_t    input_block[1024];  // 512 stereo frames, one DMA buffer
LevelMeter input_meter;

// Peak of everything the ADC delivered since the last frame, without waiting
// for more. About 1800 frames arrive per 40 ms frame, so the loop is bounded.
uint16_t drainInputPeak() {
  uint16_t peak = 0;
  for (int i = 0; i < 16; ++i) {
    size_t got = 0;
    i2s_read(INPUT_PORT, input_block, sizeof input_block, &got, 0);
    uint16_t p = peakAbs(input_block, got / sizeof(int16_t));
    if (p > peak) peak = p;
    if (got < sizeof input_block) break;
  }
  return peak;
}

void logInputLevel(uint32_t now) {
  static float    logged_db = LevelMeter::FLOOR_DB;
  static uint32_t logged_ms = 0;
  static bool     logged_clip = false;
  bool clip = input_meter.clipped(now);
  if (clip && !logged_clip) Serial.println("in: CLIP. Lower MONITOR_PGA_DB in main.cpp");
  logged_clip = clip;
  if (fabsf(input_meter.db() - logged_db) >= INPUT_LOG_STEP_DB && now - logged_ms >= INPUT_LOG_MS) {
    logged_db = input_meter.db();
    logged_ms = now;
    Serial.printf("in: %3.0f dBFS\n", logged_db);
  }
}

UiSnapshot take() {
  UiSnapshot s;
  portENTER_CRITICAL(&mux);
  s = shared;
  shared.pad_hits       = 0;
  shared.sample_changed = false;
  portEXIT_CRITICAL(&mux);
  return s;
}

void uiTask(void*) {
  uint32_t last_pot_change    = millis();
  uint32_t last_sample_change = 0;
  float    reported           = pot_ema;
  float    applied            = -1.0f;  // forces one write on the first frame

  int last_log_raw = -1000;
  int last_log_vol = -1000;

  for (;;) {
    uint32_t now = millis();

    int   counts = analogRead(PIN_POT);
    float raw    = scaleVolume(counts);
    pot_counts   = counts;

    pot_ema += POT_ALPHA * (raw - pot_ema);
    if (fabsf(pot_ema - reported) > POT_DEADBAND) {
      reported        = pot_ema;
      last_pot_change = now;
    }

    if (sink && fabsf(reported - applied) > POT_DEADBAND) {
      sink(reported);
      applied     = reported;
      pot_applied = applied;
    }

    if (LOG_POT) {
      // Logged after the filter, so the line shows what the codec was actually
      // handed rather than the previous frame's value. Keyed on *either* number
      // moving: the EMA lags a fast sweep by a few hundred ms, and keying on
      // the knob alone stops logging the instant you let go — which hides the
      // filter catching up and reads as "it never reaches 100%".
      int raw_pct = (int)(raw * 100.0f + 0.5f);
      int vol_pct = (int)(reported * 100.0f + 0.5f);
      if (abs(raw_pct - last_log_raw) >= POT_LOG_STEP ||
          abs(vol_pct - last_log_vol) >= POT_LOG_STEP) {
        last_log_raw = raw_pct;
        last_log_vol = vol_pct;
        Serial.printf("pot: raw %4d/4095 (%3d%%)  ->  vol %3d%%\n", counts,
                      raw_pct, vol_pct);
      }
    }

    input_meter.update(drainInputPeak(), now);
    if (LOG_INPUT_LEVEL) logInputLevel(now);

    UiSnapshot s  = take();
    s.volume      = reported;
    s.input_level = input_meter.level();
    s.input_clip  = input_meter.clipped(now);
    if (s.sample_changed) last_sample_change = now;

    // Sample wins over volume: cycling a bank is the more deliberate act, and
    // the pot often drifts a hair while a foot is moving.
    display::Overlay overlay = display::Overlay::Position;
    if (last_sample_change && now - last_sample_change < SMP_OVERLAY_MS) {
      overlay = display::Overlay::Sample;
    } else if (now - last_pot_change < VOL_OVERLAY_MS) {
      overlay = display::Overlay::Volume;
    }

    statusled::update(s, now);
    display::render(s, overlay);

    vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
  }
}

}  // namespace

bool ui::begin(VolumeSink volume_sink) {
  sink = volume_sink;

  analogSetPinAttenuation(PIN_POT, ADC_11db);  // full 0-3.3V swing on the wiper
  pot_ema = readPot();

  statusled::begin();
  bool ok = display::begin();

  xTaskCreatePinnedToCore(uiTask, "ui", 4096, nullptr, /*priority=*/1, nullptr,
                          /*core=*/0);
  return ok;
}

ui::PotReading ui::pot() { return {pot_counts, pot_applied}; }

void ui::publish(const UiSnapshot& s) {
  portENTER_CRITICAL(&mux);
  // Both of these are edge flags raised by the audio core between frames.
  // Merge rather than overwrite so nothing is lost if two land in one frame.
  uint8_t pending_hits   = shared.pad_hits | s.pad_hits;
  bool    pending_sample = shared.sample_changed || s.sample_changed;
  shared                = s;
  shared.pad_hits       = pending_hits;
  shared.sample_changed = pending_sample;
  portEXIT_CRITICAL(&mux);
}
