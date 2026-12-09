#include "codec_input.h"

namespace {

// ES8388 register map, as named in the datasheet and the audio driver.
constexpr uint8_t ADCPOWER    = 0x03;
constexpr uint8_t ADCCONTROL1 = 0x09;  // PGA gain: left [7:4], right [3:0], 3 dB per step
constexpr uint8_t ADCCONTROL2 = 0x0A;  // PGA input: LINSEL [7:6], RINSEL [5:4]

// Inputs and ADC powered, mic bias off: RXTX start-up turns the bias on, which
// the onboard mics don't need here.
constexpr uint8_t POWER_INPUTS_NO_MICBIAS = 0x09;
constexpr uint8_t PGA_FROM_LINE1          = 0x00;
constexpr uint8_t PGA_FROM_LINE2          = 0x50;

}  // namespace

int inputWrites(LineInput input, int pga_db, CodecWrite* out, int cap) {
  if (cap < INPUT_WRITES) return 0;
  if (pga_db < 0) pga_db = 0;
  if (pga_db > 24) pga_db = 24;
  uint8_t step = (uint8_t)(pga_db / 3);

  out[0] = {ADCPOWER, POWER_INPUTS_NO_MICBIAS};
  out[1] = {ADCCONTROL2, input == LineInput::Line1 ? PGA_FROM_LINE1 : PGA_FROM_LINE2};
  out[2] = {ADCCONTROL1, (uint8_t)((step << 4) | step)};
  return INPUT_WRITES;
}
