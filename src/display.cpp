#include "display.h"

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

#include "pins.h"

namespace {

constexpr int W = 128;
constexpr int H = 32;

// The guitar input meter owns the right edge: a 3 px column with a 2 px clip
// lamp on top. Everything else stays left of it.
constexpr int METER_W   = 3;
constexpr int METER_X   = W - METER_W;
constexpr int CONTENT_W = METER_X - 2;
constexpr int LAMP_H    = 2;
constexpr int BAR_TOP   = LAMP_H + 1;

// 400 kHz both during and after each transfer. The library's default restores
// 100 kHz after every frame, which re-clocks the bus twice per frame for nothing.
Adafruit_SSD1306 oled(W, H, &Wire1, /*rst_pin=*/-1, /*clkDuring=*/400000, /*clkAfter=*/400000);
bool ready = false;

// Adafruit_SSD1306 2.5.x does not probe the bus: its I2C path in begin() only
// fails if the frame-buffer malloc fails, then sends init commands blindly. A
// disconnected panel therefore "succeeds" and render() writes into the void, so
// probe for the ACK ourselves.
bool probe(uint8_t addr) {
  Wire1.beginTransmission(addr);
  return Wire1.endTransmission() == 0;
}

void scanBus() {
  Serial.print("display: I2C1 scan (SDA 22, SCK 5):");
  int found = 0;
  for (uint8_t a = 0x08; a < 0x78; ++a) {
    if (probe(a)) {
      Serial.printf(" 0x%02X", a);
      ++found;
    }
  }
  Serial.println(found ? "" : " nothing responded");
}

const char* stateLabel(LoopState s) {
  switch (s) {
    case LoopState::Empty:       return "READY";
    case LoopState::Recording:   return "REC";
    case LoopState::Playing:     return "PLAY";
    case LoopState::Overdubbing: return "DUB";
    case LoopState::Stopped:     return "STOP";
  }
  return "?";
}

void drawBar(float fraction) {
  if (fraction < 0.0f) fraction = 0.0f;
  if (fraction > 1.0f) fraction = 1.0f;
  oled.drawRect(0, 26, CONTENT_W, 6, SSD1306_WHITE);
  int fill = (int)((CONTENT_W - 2) * fraction);
  if (fill > 0) oled.fillRect(1, 27, fill, 4, SSD1306_WHITE);
}

void drawInputMeter(float level, bool clip) {
  if (level < 0.0f) level = 0.0f;
  if (level > 1.0f) level = 1.0f;
  // Clear the column first: a long sample name may have run into it.
  oled.fillRect(CONTENT_W, 0, W - CONTENT_W, H, SSD1306_BLACK);
  if (clip) oled.fillRect(METER_X, 0, METER_W, LAMP_H, SSD1306_WHITE);
  int fill = (int)((H - BAR_TOP) * level + 0.5f);
  if (fill > 0) oled.fillRect(METER_X, H - fill, METER_W, fill, SSD1306_WHITE);
}

}  // namespace

bool display::begin() {
  // I2C1, entirely ours. The codec has Wire/I2C0 on GPIO 32/33, which are not
  // on the expansion header, so sharing that bus is not an option here.
  // 400 kHz keeps a full 128x32 frame near 15 ms rather than ~55 ms.
  Wire1.begin(PIN_OLED_SDA, PIN_OLED_SCL, 400000);

  scanBus();
  if (!probe(OLED_ADDR)) {
    // 0x3D is the other common SSD1306 strap; report it rather than guessing,
    // since a wrong address and a wrong wire look identical from here.
    Serial.printf("display: no ACK at 0x%02X — check SDA/SCK, and VCC/GND "
                  "against the module's own silkscreen\n",
                  OLED_ADDR);
    return false;
  }

  // reset=false: the bare 4-pin module has no RST broken out.
  // periphBegin=false: Wire1 is already up, and letting the library call
  // begin() again would re-init it on the default pins.
  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR, /*reset=*/false,
                  /*periphBegin=*/false)) {
    return false;
  }
  ready = true;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.display();
  return true;
}

void display::render(const UiSnapshot& s, Overlay overlay) {
  if (!ready) return;

  oled.clearDisplay();

  oled.setTextSize(2);
  oled.setCursor(0, 0);
  oled.print(stateLabel(s.state));

  oled.setTextSize(1);
  if (s.length_ms > 0) {
    oled.setCursor(80, 0);
    oled.printf("%4.1fs", s.length_ms / 1000.0f);
  }
  oled.setCursor(80, 9);
  if (s.muted) {
    oled.print("MUTE");
  } else if (s.layers > 1) {
    oled.printf("L%u", (unsigned)s.layers);
  }

  // Pad activity: an outline, filled from the bottom on a hit as far as its
  // velocity goes, so a soft hit shows as a sliver and a full one fills it.
  for (int i = 0; i < 3; ++i) {
    int x = i * 12;
    oled.drawRect(x, 18, 9, 5, SSD1306_WHITE);
    if (s.pad_hits & (1 << i)) {
      int h = (s.pad_velocity[i] * 5 + 127) / 255;
      if (h < 1) h = 1;
      oled.fillRect(x, 23 - h, 9, h, SSD1306_WHITE);
    }
  }

  switch (overlay) {
    case Overlay::Volume:
      oled.setCursor(44, 17);
      oled.printf("VOL %3d%%", (int)(s.volume * 100.0f + 0.5f));
      drawBar(s.volume);
      break;

    case Overlay::Sample:
      // Takes the bar's row rather than the pad blocks', so hits stay visible
      // while you audition through a bank.
      oled.setCursor(0, 25);
      oled.printf("%d/%d ", s.sample_index + 1, s.sample_count);
      oled.print(s.sample_name ? s.sample_name : "-");
      break;

    case Overlay::Position:
      if (s.length_ms > 0) drawBar((float)s.position_ms / (float)s.length_ms);
      break;
  }

  drawInputMeter(s.input_level, s.input_clip);
  oled.display();
}
