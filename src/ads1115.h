#pragma once
#include <stdint.h>

#include "i2c_bitbang.h"

// One input at a time of a TI ADS1115, single-shot, measured against GND.
// The ADS1015 takes the same words (its result is 12 bits, left-aligned, so it
// reads on the same scale), so either chip works. Talks through I2cBus, so it
// runs against a fake in tests.
namespace ads {

constexpr uint8_t REG_CONVERSION = 0x00;
constexpr uint8_t REG_CONFIG     = 0x01;

// How long after a conversion is started its result can be read. At 860
// samples/s a conversion takes 1.16 ms, and the data rate may run 10% slow.
// The caller stamps the start before the bus transfers that precede it
// (a result read, then the config write, ~0.9 ms at ~100 kHz), so those are
// included too.
constexpr uint32_t READY_US = 2200;

// Full scale is ±4.096 V, so a 3.3 V input reads about 26400.
constexpr float VOLTS_PER_COUNT = 4.096f / 32768.0f;

// The config word that starts one conversion of `channel` (0..3) against GND:
// ±4.096 V, single-shot, 860 samples/s, comparator off.
uint16_t singleShotConfig(uint8_t channel);

bool startConversion(I2cBus& bus, uint8_t addr, uint8_t channel);

// The result of the last conversion. Read it no sooner than READY_US after
// starting, or it's the previous one.
bool readConversion(I2cBus& bus, uint8_t addr, int16_t& counts);

}  // namespace ads
