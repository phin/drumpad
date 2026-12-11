"""Version 4: FSR pads and the volume pot on the guitar, read by a second ESP32 that sends each hit down the cable.

The breadboard and the cable are the other guitar units', less the pot, which
moves to the guitar. The conductor in row 18 carries serial from the child's
GPIO27 to IO23; the one in row 23 is spare. Each pad is an FSR from its pin to
ground, with no resistor: the pin's own pull-up is the top of the divider.
"""

import common
import guitar_link
import parts
from board import breadboard, esp32_board
from parts import DEVKIT_X
from svg import COLORS as C, Version, dot

# GPIO numbers on the DevKit. They label the drawing, and the tests hold them to src/pins.h.
PINS = {"tx": 27, "knob": 26, "pad3": 25, "pad2": 33, "pad1": 32}
# Pin y on the DevKit's drawn header. The GPIO run is in the board's own order, five pins in a row.
PIN_Y = {"3v3": 816, "gnd": 840, "tx": 880, "knob": 904, "pad3": 928, "pad2": 952, "pad1": 976, "gnd_pads": 1008}
LABELS = {"3v3": "3V3", "gnd": "GND", "gnd_pads": "GND", **{k: str(n) for k, n in PINS.items()}}
BOTTOM = PIN_Y["gnd_pads"] + 24

FSR_TOP = BOTTOM + 42
BUS_Y = FSR_TOP + 80                # FSR ground leads join here, under the pads
# Signal leads climb round the board's left edge, the leftmost pad outermost, so none cross:
# (pad, x, name, riser x, horizontal y).
FSRS = [(3, 620, "hat", 564, BOTTOM + 24), (2, 680, "snare", 573, BOTTOM + 15), (1, 740, "kick", 582, BOTTOM + 6)]
FACE_X = 610                        # wires across the board's face leave a pin here
GND_X = 800                         # the pads' ground climbs here to meet the pot's
POT = (854, PIN_Y["knob"])


def pin(key):
    return (DEVKIT_X, PIN_Y[key])


def add_devkit(v):
    v.part("devkit", "g", "ESP32 DevKit on the guitar: a classic ESP32-WROOM-32 board, 30 or 38 pins. Only the pins "
           "this unit uses are drawn, by GPIO number; the silkscreen may say D27, IO27 or 27. 27, 26, 25, 33 and 32 "
           "sit in a row on one edge, but 3V3 and GND are elsewhere, and pin order differs between 30- and 38-pin "
           "DevKits: go by the labels. Its onboard LED, on IO2 if it has one, blinks on each hit.",
           parts.devkit([(LABELS[k], y) for k, y in PIN_Y.items()], BOTTOM)
           + '<text x="675" y="780" class="t-zone" text-anchor="middle">ON THE GUITAR</text>')


def add_fsrs(v):
    drops = []
    for n, cx, name, rx, hy in FSRS:
        px, py = pin(f"pad{n}")
        gpio = PINS[f"pad{n}"]
        v.part(f"fsr{n}", "g", f"FSR {n} ({name}). Either lead to {gpio}, the other to ground. No resistor.",
               parts.fsr(cx, name, FSR_TOP))
        v.wire(f"fsr{n}-sig", "g", C["g"],
               f"M{cx - 4},{FSR_TOP} V{hy + 10} Q{cx - 4},{hy} {cx - 14},{hy} H{rx + 10} Q{rx},{hy} {rx},{hy - 10} "
               f"V{py + 10} Q{rx},{py} {rx + 10},{py} H{px - 6}",
               f"FSR {n} ({name}) → GPIO{gpio} on the DevKit. Its pull-up is the other half of the divider.")
        drops.append(f"M{cx + 4},{FSR_TOP} Q{cx + 22},{FSR_TOP} {cx + 22},{FSR_TOP + 12} V{BUS_Y}")
    gx, gy = pin("gnd_pads")
    first = FSRS[0][1] + 22
    bus = f"M{first},{BUS_Y} H{GND_X - 10} Q{GND_X},{BUS_Y} {GND_X},{BUS_Y - 10} V{gy} H{gx + 6}"
    v.wire("fsr-gnd", "g", C["blue"], " ".join(drops + [bus]),
           "The three FSR ground leads, joined and run up the right to the DevKit's GND, across the board's face.",
           extra="".join(dot(cx + 22, BUS_Y, C["blue"]) for _, cx, _, _, _ in FSRS[1:]))

    v.section("g", "Guitar unit",
              "FSRs have no polarity, and need no resistor here. Solder to a connector the FSR's tail plugs into, "
              "never the tail: heat melts it.", [
                  *[(f"FSR {n} {name}", "one lead", f"<b>{PINS[f'pad{n}']}</b> on the DevKit", [f"fsr{n}", f"fsr{n}-sig", "devkit"])
                    for n, _, name, _, _ in sorted(FSRS)],
                  ("FSR other leads", "all three, joined", "<b>GND</b> on the DevKit, below 32", ["fsr-gnd", "devkit"]),
              ])


def add_knob(v):
    """The volume pot, on the guitar. Its pins are in the order of its legs, so its three wires never cross."""
    body, (top, wiper, bottom) = parts.pot_on_side(*POT, "5 kΩ")
    v.part("pot", "s2", "Volume pot, 5 kΩ (1–10 kΩ all work), on the guitar. Optional: without it the pedal plays at "
           "full volume. The middle leg is the wiper.", body)
    (vx, vy), (kx, ky) = pin("3v3"), pin("knob")
    v.wire("k-top", "s2", C["red"],
           f"M{FACE_X},{vy} H{GND_X - 20} Q{GND_X - 10},{vy} {GND_X - 10},{vy + 10} V{top[1] - 10} "
           f"Q{GND_X - 10},{top[1]} {GND_X},{top[1]} H{top[0]}",
           "DevKit 3V3 → one outer leg of the pot, across the board's face. The cable's 3V3 lands on the same pin.")
    v.wire("k-wiper", "s2", C["s2"], f"M{FACE_X},{ky} H{wiper[0]}",
           f"DevKit GPIO{PINS['knob']} → the pot's middle leg (wiper), across the board's face.")
    v.wire("k-bot", "s2", C["blue"],
           f"M{bottom[0]},{bottom[1]} H{GND_X + 10} Q{GND_X},{bottom[1]} {GND_X},{bottom[1] + 10} V{pin('gnd_pads')[1]}",
           "The pot's other outer leg → the pads' ground, on its way to the DevKit's GND.",
           extra=dot(GND_X, pin("gnd_pads")[1], C["blue"]))
    v.section("s2", "Stage 2 · Pot",
              "On the guitar in this unit, wired to the DevKit. Take the breadboard's pot out of a8–a10, and its "
              "jumpers from b8, b9 and b10: IO13 is unused. The pot is optional; without it the pedal plays at full "
              "volume. Swapping the outer two legs only flips the knob's direction.", [
                  ("5 kΩ pot, outer leg", "lead", "<b>3V3</b> on the DevKit, with the cable's 3V3", ["pot", "k-top", "devkit"]),
                  ("5 kΩ pot, middle leg", "lead", f"<b>{PINS['knob']}</b> on the DevKit", ["pot", "k-wiper", "devkit"]),
                  ("5 kΩ pot, other outer leg", "lead", "the pads' ground lead, to <b>GND</b> on the DevKit",
                   ["pot", "k-bot", "fsr-gnd"]),
              ])


SERIAL = (guitar_link.Line("Data", f"Serial from the child ESP32's GPIO{PINS['tx']}",
                           "Holds the line high while the guitar is unplugged.", "child_rx", f"GPIO{PINS['tx']}"),
          guitar_link.Line("Spare", "Not used by this unit, left in so every guitar unit fits the same breadboard",
                           "Not needed by this unit, left in place.", None, None))
SERIAL_NOTE = ("First take out the three tact switches and the jumpers in a13, j13, j18 and j23. Leave a18 and a23 "
               "where they are: a18 now carries the child's serial line, and a23 is spare.")


def build():
    v = Version("child", "Guitar unit · child ESP32", "FSR pads and the pot on the guitar, read by a second ESP32",
                "A second ESP32, a classic DevKit on the guitar, reads the three FSR pads and the volume pot and sends "
                "each hit down the same 4-wire cable. No resistors: the DevKit's own pull-ups do the job, so nearly "
                "every firm hit plays loud. The pedal's breadboard is the other guitar units', less the pot. "
                "Also the ¼″ output jack.",
                980, BUS_Y + 22, guitar_link.STAGES, x0=-80)
    common.add_power(v)
    common.add_oled(v)
    add_knob(v)
    guitar_link.add_guitar_link(v, "devkit", "3V3", {"vcc": PIN_Y["3v3"], "gnd": PIN_Y["gnd"], "sda": PIN_Y["tx"]},
                                lines=SERIAL, unit="DevKit", note=SERIAL_NOTE)
    common.add_led(v)
    common.add_footswitches(v, 230, 360)
    add_devkit(v)
    add_fsrs(v)
    guitar_link.add_output(v)

    common.note_dip(v)
    guitar_link.note_cable_power_off(v)
    v.note("Hands off KEY4",
           "<p>The onboard KEY4 button sits on IO23, which now carries the child's serial line. Pressing it garbles "
           "the hits until you let go. KEY5, on IO18, is free in this build.</p>")
    v.note("One supply at a time",
           "<p>The DevKit runs on the pedal's 3V3, through the cable into its 3V3 pin. Unplug the guitar cable before "
           "plugging the DevKit into the laptop, or the two supplies fight over 3V3.</p>")
    v.note("Pads without resistors",
           f"<p>Each FSR runs straight from its pad pin to ground. The pin's built-in pull-up, about 45 kΩ, is the "
           f"other half of the divider, so the pads are very sensitive: nearly every firm hit plays at full volume. "
           f"For real dynamics, fit 2–10 kΩ from each pad pin to 3V3. No firmware change.</p>"
           f"<p>The pot works the same way: with none fitted, GPIO{PINS['knob']}'s pull-up reads full volume. Use "
           f"5 kΩ (1–10 kΩ all work). It sets the drums and the guitar together.</p>")
    v.note("Pads, before power",
           f"<p>Meter on resistance, guitar unplugged. GPIO{PINS['pad1']} to GND on the DevKit reads very high at rest "
           f"and drops to a few kΩ while you press the kick pad. GPIO{PINS['pad2']} is the snare, "
           f"GPIO{PINS['pad3']} the hat.</p>")
    v.note("Switches open at rest",
           "<p>Meter on continuity, nothing pressed: each footswitch's lug A against its lug B should be silent. "
           "Test on the lugs before the leads go in. Once FS1's pull-up is in, row 12 also reaches the board's "
           "power circuitry, which can fool the meter.</p>")
    common.note_footswitch_lugs(v)
    common.note_led(v)
    common.note_rails(v)
    guitar_link.note_output_check(v)
    v.note("Which firmware",
           f"<p>Two boards, two builds. Flash the DevKit through its own micro-USB, with only it plugged into the "
           f"laptop: <code>pio run -e child -t upload</code>. Its serial log says <code>child: pads on GPIO "
           f"{PINS['pad1']}/{PINS['pad2']}/{PINS['pad3']}, knob on GPIO {PINS['knob']}, sending on GPIO {PINS['tx']} at "
           f"115200 baud</code>, then <code>child: pad 1 (kick) hit, velocity 187</code> for each hit.</p>"
           "<p>Then the pedal: <code>pio run -e with_child -t upload</code>. Its log says <code>guitar: listening for "
           "the child ESP32 on IO23 at 115200 baud</code>, then <code>guitar: child ESP32 connected</code>, or "
           "<code>guitar: lost the child ESP32 — check the cable</code> if the link drops. Unlike the I²C units, "
           "the link reconnects by itself, so the pedal doesn't need the guitar at boot.</p>")
    common.note_flash(v)

    svg = v.svg(esp32_board(set(v.header_pins.values())), breadboard())
    return v, svg
