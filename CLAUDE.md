# drumpad

Guitar drum + looper pedal built on an **AI-Thinker ESP32-Audio-Kit V2.2** (ES8388 codec). Three pads trigger WAV samples streamed from LittleFS through the codec's headphone jack; two footswitches drive an event-log looper; an SSD1306 OLED and a single-colour status LED report state; a pot sets output volume.

Pads are currently mocked with pushbuttons. Future: replace them with FSRs for velocity-sensitive hits — but see **FSR upgrade path**, the current pin map leaves no ADC1 headroom.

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
| Onboard LED4 | 14 | Shares the pin with JTAG MTMS and SD CLK |
| Onboard LED5 | 19 | Shares the pin with KEY3 |
| SD card (SDIO/SPI) | CLK 14, CMD 15, D0 2, D1 4, D2 12, D3/CS 13 | SD_Detect on 34 via R29 |
| KEY_AD (legacy multiplexed-keys ADC line) | 36 | Same pin as KEY1; ignore for our use |

Strapping pins to avoid repurposing: **0, 2, 12, 15** (boot-mode / SD).

## Pedal pin map (`src/pins.h`)

**Full rationale, breadboard layout and bring-up checklist: `docs/wiring.md`.** That file is the authority; this is the summary.

**Requires DIP switches S1 off, S2 off, S3 off, S4 ON, S5 ON** — S4/S5 route IO13/IO15 to the JTAG header, S2/S3 disconnect the SD card.

| Function | GPIO | Header | Mode |
|---|---|---|---|
| OLED SDA / SCK | 22 / 5 | main | `Wire1`/I2C1, 400 kHz, SSD1306 @ 0x3C |
| Pad 1 / 2 / 3 (kick, snare, hat) | 19 / 23 / 18 | main | `INPUT_PULLUP`, parallel KEY3/KEY4/KEY5 |
| FS1 REC/PLAY (tap), UNDO (hold) | 21 | main | `INPUT_PULLUP` |
| FS2 STOP (tap), CLEAR (hold) | 14 | JTAG | `INPUT_PULLUP` |
| Pot (volume) | 13 | JTAG | `analogRead`, ADC2_CH4, 11 dB atten |
| Status LED (single colour) | 12 | JTAG | `OUTPUT` only — see below |
| *spare* | 15 | JTAG | 3rd footswitch (restores MUTE) or 2nd LED colour |

One 220 Ω resistor for the LED; nothing else external.

### Only ten pins exist

Two connectors are broken out — main (`21 22 19 23 18 5` usable) and JTAG (`15 13 12 14`). IO0 is the boot pin, TXD/RXD the console. **Everything from GPIO 32 up is an internal trace** (32/33 codec I2C, 34 SD detect, 35 I2S DIN, 36 KEY1, 39 HP detect; 37/38 aren't bonded out of the module) and reaches no pin. Earlier maps in this project's history used 34/35/36/39 and were simply wrong.

Ten pins against nine needs is why there is **no SD card** (1-bit SDIO wants IO14+IO15 — the second footswitch and the spare) and why the **LED is single-colour**. Samples live on LittleFS instead, which has ~2.27 MB free.

### Pin traps

- **GPIO 12 is output-only in practice.** Flash-voltage strapping pin: must read LOW at boot. An LED cathode-to-GND can't pull it up, but a switch pull-up or a pot would, and the board wouldn't start.
- **GPIO 21 is the codec's PA enable**, claimed as `OUTPUT HIGH` by `out.begin()`, so all inputs are claimed *after* it in `setup()`. Reclaiming it as an input leaves the unused speaker amps statically enabled. Using it as an input rather than an LED output is deliberate — blinking there would switch the amps at the blink rate. If FS1 goes dead after the pot bottoms out, the driver re-claimed the pin on a volume-0 mute; clamp the pot's low end.
- **The pot is on ADC2**, which only works because WiFi is never enabled.
- **GPIO 14 has onboard LED4** — fine for a switch input (it lights while pressed), which is why the pot went to 13 instead.

### Free indicators

Onboard **LED5** (GPIO 19) lights on every kick hit; **LED4** (GPIO 14) lights while FS2 is held. Onboard KEY3/KEY4/KEY5 parallel pads 1/2/3, so the pedal is testable on the bare board. The LEDs by the USB socket belong to the battery-charger chip, not the ESP32.

### Two footswitches, five functions

`PressMode::InstantLong` lets FS1 fire on the press edge (a punch-in must land under the foot) while still reporting a hold. FS2 uses `ShortLong`, where Short waits for release since a hold can't be ruled out sooner.

**Mute is implemented but unreachable** — `Looper::toggleMute()` has no control bound to it, pending a third footswitch on the spare IO15.

## Build & flash

```bash
pio run -t uploadfs    # WAVs in data/ → LittleFS partition
pio run -t upload      # firmware
pio device monitor
```

Partition table is `partitions_pedal.csv`, not the stock `huge_app.csv` — 1.5 MB app (firmware is ~745 KB) and **2.37 MB** LittleFS for samples and saved loops. Chip is an ESP32-D0WD-V3 with 4 MB flash. If you change the table, the filesystem offset moves and you must re-run `uploadfs` or the mount fails at boot.

Upload port is pinned to `/dev/cu.usbserial-0001` in `platformio.ini`. If `Connecting......` hangs: hold BOOT, tap RST, release BOOT. If 460800 baud is unreliable, drop to 115200.

WAVs **must** be 16-bit PCM, 44.1 kHz, mono or stereo. 24-/32-bit files come out as static.

## Wiring map

`docs/wiring-map.html` is an interactive drawing of every connection, with one tab per hardware version: the breadboard with tact-switch pads, and FSR pads on the guitar read by a PCF8575. It is generated, so edit `tools/wiring_map/` and run `python3 tools/wiring_map/build.py`. Never hand-edit the HTML. `geometry.py` holds coordinates and wire routing, `common.py` the wiring both versions share, `buttons.py` and `guitar.py` the parts unique to each, and `page.py` the page itself.

The guitar version puts the PCF8575 on its own I²C bus on IO23 (SDA) and IO18 (SCL), the pins the tact-switch pads free up. No firmware for it exists yet.

## Code shape

| File | Owns |
|---|---|
| `src/pins.h` | The pin map. Single source of truth |
| `src/main.cpp` | Audio chain, input polling, transport dispatch |
| `src/looper.{h,cpp}` | Loop state machine, event log, layers, persistence |
| `src/samples.{h,cpp}` | SD mount, per-pad sample banks, file opening |
| `src/buttons.{h,cpp}` | Debounce + short/long press discrimination |
| `src/ui.{h,cpp}` | Core-0 task, pot sampling, snapshot handoff |
| `src/display.{h,cpp}` | SSD1306 rendering |
| `src/statusled.{h,cpp}` | Single-LED state machine |
| `src/uistate.h` | `UiSnapshot`, the audio-core → UI-core payload |

Audio chain:

```
File (LittleFS or SD)  →  StreamCopy  →  EncodedAudioStream(WAVDecoder)
                       →  ChannelFormatConverterStream  →  I2SCodecStream(AudioKitEs8388V1)
```

Re-triggering calls `play(pad)`, which closes the current `File`, opens the pad's active sample via `samples::open()`, calls `decoder.begin()` to reset the WAV header parser, and reuses the same `StreamCopy`. Single voice — a new hit cuts the old one.

**The converter is what makes mono samples safe.** Files are mono to halve their size, but the codec always runs stereo (`AudioInfo info(44100, 2, 16)`). `ChannelFormatConverterStream` widens whatever the decoder produces, re-configuring its input side on each file's `setAudioInfo` while the codec's channel count never changes. Consequence: a stereo WAV dropped on the SD card also just works, with no per-hit I2S reconfiguration pop.

### Sample banks

`samples.cpp` gives each pad an ordered list, all on LittleFS. Slot 0 is the built-in (`/kick.wav`), then `/<pad>/*.wav` alphabetically — up to 12 per pad. **Holding a pad for 600 ms cycles its bank** and auditions the result.

That gesture exists because there is no spare pin. The obvious candidate, GPIO 13 / onboard KEY2, is the SD card's DAT3 line. `PressMode::InstantLong` lets the pad fire on the press edge *and* report the hold separately, so adding the gesture costs the hit nothing.

Adding sounds needs no recompile — copy WAVs onto the card. Format must match: 16-bit PCM 44.1 kHz.

### Two-core split

A full 128x32 I2C frame takes ~15 ms. Doing that inline would starve `copier.copy()` and glitch the audio, so **the UI runs on core 0** (`ui.cpp`) and `loop()` stays on core 1 with the audio.

The handoff is a `UiSnapshot` copied under a `portMUX` spinlock. `pad_hits` is a bitmask that **accumulates** across `publish()` calls and is only cleared when the UI core has actually drawn it, so a hit landing between frames isn't lost.

Two rules this split imposes:

- **All I2C0 traffic belongs to core 0** — codec register writes included. Because the display shares the codec's bus, a volume write from `loop()` could block behind a 15 ms display frame and glitch the audio. So `main.cpp` hands `ui::begin()` a `VolumeSink` and the UI core calls it, gated by a 1% deadband so pot noise doesn't hammer the register.
- **The UI core touches only `Wire`, GPIO and ADC.** It never reaches back into `Looper`.

### Input handling

`Button::poll()` debounces at 25 ms and returns at most one event per call. `long_press_ms == 0` reports `Short` on the **press** edge (pads, FS1 — a hit or a punch-in has to land under the finger). A nonzero threshold defers `Short` to release, since a hold can't be ruled out until then, and fires `Long` the moment the threshold passes so a held footswitch responds while it's still down.

## Looper

Event-log looper: pads log MIDI-style `DrumEvent`s and `tick()` retriggers the WAVs at the right offsets. It does not record audio *yet* — the v2 pin map keeps GPIO 35 (I2S DIN) free, so line-in capture is now possible; it just isn't built.

```
Empty ──FS1──▶ Recording ──FS1──▶ Playing ──FS1──▶ Overdubbing ──FS1──▶ Playing …
                                    │ ▲                  │
                                FS2 │                FS2 │
                                    ▼ │                  ▼ │
                                  Stopped              Stopped
Any state ──FS2 held 600ms──▶ Empty
```

| Switch | GPIO | Short press | Long press (600 ms) |
|---|---|---|---|
| FS1 | 21 | Cycle Empty→Rec→Play→Overdub→Play… | Undo newest overdub layer |
| FS2 | 14 | Play/Stop toggle (no-op when Empty) | Clear to Empty |


**Layers.** Each `DrumEvent` carries a `layer`. The first recording pass is layer 0; every `Play→Overdub` transition opens a new one. `onUndo()` compacts out the top layer's events. It refuses to drop layer 0 — that would leave a correct-length loop with nothing in it, which is a worse Clear. Undo mid-overdub discards the in-progress pass and opens a fresh one so the foot can stay down. `layer_count_` saturates at 255 rather than wrapping, since aliasing back onto layer 0 would make undo destructive.

**Mute** stops `tick()` emitting events but keeps the playhead advancing and re-anchoring, so unmuting drops back in on the beat instead of restarting the bar.

Drum re-triggers from `tick()` use `triggerPad(pad, log_to_loop=false)` so they don't double-record during overdub.

**Buffers.** `audio_buf_` is an `int16_t` mono PSRAM allocation sized at `begin(seconds, sr, channels)` — default `30, 44100, 1` ≈ 2.6 MB. Allocated but unused; it's the landing pad for audio looping. Event log is a fixed `DrumEvent[1024]` in SRAM (~8 KB), appended and NOT sorted, so `tick()` does a full linear scan per window — N is small.

**Time base.** `millis()`. Fine for an event-log looper; audio looping would need a sample-count clock so audio and events stay phase-locked.

**To add audio looping** (now unblocked by the v2 map): switch to `RXTX_MODE` with `cfg.input_device = ADC_INPUT_LINE2`, feed line-in PCM into a `Looper::writeInput`, and mix loop audio + live input + drum WAVs through `OutputMixer<int16_t>` (audio-tools `CoreAudio/AudioOutput.h`). Reference: `streams-audiokit-ram-audiokit.ino` in the library's examples.

### Persistence

Saved to `/loop.dat` on LittleFS — an event-log loop is ≤ 8 KB (`DrumEvent` is 8 bytes, capped at 1024) and typically a few hundred bytes.

`enterPlaying()` and `onUndo()` set a dirty flag rather than writing inline; `loop()` calls `takeDirty()` and flushes **outside** the state transition so a flash write never lands inside one. Restored at boot into `Stopped`. Clear sets dirty with an empty loop, which makes `saveTo()` delete the file — so Clear also clears what survives a power cycle.

Events are written as raw structs, so `LOOP_MAGIC` must be bumped if `DrumEvent`'s layout ever changes; `loadFrom()` rejects a bad magic, a zero length, or an out-of-range event count.

**Loop length is not flash-bound.** `loop_length_ms_` is a `uint32_t`, so duration is effectively unlimited; the only cap is `MAX_EVENTS = 1024` *hits*, which is ~4 minutes of continuous 4-hits-per-second playing. The `30` in `looper.begin(30, 44100, 1)` sizes the **unused** PSRAM audio buffer and constrains nothing today. Raising `MAX_EVENTS` is cheap in RAM (8 bytes each) but `tick()` linear-scans the whole log per window — past a few thousand events, sort the log and walk it with a cursor instead of growing the array.

## Status LED

**Single colour on GPIO 12**, cathode to GND through 220 Ω (`PIN_LED` in `pins.h`). One pin means state is carried by *rhythm*, not hue:

| State | Behavior |
|---|---|
| Empty | Dark; 120 ms tick on a pad hit |
| Recording | Solid |
| Playing | Dark, 80 ms pulse at the loop top — it beats time |
| Overdubbing | ~5 Hz blink |
| Stopped | 60 ms heartbeat every 1.5 s, plus pad-hit ticks |

`statusled::update()` ignores `s.muted` — there is no mute indication, which costs nothing today since no control can set it. A second colour on the spare IO15 is the alternative to spending that pin on a third footswitch.

## Display

128x32, redrawn at 25 Hz. State label in size-2 text top-left; loop length and layer/mute at x=80; three pad-activity blocks at y=18. The bottom bar shows loop position, and swaps to a volume readout for 1.2 s after the pot moves.

The pedal stays fully playable if the panel doesn't ACK — `display::begin()` returns false and `render()` becomes a no-op rather than halting.

## FSR upgrade path

**Native pins cannot do this.** FSRs need one ADC1 channel each plus one for the pot, and the ESP32-A1S only breaks out ADC1 on 32, 33, 34, 35, 36, 39 — 32/33 are the codec I2C, 35 is I2S DIN, 39 is headphone detect, 34 is the pot. Two usable channels for four analog inputs.

**Use an ADS1015** on the OLED's `Wire1` bus at 22/5 (address 0x48 — no collision with the panel's 0x3C). Four single-ended channels: three FSRs plus the pot. Wire each FSR as the bottom leg of a divider with 10k to 3V3.

12-bit rather than the ADS1115's 16 is the right trade here — velocity reduces to a few usable steps anyway, while the ADS1015's **3300 SPS against 860** is what sets how late a hit lands (~1.2 ms for a four-channel sweep, versus ~4.6 ms). Same pinout and registers; only the `Adafruit_ADS1015` class and ×16 LSB scaling differ.

Code change is confined to the pad read: swap `Button::poll()` for a threshold on the ADS1015 sample, then pass the magnitude above threshold into `play()` as a velocity, mapped to `out.setVolume()` before `copier.begin(...)`.

**The bus is the blocker, not the ADC.** `Wire1` belongs to core 0, where an OLED frame holds it ~15 ms. Fine for footswitches (25 ms debounce absorbs it), not for a pad hit whose timestamp lands in the loop. Give input polling priority over the display — partial frames, shorter redraw, or a promptly-yielded mutex — before moving pads onto I2C.

Avoid putting the pot on ADC2 (GPIO 13/14) as a shortcut — it works only because WiFi is never enabled, and breaks silently the moment anyone turns WiFi on.

## Known dead-ends to skip

- **Don't enable WiFi or Bluetooth.** Deliberate project constraint, not an oversight. The volume pot sits on an ADC2 channel, and ADC2 is unusable while the WiFi driver is running — turning the radio on silently kills the knob. The chip has the hardware (`Features: WiFi, BT` from `esptool flash_id`); we simply never initialise it.
- Don't try `AudioKitEs8388V2` — wrong pinout for this board, NACKs I2C.
- Don't give the OLED its own bus. Two spare GPIOs are worth more than bus isolation here, and the v2 map has none to spare.
- Don't call `ui::begin()` or `fs_undomute.begin()` before `out.begin()` — the codec owns bus init and claims GPIO 21.
- Don't drive an LED on GPIO 21 — it's the speaker-amp enable. Static input levels only, or the amps tick at the blink rate.
- Don't put an output on GPIO 23/19/18/5 — the onboard buttons would short it to GND when pressed.
- Don't use `INPUT_PULLUP` on GPIO 34/35/36/39 — input-only pins with no internal pull-ups.
- Don't put a pull-up on GPIO 12 — strapping pin, must read LOW at boot or the chip configures for 1.8 V flash.
- Don't enable the SD card without first moving FS2 off IO14 and freeing IO15 — 1-bit SDIO needs both.

## Breadboard gotcha

On a 4-pin tact switch the two legs on the **same side of the trench** are internally shorted; the switch bridges *across* the trench. Wiring signal and GND to the same side gives a pad that reads permanently pressed. Probe each button unpressed — you want open circuit between the two wire points.
