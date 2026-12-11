"""What the guitar units share: the cable's landing on the breadboard, the cable, the ¼″ output and notes.

The guitar talks to the pedal over IO23 and IO18, the two pins the tact-switch
pads used to occupy. Their jumpers in a18 and a23 stay put; the cable lands in
the same rows from the other side. The I²C units run their bus on both; the
child ESP32 sends serial on IO23 and leaves IO18 spare.

Each unit draws its own module. The cable lands on whichever of its pins carry
power, ground and the two signals; the modules put VCC and GND in different orders.
"""

from typing import NamedTuple, Optional

import parts
from geometry import Y, exit_right, gap, hole, into, lane, main_pin, xr
from svg import COLORS as C

STAGES = [("all", "Everything", None), ("base", "Board links", C["blue"]), ("s1", "1 · OLED", C["s1"]),
          ("s2", "2 · Pot", C["s2"]), ("s3", "3 · Guitar link", C["s3"]), ("s4", "4 · LED", C["s4"]),
          ("s5", "5 · Footswitches", C["s5"]), ("g", "Guitar unit", C["g"]), ("out", "¼″ out", C["out"])]

class Line(NamedTuple):
    """How a guitar unit uses one of the cable's two signal conductors."""
    name: str                # in the checklist: "SDA", "Data", "Spare"
    use: str                 # what its IO jumper carries
    pullup: str              # why its pull-up is there
    signal: Optional[str]    # the firmware function on its GPIO, for the pin tests
    pin: Optional[str]       # the unit's pin it lands on; None leaves it taped off at the guitar end


# Row 18's conductor (IO23), then row 23's (IO18).
I2C = (Line("SDA", "Guitar bus data (SDA)", "Keeps SDA high over the long cable.", "guitar_sda", "SDA"),
       Line("SCL", "Guitar bus clock (SCL)", "Keeps SCL high over the long cable.", "guitar_scl", "SCL"))
I2C_NOTE = ("First take out the three tact switches and the jumpers in a13, j13, j18 and j23. "
            "Leave a18 and a23 where they are: they now carry the guitar bus.")


def _label(name):
    return name if name.isupper() else name.lower()


def _power(v, pins, vcc, unit):
    """Cable 3V3 and GND, from the module's top two header pins to the bottom rails.

    Whichever is higher takes the inner riser and the far rail column, so the two never cross.
    """
    kinds = {"gnd": (C["blue"], "bb", f"Cable GND: {unit} GND → bottom blue rail."),
             "vcc": (C["red"], "rb", f"Cable 3V3: {unit} {vcc} → bottom red rail.")}
    top, second = sorted(kinds, key=lambda k: pins[k])
    for kind, riser, run, col in [(top, 583, 735, 26), (second, 574, 725, 25)]:
        color, rail, info = kinds[kind]
        y = pins[kind]
        v.wire(f"c-{kind}", "s3", color,
               f"M598,{y} H{riser + 10} Q{riser},{y} {riser},{y - 10} V{run + 10} Q{riser},{run} {riser + 10},{run} "
               f"H{gap(col) - 10} Q{gap(col)},{run} {gap(col)},{run - 10} V{Y[rail]}",
               info, ends=[(gap(col), Y[rail])])


def add_guitar_link(v, module, vcc, pins, lines=I2C, unit="module", note=I2C_NOTE):
    """IO jumpers, pull-ups, and the cable with its four conductors.

    `module` is the guitar unit's part id, `vcc` its supply pin's label and `unit` what the checklist
    calls it. `lines` says what the conductors in rows 18 and 23 carry; row 18's must land on a pin.
    `pins` gives the y of the unit's "vcc", "gnd", "scl" and "sda" pins, top to bottom in that order,
    all at x 604: the cable arrives from their left. The power pins must be the top two. A spare row 23
    conductor needs no "scl".
    """
    row18, row23 = lines
    assert row18.pin, "the row 18 conductor must land on a pin"
    sda, scl = hole("e", 18), hole("e", 23)
    v.wire("b-sda", "s3", C["s3"], lane(main_pin("23"), 300, xr(18), into(xr(18), hole("a", 18)), exit_right(main_pin("23"))),
           f"a18 → IO23 on the main header. {row18.use}. This was pad 2's jumper.",
           ends=[hole("a", 18)], pin=main_pin("23"), signal=row18.signal)
    v.wire("b-scl", "s3", C["s3b"], lane(main_pin("18"), 288, xr(23), into(xr(23), hole("a", 23)), exit_right(main_pin("18"))),
           f"a23 → IO18 on the main header. {row23.use}. This was pad 3's jumper.",
           ends=[hole("a", 23)], pin=main_pin("18"), signal=row23.signal)
    v.part("pu-sda", "s3", f"2 kΩ pull-up from b18 to the top red rail. {row18.pullup}", *parts.pullup(18))
    v.part("pu-scl", "s3", f"2 kΩ pull-up from b23 to the top red rail. {row23.pullup}", *parts.pullup(23))

    _power(v, pins, vcc, unit)
    if row23.pin:
        scl_y = pins["scl"]
        v.wire("c-scl", "s3", C["s3b"],
               f"M598,{scl_y} H575 Q565,{scl_y} 565,{scl_y - 10} V730 C565,720 {scl[0]},722 {scl[0]},712 V{scl[1]}",
               f"Cable {row23.name}: {unit} {row23.pin} → e23, the same row as the IO18 jumper.", ends=[scl])
        row23_end = f"<b>{row23.pin}</b> on the {unit}"
    else:
        # Ends inside the jacket: cut short and taped off at the guitar end.
        v.wire("c-scl", "s3", C["s3b"], f"M565,792 V730 C565,720 {scl[0]},722 {scl[0]},712 V{scl[1]}",
               f"Cable {_label(row23.name)} wire: e23 → nothing. Tape it off at the guitar end.", ends=[scl])
        row23_end = "nothing at the guitar end · tape it off"
    sda_y = pins["sda"]
    v.wire("c-sda", "s3", C["s3"],
           f"M598,{sda_y} H566 Q556,{sda_y} 556,{sda_y - 10} V755 Q556,745 546,745 H{sda[0] + 10} "
           f"Q{sda[0]},745 {sda[0]},735 V{sda[1]}",
           f"Cable {row18.name}: {unit} {row18.pin} → e18, the same row as the IO23 jumper.", ends=[sda])
    spare = '' if row23.pin else '<text x="540" y="808" class="t-sub" text-anchor="end">one wire spare</text>'
    v.part("cable", "s3", f"The 4-wire cable between guitar and pedal: {_label(row18.name)}, {_label(row23.name)}, 3V3 and GND.",
           parts.cable_jacket(548, 591, 764, 800)
           + '<text x="540" y="778" class="t-sub" text-anchor="end">4-wire cable</text>'
           + '<text x="540" y="793" class="t-sub" text-anchor="end">up to ~3 m</text>' + spare, top=True)

    v.section("s3", "Stage 3 · Guitar link", note, [
        (f"{row18.name} jumper (was pad 2's)", "a18", "<b>IO23</b> · main header", ["b-sda"]),
        (f"{row23.name} jumper (was pad 3's)", "a23", "<b>IO18</b> · main header", ["b-scl"]),
        (f"{row18.name} pull-up, 2 kΩ", "b18", "<b>top red rail</b>", ["pu-sda"]),
        (f"{row23.name} pull-up, 2 kΩ", "b23", "<b>top red rail</b>", ["pu-scl"]),
        (f"Cable {_label(row18.name)}", "e18", f"<b>{row18.pin}</b> on the {unit}", ["c-sda", module]),
        (f"Cable {_label(row23.name)}", "e23", row23_end, ["c-scl", module] if row23.pin else ["c-scl"]),
        ("Cable 3V3", "bottom red rail", f"<b>{vcc}</b> on the {unit}", ["c-vcc", module]),
        ("Cable GND", "bottom blue rail", f"<b>GND</b> on the {unit}", ["c-gnd", module]),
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
