#pragma once
#include <Arduino.h>

// Pin map v4 — taken from the board's own pinout card, not the schematic PDF.
// Full rationale in docs/wiring.md.
//
// Only two connectors are broken out:
//   Main header:  GND 0 RST TXD RXD 3V3 3V3 / 21 22 19 23 18 5 GND
//   JTAG header:  15 13 12 14   (MTDO MTCK MTDI MTMS)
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

// OLED on I2C1. The codec owns Wire/I2C0 at GPIO 32/33, which never leave the
// module. Both pins below are free of onboard buttons and LEDs — that matters
// for an output, since a button on the same net would short a driven-high line.
constexpr int     PIN_OLED_SDA = 22;
constexpr int     PIN_OLED_SCL = 5;
constexpr uint8_t OLED_ADDR    = 0x3C;

// Drum pads. Each parallels an onboard key, so the pedal is playable on the
// bare board with nothing wired. Press reads LOW.
constexpr int PIN_PAD1 = 19;  // KEY3 — also drives onboard LED5, free hit tick
constexpr int PIN_PAD2 = 23;  // KEY4
constexpr int PIN_PAD3 = 18;  // KEY5

// Footswitches, internal pull-ups, press reads LOW.
constexpr int PIN_FS_PRIMARY = 21;  // Amplifier ShutDown — claim after out.begin()
constexpr int PIN_FS_STOP    = 14;  // JTAG. Onboard LED4 lights while pressed

// Volume pot. ADC2_CH4 — usable only because WiFi is never enabled, which is a
// hard project constraint. IO14 is the other reachable ADC2 pin but onboard
// LED4 hangs off it and would load the wiper.
constexpr int PIN_POT = 13;

// Single-colour status LED. GPIO 12 is the flash-voltage strapping pin and
// must read LOW at boot, so it can only ever be an output: an LED with its
// cathode to GND cannot pull it up, but a switch pull-up or a pot would, and
// the board would fail to start. Never make this an input.
constexpr int PIN_LED = 12;

// Spare: GPIO 15 on the JTAG header (S5 ON). Free for a third footswitch —
// which would restore MUTE — or a second LED colour.
