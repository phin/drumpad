# Wiring guide — drum + looper pedal

Board: **AI-Thinker ESP32-Audio-Kit V2.2** (ESP32-A1S module, ES8388 codec).
Taken from the board's own pinout card — see [What's reachable](#whats-reachable).

**Interactive map: [`wiring-map.html`](wiring-map.html).** Open it in a browser.
It has a tab per version: the ADS1115 guitar unit first, then the child ESP32
guitar unit, then the PCF8575 guitar unit, then the buttons breadboard. Tap any wire to see both of its ends; each
version has a checklist to tick off as you go.

---

## Three builds

Same board, same breadboard, same firmware apart from the pads — so only
Stage 3 differs, plus Stage 2 in the child build, where the pot moves to the
guitar.

| Build | Flash with | Pads |
|---|---|---|
| **`guitar`** — default | `pio run -t upload` | three FSRs on the guitar, read by an ADS1115 (velocity) or a PCF8575 (on/off) over a 4-wire cable |
| **`with_child`** | `pio run -e with_child -t upload`, and `pio run -e child -t upload` for the DevKit | three FSRs and the pot on the guitar, read by a second ESP32 that sends each hit down the same cable as serial |
| **`buttons`** | `pio run -e buttons -t upload` | three tact switches on the breadboard, paralleling onboard KEY3/KEY4/KEY5 |

The guitar build has two guitar units, and one firmware drives either: at boot
it looks for an ADS1115 at 0x48, then a PCF8575 at 0x20. The **ADS1115** reads
how hard each pad is hit, so soft taps play quieter. The **PCF8575** only reads
pressed or not. The pedal side is identical; only the module on the guitar
differs.

**Guitar build parts:** OLED, B10k pot (10 kΩ linear; 1–10 kΩ all work), LED + 220 Ω, two momentary footswitches,
a 1 kΩ pull-up for FS1, 3 FSRs, 2 × 2 kΩ, a 4-conductor cable, a 1/4" output
jack and a 3.5 mm stereo cable to cut. Then either an ADS1115 module and
3 × 5.1 kΩ (4.7–10 kΩ all work), or a PCF8575 module.

**Child build parts:** OLED, LED + 220 Ω, two momentary footswitches, a 1 kΩ
pull-up for FS1, 2 × 2 kΩ, a 4-conductor cable, a 1/4" output jack and a 3.5 mm
stereo cable to cut. On the guitar: a classic **ESP32 DevKit** (ESP32-WROOM-32,
30 or 38 pins) instead of the ADS1115 or PCF8575, 3 FSRs and, optionally, a
5 kΩ pot (1–10 kΩ all work). No pad resistors.

**Buttons build parts:** OLED, B10k pot (10 kΩ linear; 1–10 kΩ all work), LED + 220 Ω, two momentary
footswitches, a 1 kΩ pull-up for FS1, three 4-pin tact switches. Headphones are
enough to hear it; the 1/4" output works with either build.

---

## Set the DIP switches first

The little 5-way switch block next to the `ESP32 Audio Kit V2.2` silkscreen
decides where IO13 and IO15 go. Nothing works until it's right:

| Switch | Position | Why |
|---|---|---|
| **S1** | OFF | disconnects KEY2 from IO13 |
| **S2** | OFF | disconnects SD DATA3 from IO13 |
| **S3** | OFF | disconnects SD CMD from IO15 |
| **S4** | **ON** | routes IO13 to the JTAG header — this is the pot |
| **S5** | **ON** | routes IO15 to the JTAG header — the spare pin |

S2 and S3 off also means **the SD card is disconnected**, which is deliberate —
see [Why there's no SD card](#why-theres-no-sd-card).

---

## The map

| Function | GPIO | Header | Note |
|---|---|---|---|
| **OLED SDA** | 22 | main | hardware I²C1 (`Wire1`), 400 kHz |
| **OLED SCK** | 5 | main | KEY6 on the same pin — see below |
| **Guitar bus SDA** — guitar build | 23 | main | software I²C, ≤100 kHz · KEY4 on the same pin |
| **Guitar bus SCL** — guitar build | 18 | main | KEY5 on the same pin |
| **Pad 1** — kick, buttons build | 19 | main | KEY3 · onboard LED5 flashes on hit · unused by the guitar build |
| **Pad 2** — snare, buttons build | 23 | main | KEY4 |
| **Pad 3** — hat, buttons build | 18 | main | KEY5 |
| **FS1** — REC/PLAY, hold UNDO | 21 | main | amp enable — claimed after codec init |
| **FS2** — STOP, hold CLEAR | 14 | JTAG | pulled up on the board through the SD CLK network |
| **Pot** — volume | 13 | JTAG | ADC2_CH4 · needs S4 ON |
| **Status LED** | 12 | JTAG | output-only pin, single colour |
| *spare* | 15 | JTAG | 3rd footswitch (restores MUTE) or 2nd LED colour |

**Two I²C buses, on purpose.** The OLED keeps its 400 kHz hardware bus. The
guitar gets a bit-banged bus of its own on the two pins the button pads used,
so the long, slow cable never touches the display's bus. On the guitar the
PCF8575 sits at **0x20**: P00 kick, P01 snare, P02 hat.

### Four of these pins have an onboard key

Per the schematic's KEYS block, IO19, IO23, IO18 and IO5 each reach an onboard
key (KEY3–KEY6) through a series resistor, with a capacitor to GND on the key
side. The schematic prints no values. Pressing a key pulls its pin low.

- **IO5 is not clean.** I²C is open-drain, so pressing KEY6 can't short
  anything. But if the boot scan finds nothing at 0x3C, suspect the key network
  on IO5 before the wiring.
- **Guitar build: hands off KEY4 and KEY5.** They sit on the guitar bus, and
  pressing either one stalls the pads until you let go.
- **Buttons build:** this is what makes the bare board playable — KEY3/4/5 are
  pads 1/2/3.

```mermaid
flowchart LR
    MCU["<b>ESP32-A1S</b><br/>ESP32-Audio-Kit V2.2"]

    I2C{{"I²C1 · 400 kHz<br/>display only"}}
    OLED["SSD1306 OLED<br/>0x3C · 128×32"]
    MCU -- "IO22 SDA<br/>IO5 SCK" --> I2C
    I2C --> OLED

    subgraph GTR["Guitar build · on the guitar"]
        direction LR
        PCF["PCF8575<br/>0x20"]
        FSR["3 FSRs<br/>P00 kick · P01 snare · P02 hat"]
        PCF --- FSR
    end
    MCU -- "IO23 SDA · IO18 SCL<br/>software I²C ≤100 kHz<br/>2k pull-ups · 4-wire cable" --> PCF

    subgraph PAD["Buttons build · 4-pin tact · no resistors"]
        direction LR
        BT1["BT1<br/>kick"]
        BT2["BT2<br/>snare"]
        BT3["BT3<br/>hat"]
    end
    MCU -- "IO19 · KEY3" --> BT1
    MCU -- "IO23 · KEY4" --> BT2
    MCU -- "IO18 · KEY5" --> BT3

    subgraph FSW["Footswitches · SPST momentary · 1k pull-up on FS1"]
        direction LR
        FS1["FS1<br/>REC/PLAY · hold UNDO"]
        FS2["FS2<br/>STOP · hold CLEAR"]
    end
    MCU -- "IO21 ⚠<br/>amp enable" --> FS1
    MCU -- "IO14 · JTAG" --> FS2

    POT["10k linear pot<br/>volume"]
    LED["status LED<br/>+ 220Ω"]
    MCU -- "IO13 · ADC2_CH4<br/>JTAG · S4 ON" --> POT
    MCU -- "IO12 · JTAG<br/>output only" --> LED

    V33(("3V3 rail"))
    GNDR(("GND rail"))
    GTR --- V33
    GTR --- GNDR
    PAD --- GNDR
    FSW --- GNDR
    POT --- GNDR
    POT --- V33
    LED --- GNDR
    OLED --- V33
    OLED --- GNDR

    RSV["<b>Not reachable — internal traces</b><br/>32 · 33 codec I²C<br/>34 SD detect · 35 I²S DIN<br/>36 KEY1 · 39 headphone detect<br/>37 · 38 not bonded out of the module"]
    MCU -.- RSV

    classDef mcu  fill:#e8edf5,stroke:#c0c8d4,stroke-width:2px,color:#1a2233
    classDef bus  fill:#eaf3ee,stroke:#c0c8d4,color:#1a2233
    classDef inp  fill:#eef2fa,stroke:#c0c8d4,color:#1a2233
    classDef outp fill:#fdf3e7,stroke:#c0c8d4,color:#1a2233
    classDef rail fill:#f4f5f7,stroke:#c0c8d4,color:#1a2233
    classDef note fill:#fbeeec,stroke:#c0c8d4,color:#1a2233
    class MCU mcu
    class I2C,OLED,PCF bus
    class FSR,BT1,BT2,BT3,FS1,FS2,POT inp
    class LED outp
    class V33,GNDR rail
    class RSV note
```

---

## Breadboard layout

### The trench rule — read this before placing anything

Holes `a b c d e` in one row are joined to each other. So are `f g h i j`. **The
trench between them is a break: `a–e` and `f–j` are two separate nets.**

```
   row 02:    a   b   c   d   e  │ TRENCH │   f   g   h   i   j
              ●───●───●───●───●  │        │   ●───●───●───●───●
              └── one net ────┘  │        │   └── a DIFFERENT net
```

So a component leg and the jumper feeding it go in the **same row, same side**:

```
   ✅  OLED 3V3 pin in a2  ·  jumper to top red rail in b2   → connected
   ❌  OLED 3V3 pin in a2  ·  jumper to top red rail in f2   → NOT connected
```

**The buttons build's tact switches are the only exception**, because the
switch body bridges the trench itself — which is exactly why their GPIO wire
goes on `a–e` and their GND wire on `f–j`.

### Build it in five stages

**Wire one stage, flash, confirm it, then move to the next.** Every stage is
verifiable on its own, so a fault is always inside what you just added rather
than somewhere in eleven wires at once.

Coordinates are for a half-size 30-row breadboard: rows run **1 on the left to
30 on the right**, with `a–e` the top half and `f–j` the bottom. Stages don't
collide, so nothing has to be moved later — each one only adds.

**The rails.** Top pair, from the edge inward: **blue (−)**, then **red (+)**.
Bottom pair: **blue (−)** on top, **red (+)** at the very bottom. The board's
3V3 and GND land on the top pair. Pads and footswitches ground on the bottom
blue rail, which is why the two blue rails are joined. FS1's pull-up, and in
the guitar build the cable, take 3V3 from the bottom red rail, so the two red
rails are joined too.

#### Turn the board round first

Held the way it reads (POWER on the left, PHONES on the right), both headers
are on the **top** edge: the main header at the top right, JTAG at the top
left. For the build, turn the board **180°** so they face the breadboard:
POWER on the right, PHONES on the left, both headers along the bottom. The
map draws it this way.

Turned round, the silkscreen reads upside down, so go by these:

| Header | Row | Left to right, as you look at it turned round |
|---|---|---|
| Main (bottom left) | back row | `GND 5 18 23 19 22 21` |
| Main (bottom left) | front row, nearest the breadboard | `3V3 3V3 RXD TXD RST 0 GND` |
| JTAG (bottom right) | single row | `MTMS MTDI MTCK MTDO` — that's IO14, IO12, IO13, IO15. The board prints these names, not numbers |

Jumpers from the back row slip down between the front-row pins.

#### The board connections, done once

| Wire | From | To |
|---|---|---|
| Power | ESP32 **`3V3`** — main header, front row, left end | **top red** rail |
| Ground | ESP32 **`GND`** — main header, front row, right end | **top blue** rail |
| Ground bridge | **top blue** rail, right-hand end | **bottom blue** rail |
| Power bridge | **top red** rail, right-hand end | **bottom red** rail |

✅ **Check, unpowered:** continuity between the top and bottom blue rails
beeps, and so does top red against bottom red. Red against blue must not give
a steady beep — a short chirp as the board's capacitors charge is fine.

---

#### Stage 1 · OLED

Plug the module's 4-pin header into **`a1 a2 a3 a4`**, one pin per row, and read
its own silkscreen to know which label sits in which row.

If it reads `GND 3V3 SCL SDA` (the commonest):

| Module pin | Sits in | Jumper from | Goes to |
|---|---|---|---|
| `GND` | `a1` | `b1` | **top blue** rail |
| `3V3` | `a2` | `b2` | **top red** rail |
| `SCL` / `SCK` | `a3` | `b3` | ESP32 **IO5** — main |
| `SDA` | `a4` | `b4` | ESP32 **IO22** — main |

If it reads `3V3 GND SCL SDA`, swap only the `b1` and `b2` destinations.

✅ **Confirm:** serial prints `display: I2C1 scan (SDA 22, SCK 5): 0x3C` and the
panel shows `READY`. Nothing else needs to work for this. If the scan prints
`nothing responded`, read [the onboard-key note](#four-of-these-pins-have-an-onboard-key).

---

#### Stage 2 · Pot

**Child build:** skip this at the pedal. The pot goes on the guitar, wired to
the DevKit (see [the child ESP32](#on-the-guitar-child-esp32)), and IO13 is
unused.

Needs **S4 ON**. A trimmer plugs straight in; a panel pot means three wires into
the same holes.

| Part | Sits in | Jumper from | Goes to |
|---|---|---|---|
| Outer leg | `a8` | `b8` | **top red** rail |
| **Wiper** — middle leg | `a9` | `b9` | ESP32 **IO13** — JTAG **MTCK** |
| Outer leg | `a10` | `b10` | **top blue** rail |

✅ **Confirm:** `pot: raw nnnn/4095` sweeps roughly 0→4095 end to end and the
OLED flashes `VOL nn%`. The middle of the sweep may read a little low, because
the board has R15 from MTCK to ground; the ends still reach 0 and 4095.

⚠️ **Panel pot legs grip a breadboard badly.** If the reading sits at 0, or
jumps around until you press on the pot, a leg isn't making contact: found on
the bench, 2026-12-06. Solder a short wire to each leg and plug the wires in
instead.

In the buttons build, onboard **KEY3/KEY4/KEY5** now
make sound in headphones.

---

Do **one** Stage 3: pads for the buttons build, or the guitar link for the
guitar and child builds.

#### Stage 3 · Pads — buttons build

**These straddle the trench** — the 0.3" leg dimension crosses it, so one pair
lands in column `e` and the other in column `f`.

| Pad | Switch legs | Signal jumper | To | GND jumper | To |
|---|---|---|---|---|---|
| 1 kick | `e13 e15 f13 f15` | `a13` | **IO19** | `j13` | bottom blue rail |
| 2 snare | `e18 e20 f18 f20` | `a18` | **IO23** | `j18` | bottom blue rail |
| 3 hat | `e23 e25 f23 f25` | `a23` | **IO18** | `j23` | bottom blue rail |

⚠ **Before powering up, continuity-test `a13` against `j13` with the switch
released — you want OPEN.** If it beeps, the switch is sitting entirely in one
half and the breadboard row is shorting its two sides together.

✅ **Confirm:** serial prints `pad1 kick` and the matching OLED block fills.

---

#### Stage 3 · Guitar link — guitar build

Flash the guitar firmware for this stage: `pio run -t upload`.

**Coming from the buttons build?** Take out the three tact switches and the
jumpers in `a13`, `j13`, `j18` and `j23`. Leave `a18` and `a23` where they
are — they now carry the guitar bus.

**At the pedal:**

| Part | One end | Other end |
|---|---|---|
| SDA jumper | `a18` | ESP32 **IO23** — main |
| SCL jumper | `a23` | ESP32 **IO18** — main |
| 2 kΩ pull-up, bands red-black-red (5-band: red-black-black-brown) | `b18` | **top red** rail |
| 2 kΩ pull-up | `b23` | **top red** rail |
| Cable SDA | `e18` | module **SDA** |
| Cable SCL | `e23` | module **SCL** |
| Cable 3V3 | **bottom red** rail | module **VDD** (ADS1115) or **VCC** (PCF8575) |
| Cable GND | **bottom blue** rail | module **GND** |

The cable's 3V3 comes from the bottom red rail, which the power bridge in
[the board connections](#the-board-connections-done-once) already feeds.

**Pull-up values.** Anything from 2 kΩ to 5.6 kΩ works; 2.2 kΩ and 4.7 kΩ included.
Avoid 1 kΩ here: it's too strong for I²C, putting each chip right at the 3 mA
it's rated to sink when it pulls a line low.

**On the guitar, ADS1115 (velocity):**

| Part | One end | Other end |
|---|---|---|
| Short link | **ADDR** | **GND** → address 0x48 |
| 5.1 kΩ, bands green-brown-red (5-band: green-brown-black-brown) | **A0** | **VDD** |
| 5.1 kΩ | **A1** | **VDD** |
| 5.1 kΩ | **A2** | **VDD** |
| FSR 1 — kick | either lead | **A0** |
| FSR 2 — snare | either lead | **A1** |
| FSR 3 — hat | either lead | **A2** |
| All three FSRs | the other leads, joined | **ADDR**, which the link grounds (or straight to **GND**) |

- **Each pad is a divider.** At rest the FSR is open and its A pin sits near
  3.3 V; a hit pulls the pin down, further the harder you hit. The firmware
  takes the resting reading as silence, so there's no calibration step.
- **Go by the module's labels.** Leave ALRT and A3 unconnected. An ADS1015
  wires up the same and works with the same firmware.
- **FSRs have no polarity**, and **don't solder to an FSR's tail** — heat
  melts it. Plug the tail into a connector and solder to that.

**Before powering up, ADS1115:** meter on resistance, guitar unplugged. A0 to
VDD reads about 5.1 kΩ, the resistor. A0 to GND reads very high at rest and
drops to a few kΩ while you press the kick pad. A1 is the snare, A2 the hat.
A pad that already reads low at rest is pinched by its mounting: it still
works, with less range.

✅ **Confirm, ADS1115:** plug the guitar in, then power up. Serial prints
`guitar: ADS1115 answering at 0x48, pads sense how hard they're hit` during
boot. Tap a pad softly, then hard: each hit logs a line like
`pad1 kick   vel  87 (-15.9 dB)  vol  62% = -15.0 dB  (pot raw 2540/4095)`,
with `vel` running from 1 to 255, and the OLED block fills further for a
harder hit.

If soft taps don't register or hard ones never reach 255, the thresholds are
`ON_PRESSURE` and `FULL_PRESSURE` in `src/strike.h`; tune them from those log
lines. The pedal looks for the ADS1115 only at boot, so a guitar plugged in
later stays silent until the next power-up.

**On the guitar, PCF8575 (on/off):**

| Part | Lead | Goes to |
|---|---|---|
| FSR 1 — kick | either lead | **P00** |
| FSR 2 — snare | either lead | **P01** |
| FSR 3 — hat | either lead | **P02** |
| All three FSRs | the other leads, joined | module **GND** |
| Address pins `A0 A1 A2` | — | **GND** → address 0x20 |

- **Go by the module's labels.** Pin order varies between boards.
- **Address pins:** many modules already tie A0–A2 to GND with solder pads.
  Check: continuity from each A pin to the module's GND should beep.
- **FSRs have no polarity.** Leave every other P pin unconnected — the
  firmware treats a 0 on any non-pad pin as a garbled read.
- **Don't solder to an FSR's tail** — heat melts it. Plug the tail into a
  connector, a female header or a clincher, and solder to that.
- **On or off, no velocity.** A pad fires once pressed past the chip's
  threshold, about a firm finger tap. If one fires too easily, a 10k–47k
  resistor from its P pin to VCC makes it need a firmer hit.

⚠ **Plug and unplug the guitar cable only with the pedal unpowered.** A
TRRS-style connector slides across neighbouring contacts on the way in and
shorts 3V3 to GND for a moment.

**Before powering up, PCF8575:** red against blue still gives no steady beep.
Meter across each FSR's two leads: open unpressed, and on the resistance
setting a press shows a few kΩ.

✅ **Confirm, PCF8575:** serial prints `guitar: PCF8575 answering at 0x20,
pads are on/off` during boot and `guitar: connected (PCF8575 at 0x20)` just
after `pedal: ready`. Press an FSR: serial prints `pad1 kick` and the matching
OLED block fills.

| Serial says | Look at |
|---|---|
| `guitar: no ADS1115 at 0x48 or PCF8575 at 0x20 yet — …` | the cable, the module's power and GND, its address pins. An ADS1115 must be plugged in before power-up |
| `guitar: IO23/IO18 stuck low — check the cable, the pull-ups, and KEY4/KEY5` | SDA or SCL shorted to GND, a missing pull-up, a finger on KEY4/KEY5 |
| `guitar: lost the ADS1115 at 0x48 — check the cable` (or the PCF8575) | the cable came loose while running |

Either unit rides out up to five failed reads in a row before treating the
guitar as unplugged and releasing its pads, so a single glitch mid-hold
doesn't re-strike a pad. The PCF8575 is polled every 2 ms; the ADS1115 reads
each pad about every 9 ms, on a task of its own.

##### On the guitar, child ESP32

A second ESP32, a classic DevKit, reads the pads and the pot on the guitar and
sends each hit down the cable as serial. The pedal runs `with_child`, the
DevKit `child`.

**At the pedal**, the jumpers and pull-ups above stay exactly as they are. Take
the pot out of `a8`–`a10` and its jumpers from `b8`, `b9` and `b10`: it moves
to the guitar. Then the cable:

| Part | At the pedal | On the guitar |
|---|---|---|
| Cable data | `e18` | DevKit **27** (D27 or IO27) |
| Cable spare | `e23` | nothing — tape it off |
| Cable 3V3 | **bottom red** rail | DevKit **3V3** |
| Cable GND | **bottom blue** rail | DevKit **GND** |

**On the guitar:**

| Part | One end | Other end |
|---|---|---|
| FSR 1 — kick | either lead | DevKit **32** |
| FSR 2 — snare | either lead | DevKit **33** |
| FSR 3 — hat | either lead | DevKit **25** |
| All three FSRs | the other leads, joined | DevKit **GND** |
| 5 kΩ pot, outer leg | — | DevKit **3V3**, with the cable's 3V3 |
| 5 kΩ pot, middle leg (wiper) | — | DevKit **26** |
| 5 kΩ pot, other outer leg | — | the FSRs' joined ground |

- **27, 26, 25, 33 and 32 sit in a row** on one edge of both the 30- and the
  38-pin DevKit. 3V3 and GND are elsewhere, and the rest of the order differs
  between boards: go by the silkscreen.
- **No resistors.** Each pad pin's built-in pull-up, about 45 kΩ, is the top of
  the divider. That makes the pads very sensitive: nearly every firm hit plays
  at full volume. For real dynamics, fit 2–10 kΩ from each pad pin to 3V3. No
  firmware change.
- **The pot is optional.** With none fitted, GPIO26's pull-up reads full
  volume. Use 5 kΩ (1–10 kΩ all work). It sets the drums and the guitar
  together, as before.
- **One supply at a time.** The DevKit runs on the pedal's 3V3, through the
  cable. Unplug the guitar cable before plugging the DevKit into the laptop,
  or the two supplies fight over 3V3.
- **Hands off KEY4**: it sits on IO23, which carries the serial line, and
  garbles hits while pressed. KEY5, on IO18, is free in this build.

**Before powering up, child ESP32:** meter on resistance, guitar unplugged.
GPIO32 to GND on the DevKit reads very high at rest and drops to a few kΩ while
you press the kick pad. 33 is the snare, 25 the hat.

**Flash both boards.** The DevKit first, through its own micro-USB, with only it
plugged into the laptop: `pio run -e child -t upload`. Then the pedal:
`pio run -e with_child -t upload`.

✅ **Confirm, child ESP32:** with the DevKit alone on USB, `pio device monitor`
shows `child: pads on GPIO 32/33/25, knob on GPIO 26, sending on GPIO 27 at
115200 baud`, then one `child: pad 1 (kick) rests at 4095/4095` line per pad.
A resting pad should read near 4095: much lower, and the line ends `LOW`, which
means the pad is pressed, pinched or shorted to GND. Each hit prints a line like
`child: pad 1 (kick) hit, velocity 187`. Its onboard LED, on GPIO2 if it has one, blinks on each hit.
Then unplug the USB, plug the guitar cable in, and power the pedal: serial
prints `guitar: listening for the child ESP32 on IO23 at 115200 baud` during
boot, then `guitar: child ESP32 connected`. Hit a pad and serial prints a line
like `pad1 kick   vel 187 ...`, and the matching OLED block fills. Turn the pot
on the guitar and `pot: raw nnnn/4095` follows it.

| Serial says | Look at |
|---|---|
| no `guitar: child ESP32 connected` | the data wire, `e18` to the DevKit's **27**; the DevKit's 3V3 and GND; the DevKit flashed with `child` |
| `guitar: lost the child ESP32 — check the cable` | the cable came loose, or the DevKit lost power |
| `guitar: N garbled line(s) from the child so far`, climbing | a loose or noisy data wire; a ground that isn't shared |

Unlike the I²C units, the link reconnects by itself: the pedal doesn't need
the DevKit at boot, and picks it back up after a dropout. Still plug and
unplug the cable only with the pedal off.

---

#### Stage 4 · LED

| Part | Sits in | Jumper from | Goes to |
|---|---|---|---|
| LED **−** cathode — **short** leg, flat side of the rim | `a27` | `b27` | **top blue** rail |
| LED **+** anode — **long** leg | `a28` | — | — |
| 220 Ω leg 1 | `b28` | — | — |
| 220 Ω leg 2 | `b30` | `c30` | ESP32 **IO12** — JTAG **MTDI** |

The long leg shares row 28 with the resistor.

**Not sure which leg is which?** LED out of the board, meter on the diode
symbol. One way round shows a number (about 1.6–2.0 for red), the other shows
nothing. The way that shows a number has the red probe on **+**.

Using a 4-pin common-cathode RGB LED instead? Its **longest** leg is the
cathode — the opposite of a plain LED — so that one goes in `a27`. Put one
colour leg (red, say) in `a28` and leave the other two unconnected. One pin,
one colour.

⚠ Nothing else on IO12 ever. It's the flash-voltage strapping pin: an LED
cathode-to-GND can't disturb it, but a pull-up or a pot there stops the board
booting.

✅ **Confirm:** LED ticks on each pad hit, goes solid in `REC`.

---

#### Stage 5 · Footswitches

Same in both builds. Each switch's lug A lead goes into a junction row on the
`f–j` side, with a jumper on to the board. Lug B goes straight into the
**bottom blue** rail. FS1 also gets a pull-up.

| Part | Sits in | Jumper from | Goes to |
|---|---|---|---|
| FS1 lug A lead | `g12` | `h12` | ESP32 **IO21** — main header, right end of the back row |
| FS1 lug B lead | **bottom blue** rail | — | — |
| FS1 pull-up, 1 kΩ, bands brown-black-red | `j12` | — | **bottom red** rail, stepping over the blue one |
| FS2 lug A lead | `g16` | `h16` | ESP32 **IO14** — JTAG **MTMS** |
| FS2 lug B lead | **bottom blue** rail | — | — |

Rows 14 and 18 on the `f–j` side are not used.

**Why FS1 needs the 1 kΩ.** IO21 is also the speaker amp's enable: on the
board it runs through R46 to a node that R51 pulls to ground. That pull-down
beats the ESP32's ~45 kΩ internal pull-up, so without the resistor FS1 reads
pressed, or half-pressed, at rest. FS2 needs nothing: the board pulls IO14 up
to 3V3 through the SD card's CLK network (R26 in series, R33 to 3V3), so it
reads high at rest on its own.

To see the problem before fitting it: power off, FS1 released, a meter on Ω
between `h12` and the blue rail reads the board's pull-down rather than open
circuit. With the pull-up in, the boot log no longer prints `fs1 tap` with
nothing pressed.

**Which lugs.** A 2-lug switch goes either way round. On a 9-lug 3PDT, lug A
is the **middle** lug of one column; lug B is whichever **end** lug of that
column is silent (open) at rest on a continuity test. Ignore the other six.

⚠ **Momentary only.** Tap-versus-hold is how two switches carry five functions,
and a latching switch cannot express a hold — it would report one tap, then a
`hold` 600 ms later, then nothing until clicked again.

**Before wiring each switch in:** continuity across its lugs A and B. Silent
at rest, beep while pressed, silent again on release. Still beeping after
release means a latching switch. Test on the lugs, not the breadboard: once
FS1's pull-up is in, row 12 also reaches the board's power circuitry, which can
fool the meter.

✅ **Confirm:** `fs1 tap` on serial, and the state label walks
`READY → REC → PLAY → DUB`. FS2 prints `fs2 tap`.

### The one thing beginners get wrong: the tact switches

Buttons build only. A 4-pin tact switch has **two pairs of legs already joined
inside the part**. The button does not connect leg-to-leg — it connects
**side-to-side across the trench**.

```
            a   b   c   d   e │TRENCH│  f   g   h   i   j
                              │      │
   row 13         leg 1 ●─────┤ e13  ├ f13 ─● leg 3
                        │     │      │      │
                        │     │  /   │      │  <-- the button closes
                        │     │ /    │      │      THIS gap when pressed
                        │     │      │      │
   row 15         leg 2 ●─────┤ e15  ├ f15 ─● leg 4
                        └──┬──┘      └───┬──┘
                           │             │
                   always joined   always joined
                    (LEFT pair)     (RIGHT pair)
```

- **GPIO wire → the LEFT half of the leg's row** — `a13` for pad 1
- **GND wire → the RIGHT half of the same row** — `j13`

The *row* you tap into doesn't matter, the *side* is everything. Both wires on
the same side, or the whole switch sitting inside one half, means the breadboard
row shorts leg 1 to leg 3 and the pad reads permanently pressed.

**A stuck-closed pad does not machine-gun.** `Button::poll()` is edge-triggered,
so it fires one hit on the first accepted edge, a `hold` at 600 ms, then nothing
ever again — and its onboard KEY stops working too, because the pin is already
held LOW. Silence, not a stutter, is the symptom.

**Test each switch before powering up:** multimeter on continuity, one probe on
each of your two wire points, button *not* pressed. You want **open circuit**.

### Board-side totals

Eleven wires reach the board in the buttons build, ten in the guitar build,
which has no `a13`. The stage tables above are the authority for breadboard
holes; this is the at-a-glance view of the other end:

| Breadboard hole | To board | Header |
|---|---|---|
| `b4` | IO22 — OLED SDA | main |
| `b3` | IO5 — OLED SCL | main |
| `a13` | IO19 — pad 1 · **buttons build only** | main |
| `a18` | IO23 — pad 2 · guitar SDA | main |
| `a23` | IO18 — pad 3 · guitar SCL | main |
| `h12` | IO21 — FS1 | main |
| `b9` | IO13 — pot wiper | **JTAG** MTCK |
| `c30` | IO12 — LED via 220 Ω | **JTAG** MTDI |
| `h16` | IO14 — FS2 | **JTAG** MTMS |
| top red rail | 3V3 | main |
| top blue rail | GND | main |

---

## Physical layout — two units

The guitar build splits across two places, and the split is decided by what
*cannot* travel down a cable rather than by what's convenient:

| Anchored to the floor unit | Travels to the guitar |
|---|---|
| **OLED** — I²C at 400 kHz dies over a long cable | **Pads** — the ADS1115 (or PCF8575) reads them on the guitar and sends slow I²C down the cable |
| **Pot** — high-impedance analog, picks up hum | |

In the child build a second ESP32 on the guitar reads the pads *and* the pot,
so both travel and only serial crosses the cable.

So the board lives in the **floor unit** with the OLED, the pot, the
footswitches, the power and the 1/4" output. The guitar carries the FSRs and
their module, and four conductors join them. The FSRs' analog voltages never
leave the guitar; only I²C travels.

```
   GUITAR UNIT                                  FLOOR UNIT (pedal enclosure)
   ┌───────────────────┐                        ┌────────────────────────────┐
   │  FSR 1  kick      │                        │  ESP32-Audio-Kit V2.2      │
   │  FSR 2  snare     │   4-conductor cable    │  OLED   ·  Pot  ·  LED     │
   │  FSR 3  hat       │ ═══════════════════════│  FS1 REC/PLAY              │
   │  ADS1115 · 0x48   │   SDA SCL 3V3 GND      │  FS2 STOP/CLEAR            │
   └───────────────────┘                        └──────────┬─────────────────┘
                                                           │ 1/4" to amp
                                                           ▼
```

### The link cable

Four conductors — SDA, SCL, 3V3, GND — up to about 3 m. The bus runs at up to
~100 kHz with the 2 kΩ pull-ups at the pedal end, which is what a run that
long wants. The child build uses the same cable for serial at 115200 baud:
the SDA conductor carries the data and the SCL one is spare.

To make it detachable, a **3.5 mm TRRS** jack and plug fit exactly and stay
small enough to mount on a guitar:

| TRRS contact | Carries |
|---|---|
| **T**ip | SDA (child build: data) |
| **R**ing 1 | SCL (child build: spare) |
| **R**ing 2 | 3V3 |
| **S**leeve | GND |

⚠ **Plug and unplug it only with the pedal unpowered.** A TRRS plug slides
across neighbouring contacts on the way in, which shorts 3V3 to GND for a
moment.

> **If this is going on stage**, a 5-pin DIN (MIDI) cable is the tougher
> choice: shielded, built to be stepped on, with a spare conductor. Bulkier on
> a guitar, so it's a genuine trade.

### Audio out — the 1/4" jack

The output is the **3.5 mm PHONES jack, `J2`**, fed from the module's
`HPOUTL`/`HPOUTR` (pins 27/28) through series resistors R21/R20, with **AGND**
as the return. It is *not* the speaker amp — see [Dead ends](#dead-ends).

Only the **left** channel is used. Samples are mono duplicated to both, so
nothing is lost, and leaving the right channel open avoids driving that half of
the headphone amp into a load it doesn't need.

**Build it as a pigtail, not board surgery.** Cut a cheap 3.5 mm stereo cable,
keep the plug end, and solder it to the 1/4" jack's lugs:

| 3.5 mm plug | 1/4" jack lug | |
|---|---|---|
| **Tip** — left, usually the white wire | **T** | the signal |
| **Sleeve** — the bare shield | **S** | AGND at the board |
| **Ring** — right, usually the red wire | *nothing* | tape the end off; do **not** tie to sleeve |

Tying ring to sleeve is what a plain mono 3.5 mm plug does, and it makes the
right-channel driver work into a short. Taped off is free and correct.

The pigtail leaves the board untouched, keeps the jack-detect switch on IO39
intact, and is reversible. Soldering straight to `J2`'s pins is sturdier under a
foot but permanent, and those pins aren't labelled on the silkscreen — probe for
continuity against a plug's tip and sleeve before committing.

**Measure DC before it meets the amp.** Multimeter on DC volts across the 1/4"
jack's T and S lugs, pedal on and idle. Expect roughly 0 V. If it sits near a
volt, the output is biased around mid-rail and wants a **1–10 µF film or
bipolar cap in series with the tip** (electrolytic: + toward the board). Every
guitar amp input is AC-coupled and would block it regardless, but the cap costs
nothing and settles the question.

**This is line level, not instrument level** — full scale is around 1 V RMS,
roughly ten times what a guitar puts out. Start with the pot near the bottom,
and prefer the amp's line input or FX return over the instrument input if it has
one.

### Power

USB into the **POWER** micro-USB port. Any 5 V 1 A supply is ample. The **UART**
port is the one to use while flashing and watching the serial monitor.

### Guitar in: LINE IN

The guitar plugs into the board's **LINE IN**, connector **`J1`**, and is
always heard: the ESP32 reads it through the codec and mixes it with the drums,
so one cable leaves the pedal for the amp. It comes out about 6 ms behind,
which you shouldn't notice. The pot sets the guitar and the drums together, so
the guitar is inaudible with the pot near the bottom.

`J1` is a 3.5 mm jack, so a guitar lead needs a 1/4" to 3.5 mm adapter. It is
**already AC-coupled** (C12/C13 sit between the jack and the module's
`LINEINL`/`LINEINR`, pins 21/22), so a panel 1/4" input jack can later go
straight to `INL` and `AGND` with no coupling cap of your own.

✅ **Confirm:** the boot log says `pedal: guitar in on LINE IN (LIN2), input
gain +6 dB, mixed with the drums`, and the OLED's rightmost column rises as you
play. If the column moves but you hear no guitar, turn the pot up. If the column
clips (the log says `in: CLIP`), turn the guitar's volume down or lower
`GUITAR_PGA_DB` in `src/main.cpp`. If the column stays flat, flip `GUITAR_INPUT`
to `Line1`.

⚠ **A guitar is not a line source, though.** Passive pickups want to see ~1 MΩ;
the ES8388's line input is 20 kΩ, and loading a pickup that
hard bleeds off the high end and drops the level — it will sound dull and quiet,
not broken, which makes it easy to misdiagnose as a code problem. The real fix
is a **JFET or op-amp buffer** (a one-transistor Klon-style buffer, ~$1 of
parts) between jack and `J1`. A guitar with active pickups or anything already
through a pedal is line level and fine.

---

## What's reachable

Only two connectors are broken out. Read with POWER on the left, as printed:

```
Main header:  GND  0  RST  TXD  RXD  3V3  3V3
              21  22  19   23   18   5    GND

JTAG header:  MTDO MTCK MTDI MTMS   (printed names: IO15 IO13 IO12 IO14)
```

For the order with the board turned round for the build, see
[Turn the board round first](#turn-the-board-round-first).

That's **ten usable GPIOs**: `5 18 19 21 22 23` and `12 13 14 15`. IO0 is the
boot-mode pin and TXD/RXD are the serial console, so they're off limits.

Everything from GPIO 32 up is consumed by the board itself as PCB traces and
never reaches a pin:

| GPIO | Wired to |
|---|---|
| 32 / 33 | ES8388 codec — I²C SCL / SDA |
| 34 | SD card detect switch |
| 35 | I²S DIN — codec audio data |
| 36 | KEY1 button |
| 37 / 38 | not bonded out of the ESP32-A1S module at all |
| 39 | headphone-detect switch |

GPIO 36 and 39 are still *readable in software* since they sit on the onboard
KEY1 and the headphone jack. Handy for testing, useless for an enclosure.

### Why there's no SD card

1-bit SDIO needs **CLK on IO14 and CMD on IO15** — the second footswitch and
the spare. With ten pins and nine needs, the card costs a footswitch.

The firmware matches the DIP switches: `cfg.sd_active = false`. Left at its
default, the audio driver would start the card over SPI on IO13/14/15/2 — the
pot, FS2 and the spare.

It buys convenience rather than capacity: LittleFS has **~2.27 MB free** after
the repartition and trimming, and a trimmed mono sample is ~30 KB, so there's
room for roughly 70 more sounds. Add them under `data/` and re-flash.

### Why the LED is one colour

The status LED gets exactly one pin, so state is encoded in rhythm. It's
dimmed with PWM, so each rhythm fades rather than switching:

| State | LED |
|---|---|
| Recording | solid |
| Overdubbing | quick pulse, 2.5 a second |
| Playing | flash on each loop's downbeat, fading out — it beats time |
| Stopped | slow, dim breathing |
| Empty | dark; each pad hit flashes and fades |

The spare IO15 could carry a second colour instead of a third footswitch.

### Why the pot has to be on IO13

The ESP32's ADC only exists on GPIO 0/2/4/12/13/14/15/25/26/27 and 32–39.
Reachable and safe leaves **13** and **14** — and IO14 is pulled up to 3V3
through the SD card's CLK network (R26 in series, R33 to 3V3), which would load
the wiper. IO12 is an ADC pin too but must read LOW at boot, so a knob turned
up would stop the board starting.

ADC2 works here only because **WiFi is never enabled** — that's a hard project
constraint, not a default. Turning the radio on silently kills the knob.

---

## Build, flash, run

Flash over the board's **UART** micro-USB port with a micro-USB **data** cable
(a USB-A to USB-C adapter on the Mac end). If the board lights up but
`ls /dev/cu.usbserial*` lists nothing, the cable only charges.

```bash
pio run                        # compile the default guitar build
pio run -t uploadfs            # samples in data/ → LittleFS. Needed when data/ changes
pio run -t upload              # firmware, guitar build
pio run -e buttons -t upload   # firmware, buttons build instead
pio run -e with_child -t upload  # firmware, child build: the pedal
pio run -e child -t upload     # the child build's DevKit, alone on USB
pio device monitor             # serial, 115200
```

First flash of a fresh board needs **both** `uploadfs` and `upload`. If
`Connecting......` hangs: hold **BOOT**, tap **RST**, release **BOOT**.

**The samples are not in the repo** — their licence is unconfirmed. Put your
own `kick.wav`, `snare.wav` and `hat.wav` (16-bit PCM, 44.1 kHz) in `data/`
before `pio run -t uploadfs`.

Library versions are pinned in `platformio.ini`.

```bash
pio test -e native                              # firmware logic, on the Mac
python3 -m unittest discover tools/wiring_map   # the wiring map
```

### Adding sounds

```
data/snare.wav            ->  /snare.wav           slot 0, the built-in
data/snare/rimshot.wav    ->  /snare/rimshot.wav   slot 1
data/snare/brush.wav      ->  /snare/brush.wav     slot 2
```

Then `pio run -t uploadfs`. Up to 12 per pad. Format must be **16-bit PCM**;
24- and 32-bit files play as static:

```bash
ffmpeg -i in.wav -ac 1 -ar 44100 -c:a pcm_s16le out.wav
```

### Playing it

| Action | Result |
|---|---|
| Hit a pad | Sample fires |
| **Hold a pad** 600 ms | Next sample in that pad's bank, auditioned |
| **FS1** tap | `READY → REC → PLAY → DUB → PLAY …` |
| **FS1** hold 600 ms | Undo the newest overdub layer |
| **FS2** tap | Stop / resume. While recording, it ends the take and stops |
| **FS2** hold 600 ms | Clear back to `READY`, and delete the saved loop |
| Turn the pot | Output volume; OLED shows `VOL nn%` for 1.2 s. Fully down is the codec's quietest step, about −45 dB — not silence |

Loop length is set by how long you leave it in `REC`. The loop is saved
automatically when a recording pass closes and restored at boot, arriving
**Stopped** rather than playing.

**Mute is implemented but has no control** — it's waiting on a third footswitch
on the spare IO15.

---

## Bring-up checklist

**Flash before you wire anything — the buttons build, even if you're making the
guitar one.** In that build the onboard KEY3/KEY4/KEY5 are pads 1/2/3, so a
bare board plays samples on its own — which separates "the firmware and board
are good" from "my wiring is good" instead of debugging both at once.

1. **DIP switches**: S1 off, S2 off, S3 off, S4 ON, S5 ON. Read the printed
   `1 2 3 4 5` on the block, not positions — the whole thing is easy to read
   from the wrong end, and only **S4** routes IO13 to the pot.
2. Samples into `data/`. USB into the **UART** port. `pio run -t uploadfs`,
   then `pio run -e buttons -t upload`, then `pio device monitor`. Expect
   `samples: kick 1 option(s)` ×3, `pedal: pads from buttons on …` and
   `pedal: ready`. `display: no ACK` is correct at this point.
3. Press onboard **KEY3 / KEY4 / KEY5** — serial should print `pad1 kick` and so
   on. **If they log but you hear nothing, that's the pot**: volume follows
   IO13 with no default, and a floating IO13 can sit near the bottom — the
   codec's quietest step, close to nothing in headphones. Jumper IO13 to 3V3
   for full volume if you want sound before Stage 2.

Then work the [five stages](#build-it-in-five-stages) in order, confirming each
before adding the next. For the guitar build, switch firmware at Stage 3 with
`pio run -t upload` (the child build: `pio run -e with_child -t upload`), and
keep your fingers off KEY4 and KEY5 from then on.

Traps worth re-reading before power: **continuity across every switch released
must be OPEN**; **the LED's long leg (+) goes toward the resistor**; **nothing
but that LED on IO12**; **the guitar cable goes in and out with the power off**.

The two red `vfs_api.cpp` lines about `/kick` and `/loop.dat` not existing are
cosmetic — the bank directories genuinely don't exist and there's no saved loop
yet. Both paths are handled a line later.

Unrelated but expected: the LEDs by the USB socket belong to the **battery
charger chip**, not the ESP32. With no battery fitted the charger keeps
retrying a cycle, so they sit lit. Nothing in firmware can change that.

---

## Storing loops

A `DrumEvent` is 8 bytes and the log caps at 1024, so a saved loop is at most
8 KB and a realistic one is 1–2 KB. Saved to `/loop.dat`, restored at boot.

### Flash budget

The chip is an **ESP32-D0WD-V3 with 4 MB flash**. Stock `huge_app.csv` splits
that 3 MB app / 896 KB filesystem, but the firmware is ~770 KB — so most of the
app partition was dead space. `partitions_pedal.csv` rebalances it:

| Partition | huge_app | pedal |
|---|---|---|
| `app0` | 3,145,728 | 1,572,864 |
| `spiffs` (LittleFS) | 917,504 | **2,490,368** |

| | Bytes |
|---|---|
| LittleFS partition | 2,490,368 |
| `snare.wav` | 80,340 |
| `kick.wav` | 16,876 |
| `hat.wav` | 11,584 |
| **Free** | **~2,381,500** |

> **Changing the partition table moves the filesystem offset**, orphaning
> whatever was flashed at the old one. Run `pio run -t uploadfs` after the next
> firmware upload or `LittleFS.begin()` will fail — the boot message says so.

### Sample format

Mono 16-bit 44.1 kHz, trimmed to audible content. The originals are kept
locally in `sounds/`, which isn't in the repo either.

| | Was | Now |
|---|---|---|
| `kick.wav` | 2ch, 0.30 s, 51 KB | 1ch, 0.19 s, **16.5 KB** |
| `snare.wav` | 2ch, 3.70 s, 637 KB | 1ch, 0.91 s, **78.5 KB** |
| `hat.wav` | 2ch, 0.45 s, 78 KB | 1ch, 0.13 s, **11.3 KB** |
| **Total** | **766 KB** | **106 KB** |

Nothing audible was lost — all three sources were mostly digital silence (the
snare hit true zero at 0.881 s of a 3.70 s file). Each is cut to the last
audible sample plus ~30 ms with a 15 ms fade-out so the edit doesn't click.

**Mono is safe because the codec stays stereo.** A
`ChannelFormatConverterStream` sits between the decoder and the I2S output and
widens whatever the file provides, so a stereo WAV also just works with no
per-hit I2S reconfiguration pop.

---

## Velocity

Built: the ADS1115 guitar unit in [Stage 3](#stage-3--guitar-link--guitar-build).
Native pins couldn't do it: three FSRs need three ADC channels, and IO13, the
only one both reachable and safe, is the pot. So the analog reads happen on the
guitar and only I²C travels.

The firmware reads A0, A1 and A2 in turn with single-shot conversions at 860
samples per second, so each pad comes round about every 9 ms. A hit fires at
its peak, not its first edge, and that peak sets the velocity: 1 to 255,
linear in pressure, which plays the sample from 24 dB down to full. Loops keep
each hit's velocity. The details are in `src/strike.h` and
`src/velocity_pads.h`.

An **ADS1015** works unchanged: same pins, same registers, readings on the
same scale. Its faster conversions don't speed anything up, since the firmware
allows every conversion the ADS1115's time.

**The old bus problem is gone.** Pads on I²C once meant sharing `Wire1` with
the OLED, where a ~15 ms frame would have jittered every hit's timestamp. The
guitar has its own bus now, so nothing on it waits for the display.

---

## Dead ends

- **Don't enable WiFi or Bluetooth.** The pot is on ADC2, which the WiFi driver
  takes over. Hard project constraint.
- Don't try `AudioKitEs8388V2` — wrong pinout for this board, NACKs I2C.
- Don't expect anything above GPIO 23 on a header. It isn't there.
- Don't make GPIO 12 an input, and never put a pull-up or a pot on it — it's
  the flash-voltage strapping pin and must read LOW at boot.
- **Don't claim any pin before `out.begin()`.** It reconfigures GPIO 5, 18, 19
  and 23 as keys (`INPUT_PULLUP`), 22 as an LED (`OUTPUT`), 12 as
  `INPUT_PULLUP` and 21 as the amp enable (`OUTPUT HIGH`), and by default it
  starts the SD card over SPI on 13/14/15/2. The firmware turns the card off
  and claims every pedal pin after `out.begin()`.
- Don't drive an LED on GPIO 21 — it's the speaker-amp enable. Static input
  levels only, or the amps tick at the blink rate.
- Don't put a push-pull output on GPIO 5/18/19/23 — each one's onboard key
  would short it to GND when pressed. I²C is open-drain, which is why the OLED
  and the guitar bus are fine there.
- Don't move the guitar onto the OLED's `Wire1` bus. The long cable wants
  ≤100 kHz, and the display's 15 ms frames would delay every pad read.
- Don't enable the SD card without moving FS2 and freeing IO14/IO15.
- **Don't tap the speaker terminals `J3`/`J4` for the 1/4" out.** They're the
  easiest solder points on the board and the wrong ones: U4/U5 drive
  bridge-tied loads, so `LOP`/`LON` both swing and *neither* is referenced to
  ground. An amp's sleeve would ground one leg — a short across a live output
  stage. Take the headphone jack, which is ground-referenced to AGND.
