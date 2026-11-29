# Wiring map — drum + looper pedal

Board: **AI-Thinker ESP32-Audio-Kit V2.2** (ESP32-A1S module, ES8388 codec).
Taken from the board's own pinout card — see [What's reachable](#whats-reachable).

**External parts: one 220 Ω resistor.** Plus the OLED, three tact switches, two
footswitches, a 10k pot, an LED, and a 1/4" jack on a 3.5 mm pigtail for the amp.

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

S2 and S3 off also means **the SD card is disconnected**, which is deliberate.

---

## The map

| Function | GPIO | Header | Note |
|---|---|---|---|
| **OLED SDA** | 22 | main | no button or LED on this net |
| **OLED SCK** | 5 | main | no button or LED on this net |
| **Pad 1** — kick | 19 | main | KEY3 · onboard LED5 flashes on hit |
| **Pad 2** — snare | 23 | main | KEY4 |
| **Pad 3** — hat | 18 | main | KEY5 |
| **FS1** — REC/PLAY, hold UNDO | 21 | main | amp enable — claimed after codec init |
| **FS2** — STOP, hold CLEAR | 14 | JTAG | onboard LED4 lights while pressed |
| **Pot** — volume | 13 | JTAG | ADC2_CH4 · needs S4 ON |
| **Status LED** | 12 | JTAG | output-only pin, single colour |
| *spare* | 15 | JTAG | 3rd footswitch (restores MUTE) or 2nd LED colour |

```mermaid
flowchart LR
    MCU["<b>ESP32-A1S</b><br/>ESP32-Audio-Kit V2.2"]

    I2C{{"I²C1 · 400 kHz<br/>display only"}}
    OLED["SSD1306 OLED<br/>0x3C · 128×32"]
    MCU -- "IO22 SDA<br/>IO5 SCK" --> I2C
    I2C --> OLED

    subgraph PAD["Drum pads · 4-pin tact · no resistors"]
        direction LR
        BT1["BT1<br/>kick"]
        BT2["BT2<br/>snare"]
        BT3["BT3<br/>hat"]
    end
    MCU -- "IO19 · KEY3" --> BT1
    MCU -- "IO23 · KEY4" --> BT2
    MCU -- "IO18 · KEY5" --> BT3

    subgraph FSW["Footswitches · SPST momentary · no resistors"]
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
    class I2C,OLED bus
    class BT1,BT2,BT3,FS1,FS2,POT inp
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
   ✅  OLED 3V3 pin in a2  ·  jumper to red rail in b2   → connected
   ❌  OLED 3V3 pin in a2  ·  jumper to red rail in f2   → NOT connected
```

**The tact switches are the only exception**, because the switch body bridges the
trench itself — which is exactly why their GPIO wire goes on `a–e` and their GND
wire on `f–j`.

### Build it in five stages

**Wire one stage, flash, confirm it, then move to the next.** Every stage is
verifiable on its own, so a fault is always inside what you just added rather
than somewhere in eleven wires at once.

Coordinates are for a half-size 30-row breadboard. Stages don't collide, so
nothing has to be moved later — each one only adds.

#### The two board connections, done once

| Wire | From | To |
|---|---|---|
| Power | ESP32 **`3V3`** — main header, top row | **red** rail |
| Ground | ESP32 **`GND`** — main header | **blue** rail |

The main header reads `GND 0 RST TXD RXD 3V3 3V3` on top, `21 22 19 23 18 5 GND`
underneath. The JTAG header is `15 13 12 14` — **pin 1 is IO15.**

---

#### Stage 1 — OLED alone

Plug the module's 4-pin header into **`a1 a2 a3 a4`**, one pin per row, and read
its own silkscreen to know which label sits in which row.

If it reads `GND 3V3 SCL SDA` (the commonest):

| Module pin | Sits in | Jumper from | Goes to |
|---|---|---|---|
| `GND` | `a1` | `b1` | **blue** rail |
| `3V3` | `a2` | `b2` | **red** rail |
| `SCL` / `SCK` | `a3` | `b3` | ESP32 **IO5** — main |
| `SDA` | `a4` | `b4` | ESP32 **IO22** — main |

If it reads `3V3 GND SCL SDA`, swap only the `b1` and `b2` destinations.

✅ **Confirm:** serial prints `display: I2C1 scan (SDA 22, SCK 5): 0x3C` and the
panel shows `READY`. Nothing else needs to work for this.

---

#### Stage 2 — add the pot

Needs **S4 ON**. A trimmer plugs straight in; a panel pot means three wires into
the same holes.

| Part | Sits in | Jumper from | Goes to |
|---|---|---|---|
| Outer leg | `a8` | `b8` | **red** rail |
| **Wiper** — middle leg | `a9` | `b9` | ESP32 **IO13** — JTAG **pin 2** |
| Outer leg | `a10` | `b10` | **blue** rail |

✅ **Confirm:** `pot: raw nnnn / 4095` sweeps roughly 0→4095 end to end, the OLED
flashes `VOL nn%`, and onboard **KEY3/KEY4/KEY5** now make sound in headphones.

---

#### Stage 3 — add the pads

**These straddle the trench** — the 0.3" leg dimension crosses it, so one pair
lands in column `e` and the other in column `f`.

| Pad | Switch legs | Signal jumper | To | GND jumper | To |
|---|---|---|---|---|---|
| 1 kick | `e13 e15 f13 f15` | `a13` | **IO19** | `j13` | blue rail |
| 2 snare | `e18 e20 f18 f20` | `a18` | **IO23** | `j18` | blue rail |
| 3 hat | `e23 e25 f23 f25` | `a23` | **IO18** | `j23` | blue rail |

⚠ **Before powering up, continuity-test `a13` against `j13` with the switch
released — you want OPEN.** If it beeps, the switch is sitting entirely in one
half and the breadboard row is shorting its two sides together.

✅ **Confirm:** serial prints `pad1 kick` and the matching OLED block fills.

---

#### Stage 4 — add the status LED

| Part | Sits in | Jumper from | Goes to |
|---|---|---|---|
| LED **cathode** — longest leg | `a27` | `b27` | **blue** rail |
| LED **anode** — short leg | `a28` | — | — |
| 220 Ω leg 1 | `b28` | — | — |
| 220 Ω leg 2 | `b30` | `c30` | ESP32 **IO12** — JTAG **pin 3** |

⚠ Nothing else on IO12 ever. It's the flash-voltage strapping pin: an LED
cathode-to-GND can't disturb it, but a pull-up or a pot there stops the board
booting.

✅ **Confirm:** LED ticks on each pad hit, goes solid in `REC`.

---

#### Stage 5 — add the footswitches

These are external switches on wires, so **they need no breadboard rows at
all** — much the simplest option:

| Switch | Terminal 1 | Terminal 2 |
|---|---|---|
| FS1 | straight onto the **IO21** header pin | any hole in the **blue** rail |
| FS2 | straight onto the **IO14** header pin (JTAG pin 4) | any hole in the **blue** rail |

If the leads are bare wire and need junction rows, put them **below the pot** on
the `f–j` side. Not rows 1–7: the OLED module physically overhangs those, and
you'd be reaching for holes underneath the panel.

| Part | Sits in | Jumper from | Goes to |
|---|---|---|---|
| FS1 terminal 1 | `g12` | `h12` | ESP32 **IO21** — main |
| FS1 terminal 2 | `g14` | `h14` | **blue** rail |
| FS2 terminal 1 | `g16` | `h16` | ESP32 **IO14** — JTAG **pin 4** |
| FS2 terminal 2 | `g18` | `h18` | **blue** rail |

A 2-terminal switch is too narrow to straddle anything, so its wires go in **two
different rows on the same side** — different rows is what keeps them apart.
Rows 21+ stay free for the pads.

On a 9-lug 3PDT, use one column's **middle** lug as terminal 1 and whichever
outer lug of that column reads **open at rest** as terminal 2; ignore the other
six lugs.

⚠ **Momentary only.** Tap-versus-hold is how two switches carry five functions,
and a latching switch cannot express a hold — it would report one tap, then a
`hold` 600 ms later, then nothing until clicked again.

✅ **Confirm:** `fs1 tap` on serial, and the state label walks
`READY → REC → PLAY → DUB`.

Using the 4-pin RGB LED you already have? Wire **one** leg (red, say) through
the 220 Ω to IO12, the **longest leg** (cathode) to GND, and leave the other
two legs unconnected. Only one pin is available, so only one colour.

### The one thing beginners get wrong: the tact switches

A 4-pin tact switch has **two pairs of legs already joined inside the part**.
The button does not connect leg-to-leg — it connects **side-to-side across the
trench**.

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

Eleven wires reach the board — eight to the main header, three to JTAG. The
stage tables above are the authority for breadboard holes; this is the
at-a-glance view of the other end:

| Breadboard hole | To board | Header |
|---|---|---|
| `b4` | IO22 — OLED SDA | main |
| `b3` | IO5 — OLED SCL | main |
| `a13` | IO19 — pad 1 | main |
| `a18` | IO23 — pad 2 | main |
| `a23` | IO18 — pad 3 | main |
| FS1 lead (or `h12`) | IO21 — FS1 | main |
| `b9` | IO13 — pot wiper | **JTAG** pin 2 (MTCK) |
| `c30` | IO12 — LED via 220 Ω | **JTAG** pin 3 (MTDI) |
| FS2 lead (or `h16`) | IO14 — FS2 | **JTAG** pin 4 (MTMS) |
| red rail | 3V3 | main |
| blue rail | GND | main |

---

## Physical layout — two units

The pedal splits across two places, and the split is decided by what *cannot*
travel down a cable rather than by what's convenient:

| Anchored to the board | Travels fine |
|---|---|
| **OLED** — I²C at 400 kHz dies over a long cable | **Pad switches** — plain contacts to GND, debounced 25 ms in software |
| **Pot** — high-impedance analog, picks up hum | **Footswitches** — same |

So the board lives in the **floor unit**, because the OLED, the pot, the power
and the 1/4" output are all anchored there too. Only three switch contacts and
a ground go up to the guitar.

```
   GUITAR UNIT                                  FLOOR UNIT (pedal enclosure)
   ┌───────────────────┐                        ┌────────────────────────────┐
   │  Pad 1  kick      │                        │  ESP32-Audio-Kit V2.2      │
   │  Pad 2  snare     │   4-conductor cable    │  OLED   ·  Pot  ·  LED     │
   │  Pad 3  hat       │ ═══════════════════════│  FS1 REC/PLAY              │
   │                   │   3 signals + GND      │  FS2 STOP/CLEAR            │
   │  TRRS jack        │                        │  TRRS jack                 │
   └───────────────────┘                        └──────────┬─────────────────┘
                                                           │ 1/4" to amp
                                                           ▼
```

### The link cable

Three pad signals plus a shared ground — four conductors. A **3.5 mm TRRS**
connector fits exactly, is cheap, and stays small enough to mount on a guitar:

| TRRS contact | Carries | Board pin |
|---|---|---|
| **T**ip | Pad 1 — kick | IO19 |
| **R**ing 1 | Pad 2 — snare | IO23 |
| **R**ing 2 | Pad 3 — hat | IO18 |
| **S**leeve | Ground | GND |

Each pad switch sits between its contact and the sleeve. Nothing else goes up
the cable — the pull-ups stay at the board end.

Plugging a TRRS in momentarily shorts adjacent contacts, so expect a stray pad
hit on connection. Harmless.

> **If this is going on stage**, a 5-pin DIN (MIDI) cable is the tougher
> choice: shielded, built to be stepped on, and the spare conductors cover the
> I²C upgrade below. Bulkier on a guitar, so it's a genuine trade.

### Pull-ups for the long run

The breadboard build needs no resistors, because the ESP32's internal pull-ups
are enough over 10 cm. Over 2–3 m they are not — a 45 kΩ pull-up on an
unshielded wire is a decent antenna. At the **board end**, per pad:

```
   3V3 ──[ 4.7 kΩ ]──┬────────── to TRRS contact ── pad switch ── GND
                     │
                  [100 nF]
                     │
   IO19/23/18 ────────┴────────── GND
```

- **4.7 kΩ to 3V3** parallels the internal pull-up and drops the source
  impedance roughly tenfold. That, not the capacitor, is what buys noise
  immunity.
- **100 nF to GND** filters RF pickup.

Neither costs you feel: pressing a pad shorts the pin to ground instantly, and
release only has to beat the 25 ms debounce.

### Audio out — the 1/4" jack

The output is the **3.5 mm headphone jack, `J2`**, fed from the module's
`HPOUTL`/`HPOUTR` (pins 27/28) through series resistors R21/R20, with **AGND**
as the return. It is *not* the speaker amp — see [Dead ends](#dead-ends).

Only the **left** channel is used. Samples are mono duplicated to both, so
nothing is lost, and leaving the right channel open avoids driving that half of
the headphone amp into a load it doesn't need.

**Build it as a pigtail, not board surgery.** Cut a cheap 3.5 mm TRS cable in
half and solder the plug end to the 1/4" jack's lugs:

| 3.5 mm plug | 1/4" jack lug | |
|---|---|---|
| **Tip** — left | **Tip** | the signal |
| **Sleeve** | **Sleeve** / ground | AGND at the board |
| **Ring** — right | *nothing* | leave floating, do **not** tie to sleeve |

Tying ring to sleeve is what a plain mono 3.5 mm plug does, and it makes the
right-channel driver work into a short. Floating is free and correct.

The pigtail leaves the board untouched, keeps the jack-detect switch on IO39
intact, and is reversible. Soldering straight to `J2`'s pins is sturdier under a
foot but permanent, and those pins aren't labelled on the silkscreen — probe for
continuity against a plug's tip and sleeve before committing.

**Measure DC on the tip before it meets the amp.** Multimeter on DC volts, tip
to sleeve, board powered and idle. Expect roughly 0 V. If it sits near a volt,
the output is biased around mid-rail and wants a **1–10 µF film or bipolar cap
in series with the tip** (electrolytic: + toward the board). Every guitar amp
input is AC-coupled and would block it regardless, but the cap costs nothing and
settles the question.

**This is line level, not instrument level** — full scale is around 1 V RMS,
roughly ten times what a guitar puts out. Start with the pot near the bottom,
and prefer the amp's line input or FX return over the instrument input if it has
one.

### Power

USB into the **POWER** micro-USB port. Any 5 V 1 A supply is ample. The **UART**
port is the one to use while flashing and watching the serial monitor.

### Still to decide: how the guitar reaches the amp

As built, the pedal outputs **drums only** — your guitar doesn't pass through
it. At the amp you therefore have two sources to combine: two channels, a small
mixer, or something else.

The tidy fix is to run the guitar *into* the board's LINE IN connector and mix
internally, so one cable leaves the pedal. That is the deferred line-in work and
it is still open — IO35 (I²S DIN) is an internal trace, so nothing in the pin
map ever blocked it. It needs the codec in `RXTX_MODE` plus an `OutputMixer`.

Decide before cutting the enclosure: pass-through means a **1/4" input jack**
too.

The wiring end of that is easy. LINE IN is connector **`J1`**, and it is
**already AC-coupled** — C12/C13 sit between the jack and the module's
`LINEINL`/`LINEINR` (pins 21/22), so a 1/4" input jack goes straight to `INL`
and `AGND` with no coupling cap of your own.

⚠ **A guitar is not a line source, though.** Passive pickups want to see ~1 MΩ;
the ES8388's line input is orders of magnitude lower, and loading a pickup that
hard bleeds off the high end and drops the level — it will sound dull and quiet,
not broken, which makes it easy to misdiagnose as a code problem. Plugging in
straight is worth trying to hear the extent of it, but the real fix is a **JFET
or op-amp buffer** (a one-transistor Klon-style buffer, ~$1 of parts) between
jack and `J1`. Budget for it rather than being surprised by it. A guitar with
active pickups or anything already through a pedal is line level and fine.

### When the pads become FSRs

FSRs are analog, and analog does not travel like a switch contact does. At that
point the **ADS1015 moves to the guitar unit** and digitises at the source,
sending I²C down the same four conductors:

| TRRS contact | Then carries |
|---|---|
| Tip | SDA |
| Ring 1 | SCL |
| Ring 2 | 3V3 |
| Sleeve | GND |

Drop to **100 kHz** with **2.2 kΩ** pull-ups for a run that long, and use
shielded cable. Do not run raw FSR voltages 3 m.

---

## What's reachable

Only two connectors are broken out:

```
Main header:  GND  0  RST  TXD  RXD  3V3  3V3
              21  22  19   23   18   5    GND

JTAG header:  15  13  12  14        (MTDO MTCK MTDI MTMS)
```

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

It buys convenience rather than capacity: LittleFS has **~2.27 MB free** after
the repartition and trimming, and a trimmed mono sample is ~30 KB, so there's
room for roughly 70 more sounds. Add them under `data/` and re-flash.

If you'd rather have the card, a **PCF8575** I²C port expander rides the OLED
bus at 0x20 and gives the footswitches back for zero GPIO. Sixteen bits is far
more than that costs, so the same part also buys the **third footswitch that
restores MUTE** and a **full RGB LED**, freeing IO21, IO14 and IO15 together.

Two things it does not do:

- **It's digital only.** Velocity still needs the ADS1015 — see
  [FSR upgrade path](#fsr-upgrade-path). Both can share the bus (0x20 / 0x48 /
  OLED 0x3C, no collisions).
- **It can't source current.** PCF8575 pins are quasi-bidirectional: they sink
  25 mA but only source ~100 µA, so an LED must go **common anode** — anode to
  3V3 through its resistor, cathode to the expander pin, **lit when the pin is
  driven LOW**. That inverts `statusled.cpp`'s `set()`. (An MCP23017 has true
  push-pull outputs and wouldn't; the PCF8575 is what's in hand.)

Keep the **pads on native GPIO** regardless — the ~15 ms bus stall explained
under the FSR path is exactly the latency a pad can't absorb, and native pins
also keep the onboard-KEY3/4/5 parallel that makes the bare board playable.

### Why the LED is one colour

The status LED gets exactly one pin, so state is encoded in rhythm:

| State | LED |
|---|---|
| Recording | solid |
| Overdubbing | fast blink, ~5 Hz |
| Playing | short pulse at the top of each loop — it beats time |
| Stopped | slow heartbeat |
| Empty | dark, brief tick on each pad hit |

The spare IO15 could carry a second colour instead of a third footswitch.

### Why the pot has to be on IO13

The ESP32's ADC only exists on GPIO 0/2/4/12/13/14/15/25/26/27 and 32–39.
Reachable and safe leaves **13** and **14** — and IO14 has onboard LED4 hanging
off it, which would load the wiper. IO12 is an ADC pin too but must read LOW at
boot, so a knob turned up would stop the board starting.

ADC2 works here only because **WiFi is never enabled** — that's a hard project
constraint, not a default. Turning the radio on silently kills the knob.

---

## Build, flash, run

```bash
pio run                # compile only
pio run -t uploadfs    # samples in data/ → LittleFS. Needed when data/ changes
pio run -t upload      # firmware
pio device monitor     # serial, 115200
```

First flash of a fresh board needs **both** `uploadfs` and `upload`. If
`Connecting......` hangs: hold **BOOT**, tap **RST**, release **BOOT**.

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
| **FS2** tap | Stop / resume |
| **FS2** hold 600 ms | Clear back to `READY`, and delete the saved loop |
| Turn the pot | Output volume; OLED shows `VOL nn%` for 1.2 s |

Loop length is set by how long you leave it in `REC`. The loop is saved
automatically when a recording pass closes and restored at boot, arriving
**Stopped** rather than playing.

**Mute is implemented but has no control** — it's waiting on a third footswitch
on the spare IO15.

---

## Bring-up checklist

**Flash before you wire anything.** The onboard KEY3/KEY4/KEY5 parallel pads
1/2/3, so a bare board plays samples on its own — which separates "the firmware
and board are good" from "my wiring is good" instead of debugging both at once.

1. **DIP switches**: S1 off, S2 off, S3 off, S4 ON, S5 ON. Read the printed
   `1 2 3 4 5` on the block, not positions — the whole thing is easy to read
   from the wrong end, and only **S4** routes IO13 to the pot.
2. USB into the **UART** port. `pio run -t uploadfs`, then `pio run -t upload`,
   then `pio device monitor`. Expect `samples: kick 1 option(s)` ×3 and
   `pedal: ready`. `display: no ACK` is correct at this point.
3. Press onboard **KEY3 / KEY4 / KEY5** — serial should print `pad1 kick` and so
   on. **If they log but you hear nothing, that's the pot**: volume is read from
   it at boot with no default, and a floating IO13 means silence. Jumper IO13 to
   3V3 for full volume if you want sound before Stage 2.

Then work the [five stages](#build-it-in-five-stages) in order, confirming each
before adding the next.

Per-stage traps worth re-reading before power: **continuity across every switch
released must be OPEN**; **LED cathode is the longest leg**; and **nothing but
that LED on IO12**.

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
that 3 MB app / 896 KB filesystem, but the firmware is ~762 KB — so most of the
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

Mono 16-bit 44.1 kHz, trimmed to audible content. Originals kept in `sounds/`.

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

## FSR upgrade path

**Native pins cannot do this.** Three FSRs need three ADC channels plus one for
the pot, and only IO13 is both reachable and safe.

**Use an ADS1015** on the OLED's I²C bus (address 0x48, no collision with
0x3C). Four single-ended channels — three FSRs plus the pot — for zero extra
GPIO. Wire each FSR as the bottom leg of a divider with 10k to 3V3.

The **ADS1015 is the 12-bit sibling of the ADS1115, and here that's the right
trade**: velocity ends up as a handful of usable steps no matter what, while the
ADS1015's **3300 SPS against the ADS1115's 860** is the number that decides how
late a hit lands. Round-robining four single-shot channels is ~1.2 ms a sweep
instead of ~4.6 ms. Same pinout, same registers, same library — only the
`Adafruit_ADS1015` class and the ×16 LSB scaling differ.

That also frees IO13, IO19, IO23 and IO18 — enough to bring back the SD card,
a third footswitch and a full RGB LED.

Code change is confined to the pad read: swap `Button::poll()` for a threshold
on the ADS1015 sample, then pass the magnitude above threshold into `play()` as
a velocity, mapped to `out.setVolume()` before `copier.begin(...)`.

⚠ **The bus, not the ADC, is the hard part.** Both spare I²C devices land on
`Wire1` at 22/5, and that bus belongs to **core 0**, where a 128×32 OLED frame
holds it for ~15 ms. A footswitch shrugs that off — it debounces for 25 ms
anyway — but a pad hit is timestamped into the loop, so 15 ms of jitter is
audible. Moving pads onto I²C means first giving input polling priority over the
display: partial-frame updates, a shorter redraw, or a bus mutex that the
display yields promptly. Solve that before the FSRs, not during.

---

## Dead ends

- **Don't enable WiFi or Bluetooth.** The pot is on ADC2, which the WiFi driver
  takes over. Hard project constraint.
- Don't try `AudioKitEs8388V2` — wrong pinout for this board, NACKs I2C.
- Don't expect anything above GPIO 23 on a header. It isn't there.
- Don't make GPIO 12 an input, and never put a pull-up or a pot on it — it's
  the flash-voltage strapping pin and must read LOW at boot.
- Don't claim any input pin before `out.begin()` — it takes GPIO 21.
- Don't drive an LED on GPIO 21 — it's the speaker-amp enable. Static input
  levels only, or the amps tick at the blink rate.
- Don't put an output on GPIO 19/23/18 — the onboard keys would short it.
- Don't enable the SD card without moving FS2 and freeing IO14/IO15.
- **Don't tap the speaker terminals `J3`/`J4` for the 1/4" out.** They're the
  easiest solder points on the board and the wrong ones: U4/U5 drive
  bridge-tied loads, so `LOP`/`LON` both swing and *neither* is referenced to
  ground. An amp's sleeve would ground one leg — a short across a live output
  stage. Take the headphone jack, which is ground-referenced to AGND.
