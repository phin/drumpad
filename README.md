# drumpad

Drum pads on your guitar, and a looper at your feet. Three force-sensitive pads (FSRs) on the guitar body trigger kick, snare and hi-hat samples. Two footswitches record, overdub, undo, stop and clear loops of what you play. It runs on an AI-Thinker **ESP32-Audio-Kit V2.2** and plays through the board's headphone output into an amp.

> **Status: work in progress.** The firmware builds, its logic is covered by unit tests, and it boots on the board. The full hardware build is being wired now. See [Known issues](#known-issues).

![Wiring of the FSR guitar unit: the ESP32 board at the top, the breadboard in the middle, two footswitches and the PCF8575 with three FSRs below](docs/images/wiring-guitar.png)

## What it does

- **Three pads:** kick, snare and hi-hat. The default build reads FSRs on the guitar through a PCF8575 I/O expander, over a 4-wire cable. A second build reads tact switches on a breadboard, or the board's own KEY3–KEY5.
- **Sample banks:** each pad holds up to 12 sounds. Hold a pad for 600 ms to step to the next one and hear it.
- **Looper:** records your hits, not audio, and plays them back in time. It overdubs in layers, undoes the newest layer, and keeps the loop through a power cycle.
- **Feedback:** a 128×32 OLED shows the looper state, loop length, layers, pad hits and loop position. A single status LED shows the state by rhythm.
- **Guitar monitor:** plug the guitar into the board's LINE IN and it's always heard, mixed with the drums inside the codec, with no added delay.
- **Volume:** a B10k pot sets the output level of the drums and the guitar together.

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
| B10k potentiometer | Linear taper is right here: the codec's volume steps are already in dB |
| LED + 220 Ω resistor | Single colour |
| 2 momentary footswitches | SPST, or a momentary 3PDT. Latching switches won't work |
| 1 kΩ resistor | FS1 pull-up. The board pulls FS1's pin low through the speaker-amp enable, which beats the ESP32's own pull-up |
| PCF8575 16-bit I/O expander module | On the guitar, address 0x20 with A0–A2 to GND |
| 3 FSRs | One per pad. Don't solder to their tails: heat melts them |
| 2 × 2.2–5.6 kΩ resistors | Pull-ups for the guitar cable's two data lines. 2.2 kΩ is the design value; not 1 kΩ, which is too strong for I²C |
| 4-conductor cable | Guitar to pedal: SDA, SCL, 3V3, GND. A TRRS cable works |
| ¼″ mono jack + a 3.5 mm stereo cable to cut | The output to the amp |
| Breadboard, jumpers, micro-USB data cable, 5 V USB supply | |

The **buttons build** swaps the PCF8575, the FSRs, the I²C pull-ups and the cable for three tact switches on the breadboard. It keeps the FS1 pull-up.

### Board setup

Set the DIP switches by the numbers printed on the block: **1, 2, 3 OFF · 4, 5 ON**. Switch 4 routes IO13 to the pot; the others disconnect the SD card, which this pedal doesn't use.

### Pin map

| Function | GPIO | Header |
|---|---|---|
| OLED SDA / SCK | 22 / 5 | main |
| Guitar bus SDA / SCL (FSR build) | 23 / 18 | main |
| Pads 1 / 2 / 3 (buttons build) | 19 / 23 / 18 | main |
| FS1: record / play, hold to undo | 21 | main |
| FS2: stop, hold to clear | 14 | JTAG, printed MTMS |
| Volume pot | 13 | JTAG, printed MTCK |
| Status LED | 12 | JTAG, printed MTDI |
| Spare | 15 | JTAG, printed MTDO |

The board breaks out only ten usable pins, which is why there's one LED colour and no SD card. [`src/pins.h`](src/pins.h) is the single source of truth.

## Wiring

**The interactive wiring map is the easiest way to build it:** [`docs/wiring-map.html`](docs/wiring-map.html).
- Open it in a browser after cloning. GitHub only shows the file's source.
- Tap any wire, part or row to see where both ends go.
- Show one build stage at a time.
- Tick off each connection as you check it.

**To print it:** [`docs/wiring-guitar.pdf`](docs/wiring-guitar.pdf) and [`docs/wiring-buttons.pdf`](docs/wiring-buttons.pdf). Each is two pages: the drawing, then every connection with a tick box. The pages fit both A4 and US Letter at 100%.

Step-by-step instructions, with continuity tests and what each stage should print, are in [`docs/wiring.md`](docs/wiring.md).

### FSR guitar unit (default)

![Wiring of the FSR guitar unit](docs/images/wiring-guitar.png)

The breadboard keeps the OLED, pot, LED and footswitch junctions, with a 1 kΩ pull-up from FS1's row to the bottom red rail. The guitar's cable lands on rows 18 (SDA) and 23 (SCL), with a 2.2 kΩ pull-up on each, plus the rails. On the guitar, each FSR runs from P00, P01 or P02 to GND. The output is a 3.5 mm plug in the board's PHONES jack, cut and soldered to a ¼″ jack: tip to T, shield to S, and the ring taped off.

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
pio device monitor               # serial log at 115200
```

`platformio.ini` pins the upload port to `/dev/cu.usbserial-0001` (macOS). Change `upload_port` and `monitor_port` for your machine. If upload sticks at `Connecting...`, hold **BOOT**, tap **RST**, release **BOOT**.

A healthy boot on a bare board looks like this. Nothing is wired, so it reports no expander and no OLED, and the pedal carries on:

```
pedal: booting
samples: kick   1 option(s)
samples: snare  1 option(s)
samples: hat    1 option(s)
guitar: no PCF8575 at 0x20 yet — pads wake up when it answers
pedal: pads from FSRs via PCF8575 on IO23 (SDA) / IO18 (SCL)
display: I2C1 scan (SDA 22, SCK 5): nothing responded
display: no ACK at 0x3C — check SDA/SCK, and VCC/GND against the module's own silkscreen
pedal: OLED init FAILED (continuing headless)
pedal: ready
```

The `vfs_api.cpp ... does not exist` lines in between are harmless. They come from optional files that aren't there yet: extra sample folders and a saved loop. Every pad hit and footswitch press is also logged, which helps when checking wiring.

## Tests

```bash
pio test -e native                               # firmware logic, 116 tests, runs on your computer
python3 -m unittest discover tools/wiring_map    # wiring map, 59 tests, Python stdlib only
```

The **firmware tests** cover:
- debounce and tap/hold timing
- the looper's transport, timing, layers and undo
- the saved-loop file format, and every way a file can be corrupt
- LED rhythms, volume scaling and sample naming
- the input meter, and the codec writes that route the guitar to the output
- the software I²C driver, run against a simulated PCF8575 line by line: missing devices, clock stretching, shorted lines, a chip stuck mid-transfer
- the pad reader's handling of glitches and unplugging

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
  pads_guitar.cpp    pads from the PCF8575 (default build)
  pads_buttons.cpp   pads from tact switches (buttons build)
  guitar_pads.*      PCF8575 pad reader          ┐
  i2c_bitbang.*      software I²C master         │ hardware-free,
  looper.*           loop state machine + format │ unit-tested
  press.*            debounce, tap/hold          │
  led_pattern.*, sample_names.*, volume.h        │
  codec_monitor.*, level_meter.*                 ┘
  loop_store.*, samples.*, buttons.*, statusled.*, ui.*, display.*
test/                firmware unit tests (env:native)
tools/wiring_map/    generator for docs/wiring-map.html, its tests, screenshots.py, print_sheet.py
docs/                wiring guide, interactive map, print sheets, screenshots, board schematic
```

## Known issues

- **Latency during playback:** a hit can be heard up to about 70 ms late while a sample is still playing, because the audio driver queues that much audio ahead. Smaller I²S buffers should fix it, but they need tuning by ear.
- **No velocity yet:** the PCF8575 only reads pressed or not pressed. Adding an ADS1015 on the same guitar bus is the planned upgrade.
- **Fully down isn't silent:** the knob at zero is the codec's lowest step, about −45 dB.
- **A passive guitar sounds dull straight into LINE IN:** the line input loads the pickups far more than an amp does. Any buffered pedal in front of it, such as a tuner, fixes that.
- **FS1 needs a 1 kΩ pull-up:** the board ties GPIO 21 to the speaker-amp enable, which has a pull-down (R51). Without the resistor, FS1 reads pressed, or half-pressed, at rest.
- **Mute has no control:** it's implemented, but needs a third footswitch on the spare IO15.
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
