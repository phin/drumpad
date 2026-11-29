#include <Arduino.h>
#include <driver/gpio.h>

#include "guitar_pads.h"
#include "i2c_bitbang.h"
#include "pads.h"
#include "pins.h"

namespace {

// Open-drain GPIO with input enabled, so a line can be read back while
// released. The 2.2 kΩ pull-ups on the breadboard do the real work; the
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
GuitarPads guitar;

}  // namespace

bool pads::begin(PressMode mode, uint16_t long_press_ms) {
  lines.begin();
  bool ok = bus.begin();
  if (!ok) Serial.println("guitar: IO23/IO18 stuck low — check the cable, the pull-ups, and KEY4/KEY5");
  guitar.begin(bus, GUITAR_ADDR, GUITAR_PAD_BITS, mode, long_press_ms);

  uint8_t probe[2];
  if (bus.read(GUITAR_ADDR, probe, 2)) Serial.printf("guitar: PCF8575 answering at 0x%02X\n", GUITAR_ADDR);
  else Serial.printf("guitar: no PCF8575 at 0x%02X yet — pads wake up when it answers\n", GUITAR_ADDR);
  return ok;
}

void pads::poll(uint32_t now_ms, PressEvent out[COUNT]) {
  guitar.poll(now_ms, out);
  bool connected;
  if (guitar.takeConnectionChange(connected)) {
    Serial.printf(connected ? "guitar: connected (0x%02X)\n"
                            : "guitar: lost the PCF8575 at 0x%02X — check the cable\n",
                  GUITAR_ADDR);
  }
}

const char* pads::source() { return "FSRs via PCF8575 on IO23 (SDA) / IO18 (SCL)"; }
