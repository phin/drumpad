"""What both guitar units share: the guitar bus on the breadboard, the cable, the ¼″ output and notes.

The guitar talks to the pedal over its own I²C bus on IO23 (SDA) and IO18 (SCL),
the two pins the tact-switch pads used to occupy. Their jumpers in a18 and a23
stay put; the cable lands in the same rows from the other side.

Each unit draws its own module. The cable lands on whichever of its pins carry
power, ground, SCL and SDA; the two modules put VCC and GND in opposite order.
"""

import parts
from geometry import Y, exit_right, gap, hole, into, lane, main_pin, xr
from svg import COLORS as C

STAGES = [("all", "Everything", None), ("base", "Board links", C["blue"]), ("s1", "1 · OLED", C["s1"]),
          ("s2", "2 · Pot", C["s2"]), ("s3", "3 · Guitar link", C["s3"]), ("s4", "4 · LED", C["s4"]),
          ("s5", "5 · Footswitches", C["s5"]), ("g", "Guitar unit", C["g"]), ("out", "¼″ out", C["out"])]

def _power(v, pins, vcc):
    """Cable 3V3 and GND, from the module's top two header pins to the bottom rails.

    Whichever is higher takes the inner riser and the far rail column, so the two never cross.
    """
    kinds = {"gnd": (C["blue"], "bb", "Cable GND: module GND → bottom blue rail."),
             "vcc": (C["red"], "rb", f"Cable 3V3: module {vcc} → bottom red rail.")}
    top, second = sorted(kinds, key=lambda k: pins[k])
    for kind, riser, run, col in [(top, 583, 735, 26), (second, 574, 725, 25)]:
        color, rail, info = kinds[kind]
        y = pins[kind]
        v.wire(f"c-{kind}", "s3", color,
               f"M598,{y} H{riser + 10} Q{riser},{y} {riser},{y - 10} V{run + 10} Q{riser},{run} {riser + 10},{run} "
               f"H{gap(col) - 10} Q{gap(col)},{run} {gap(col)},{run - 10} V{Y[rail]}",
               info, ends=[(gap(col), Y[rail])])


def add_guitar_link(v, module, vcc, pins):
    """Bus jumpers, pull-ups, and the cable with its four conductors.

    `module` is the guitar unit's part id and `vcc` its supply pin's label. `pins` gives the y of the
    module's "vcc", "gnd", "scl" and "sda" pins, top to bottom in that header's order, all at x 604:
    the cable arrives from their left. The power pins must be the top two.
    """
    sda, scl = hole("e", 18), hole("e", 23)
    v.wire("b-sda", "s3", C["s3"], lane(main_pin("23"), 300, xr(18), into(xr(18), hole("a", 18)), exit_right(main_pin("23"))),
           "a18 → IO23 on the main header. Guitar bus data (SDA). This was pad 2's jumper.",
           ends=[hole("a", 18)], pin=main_pin("23"), signal="guitar_sda")
    v.wire("b-scl", "s3", C["s3b"], lane(main_pin("18"), 288, xr(23), into(xr(23), hole("a", 23)), exit_right(main_pin("18"))),
           "a23 → IO18 on the main header. Guitar bus clock (SCL). This was pad 3's jumper.",
           ends=[hole("a", 23)], pin=main_pin("18"), signal="guitar_scl")
    v.part("pu-sda", "s3", "2.2 kΩ pull-up from b18 to the top red rail. Keeps SDA high over the long cable.", *parts.pullup(18))
    v.part("pu-scl", "s3", "2.2 kΩ pull-up from b23 to the top red rail. Keeps SCL high over the long cable.", *parts.pullup(23))

    _power(v, pins, vcc)
    scl_y, sda_y = pins["scl"], pins["sda"]
    v.wire("c-scl", "s3", C["s3b"],
           f"M598,{scl_y} H575 Q565,{scl_y} 565,{scl_y - 10} V730 C565,720 {scl[0]},722 {scl[0]},712 V{scl[1]}",
           "Cable SCL: module SCL → e23, the same row as the IO18 jumper.", ends=[scl])
    v.wire("c-sda", "s3", C["s3"],
           f"M598,{sda_y} H566 Q556,{sda_y} 556,{sda_y - 10} V755 Q556,745 546,745 H{sda[0] + 10} "
           f"Q{sda[0]},745 {sda[0]},735 V{sda[1]}",
           "Cable SDA: module SDA → e18, the same row as the IO23 jumper.", ends=[sda])
    v.part("cable", "s3", "The 4-wire cable between guitar and pedal: SDA, SCL, 3V3 and GND.",
           parts.cable_jacket(548, 591, 764, 800)
           + '<text x="540" y="778" class="t-sub" text-anchor="end">4-wire cable</text>'
           + '<text x="540" y="793" class="t-sub" text-anchor="end">up to ~3 m</text>', top=True)

    v.section("s3", "Stage 3 · Guitar link",
              "First take out the three tact switches and the jumpers in a13, j13, j18 and j23. "
              "Leave a18 and a23 where they are: they now carry the guitar bus.", [
                  ("SDA jumper (was pad 2's)", "a18", "<b>IO23</b> · main header", ["b-sda"]),
                  ("SCL jumper (was pad 3's)", "a23", "<b>IO18</b> · main header", ["b-scl"]),
                  ("SDA pull-up, 2.2 kΩ", "b18", "<b>top red rail</b>", ["pu-sda"]),
                  ("SCL pull-up, 2.2 kΩ", "b23", "<b>top red rail</b>", ["pu-scl"]),
                  ("Cable SDA", "e18", "<b>SDA</b> on the module", ["c-sda", module]),
                  ("Cable SCL", "e23", "<b>SCL</b> on the module", ["c-scl", module]),
                  ("Cable 3V3", "bottom red rail", f"<b>{vcc}</b> on the module", ["c-vcc", module]),
                  ("Cable GND", "bottom blue rail", "<b>GND</b> on the module", ["c-gnd", module]),
              ])


def add_output(v):
    v.part("plug", "out", "3.5 mm plug in the board's PHONES jack, on a cut-off cable.", parts.phones_plug())
    v.part("jack", "out", "¼″ output jack, to the amp. T is tip, S is sleeve.", parts.quarter_jack())
    v.wire("o-tip", "out", C["tip"], "M34,144 C34,158 -21,152 -21,168",
           "Tip conductor (left channel, usually white) → the jack's T lug.")
    v.wire("o-sleeve", "out", C["braid"], "M40,144 C40,158 1,152 1,168",
           "Sleeve (the bare shield) → the jack's S lug.")
    v.wire("o-ring", "out", C["red"], "M46,144 C46,168 80,170 80,196",
           "Ring conductor (right channel, usually red): not connected. Tape the end.",
           extra='<rect x="73" y="194" width="14" height="12" rx="3" fill="#2b2f33"/>'
                 '<text x="100" y="224" class="t-sub" text-anchor="end">ring: tape off</text>')
    v.section("out", "¼″ output", "Cut a 3.5 mm stereo cable, keep the plug end, and solder it to the ¼″ jack.", [
        ("3.5 mm plug", "board's PHONES jack", "cable to the ¼″ jack", ["plug"]),
        ("Tip conductor (usually white)", "cut cable end", "<b>T</b> lug of the ¼″ jack", ["o-tip", "jack"]),
        ("Shield (bare braid)", "cut cable end", "<b>S</b> lug of the ¼″ jack", ["o-sleeve", "jack"]),
        ("Ring conductor (usually red)", "cut cable end", "nothing · tape the end", ["o-ring"]),
    ])


# ---------------------------------------------------------------- notes

def note_cable_power_off(v):
    v.note("Cable in, power off",
           "<p>Plug and unplug the guitar cable only while the pedal is unpowered. A connector slides across its "
           "neighbouring contacts on the way in, which shorts 3V3 to ground for a moment.</p>")


def note_keys(v):
    v.note("Hands off KEY4 and KEY5",
           "<p>The onboard KEY4 and KEY5 buttons sit on IO23 and IO18, which now carry the guitar bus. "
           "Pressing either one stalls the pads until you let go.</p>")


def note_output_check(v):
    v.note("Check the output before the amp",
           "<p>Multimeter on DC volts across the ¼″ jack's T and S lugs, pedal on and idle: expect about 0 V. "
           "It's line level, so start with the pot low and use the amp's line input or FX return if it has one.</p>")
