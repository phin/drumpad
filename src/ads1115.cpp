#include "ads1115.h"

namespace ads {

namespace {
constexpr uint16_t OS_START        = 1u << 15;
constexpr uint16_t MUX_AIN0_GND    = 4u << 12;  // 4..7 = AIN0..AIN3 against GND
constexpr uint16_t PGA_4V096       = 1u << 9;
constexpr uint16_t MODE_SINGLE     = 1u << 8;
constexpr uint16_t DR_860SPS       = 7u << 5;   // 3300/s on the ADS1015
constexpr uint16_t COMP_QUE_OFF    = 3u;
}  // namespace

uint16_t singleShotConfig(uint8_t channel) {
  return OS_START | (uint16_t)(MUX_AIN0_GND + ((channel & 3u) << 12)) | PGA_4V096 | MODE_SINGLE |
         DR_860SPS | COMP_QUE_OFF;
}

bool startConversion(I2cBus& bus, uint8_t addr, uint8_t channel) {
  uint16_t      cfg   = singleShotConfig(channel);
  const uint8_t buf[] = {REG_CONFIG, (uint8_t)(cfg >> 8), (uint8_t)(cfg & 0xFF)};
  return bus.write(addr, buf, sizeof buf);
}

bool readConversion(I2cBus& bus, uint8_t addr, int16_t& counts) {
  const uint8_t ptr = REG_CONVERSION;
  uint8_t       b[2];
  if (!bus.write(addr, &ptr, 1) || !bus.read(addr, b, 2)) return false;
  counts = (int16_t)((uint16_t)b[0] << 8 | b[1]);
  return true;
}

}  // namespace ads
