# drumpad

Guitar drum + looper pedal built on an **AI-Thinker ESP32-Audio-Kit V2.2** (ES8388 codec). Three pads trigger WAV samples streamed from LittleFS through the codec's headphone jack, mixed with the guitar from LINE IN; two footswitches drive an event-log looper; an SSD1306 OLED and a single-colour status LED report state; a pot sets output volume.

The pads are three FSRs on the guitar, read by an ADS1115 over a 4-wire cable, so each hit has a velocity — the default build, `env:guitar`. A guitar unit with the earlier PCF8575 still works, as on/off pads: the firmware uses whichever answers at boot. A second build, `env:buttons`, keeps the breadboard tact switches for bench testing. A third, `env:with_child`, takes the pads and the volume knob from a second ESP32 on the guitar, running `env:child`, over serial. See **FSR pads and velocity** and **Child ESP32**.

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
| Child link RX (`env:with_child`) | 23 | main | UART2 RX only, 115200 baud, from the child's GPIO27. IO18 unused |
| Pad 1 / 2 / 3 (`env:buttons`) | 19 / 23 / 18 | main | `INPUT_PULLUP`, parallel KEY3/KEY4/KEY5 |
| FS1 REC/PLAY (tap), UNDO (hold) | 21 | main | `INPUT_PULLUP` |
| FS2 STOP (tap), CLEAR (hold) | 14 | JTAG MTMS | `INPUT_PULLUP` |
| Pot (volume) | 13 | JTAG MTCK | `analogRead`, ADC2_CH4, 11 dB atten. Unused in `env:with_child`: the knob is on the guitar |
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
pio run -e with_child -t upload     # env:with_child: pads and knob from a child ESP32 on the guitar
pio run -e child -t upload          # env:child: that DevKit, plugged in alone (its port isn't pinned)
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

`docs/wiring-map.html` is an interactive drawing of every connection, with one tab per hardware version: the ADS1115 guitar unit (`velocity`, the default tab), the child-ESP32 guitar unit (`child`), the PCF8575 guitar unit (`guitar`) and the breadboard with tact-switch pads (`buttons`). It is generated, so edit `tools/wiring_map/` and run `python3 tools/wiring_map/build.py`. Never hand-edit the HTML. `geometry.py` holds coordinates and wire routing, `common.py` the wiring every version shares, `guitar_link.py` what the three guitar units share (cable, pull-ups, ¼″ output; its `lines` argument lets the child mark the second data conductor spare), `velocity.py`, `child.py`, `guitar.py` and `buttons.py` the parts unique to each, and `page.py` the page itself. The child tab draws the DevKit's pins in their board order and leaves the pot off the breadboard.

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
| `src/pads.h`, `pads_guitar.cpp`, `pads_buttons.cpp`, `pads_child.cpp` | Where the pads come from; the PlatformIO env builds one of the three |
| `src/knob.h`, `knob_local.cpp` | Where the volume knob is read: IO13, or the child (in `pads_child.cpp`) |
| `src/pad_link.{h,cpp}` | The child ↔ pedal line format: encode, decode, checksum |
| `src/child_pads.{h,cpp}` | The pedal's end of that link: hits, holds, the knob, the heartbeat |
| `src/child/main.cpp` | `env:child`, the firmware for the ESP32 on the guitar |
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
| `src/codec_input.{h,cpp}` | The ES8388 register writes that set up LINE IN for the ADC |
| `src/guitar_mix.{h,cpp}` | One block of output: the guitar plus the drums, and the guitar's peak |
| `src/byte_fifo.h` | The queue between the drum chain and the audio loop |
| `src/fade_in.{h,cpp}` | Start-up: silence, then a fade up to full |
| `src/level_meter.{h,cpp}` | Block peak → the OLED's input meter, with fall and clip hold |
| `src/uistate.h` | `UiSnapshot`, the audio-core → UI-core payload |

**Logic is kept hardware-free so it can be tested.** `press`, `looper`, `velocity_pads`, `strike`, `ads1115`, `velocity.h`, `guitar_pads`, `i2c_bitbang`, `led_pattern`, `sample_names`, `codec_input`, `guitar_mix`, `byte_fifo`, `fade_in`, `level_meter`, `pad_link`, `child_pads` and `volume.h` include no Arduino headers; `env:native` compiles them and `test/` covers them. Anything touching Arduino, LittleFS or a GPIO stays in a thin wrapper (`buttons`, `loop_store`, `pads_*`, `knob_local`, `statusled`, `samples`, `child/main`). Keep new logic on the pure side.

Audio chain:

```
Drums:   File (LittleFS) → StreamCopy → EncodedAudioStream(WAVDecoder)
                         → ChannelFormatConverterStream → VolumeStream → DrumSink → ByteFifo
Guitar:  I2S RX (ADC, LINE IN) ──┐
Drums:   ByteFifo ───────────────┴→ mixBlock() → I2S TX (DAC) → PHONES
```

`pumpAudio()` in `main.cpp` runs once per `loop()`. It reads one 64-frame block from the ADC, and that wait is what paces `loop()` at the sample rate, every 1.45 ms. It tops the drum queue up with `copier.copy()` only as far as the block needs, mixes with `mixBlock()`, and writes with a zero timeout. A full output queue drops the block instead of letting the guitar's delay grow, and serial logs `audio: N block(s) dropped so far`.

**Start-up is quiet.** `FadeIn` keeps the mix silent for 0.5 s after the first block, while the codec and its input settle, then fades it up over 1.5 s (`START_HOLD_MS`, `START_FADE_MS`), as the square of the time so it sounds even. So whatever plays first, a strum, a hit or input noise, never reaches the speakers at full level at once. It can't stop the click at the moment the board resets (flashing, RST, power): the codec loses its clocks mid-sound. The driver itself mutes the DAC while it sets the codec up (`DACCONTROL3`), and the I2S driver's `auto_clear` makes a stalled loop play silence, not the last blocks again.

Re-triggering calls `play(pad, velocity)`, which closes the current `File`, clears the drum queue, opens the pad's active sample via `samples::open()`, sets the `VolumeStream` to `velocityGain(velocity) × DRUM_LEVEL`, calls `decoder.begin()` to reset the WAV header parser, and reuses the same `StreamCopy`. Single voice — a new hit cuts the old one.

**The drum chain ends in `DrumSink`, a plain `Print`** that fills the queue. Given an `AudioStream` instead, the `VolumeStream` would register for format changes and pass a mono file's on. It uses a `LinearVolumeControl`, set after `begin()` (which installs its own curve), since `velocityGain()` already works in dB.

**The converter is what makes mono samples safe.** Files are mono to halve their size, but the codec always runs stereo (`AudioInfo info(44100, 2, 16)`). `ChannelFormatConverterStream` widens whatever the decoder produces, re-configuring its input side on each file's `setAudioInfo` while the codec's channel count never changes. Consequence: a stereo WAV dropped in `data/` also just works, with no per-hit I2S reconfiguration pop.

**Latency.** The I2S driver runs 4 DMA buffers of 64 frames each way (`I2S_BUFFERS`, `BLOCK_FRAMES`), about 6 ms queued. That is the guitar's delay through the pedal, and a hit's. It used to be 6 × 512 frames, about 70 ms.
- **`copier.setDelayOnNoData(0)` matters.** `StreamCopy` otherwise naps 5 ms whenever its file has nothing to give. On the bench that halved the guitar's sample rate, and it sounded badly distorted.
- **Anything that blocks `loop()` for longer than the input queue (4 blocks, 5.8 ms) drops guitar audio.** A LittleFS write when a loop is saved can. A full UART would too, which is why `Serial` gets a 2 KB TX buffer.

### Sample banks

`samples.cpp` gives each pad an ordered list, all on LittleFS. Slot 0 is the built-in (`/kick.wav`), then `/<pad>/*.wav`, sorted case-insensitively by the firmware (directory listings promise no order) — up to 12 per pad. **Holding a pad for 600 ms cycles its bank** and auditions the result.

That gesture exists because there is no spare pin. `PressMode::InstantLong` lets the pad fire on the press edge *and* report the hold separately, so adding the gesture costs the hit nothing. The ADS1115 pads' `StrikeDetector` does the same, firing at the strike's peak instead of the edge.

Adding sounds needs no recompile — drop WAVs under `data/` and re-run `uploadfs`. Format must match: 16-bit PCM 44.1 kHz.

### Two-core split

A full 128x32 I2C frame takes ~12 ms. Doing that inline would stall the audio loop, which has 1.45 ms per block, so **the UI runs on core 0** (`ui.cpp`) and `loop()` stays on core 1 with the audio.

The handoff is a `UiSnapshot` copied under a `portMUX` spinlock. `pad_hits` is a bitmask that **accumulates** across `publish()` calls and is only cleared when the UI core has actually drawn it, so a hit landing between frames isn't lost.

Two rules this split imposes:

- **Codec volume writes run on core 0.** The codec is on `Wire` (internal 32/33) and the OLED on `Wire1` (22/5), so they don't share a bus, but blocking I²C calls stay off the audio core. The UI core reads the knob through `knob::counts()` (`knob.h`), so the pot can be on IO13 or on the guitar, and `main.cpp` hands `ui::begin()` a `VolumeSink` that it calls, gated by a 1% deadband so pot noise doesn't hammer the register. The driver turns 0..1 into an output step from 0 to 33: −45 dB to +4.5 dB in 1.5 dB steps (`codecVolumeDb()` in `volume.h`). Each live pad hit logs the pot's raw reading and that dB, since without velocity the pot alone sets how loud a hit is.
- **The UI core touches only `Wire`/`Wire1`, GPIO and ADC.** It never reaches back into `Looper`.

The guitar bus is bit-banged. **With an ADS1115 a task on core 0 reads it** (`pads_guitar.cpp`, priority 2, above the UI task's 1), because a sweep of the three pads takes ~9 ms of slow bus transfers, which would eat into the audio loop's 1.45 ms blocks. The task sleeps a tick between polls and hands hits to `loop()` through a FreeRTOS queue. With a PCF8575, `loop()` polls it directly on core 1, at most every 2 ms (~0.3 ms a read).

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

**To add audio looping:** the guitar's PCM already passes through `pumpAudio()` a block at a time (see **Guitar input and input meter**). Record those blocks into a `Looper::writeInput`, and mix the loop's audio in `mixBlock()` next to the drums. The block count is a ready sample clock for keeping audio and events phase-locked.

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

## Guitar input and input meter

The guitar on LINE IN is always audible, mixed with the drums by the ESP32: the codec's ADC → `pumpAudio()` → `mixBlock()` → the DAC. It arrives about 6 ms late, the length of the I2S queue. The output volume registers (0x2E–0x31) come after the DAC, so the pot sets drums and guitar together.

- **The codec's own analog route doesn't work on this board.** The ES8388 can mix LINE IN straight into its output (0x26 picks LIN1, LIN2 or the PGA; bit 6 of 0x27/0x2A adds it in), and that was the first design. Every register read back, but at best a faint trace came out: direct from LIN2 at +6 dB, and through the PGA at +24 dB with the ADC clipping, with two guitars. On the bench, 2026-12-08. So the mixers keep the driver's DAC-only setup (0x90). The cause is unknown.
- **No driver API sets the input up.** `startGuitarInput()` in `main.cpp` writes `inputWrites()` (`codec_input.cpp`) with `es8388_write_reg()` after `out.begin()`, and reads each one back:
  - 0x0A picks the PGA's input: 0x50 for LIN2, 0x00 for LIN1.
  - 0x09 is the PGA gain, 3 dB per step.
  - 0x03 = 0x09 keeps the mic bias off. The RXTX start-up turns it on.
- **Which input pair:** LIN2 (`GUITAR_INPUT`). The ADC sees the guitar there.
- **Which slot:** in the ADC's 16-bit frames the right sample comes first, so the left ADC, where a mono TS plug lands, is slot 1 (`GUITAR_SLOT` in `guitar_mix.h`). Found by moving only the right ADC to RIN1: the guitar stayed in slot 1. Only that slot is played, on both output channels. The right input is a grounded ring and noise.
- **Gain and mix:** `GUITAR_PGA_DB` (+6 dB) sets the ADC's level; the meter's clip lamp and an `in: CLIP` log line say when to lower it. `GUITAR_LEVEL` and `DRUM_LEVEL` (both 0.5, −6 dB) set the balance, leaving headroom for a hit and a strum together. `mixBlock()` saturates rather than wrapping.
- **A passive guitar is loaded hard.** LINE IN is 20 kΩ and pickups want about 1 MΩ, which costs level and treble. A buffered pedal in front fixes both.

**The meter.** `mixBlock()` returns each block's guitar peak, and `loop()` puts it in the `UiSnapshot` as `input_peak`. `publish()` keeps the largest until the UI core takes it, like `pad_hits`. `LevelMeter` turns it into a 48 dB bar with an instant rise, a 24 dB/s fall and a 1 s clip hold. The display draws it in the rightmost 3 px column, and everything else stays left of x = 123. `LOG_INPUT_LEVEL` prints the level on serial in 6 dB steps.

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

## Child ESP32

`env:with_child` takes the pads from a second ESP32, a classic DevKit on the guitar running `env:child` (`src/child/main.cpp`). It is the same 4-wire cable: the DevKit takes 3V3 and GND from the pedal, and its GPIO27 sends to the pedal's IO23. The fourth conductor is spare. **Untested on hardware so far.**

- **No pad resistors.** Each FSR runs from its pin (32, 33, 25) to GND, and the pin's RTC pull-up (~45 kΩ) is the top of the divider. `adc*_config_channel_atten()` turns pulls off, so the pull-up is enabled after it, and the reads use the IDF's `adc1_get_raw`/`adc2_get_raw`, since `analogRead()` re-claims the pin and drops the pull. 34–39 have no pull-ups. 25 and 26 are ADC2, fine with the radio off. The boot log prints each pad's resting reading: about 4095 means the pull-up is on.
- **Velocity range is narrow.** 45 kΩ against an FSR puts most firm hits near full. A 2–10 kΩ resistor from a pad pin to 3V3 sits in parallel with the pull-up and restores the ADS1115 unit's range with no firmware change.
- **The child decides the hits.** It sums 8 conversions per reading (0..32760, so `StrikeDetector` runs unchanged), reads each pad every ~2 ms, and sends `Short` as a hit with its velocity and `Long` as a hold. Its `LONG_PRESS_MS` must match the pedal's (600).
- **The knob is on the guitar too.** The wiper goes to GPIO26, also pulled up, so with no pot fitted it reads full. Its reading rides on the heartbeat, every 50 ms. On the pedal, `knob::counts()` returns the latest; IO13 is unused.
- **The line format** (`pad_link.h`) is text, so a serial monitor on either end reads it: `H2,187*68` (hit, pad 2, velocity 187), `L2*7E` (hold), `A4095*49` (alive, knob at 4095). The two hex digits are the XOR of the bytes before `*`; a garbled line is dropped and counted, and serial logs the count.
- **The pedal only listens.** UART2 RX on IO23, no TX: IO23 and IO18 carry KEY4/KEY5, and an output there would be shorted by a key press. `ChildPads` counts the link up on the first good line and down after 500 ms without one, logging both, so the guitar can be plugged in after boot.
- **Power.** The DevKit runs at 80 MHz with the radio off, off the pedal's 3V3. Unplug the guitar cable before plugging the DevKit into a computer, or two regulators feed one rail.
- **Flashing.** `env:child` doesn't pin a port, so plug in only the DevKit. It keeps the pedal's partition table, so flashing the pedal by mistake leaves the samples where they are: re-flash the pedal's firmware and it's back.

## Known dead-ends to skip

- **Don't enable WiFi or Bluetooth.** Deliberate project constraint, not an oversight. The volume pot sits on an ADC2 channel, and ADC2 is unusable while the WiFi driver is running — turning the radio on silently kills the knob. The chip has the hardware (`Features: WiFi, BT` from `esptool flash_id`); we simply never initialise it.
- Don't try `AudioKitEs8388V2` — wrong pinout for this board, NACKs I2C.
- Don't route LINE IN through the codec's own output mixers (0x26/0x27/0x2A). Tried with every source and gain: the registers read back, and the guitar stayed inaudible. It goes through the ESP32 instead.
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
