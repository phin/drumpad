// env:child: the ESP32 DevKit on the guitar. It reads the three FSR pads and
// the volume knob, decides what's a hit, and sends it all to the pedal
// (env:with_child) as lines of text on one wire. See pad_link.h for the format.
//
// Each FSR runs from its pin to GND, with the pin's internal pull-up as the
// top of the divider, so no resistors. The pull-up is about 45 kΩ, much
// stiffer than the ADS1115 unit's 5.1 kΩ, so most firm hits land near full
// velocity. A 2–10 kΩ resistor from a pad's pin to 3V3 gives it the full
// range, with no change here.
#include <Arduino.h>
#include <driver/adc.h>
#include <driver/rtc_io.h>

#include "pad_link.h"
#include "pins.h"
#include "strike.h"

namespace {

// The pedal's LONG_PRESS_MS (main.cpp): holding a pad this long cycles its
// sample bank. The child decides it, so the two must agree.
constexpr uint16_t LONG_PRESS_MS = 600;

constexpr uint32_t ALIVE_MS     = 50;   // heartbeat, carrying the knob; the pedal gives up after 500
constexpr int      PAD_SAMPLES  = 8;    // conversions summed per reading: 8 × 4095 fits StrikeDetector's int16
constexpr int      KNOB_SAMPLES = 16;   // averaged
constexpr uint32_t LED_MS       = 40;

constexpr int         PAD_PINS[LINK_PADS]  = {PIN_CHILD_PAD1, PIN_CHILD_PAD2, PIN_CHILD_PAD3};
constexpr const char* PAD_NAMES[LINK_PADS] = {"kick", "snare", "hat"};

HardwareSerial& to_pedal = Serial2;

// One ADC input. Arduino numbers ADC2's channels after ADC1's.
struct AdcPin {
  bool adc2;
  int  channel;
};

AdcPin adcPin(int gpio) {
  int ch = digitalPinToAnalogChannel(gpio);
  if (ch >= SOC_ADC_MAX_CHANNEL_NUM) return {true, ch - SOC_ADC_MAX_CHANNEL_NUM};
  return {false, ch};
}

// Full 0–3.3 V range, then the pull-up: the channel setup turns pulls off.
void setUpInput(int gpio, AdcPin a) {
  if (a.adc2) adc2_config_channel_atten((adc2_channel_t)a.channel, ADC_ATTEN_DB_12);
  else adc1_config_channel_atten((adc1_channel_t)a.channel, ADC_ATTEN_DB_12);
  rtc_gpio_pulldown_dis((gpio_num_t)gpio);
  rtc_gpio_pullup_en((gpio_num_t)gpio);
}

int readRaw(AdcPin a) {
  if (!a.adc2) return adc1_get_raw((adc1_channel_t)a.channel);
  int raw = 0;
  return adc2_get_raw((adc2_channel_t)a.channel, ADC_WIDTH_BIT_12, &raw) == ESP_OK ? raw : 0;
}

int readSum(AdcPin a, int samples) {
  int sum = 0;
  for (int i = 0; i < samples; ++i) sum += readRaw(a);
  return sum;
}

AdcPin         pads[LINK_PADS];
AdcPin         knob;
StrikeDetector strikes[LINK_PADS];
uint32_t       alive_ms = 0;
uint32_t       led_ms   = 0;
bool           led_on   = false;

void send(const LinkMessage& m) {
  char   line[LINK_MAX_BYTES];
  size_t n = encodeLink(m, line, sizeof line);
  if (n) to_pedal.write((const uint8_t*)line, n);
}

void blink(uint32_t now_ms) {
  digitalWrite(PIN_CHILD_LED, HIGH);
  led_on = true;
  led_ms = now_ms;
}

// The first readings, for the log: a pad that's low already is pressed,
// pinched by its mounting, or shorted, and won't fire until it's let go.
void logRest() {
  for (int i = 0; i < LINK_PADS; ++i) {
    int raw = readSum(pads[i], PAD_SAMPLES) / PAD_SAMPLES;
    Serial.printf("child: pad %d (%s) rests at %d/4095%s\n", i + 1, PAD_NAMES[i], raw,
                  raw * PAD_SAMPLES < StrikeDetector::MIN_REST ? " — LOW: pressed, pinched or shorted to GND?" : "");
  }
}

}  // namespace

void setup() {
  setCpuFrequencyMhz(80);  // it has little to do, and it runs off the pedal's 3V3
  Serial.begin(115200);
  to_pedal.begin(CHILD_LINK_BAUD, SERIAL_8N1, -1, PIN_CHILD_TX);
  pinMode(PIN_CHILD_LED, OUTPUT);
  digitalWrite(PIN_CHILD_LED, LOW);

  adc1_config_width(ADC_WIDTH_BIT_12);
  for (int i = 0; i < LINK_PADS; ++i) {
    pads[i] = adcPin(PAD_PINS[i]);
    setUpInput(PAD_PINS[i], pads[i]);
    strikes[i].configure(LONG_PRESS_MS * 1000UL);
  }
  knob = adcPin(PIN_CHILD_KNOB);
  setUpInput(PIN_CHILD_KNOB, knob);
  delay(5);  // let the pull-ups charge the cable to the pads

  Serial.printf("child: pads on GPIO %d/%d/%d, knob on GPIO %d, sending on GPIO %d at %ld baud\n", PIN_CHILD_PAD1,
                PIN_CHILD_PAD2, PIN_CHILD_PAD3, PIN_CHILD_KNOB, PIN_CHILD_TX, CHILD_LINK_BAUD);
  logRest();
  to_pedal.write('\n');  // ends whatever half line the pedal heard while this booted
}

void loop() {
  uint32_t now_ms = millis();

  for (int i = 0; i < LINK_PADS; ++i) {
    int16_t    counts   = (int16_t)readSum(pads[i], PAD_SAMPLES);
    uint8_t    velocity = 0;
    PressEvent ev       = strikes[i].update(counts, micros(), velocity);
    if (ev == PressEvent::Short) {
      send({LinkKind::Hit, (uint8_t)i, velocity});
      blink(now_ms);
      Serial.printf("child: pad %d (%s) hit, velocity %u\n", i + 1, PAD_NAMES[i], velocity);
    } else if (ev == PressEvent::Long) {
      send({LinkKind::Hold, (uint8_t)i, 0});
      Serial.printf("child: pad %d (%s) held\n", i + 1, PAD_NAMES[i]);
    }
  }

  if (now_ms - alive_ms >= ALIVE_MS) {
    alive_ms = now_ms;
    send({LinkKind::Alive, 0, (uint16_t)(readSum(knob, KNOB_SAMPLES) / KNOB_SAMPLES)});
  }
  if (led_on && now_ms - led_ms >= LED_MS) {
    digitalWrite(PIN_CHILD_LED, LOW);
    led_on = false;
  }

  delay(1);  // a sweep takes about 1 ms more, so each pad is read every ~2 ms
}
