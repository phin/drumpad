# drumpad

Drum pads on your guitar, and a looper at your feet. Three force-sensitive pads (FSRs) on the guitar body trigger kick, snare and hi-hat samples. Two footswitches record, overdub, undo, stop and clear loops of what you play. It runs on an AI-Thinker **ESP32-Audio-Kit V2.2** and plays through the board's headphone output into an amp.

> **Status: work in progress.** The firmware builds, its logic is covered by unit tests, and it boots on the board. The full hardware build is being wired now. See [Known issues](#known-issues).

![Wiring of the FSR guitar unit: the ESP32 board at the top, the breadboard in the middle, two footswitches and the ADS1115 with three FSRs below](docs/images/wiring-velocity.png)

## What it does

- **Three pads:** kick, snare and hi-hat. The default build reads FSRs on the guitar through an ADS1115, over a 4-wire cable, so how hard you hit sets how loud the hit is. A guitar unit built with the earlier PCF8575 still works, as on/off pads. A second build reads tact switches on a breadboard, or the board's own KEY3–KEY5. A third puts a second ESP32 on the guitar: it reads the FSRs with no resistors, and the volume knob too, and sends them down the cable.
- **Sample banks:** each pad holds up to 12 sounds. Hold a pad for 600 ms to step to the next one and hear it.
- **Looper:** records your hits, not audio, and plays them back in time. It overdubs in layers, undoes the newest layer, and keeps the loop through a power cycle.
- **Feedback:** a 128×32 OLED shows the looper state, loop length, layers, pad hits and loop position. A single status LED shows the state by rhythm.
- **Guitar monitor:** plug the guitar into the board's LINE IN and it's always heard, mixed with the drums by the ESP32, about 6 ms behind.
- **Volume:** a B10k pot sets the output level of the drums and the guitar together. In the child-ESP32 build it sits on the guitar.

## Controls

| Control | Tap | Hold 600 ms |
|---|---|---|
| **Pad** | Play its sound; recorded while recording or overdubbing | Switch to the next sample in that pad's bank |
| **FS1** | Record → Play → Overdub → Play → … | Undo the newest overdub layer |
| **FS2** | Stop / Play. While recording, it ends the take and stops | Clear the loop |
| **Pot** | Volume of drums and guitar. Fully down is about −45 dB, not silent | — |

```
Empty ──FS1──▶ Recording ──FS1──▶ Playing ──FS1──▶ Overdubbing ──FS1──▶ Playing …
                   │                │ ▲                  │
               FS2 │            FS2 │                FS2 │
                   ▼                ▼ │                  ▼ │
                Stopped           Stopped              Stopped
Any state ──FS2 held 600 ms──▶ Empty
```

How the looper behaves:

- **Recording:** the first FS1 tap starts recording. The second sets the loop length and starts playback from the top. FS2 instead sets the length and stops.
- **Overdubs:** leaving an overdub keeps the loop playing in time.
- **Restarts:** Stop then Play restarts the loop from the top.
- **Undo:** never removes the first recording. Use Clear for that.
- **Saving:** the loop is saved after each recording or overdub pass, and restored, stopped, at power-up. Clear deletes the saved copy too.

### Status LED

One colour, so each state has its own rhythm. The LED fades rather than switching, so the rhythms are easy to tell apart at a glance:

| State | LED |
|---|---|
| Empty | Dark; each pad hit flashes and fades out |
| Recording | Solid |
| Playing | Flashes on the downbeat of each loop and fades out, so it beats time |
| Overdubbing | Quick pulse, 2.5 times a second |
| Stopped | Slow, dim breathing, plus pad-hit flashes |

### Display

- **Top left:** `READY`, `REC`, `PLAY`, `DUB` or `STOP`.
- **Top right:** the loop length in seconds, with the layer count (`L2`, `L3` …) below it.
- **Middle:** three small blocks that fill on each pad hit.
- **Bottom bar:** the loop position. It shows `VOL nn%` for 1.2 s after you turn the pot, and the sample name for 1.8 s after you switch samples.
- **Right edge:** the guitar input level, with a small clip lamp on top that stays lit for a second after the input clips.

The pedal still works if the OLED is missing.

## Hardware

### Parts (FSR guitar build)

| Part | Notes |
|---|---|
| AI-Thinker ESP32-Audio-Kit V2.2 | ES8388 codec; ESP32-A1S module with PSRAM |
| SSD1306 OLED, 128×32, I²C | The common 0.91″ 4-pin module, address 0x3C |
| B10k potentiometer | Linear taper is right here: the codec's volume steps are already in dB. Anything from 1 kΩ to 10 kΩ works; lower reads steadier |
| LED + 220 Ω resistor | Single colour |
| 2 momentary footswitches | SPST, or a momentary 3PDT. Latching switches won't work |
| 1 kΩ resistor | FS1 pull-up. The board pulls FS1's pin low through the speaker-amp enable, which beats the ESP32's own pull-up |
| ADS1115 ADC module | On the guitar, address 0x48 with ADDR to GND. Reads how hard each pad is hit. An ADS1015 works too |
| 3 FSRs | One per pad. Don't solder to their tails: heat melts them |
| 3 × 5.1 kΩ resistors | On the guitar, one from each pad's ADS1115 input to 3V3. Anything from 4.7 to 10 kΩ works |
| 2 × 2 kΩ resistors | Pull-ups for the guitar cable's two data lines. Anything from 2 to 5.6 kΩ works; not 1 kΩ, which is too strong for I²C |
| 4-conductor cable | Guitar to pedal: SDA, SCL, 3V3, GND. A TRRS cable works |
| ¼″ mono jack + a 3.5 mm stereo cable to cut | The output to the amp |
| Breadboard, jumpers, micro-USB data cable, 5 V USB supply | |

The **buttons build** swaps the ADS1115, the FSRs, the I²C pull-ups and the cable for three tact switches on the breadboard. It keeps the FS1 pull-up.

The **child-ESP32 build** swaps the ADS1115 and its three resistors for a classic ESP32 DevKit (WROOM or WROVER) on the guitar, and moves the pot there. The cable carries 3V3, GND and the DevKit's serial line; its fourth conductor is spare.

### Board setup

Set the DIP switches by the numbers printed on the block: **1, 2, 3 OFF · 4, 5 ON**. Switch 4 routes IO13 to the pot; the others disconnect the SD card, which this pedal doesn't use.

### Pin map

| Function | GPIO | Header |
|---|---|---|
| OLED SDA / SCK | 22 / 5 | main |
| Guitar bus SDA / SCL (FSR build) | 23 / 18 | main |
| Serial in from the child ESP32 (child build) | 23 | main |
| Pads 1 / 2 / 3 (buttons build) | 19 / 23 / 18 | main |
| FS1: record / play, hold to undo | 21 | main |
| FS2: stop, hold to clear | 14 | JTAG, printed MTMS |
| Volume pot (on the guitar in the child build) | 13 | JTAG, printed MTCK |
| Status LED | 12 | JTAG, printed MTDI |
| Spare | 15 | JTAG, printed MTDO |

The board breaks out only ten usable pins, which is why there's one LED colour and no SD card. [`src/pins.h`](src/pins.h) is the single source of truth.

## Wiring

**The interactive wiring map is the easiest way to build it:** [`docs/wiring-map.html`](docs/wiring-map.html).
- Open it in a browser after cloning. GitHub only shows the file's source.
- Tap any wire, part or row to see where both ends go.
- Show one build stage at a time.
- Tick off each connection as you check it.

**To print it:** [`docs/wiring-velocity.pdf`](docs/wiring-velocity.pdf) (ADS1115 guitar unit), [`docs/wiring-child.pdf`](docs/wiring-child.pdf) (child-ESP32 guitar unit), [`docs/wiring-guitar.pdf`](docs/wiring-guitar.pdf) (PCF8575 guitar unit) and [`docs/wiring-buttons.pdf`](docs/wiring-buttons.pdf). Each is two pages: the drawing, then every connection with a tick box. The pages fit both A4 and US Letter at 100%.

Step-by-step instructions, with continuity tests and what each stage should print, are in [`docs/wiring.md`](docs/wiring.md).

### FSR guitar unit with an ADS1115 (default)

![Wiring of the FSR guitar unit with an ADS1115](docs/images/wiring-velocity.png)

The breadboard keeps the OLED, pot, LED and footswitch junctions, with a 1 kΩ pull-up from FS1's row to the bottom red rail. The guitar's cable lands on rows 18 (SDA) and 23 (SCL), with a 2 kΩ pull-up on each, plus the rails. On the guitar, each FSR runs from A0, A1 or A2 to ground, with a 5.1 kΩ resistor from the same pin up to VDD, and a short link ties ADDR to GND. The output is a 3.5 mm plug in the board's PHONES jack, cut and soldered to a ¼″ jack: tip to T, shield to S, and the ring taped off.

### FSR guitar unit with a child ESP32

![Wiring of the FSR guitar unit with a child ESP32](docs/images/wiring-child.png)

The same breadboard and cable, without the pot. On the guitar, a classic ESP32 DevKit takes 3V3 and GND from the cable and sends on GPIO27 to the pedal's IO23. Each FSR runs from GPIO32, 33 or 25 to the DevKit's GND, with no resistor: the pin's built-in pull-up does that job. The pot's wiper goes to GPIO26, its ends to 3V3 and GND. Unplug the guitar cable before plugging the DevKit into a computer.

### FSR guitar unit with a PCF8575

![Wiring of the FSR guitar unit with a PCF8575](docs/images/wiring-guitar.png)

The same breadboard and cable. On the guitar, each FSR runs from P00, P01 or P02 to GND, and every hit plays at full volume.

### Breadboard with button pads

![Wiring of the breadboard build with three tact-switch pads](docs/images/wiring-buttons.png)

The same board, footswitches and FS1 pull-up, with three tact switches straddling the breadboard's centre gap as pads.

The ESP32 board is turned 180° so both headers face the breadboard: POWER on the right, PHONES on the left. Turned that way the headers read backwards, so the wiring guide lists their pin order. The breadboard is drawn with rows 1–30 left to right. From the top edge, the rails run − then +; at the bottom, − then + along the very edge.

## Build and flash

You need [PlatformIO](https://platformio.org/) and a micro-USB **data** cable into the board's **UART** port.

The drum samples aren't in the repo. Add your own 16-bit PCM, 44.1 kHz WAVs (mono is fine) before uploading:

```
data/kick.wav      data/snare.wav      data/hat.wav     (slot 0 for each pad)
data/kick/*.wav    data/snare/*.wav    data/hat/*.wav   (optional extras, sorted by name)
```

Then:

```bash
pio run -t uploadfs              # copy data/ to the board's flash
pio run -t upload                # FSR guitar build (default)
pio run -e buttons -t upload     # or: the breadboard button build
pio run -e with_child -t upload  # or: pads from a child ESP32 on the guitar
pio run -e child -t upload       # ...and this on the DevKit, plugged in on its own
pio device monitor               # serial log at 115200
```

`platformio.ini` pins the upload port to `/dev/cu.usbserial-0001` (macOS). Change `upload_port` and `monitor_port` for your machine. If upload sticks at `Connecting...`, hold **BOOT**, tap **RST**, release **BOOT**.

A healthy boot on a bare board looks like this. Nothing is wired, so it reports no expander and no OLED, and the pedal carries on:

```
pedal: booting
samples: kick   1 option(s)
samples: snare  1 option(s)
samples: hat    1 option(s)
guitar: no ADS1115 at 0x48 or PCF8575 at 0x20 yet — on/off pads wake up when the PCF8575 answers
pedal: pads from FSRs via PCF8575 (on/off) on IO23 (SDA) / IO18 (SCL)
display: I2C1 scan (SDA 22, SCK 5): nothing responded
display: no ACK at 0x3C — check SDA/SCK, and VCC/GND against the module's own silkscreen
pedal: OLED init FAILED (continuing headless)
pedal: ready
```

With the guitar plugged in, the pads line reads `guitar: ADS1115 answering at 0x48, pads sense how hard they're hit`. The guitar is only looked for at boot, so plug it in first. The `vfs_api.cpp ... does not exist` lines in between are harmless. They come from optional files that aren't there yet: extra sample folders and a saved loop. Every pad hit and footswitch press is also logged, which helps when checking wiring. A hit's line shows its velocity and the pot's volume:

```
pad1 kick   vel 180 ( -7.1 dB)  vol  62% = -15.0 dB  (pot raw 2540/4095)
```

## Tests

```bash
pio test -e native                               # firmware logic, 159 tests, runs on your computer
python3 -m unittest discover tools/wiring_map    # wiring map, 59 tests, Python stdlib only
```

The **firmware tests** cover:
- debounce and tap/hold timing
- the looper's transport, timing, layers and undo
- the saved-loop file format, and every way a file can be corrupt
- LED rhythms, volume scaling and sample naming
- the input meter, and the codec writes that route the guitar to the output
- the software I²C driver, run against a simulated chip line by line: reads and writes, missing devices, clock stretching, shorted lines, a chip stuck mid-transfer
- velocity: soft and hard hits, a tap caught in one reading, bounce, rolls, holds, a pad held at power-up, an unwired input
- the ADS1115 driver and its pad sweep: conversion timing, order, unplugging
- both pad readers' handling of glitches and unplugging

The **wiring map tests** check that:
- every lead lands in a real breadboard hole
- no hole or header pin is used twice
- the map's pins match `src/pins.h`
- the committed map is up to date
- the print sheets carry the whole drawing and every connection

## Project layout

```
src/                 firmware
  main.cpp           audio chain, input dispatch
  pins.h             the pin map
  pads_guitar.cpp    pads from the ADS1115 or PCF8575 (default build)
  pads_buttons.cpp   pads from tact switches (buttons build)
  pads_child.cpp     pads and knob from the child ESP32 (with_child build)
  knob_local.cpp     the volume pot on IO13 (the other builds)
  child/main.cpp     firmware for the child ESP32 (child build)
  velocity_pads.*    ADS1115 pad reader          ┐
  strike.*, ads1115.*, velocity.h                │
  guitar_pads.*      PCF8575 pad reader          │
  i2c_bitbang.*      software I²C master         │ hardware-free,
  looper.*           loop state machine + format │ unit-tested
  press.*            debounce, tap/hold          │
  led_pattern.*, sample_names.*, volume.h        │
  codec_input.*, guitar_mix.*, byte_fifo.h       │
  pad_link.*, child_pads.*  child ESP32 link     │
  level_meter.*                                  ┘
  loop_store.*, samples.*, buttons.*, statusled.*, ui.*, display.*
test/                firmware unit tests (env:native)
tools/wiring_map/    generator for docs/wiring-map.html, its tests, screenshots.py, print_sheet.py
docs/                wiring guide, interactive map, print sheets, screenshots, board schematic
```

## Known issues

- **The board clicks when it restarts:** flashing, the RST button or pulling the power stops the codec mid-sound. After that the pedal starts silent and fades in over two seconds, but turn your speakers down before flashing.
- **Saving a loop can cut the sound for a moment:** the flash write when a recording or overdub pass closes can stall the audio loop long enough to drop a little guitar.
- **Velocity thresholds are untuned:** how hard a hit must be to register, and to reach full volume, are first guesses. The serial log shows each hit's velocity to tune them by.
- **Fully down isn't silent:** the knob at zero is the codec's lowest step, about −45 dB.
- **A passive guitar sounds dull straight into LINE IN:** the line input (20 kΩ) loads the pickups far more than an amp does. The input gain makes up the level, but not the lost treble. Any buffered pedal in front of it, such as a tuner, fixes that.
- **FS1 needs a 1 kΩ pull-up:** the board ties GPIO 21 to the speaker-amp enable, which has a pull-down (R51). Without the resistor, FS1 reads pressed, or half-pressed, at rest.
- **Mute has no control:** it's implemented, but needs a third footswitch on the spare IO15.
- **The child-ESP32 build is untested on hardware.** Its boot log prints each pad's resting reading, which should be near 4095.
- **Child-ESP32 pads have little velocity range:** the built-in pull-ups make them sensitive, so most firm hits come out near full volume. A 2–10 kΩ resistor from each pad's pin to 3V3 gives the full range, with no firmware change.
- **Onboard keys share pins:** in the FSR build, the board's KEY4 and KEY5 sit on the guitar bus. Pressing either stalls the pads until released.

## Contributing

- Work on a branch and open a pull request.
- Run both test suites before pushing.
- If you change the wiring, rebuild the map, then refresh the screenshots and print sheets:

  ```bash
  python3 tools/wiring_map/build.py
  python3 tools/wiring_map/screenshots.py   # needs Google Chrome and Pillow
  python3 tools/wiring_map/print_sheet.py   # needs Google Chrome
  ```

- Never commit keys, tokens or other secrets. The repository is public.

## Licence

No licence has been chosen yet, so all rights are reserved by default.
