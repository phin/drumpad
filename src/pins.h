#pragma once
#include <stdint.h>

// Pin map v5. Full rationale in docs/wiring.md; the interactive drawing of every
// connection is docs/wiring-map.html.
//
// Only two connectors are broken out:
//   Main header:  GND 0 RST TXD RXD 3V3 3V3 / 21 22 19 23 18 5 GND
//   JTAG header:  15 13 12 14, printed as MTDO MTCK MTDI MTMS
//
// Nothing above GPIO 23 is reachable — 32/33 go to the codec, 34 to SD detect,
// 35 to I2S DIN, 36 to KEY1, 39 to headphone detect, and 37/38 are not bonded
// out of the module at all. IO0 is the boot pin and TXD/RXD are the serial
// console, which leaves exactly ten usable pins: 5 18 19 21 22 23 12 13 14 15.
//
// REQUIRED DIP SWITCH POSITIONS: S1 off, S2 off, S3 off, S4 ON, S5 ON.
//   S4 ON   routes IO13 to the JTAG header, away from KEY2 and SD DATA3
//   S5 ON   routes IO15 to the JTAG header, away from SD CMD
//   S2/S3 off disconnects the SD card, which is deliberate — 1-bit SDIO wants
//   IO14 and IO15, and those are the footswitch and the spare.
//
// Onboard keys: per the schematic's KEYS block, IO19, IO23, IO18 and IO5 each
// reach an onboard key (KEY3–KEY6) through a series resistor, with a capacitor
// to GND on the key side. Pressing one pulls its pin low.

// OLED on I2C1 (Wire1). The codec owns Wire/I2C0 at GPIO 32/33, which never
// leave the module. IO5 also carries KEY6. I2C is open-drain, so pressing KEY6
// cannot short anything, but the key's capacitor may slow the clock edges —
// unverified. If the boot scan finds nothing at 0x3C, suspect that first.
constexpr int     PIN_OLED_SDA = 22;
constexpr int     PIN_OLED_SCL = 5;
constexpr uint8_t OLED_ADDR    = 0x3C;

// Drum pads, buttons build (`pio run -e buttons`). Each parallels an onboard
// key, so that build is playable on the bare board. Press reads LOW.
constexpr int PIN_PAD1 = 19;  // KEY3 — also drives onboard LED5, free hit tick
constexpr int PIN_PAD2 = 23;  // KEY4
constexpr int PIN_PAD3 = 18;  // KEY5

// Drum pads, guitar build (the default). Three FSRs on the guitar are read
// over a 4-wire cable, on a bit-banged I2C bus of its own on the two pins the
// button pads free up. Its own bus keeps the long, slow cable away from the
// OLED's 400 kHz bus. Pressing KEY4 or KEY5 stalls this bus.
//
// An ADS1115 reads how hard each pad is hit; each FSR is the bottom leg of a
// divider with 4.7–10 kΩ to 3V3. Without one, a PCF8575 reads the pads as on/off.
// Whichever answers at boot is used, the ADS1115 first.
constexpr int     PIN_GUITAR_SDA = 23;
constexpr int     PIN_GUITAR_SCL = 18;
constexpr uint8_t ADS_ADDR       = 0x48;  // ADS1115, ADDR to GND
constexpr uint8_t ADS_PAD_CHANNELS[3] = {0, 1, 2};  // A0 kick, A1 snare, A2 hat
constexpr uint8_t GUITAR_ADDR    = 0x20;  // PCF8575, A0–A2 to GND
constexpr uint8_t GUITAR_PAD_BITS[3] = {0, 1, 2};  // P00 kick, P01 snare, P02 hat

// Footswitches, internal pull-ups, press reads LOW.
// FS1's pin is also the amp enable (ShutDown → R46 → amp CTRL), which R51
// pulls to ground harder than the internal pull-up can lift it. FS1 needs a
// 1 kΩ pull-up to 3V3 on the breadboard, or it reads pressed at rest.
// FS2's pin is the SD clock, already pulled up by R33 through R26.
constexpr int PIN_FS_PRIMARY = 21;  // Amplifier ShutDown — claim after out.begin()
constexpr int PIN_FS_STOP    = 14;  // JTAG MTMS, SD CLK

// Volume pot. ADC2_CH4 — usable only because WiFi is never enabled, which is a
// hard project constraint. The JTAG pin has R15 to ground on the board, which
// sags the middle of the curve. IO14 is the other reachable ADC2 pin, but its
// SD-clock pull-up would load the wiper harder.
constexpr int PIN_POT = 13;

// Single-colour status LED. GPIO 12 is the flash-voltage strapping pin and
// must read LOW at boot, so it can only ever be an output: an LED with its
// cathode to GND cannot pull it up, but a switch pull-up or a pot would, and
// the board would fail to start. Never make this an input.
constexpr int PIN_LED = 12;

// Spare: GPIO 15 on the JTAG header (S5 ON). Free for a third footswitch —
// which would restore MUTE — or a second LED colour.
