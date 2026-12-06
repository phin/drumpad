#include "codec_monitor.h"

namespace {

// ES8388 register map, as named in the datasheet and the audio driver.
constexpr uint8_t ADCPOWER     = 0x03;
constexpr uint8_t ADCCONTROL1  = 0x09;  // PGA gain: left [7:4], right [3:0], 3 dB per step
constexpr uint8_t ADCCONTROL2  = 0x0A;  // PGA input: LINSEL [7:6], RINSEL [5:4]
constexpr uint8_t DACCONTROL16 = 0x26;  // mixer source: LMIXSEL [5:3], RMIXSEL [2:0]
constexpr uint8_t DACCONTROL17 = 0x27;  // left mixer: DAC [7], input [6], input volume [5:3]
constexpr uint8_t DACCONTROL20 = 0x2A;  // right mixer, same layout

// Inputs and ADC powered, mic bias off: RXTX start-up turns the bias on, which
// the onboard mics don't need here.
constexpr uint8_t POWER_INPUTS_NO_MICBIAS = 0x09;
constexpr uint8_t PGA_FROM_LINE1          = 0x00;
constexpr uint8_t PGA_FROM_LINE2          = 0x50;
constexpr uint8_t MIXERS_FROM_PGA         = 0x1B;  // LMIXSEL = RMIXSEL = 011
constexpr uint8_t MIXER_DAC_AND_INPUT_0DB = 0xD0;  // DAC on, input on, input at 0 dB

}  // namespace

int monitorWrites(LineInput input, int pga_db, CodecWrite* out, int cap) {
  if (cap < MONITOR_WRITES) return 0;
  if (pga_db < 0) pga_db = 0;
  if (pga_db > 24) pga_db = 24;
  uint8_t step = (uint8_t)(pga_db / 3);

  out[0] = {ADCPOWER, POWER_INPUTS_NO_MICBIAS};
  out[1] = {ADCCONTROL2, input == LineInput::Line1 ? PGA_FROM_LINE1 : PGA_FROM_LINE2};
  out[2] = {ADCCONTROL1, (uint8_t)((step << 4) | step)};
  out[3] = {DACCONTROL16, MIXERS_FROM_PGA};
  out[4] = {DACCONTROL17, MIXER_DAC_AND_INPUT_0DB};
  out[5] = {DACCONTROL20, MIXER_DAC_AND_INPUT_0DB};
  return MONITOR_WRITES;
}
