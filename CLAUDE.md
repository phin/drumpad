# drumpad

Guitar drum + looper pedal built on an **AI-Thinker ESP32-Audio-Kit V2.2** (ES8388 codec). Three pads trigger WAV samples streamed from LittleFS through the codec's headphone jack; two footswitches drive an event-log looper; an SSD1306 OLED and a single-colour status LED report state; a pot sets output volume.

The pads are three FSRs on the guitar, read by an ADS1115 over a 4-wire cable, so each hit has a velocity — the default build, `env:guitar`. A guitar unit with the earlier PCF8575 still works, as on/off pads: the firmware uses whichever answers at boot. A second build, `env:buttons`, keeps the breadboard tact switches for bench testing. See **FSR pads and velocity**.

## Board pinout (verified against `docs/esp32-audio-kit_v2.2_sch.pdf`)

**The library calls this pin profile "V1" even though the board silkscreen says V2.2.** The library's `AudioKitEs8388V1` vs `AudioKitEs8388V2` distinguishes two different pinouts within the AI-Thinker family — they are not the board's revision number. Use `AudioKitEs8388V1`. V2 puts I2C on 23/18 (which collide with KEY4/KEY5) and BCK on 5; that profile fails I2C with `endTransmission: 2` NACKs.

| Function | GPIO | Notes |
|---|---|---|
| ES8388 I2C SCL / SDA | 32 / 33 | On `Wire`/I2C0. The OLED cannot share it — see below |
| I2S MCLK / BCK / WS / DOUT / DIN | 0 / 27 / 25 / 26 / 35 | |
| PA enable (`ShutDown` → R46 → U4/U5 amp CTRL) | 21 | High = amp on |
| Headphone detect | 39 | R36 pull-up to 3V3 + jack detect switch |
| KEY1 | 36 | Input-only, no internal pull-up; board has external pull-up R53 |
| KEY2 | 13 | **Shares pin with SD_DATA3/CS** — drop KEY2 if SD is enabled |
| KEY3 | 19 | **Shares pin with onboard LED5** — pressing KEY3 also lights LED5 |
| KEY4 / KEY5 / KEY6 | 23 / 18 / 5 | |
| Onboard LED4 | 22 | VDD3V3 → R14 → LED4 → IO22, so it flickers with the OLED's SDA traffic |
| Onboard LED5 | 19 | VDD3V3 → R76 → LED5 → IO19. Shares the pin with KEY3 |
| SD card (SDIO/SPI) | CLK 14, CMD 15, D0 2, D1 4, D2 12, D3/CS 13 | SD_Detect on 34 via R29 |
| KEY_AD (legacy multiplexed-keys ADC line) | 36 | Same pin as KEY1; ignore for our use |

Strapping pins to avoid repurposing: **0, 2, 12, 15** (boot-mode / SD).

## Pedal pin map (`src/pins.h`)

**Full rationale, breadboard layout and bring-up checklist: `docs/wiring.md`.** That file is the authority; this is the summary. The interactive drawing of every connection is `docs/wiring-map.html`.

**Requires DIP switches S1 off, S2 off, S3 off, S4 ON, S5 ON** — S4/S5 route IO13/IO15 to the JTAG header, S2/S3 disconnect the SD card.

| Function | GPIO | Header | Mode |
|---|---|---|---|
| OLED SDA / SCK | 22 / 5 | main | `Wire1`/I2C1, 400 kHz, SSD1306 @ 0x3C |
| Guitar bus SDA / SCL (`env:guitar`) | 23 / 18 | main | Bit-banged I²C, ≤100 kHz, 2 kΩ pull-ups. ADS1115 @ 0x48, pads on A0/A1/A2 (or a PCF8575 @ 0x20, P00/P01/P02) |
| Pad 1 / 2 / 3 (`env:buttons`) | 19 / 23 / 18 | main | `INPUT_PULLUP`, parallel KEY3/KEY4/KEY5 |
| FS1 REC/PLAY (tap), UNDO (hold) | 21 | main | `INPUT_PULLUP` |
| FS2 STOP (tap), CLEAR (hold) | 14 | JTAG MTMS | `INPUT_PULLUP` |
| Pot (volume) | 13 | JTAG MTCK | `analogRead`, ADC2_CH4, 11 dB atten |
| Status LED (single colour) | 12 | JTAG MTDI | `OUTPUT` only — see below |
| *spare* | 15 | JTAG MTDO | 3rd footswitch (restores MUTE) or 2nd LED colour |

External parts: one 220 Ω resistor for the LED and a 1 kΩ pull-up on FS1 (see **Pin traps**), plus two 2 kΩ pull-ups for the guitar bus in the default build (2–5.6 kΩ all work at its speed; 1 kΩ is too strong for I²C), and on the guitar one 5.1 kΩ from each pad's ADS1115 input to 3V3 (4.7–10 kΩ all work). The map draws the values Phin has on hand.

### Only ten pins exist

Two connectors are broken out — main (`21 22 19 23 18 5` usable) and JTAG (`15 13 12 14`, printed on the board as their signal names MTDO MTCK MTDI MTMS). IO0 is the boot pin, TXD/RXD the console. **Everything from GPIO 32 up is an internal trace** (32/33 codec I2C, 34 SD detect, 35 I2S DIN, 36 KEY1, 39 HP detect; 37/38 aren't bonded out of the module) and reaches no pin. Earlier maps in this project's history used 34/35/36/39 and were simply wrong.

Ten pins against nine needs is why there is **no SD card** (1-bit SDIO wants IO14+IO15 — the second footswitch and the spare) and why the **LED is single-colour**. Samples live on LittleFS instead, which has ~2.27 MB free.

### Pin traps

- **`out.begin()` reconfigures pins.** The audio driver sets 5, 18, 19 and 23 to `INPUT_PULLUP` (its keys), 22 to `OUTPUT` (its LED), 12 to `INPUT_PULLUP` and 21 to `OUTPUT HIGH` (amp enable). By default it would also start the SD card over SPI on 13/14/15/2; `cfg.sd_active = false` stops that. Claim every pedal pin after `out.begin()`.
- **IO5, IO19, IO23 and IO18 each carry an onboard key** (KEY6, KEY3–KEY5) through a series resistor, with a capacitor to GND on the key side. The schematic's KEYS block prints no values. If the OLED scan finds nothing, suspect the network on IO5. In `env:guitar`, pressing KEY4 or KEY5 stalls the guitar bus.
- **GPIO 12 is output-only in practice.** Flash-voltage strapping pin: must read LOW at boot. An LED cathode-to-GND can't pull it up, but a switch pull-up or a pot would, and the board wouldn't start.
- **GPIO 21 is the codec's PA enable**, set as `OUTPUT HIGH` by `out.begin()`, so FS1 is claimed after it. On the board it runs through R46 to the amps' CTRL node, which **R51 pulls to ground**. That beats the ESP32's ~45 kΩ internal pull-up, so FS1 reads pressed or half-pressed at rest. Found on the bench, 2026-12-06: phantom taps at boot, and stomps that needed doing twice. FS1 needs a **1 kΩ pull-up** from its breadboard row to 3V3, and `setup()` warns if IO21 reads low at boot. Every `Button` ignores its switch until it has read released once (`PressDecoder::armOnRelease()`), so FS1 low at boot no longer starts a recording; without the pull-up it's simply dead. With the pull-up fitted, the unused speaker amps sit statically enabled. Using it as an input rather than an LED output is deliberate — blinking there would switch the amps at the blink rate. The volume path never touches GPIO 21; an old theory that a volume of 0 re-claims it was checked against the driver and is false.
- **The pot is on ADC2**, which only works because WiFi is never enabled.
- **GPIO 14 is the SD card's CLK**, through R26, with R33 pulling it to 3V3. That pull-up makes FS2 solid at rest, but would load a pot wiper, which is why the pot went to 13. LED4 is not on IO14: it's on IO22.
- **GPIO 13's JTAG pin has R15 to ground** (JT_MTCK, the board side of DIP switch 4). It sits across the lower half of the pot, so the volume curve sags in the middle. The value isn't printed.

### Free indicators

Onboard **LED4** sits on GPIO 22, the OLED's SDA, so it flickers with display traffic. In `env:buttons`, onboard **LED5** (GPIO 19) lights on every kick hit and onboard KEY3/KEY4/KEY5 parallel pads 1/2/3, so that build is testable on the bare board. In `env:guitar`, IO19 is unused. The LEDs by the USB socket belong to the battery-charger chip, not the ESP32.

### Two footswitches, five functions

`PressMode::InstantLong` lets FS1 fire on the press edge (a punch-in must land under the foot) while still reporting a hold. FS2 uses `ShortLong`, where Short waits for release since a hold can't be ruled out sooner.

**Mute is implemented but unreachable** — `Looper::toggleMute()` has no control bound to it, pending a third footswitch on the spare IO15.

## Build & flash

```bash
pio run -t uploadfs                 # WAVs in data/ → LittleFS partition
pio run -t upload                   # env:guitar (default): FSR pads via the ADS1115 (or a PCF8575)
pio run -e buttons -t upload        # env:buttons: breadboard tact-switch pads
pio device monitor
pio test -e native                  # firmware logic tests, on the host
python3 -m unittest discover tools/wiring_map   # wiring map tests
```

Flash over the board's **UART** micro-USB port with a data cable. The upload port is pinned to `/dev/cu.usbserial-0001` in `platformio.ini`. If `Connecting......` hangs: hold BOOT, tap RST, release BOOT. If 460800 baud is unreliable, drop to 115200.

Library versions are pinned to exact commits in `platformio.ini`. The audio libraries' master moves fast and at least once didn't link.

Partition table is `partitions_pedal.csv`, not the stock `huge_app.csv` — 1.5 MB app (firmware is ~770 KB) and **2.37 MB** LittleFS for samples and saved loops. Chip is an ESP32-D0WD-V3 with 4 MB flash. If you change the table, the filesystem offset moves and you must re-run `uploadfs` or the mount fails at boot.

WAVs **must** be 16-bit PCM, 44.1 kHz, mono or stereo. 24-/32-bit files come out as static. The samples are **not in git** (their licence is unconfirmed), so a fresh clone needs its own `data/kick.wav`, `snare.wav` and `hat.wav` before `uploadfs`.

The repo is public (github.com/phin/drumpad). Never commit keys or secrets.

## Wiring map

`docs/wiring-map.html` is an interactive drawing of every connection, with one tab per hardware version: the ADS1115 guitar unit (`velocity`, the default tab), the PCF8575 guitar unit (`guitar`) and the breadboard with tact-switch pads (`buttons`). It is generated, so edit `tools/wiring_map/` and run `python3 tools/wiring_map/build.py`. Never hand-edit the HTML. `geometry.py` holds coordinates and wire routing, `common.py` the wiring every version shares, `guitar_link.py` what the two guitar units share (bus, cable, ¼″ output), `velocity.py`, `guitar.py` and `buttons.py` the parts unique to each, and `page.py` the page itself.

The tests in `tools/wiring_map/tests/` check that every lead lands in a real hole and no hole takes two leads, that every wire lands on a real header pin, that each version's pins agree with `src/pins.h`, and that the committed HTML is up to date.

The two guitar modules put VCC and GND in opposite order, so `guitar_link.add_guitar_link()` takes each module's pin heights and routes the cable's power conductors to suit; a test pins which rail each lands on. The ADS1115's pins are 24 px apart, not 18, so each label, which sits above its pin because wires leave on both sides, is plainly nearer its own pin.

`python3 tools/wiring_map/screenshots.py` (needs Chrome and Pillow) renders `docs/images/wiring-<version>.png`, which `README.md` and pull requests show. `python3 tools/wiring_map/print_sheet.py` (needs Chrome) renders `docs/wiring-<version>.pdf`: the drawing on page 1 and the connection list with tick boxes on page 2, on a 210 × 279.4 mm page that fits A4 and Letter. Both share `chrome.py`. Refresh the images and PDFs whenever the wiring changes, and check each PDF is still two pages.

The ESP32 board is drawn turned 180° from how it reads (POWER right, PHONES left) so both headers sit on the bottom edge facing the breadboard, as Phin places it. Held normally the main header is top right and JTAG top left. Turned round, the main header's GPIO row is the back row and the power row the front; jumpers from the back row exit between front-row pins (`exit_left`/`exit_right` in `geometry.py`).

The breadboard is drawn as Phin's is: rows 1–30 left to right; top rails from the edge in are − then +; bottom rails are − then + at the very bottom.

## Code shape

| File | Owns |
|---|---|
| `src/pins.h` | The pin map. Single source of truth |
| `src/main.cpp` | Audio chain, input dispatch, transport |
| `src/press.{h,cpp}` | Debounce and short/long press decoding |
| `src/buttons.{h,cpp}` | A `PressDecoder` on a GPIO |
| `src/pads.h`, `pads_guitar.cpp`, `pads_buttons.cpp` | Where the pads come from; the PlatformIO env builds one of the two |
| `src/velocity_pads.{h,cpp}` | ADS1115 pad reader: the conversion sweep, unplug grace |
| `src/strike.{h,cpp}` | One pad's readings → hits with a velocity |
| `src/ads1115.{h,cpp}` | ADS1115 single-shot conversions over `I2cBus` |
| `src/velocity.h` | Velocity → the sample's gain |
| `src/guitar_pads.{h,cpp}` | PCF8575 pad reader (on/off): polling, bad-read rejection, unplug grace |
| `src/i2c_bitbang.{h,cpp}` | Software I²C master over an `OpenDrainLines` interface |
| `src/looper.{h,cpp}` | Loop state machine, event log, layers, on-flash byte format |
| `src/loop_store.{h,cpp}` | Moves that byte format to and from `/loop.dat` |
| `src/samples.{h,cpp}`, `sample_names.{h,cpp}` | Per-pad sample banks; naming and sorting |
| `src/ui.{h,cpp}` | Core-0 task, pot sampling, snapshot handoff |
| `src/display.{h,cpp}` | SSD1306 rendering |
| `src/statusled.{h,cpp}`, `led_pattern.{h,cpp}` | The LED pin, and the pattern as a pure function |
| `src/volume.h` | Pot counts → codec volume |
| `src/codec_monitor.{h,cpp}` | The ES8388 register writes that route LINE IN into the output mixers |
| `src/level_meter.{h,cpp}` | Block peak → the OLED's input meter, with fall and clip hold |
| `src/uistate.h` | `UiSnapshot`, the audio-core → UI-core payload |

**Logic is kept hardware-free so it can be tested.** `press`, `looper`, `velocity_pads`, `strike`, `ads1115`, `velocity.h`, `guitar_pads`, `i2c_bitbang`, `led_pattern`, `sample_names`, `codec_monitor`, `level_meter` and `volume.h` include no Arduino headers; `env:native` compiles them and `test/` covers them. Anything touching Arduino, LittleFS or a GPIO stays in a thin wrapper (`buttons`, `loop_store`, `pads_*`, `statusled`, `samples`). Keep new logic on the pure side.

Audio chain:

```
File (LittleFS)  →  StreamCopy  →  EncodedAudioStream(WAVDecoder)
                 →  ChannelFormatConverterStream  →  VolumeStream  →  I2SCodecStream(AudioKitEs8388V1)
```

Re-triggering calls `play(pad, velocity)`, which closes the current `File`, opens the pad's active sample via `samples::open()`, sets the `VolumeStream` to `velocityGain(velocity)`, calls `decoder.begin()` to reset the WAV header parser, and reuses the same `StreamCopy`. Single voice — a new hit cuts the old one.

**The `VolumeStream` is attached as a plain `Print`** (`static_cast<Print&>(out)`). Given the codec as an `AudioStream`, it registers for format changes and would pass a mono file's on to the codec, turning it mono. It uses a `LinearVolumeControl`, set after `begin()` (which installs its own curve), since `velocityGain()` already works in dB. At full velocity it passes samples straight through.

**The converter is what makes mono samples safe.** Files are mono to halve their size, but the codec always runs stereo (`AudioInfo info(44100, 2, 16)`). `ChannelFormatConverterStream` widens whatever the decoder produces, re-configuring its input side on each file's `setAudioInfo` while the codec's channel count never changes. Consequence: a stereo WAV dropped in `data/` also just works, with no per-hit I2S reconfiguration pop.

**Known latency issue, not yet fixed.** The I2S driver keeps 6 × 512 frames ≈ 70 ms queued, and `copier.copy()` blocks until there's room. So during playback `loop()` runs about every 11.6 ms, and a new hit is heard behind whatever is still queued: up to ~70 ms late. Smaller `buffer_count`/`buffer_size` in the I2S config is the likely fix. Tune it by ear, watching for underruns during LittleFS writes.

### Sample banks

`samples.cpp` gives each pad an ordered list, all on LittleFS. Slot 0 is the built-in (`/kick.wav`), then `/<pad>/*.wav`, sorted case-insensitively by the firmware (directory listings promise no order) — up to 12 per pad. **Holding a pad for 600 ms cycles its bank** and auditions the result.

That gesture exists because there is no spare pin. `PressMode::InstantLong` lets the pad fire on the press edge *and* report the hold separately, so adding the gesture costs the hit nothing. The ADS1115 pads' `StrikeDetector` does the same, firing at the strike's peak instead of the edge.

Adding sounds needs no recompile — drop WAVs under `data/` and re-run `uploadfs`. Format must match: 16-bit PCM 44.1 kHz.

### Two-core split

A full 128x32 I2C frame takes ~12 ms. Doing that inline would starve `copier.copy()` and glitch the audio, so **the UI runs on core 0** (`ui.cpp`) and `loop()` stays on core 1 with the audio.

The handoff is a `UiSnapshot` copied under a `portMUX` spinlock. `pad_hits` is a bitmask that **accumulates** across `publish()` calls and is only cleared when the UI core has actually drawn it, so a hit landing between frames isn't lost.

Two rules this split imposes:

- **Codec volume writes run on core 0.** The codec is on `Wire` (internal 32/33) and the OLED on `Wire1` (22/5), so they don't share a bus, but blocking I²C calls stay off the audio core. `main.cpp` hands `ui::begin()` a `VolumeSink` and the UI core calls it, gated by a 1% deadband so pot noise doesn't hammer the register. The driver turns 0..1 into an output step from 0 to 33: −45 dB to +4.5 dB in 1.5 dB steps (`codecVolumeDb()` in `volume.h`). Each live pad hit logs the pot's raw reading and that dB, since without velocity the pot alone sets how loud a hit is.
- **The UI core touches only `Wire`/`Wire1`, GPIO and ADC.** It never reaches back into `Looper`.

The guitar bus is bit-banged. **With an ADS1115 a task on core 0 reads it** (`pads_guitar.cpp`, priority 2, above the UI task's 1), because each pad is read only every ~9 ms. Polled from `loop()`, which runs every ~12 ms during playback, that would be every ~35 ms, missing short taps and their peaks. The task sleeps a tick between polls and hands hits to `loop()` through a FreeRTOS queue. With a PCF8575, `loop()` polls it directly on core 1, at most every 2 ms (~0.3 ms a read).

### Input handling

`PressDecoder::update()` debounces at 25 ms and returns at most one event per call. The first edge after a quiet spell is accepted at once, then edges are ignored for 25 ms. `long_press_ms == 0` reports `Short` on the **press** edge (pads, FS1 — a hit or a punch-in has to land under the finger). A nonzero threshold defers `Short` to release, since a hold can't be ruled out until then, and fires `Long` the moment the threshold passes so a held footswitch responds while it's still down.

Every GPIO `Button` calls `armOnRelease()`: nothing counts until the switch has read released once. A switch held at power-up, or FS1 pulled low by R51, then can't fire a phantom press. The release is treated as an edge, so its bounce is debounced too. The guitar pads don't use it.

`loop()` polls the footswitches before the pads, so a pad struck together with the punch-in lands on the loop's downbeat.

## Looper

Event-log looper: pads log MIDI-style `DrumEvent`s and `tick()` retriggers the WAVs at the right offsets. It does not record audio *yet* — GPIO 35 (I2S DIN) is an internal trace, so line-in capture was never blocked by the pin map; it just isn't built.

```
Empty ──FS1──▶ Recording ──FS1──▶ Playing ──FS1──▶ Overdubbing ──FS1──▶ Playing …
                   │                │ ▲                  │
               FS2 │            FS2 │                FS2 │
                   ▼                ▼ │                  ▼ │
                Stopped           Stopped              Stopped
Any state ──FS2 held 600ms──▶ Empty
```

| Switch | GPIO | Short press | Long press (600 ms) |
|---|---|---|---|
| FS1 | 21 | Cycle Empty→Rec→Play→Overdub→Play… | Undo newest overdub layer |
| FS2 | 14 | Play/Stop toggle; ends the take while Recording (no-op when Empty) | Clear to Empty |

**Transport.** Rec→Play and Stop→Play start the pass from the top. Rec→Stop (FS2 during the first take) sets the length and keeps the take, stopped, instead of ignoring the stomp. Overdub→Play keeps the playhead running, so ending an overdub doesn't jump the groove. Overdub→Play and Overdub→Stop both mark the loop dirty so the pass is saved.

**Timing.** Time comes in as arguments (`main.cpp` passes `millis()`), so the looper runs unchanged in tests. Event offsets live in `(0, length]`: the downbeat is stored as `length`, not 0, so it falls inside the `(previous, now]` window that closes each pass. A restart owes the downbeat on the next tick. Each event keeps the hit's velocity, so a loop plays back with its dynamics. An overdub hit is stamped at the playhead the last tick reached, so it replays from the next pass instead of echoing straight back. A stall longer than a whole loop skips what it missed rather than bursting it out.

**Layers.** Each `DrumEvent` carries a `layer`. The first recording pass is layer 0; every `Play→Overdub` transition opens a new one. `onUndo()` compacts out the top layer's events and returns how many it dropped, or -1. It refuses to drop layer 0 — that would leave a correct-length loop with nothing in it, which is a worse Clear. Undo mid-overdub discards the in-progress pass and opens a fresh one so the foot can stay down. `layer_count_` saturates at 255 rather than wrapping, since aliasing back onto layer 0 would make undo destructive.

**Mute** stops `tick()` emitting events but keeps the playhead advancing and re-anchoring, so unmuting drops back in on the beat instead of restarting the bar.

Drum re-triggers from `tick()` use `triggerPad(pad, log_to_loop=false, now)` so they don't double-record during overdub.

**Buffers.** The event log is a fixed `DrumEvent[1024]` in SRAM (~8 KB), appended and NOT sorted, so `tick()` does a full linear scan per window — N is small. There is no audio buffer: an unused 2.6 MB PSRAM allocation was removed. Add one back when audio looping is built.

**To add audio looping:** the codec already runs `RXTX_MODE` with LINE IN on the ADC (see **Guitar monitor and input meter**). Feed that PCM into a `Looper::writeInput`, and mix loop audio + live input + drum WAVs through `OutputMixer<int16_t>` (audio-tools `CoreAudio/AudioOutput.h`). Reference: `streams-audiokit-ram-audiokit.ino` in the library's examples. It will need a sample-count clock so audio and events stay phase-locked.

### Persistence

Saved to `/loop.dat` on LittleFS by `LoopStore`. `Looper::serialize()`/`deserialize()` own the format: a 12-byte header (magic `DPL1`, length, event count, layer count) and 8 bytes per event (time, pad, layer, velocity, a zero), all little-endian. Velocity took a byte that older firmware wrote as 0, which loads as full and which older firmware ignores, so the magic didn't change. A loop is ≤ 8 KB and typically a few hundred bytes.

`deserialize()` rejects a short buffer, a bad magic, a zero length, an impossible event count, an event past the loop's end, or an event on a layer that doesn't exist — and leaves the looper untouched unless it succeeds. Files from older firmware load: a downbeat stored as 0 becomes `length`, and a layer count of 0 means 1. Restored loops come up `Stopped`.

State transitions set a dirty flag rather than writing inline; `loop()` calls `takeDirty()` and flushes **outside** the transition, so a flash write never lands inside one. Clear sets dirty with an empty loop, which makes `save()` delete the file — so Clear also clears what survives a power cycle. Bump `LOOP_MAGIC` if the format ever changes.

**Loop length is not flash-bound.** `loop_length_ms_` is a `uint32_t`; the only cap is `MAX_EVENTS = 1024` *hits*, which is ~4 minutes of continuous 4-hits-per-second playing. Raising it is cheap in RAM (8 bytes each), but `tick()` linear-scans the whole log per window — past a few thousand events, sort the log and walk it with a cursor instead.

## Status LED

**Single colour on GPIO 12**, cathode to GND through 220 Ω (`PIN_LED` in `pins.h`). One pin means state is carried by *rhythm*, not hue:

| State | Behavior |
|---|---|
| Empty | Dark; a pad hit flashes full and fades out over 250 ms |
| Recording | Solid |
| Playing | Full on the downbeat, fading out over 300 ms — it beats time. Hits don't flash |
| Overdubbing | Raised-cosine pulse between 10% and full, every 400 ms |
| Stopped | Breathes up to 45% and back every 3 s; pad-hit flashes show over it |

**It's dimmed with LEDC PWM**: channel 6, 25 kHz so the switching can't whine into the audio, 8-bit. `ledLevel()` (`led_pattern.cpp`) works in perceived brightness and `ledDuty()` applies a 2.2 gamma, without which a linear fade seems to snap off at the dark end. The UI task updates it at 25 Hz, so the shortest fade spans about six steps.

`statusled::update()` ignores `s.muted` — there is no mute indication, which costs nothing today since no control can set it. A second colour on the spare IO15 is the alternative to spending that pin on a third footswitch.

## Display

128x32, redrawn at 25 Hz. State label in size-2 text top-left; loop length and layer/mute at x=80; three pad-activity blocks at y=18, each filled from the bottom as far as its hit's velocity. The bottom bar shows loop position, and swaps to a volume readout for 1.2 s after the pot moves.

The pedal stays fully playable if the panel doesn't ACK — `display::begin()` returns false and `render()` becomes a no-op rather than halting.

The SSD1306 is constructed with 400 kHz both during and after transfers. Its default restores 100 kHz after every frame, re-clocking `Wire1` twice per frame.

## Guitar monitor and input meter

The guitar on LINE IN is always audible. The codec mixes it with the drums in its **analog** path: LINE IN → PGA → output mixer → headphone amp. It never passes through the ESP32, so it adds no latency and the ~70 ms I2S queue doesn't apply to it. The output volume registers (0x2E–0x31) sit after the mixer, so the pot sets drums and guitar together.

- **No driver API exists for this.** `startGuitarMonitor()` in `main.cpp` writes the registers from `monitorWrites()` (`codec_monitor.cpp`) with `es8388_write_reg()`, after `out.begin()`, and reads each one back.
- **Why LINE IN used to be silent:** the driver's setup routes only the DAC into the mixers (0x27/0x2A = 0x90). Its own line-in branch writes 0x50, which would drop the DAC, and it's unreachable anyway.
- **Register meanings:**
  - 0x26 = 0x1B: both mixers take the PGA. The ES8388 datasheet (rev 5.0, §6.3.16) gives 011 as "ADC input (after mic amplifier)". Linux's es8328 driver encodes this register differently, so don't copy values from it.
  - 0x27/0x2A = 0xD0: DAC and input both into the mixer, input at 0 dB.
  - 0x0A picks the PGA's input: 0x50 for LIN2, 0x00 for LIN1.
  - 0x09 is the PGA gain, 3 dB per step.
  - 0x03 = 0x09 keeps the mic bias off. The RXTX start-up turns it on.
- **Which input pair:** the schematic shows only the module's LINEINL/LINEINR pins, and library comments conflict about LIN1 vs LIN2. `MONITOR_INPUT` in `main.cpp` is LIN2; flip it if the meter stays flat while the guitar plays.
- **Gain:** `MONITOR_PGA_DB` sets it, +18 dB. The line input is 20 kΩ, so a passive guitar arrives weak: at +6 dB it peaked around −30 dBFS on the bench, some 30 dB under a drum hit and inaudible next to it. The meter's clip lamp (and an `in: CLIP` log line) say when to lower it. The mixer's own input gain (0x27/0x2A bits 5:3) can add up to +6 dB more, but the meter can't see it.
- **A mono TS plug** grounds the right input, so the guitar is on the left channel only. That's the channel the ¼″ output takes.

The codec runs **full duplex** (`RXTX_MODE`, DIN on GPIO 35), only so the ADC can feed the meter. The UI task on core 0 drains the RX side every frame with a zero-timeout `i2s_read()` on port 0. The IDF driver locks RX and TX separately, so this never stalls the audio core's writes. `LevelMeter` turns each frame's peak into a 48 dB bar with an instant rise, a 24 dB/s fall and a 1 s clip hold. The display draws it in the rightmost 3 px column, and everything else stays left of x = 123. `LOG_INPUT_LEVEL` prints the level on serial in 6 dB steps.

## FSR pads and velocity

The FSRs are read over a guitar bus of their own, bit-banged on IO23/IO18 (`i2c_bitbang.cpp`). Both hardware I²C controllers are taken: the codec has `Wire` and the OLED `Wire1`. The bus runs at ≤100 kHz with 2 kΩ pull-ups for a few metres of cable. `pads::begin()` probes it once, at boot: **an ADS1115 at 0x48 wins**, and a PCF8575 at 0x20 is the fallback. So plug the guitar in before powering up.

**ADS1115 (velocity).** Each FSR is the bottom leg of a divider: one leg to GND, the other to A0/A1/A2, with 5.1 kΩ (4.7–10 kΩ) from that input to 3V3. Pressing harder pulls the input lower.
- `ads1115.cpp` starts single-shot conversions (±4.096 V, 860 SPS, against GND) and reads them back. The ADS1015 takes the same words and reads on the same scale.
- `velocity_pads.cpp` reads the pads in turn. Each poll collects the conversion started on an earlier one once `ads::READY_US` (2.2 ms) has passed, then starts the next. That covers the 1.16 ms conversion, the data rate running 10% slow, and the bus transfers stamped before it. With 1 ms ticks a pad comes round every ~9 ms.
- `strike.cpp` turns one pad's readings into hits. Pressure is 0..1 below the highest reading seen, which is the pad at rest, so there's no calibration step, and a pad held at power-up can't fire. A strike starts at 15% pressure (`ON_PRESSURE`), ends below 8% (hysteresis), and fires once its peak is known: the first reading that stops rising, or 8 ms after the start. A strike already at full pressure (80%) fires at once. Hits closer than 25 ms are taken as bounce. Holding 600 ms gives `Long`, as `InstantLong` does.
- Velocity runs 1..255, linear in peak pressure from 15% to 80%. `velocityGain()` maps it to −24 dB..0 dB, linear in dB. Each hit logs its velocity next to the pot's volume. Tune `ON_PRESSURE`/`FULL_PRESSURE` from those logs if soft hits don't register or hard ones never reach full.
- An input that never reads above ~1 V (`MIN_REST`) isn't a divider, perhaps a missing resistor, and never fires.
- Failed transfers are ridden out for five in a row; after that the unit counts as unplugged and any strike in progress is dropped. Connects and disconnects are logged.

**PCF8575 (on/off fallback).** Each FSR pulls its port pin low once pressed past the chip's input threshold (`guitar_pads.cpp`), so every hit is full velocity.
- A read with any non-pad pin low is rejected as garbage (SDA shorted low reads all zeros).
- Up to five failed reads in a row are ridden out on the last good state, so one glitch mid-hold can't end the hold and re-strike the pad.
- After five, the unit counts as unplugged and its pads are released.

Because the guitar has its own bus, the OLED's frames don't delay pad reads.

## Known dead-ends to skip

- **Don't enable WiFi or Bluetooth.** Deliberate project constraint, not an oversight. The volume pot sits on an ADC2 channel, and ADC2 is unusable while the WiFi driver is running — turning the radio on silently kills the knob. The chip has the hardware (`Features: WiFi, BT` from `esptool flash_id`); we simply never initialise it.
- Don't try `AudioKitEs8388V2` — wrong pinout for this board, NACKs I2C.
- Don't put the guitar cable on the OLED's `Wire1`. The cable needs ≤100 kHz, which would stretch every OLED frame to ~47 ms and delay pad reads.
- Don't claim any pin (`pads::begin()`, a `Button`, `ui::begin()`) before `out.begin()`. It resets 5/12/18/19/21/22/23 to its own defaults.
- Don't drive an LED on GPIO 21 — it's the speaker-amp enable. Static input levels only, or the amps tick at the blink rate.
- Don't put an output on GPIO 23/19/18/5 — the onboard buttons would short it to GND when pressed. (The guitar bus on 23/18 is open-drain, so that's safe.)
- Don't use `INPUT_PULLUP` on GPIO 34/35/36/39 — input-only pins with no internal pull-ups.
- Don't put a pull-up on GPIO 12 — strapping pin, must read LOW at boot or the chip configures for 1.8 V flash.
- Don't enable the SD card without first moving FS2 off IO14 and freeing IO15 — 1-bit SDIO needs both. The driver's own SD start is turned off with `cfg.sd_active = false`.
- Don't unpin the audio libraries in `platformio.ini` without building both envs.

## Breadboard gotcha

On a 4-pin tact switch the two legs on the **same side of the trench** are internally shorted; the switch bridges *across* the trench. Wiring signal and GND to the same side gives a pad that reads permanently pressed. Probe each button unpressed — you want open circuit between the two wire points.
