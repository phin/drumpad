"""Version 2: FSR pads on the guitar, read by a PCF8575, plus the ¼″ output jack.

The guitar talks to the pedal over its own I²C bus on IO23 (SDA) and IO18 (SCL),
the two pins the tact-switch pads used to occupy. Their jumpers in a18 and a23
stay put; the cable lands in the same rows from the other side.
"""

import common
import parts
from board import breadboard, esp32_board
from geometry import Y, exit_right, gap, hole, into, lane, main_pin, rail_bridge, xr
from parts import FSR_TOP, P0_Y, p0_pin
from svg import COLORS as C, Version

STAGES = [("all", "Everything", None), ("base", "Board links", C["blue"]), ("s1", "1 · OLED", C["s1"]),
          ("s2", "2 · Pot", C["s2"]), ("s3", "3 · Guitar link", C["s3"]), ("s4", "4 · LED", C["s4"]),
          ("s5", "5 · Footswitches", C["s5"]), ("g", "Guitar unit", C["g"]), ("out", "¼″ out", C["out"])]

FSRS = [(1, 610, "kick"), (2, 680, "snare"), (3, 750, "hat")]
BUS_Y = 1018                       # FSR ground leads join here


def add_guitar_link(v):
    sda, scl = hole("e", 18), hole("e", 23)
    v.wire("b-sda", "s3", C["s3"], lane(main_pin("23"), 300, xr(18), into(xr(18), hole("a", 18)), exit_right(main_pin("23"))),
           "a18 → IO23 on the main header. Guitar bus data (SDA). This was pad 2's jumper.",
           ends=[hole("a", 18)], pin=main_pin("23"), signal="guitar_sda")
    v.wire("b-scl", "s3", C["s3b"], lane(main_pin("18"), 288, xr(23), into(xr(23), hole("a", 23)), exit_right(main_pin("18"))),
           "a23 → IO18 on the main header. Guitar bus clock (SCL). This was pad 3's jumper.",
           ends=[hole("a", 23)], pin=main_pin("18"), signal="guitar_scl")
    v.part("pu-sda", "s3", "2.2 kΩ pull-up from b18 to the top red rail. Keeps SDA high over the long cable.", *parts.pullup(18))
    v.part("pu-scl", "s3", "2.2 kΩ pull-up from b23 to the top red rail. Keeps SCL high over the long cable.", *parts.pullup(23))
    v.wire("p-rbridge", "s3", C["red"], rail_bridge(28, Y["rt"], Y["rb"], 812),
           "Top red rail ↔ bottom red rail, so the cable can take 3V3 from the bottom one.",
           ends=[(gap(28), Y["rt"]), (gap(28), Y["rb"])])

    # cable conductors: module header (GND VCC SCL SDA, top to bottom) → breadboard
    v.wire("c-gnd", "s3", C["blue"],
           f"M598,816 H593 Q583,816 583,806 V745 Q583,735 593,735 H{gap(26) - 10} Q{gap(26)},735 {gap(26)},725 V{Y['bb']}",
           "Cable GND: module GND → bottom blue rail.", ends=[(gap(26), Y["bb"])])
    v.wire("c-vcc", "s3", C["red"],
           f"M598,834 H584 Q574,834 574,824 V735 Q574,725 584,725 H{gap(25) - 10} Q{gap(25)},725 {gap(25)},715 V{Y['rb']}",
           "Cable 3V3: module VCC → bottom red rail.", ends=[(gap(25), Y["rb"])])
    v.wire("c-scl", "s3", C["s3b"],
           f"M598,852 H575 Q565,852 565,842 V730 C565,720 {scl[0]},722 {scl[0]},712 V{scl[1]}",
           "Cable SCL: module SCL → e23, the same row as the IO18 jumper.", ends=[scl])
    v.wire("c-sda", "s3", C["s3"],
           f"M598,870 H566 Q556,870 556,860 V755 Q556,745 546,745 H{sda[0] + 10} Q{sda[0]},745 {sda[0]},735 V{sda[1]}",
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
                  ("Red rail bridge", "top red rail", "<b>bottom red rail</b>", ["p-rbridge"]),
                  ("Cable SDA", "e18", "<b>SDA</b> on the module", ["c-sda", "pcf"]),
                  ("Cable SCL", "e23", "<b>SCL</b> on the module", ["c-scl", "pcf"]),
                  ("Cable 3V3", "bottom red rail", "<b>VCC</b> on the module", ["c-vcc", "pcf"]),
                  ("Cable GND", "bottom blue rail", "<b>GND</b> on the module", ["c-gnd", "pcf"]),
              ])


def add_guitar_unit(v):
    v.part("pcf", "g", "PCF8575 on the guitar, address 0x20 with A0–A2 to GND. Pin order on your module may differ: go by the labels.",
           parts.pcf8575({"GND", "VCC", "SCL", "SDA"}, {"GND"}, {0, 1, 2})
           + '<text x="700" y="788" class="t-zone" text-anchor="middle">ON THE GUITAR</text>')
    drops = []
    for n, cx, name in FSRS:
        px, _ = p0_pin(n - 1)
        v.part(f"fsr{n}", "g", f"FSR {n} ({name}). Either lead to P0{n - 1}, the other to ground.", parts.fsr(cx, name))
        v.wire(f"fsr{n}-sig", "g", C["g"],
               f"M{cx - 4},{FSR_TOP} C{cx - 4},{FSR_TOP - 15} {px},{P0_Y + 21} {px},{P0_Y + 6}",
               f"FSR {n} ({name}) → P0{n - 1} on the PCF8575.")
        drops.append(f"M{cx + 4},{FSR_TOP} Q{cx + 22},{FSR_TOP} {cx + 22},{FSR_TOP + 12} V{BUS_Y}")
    first = FSRS[0][1] + 22
    bus = f"M{first},{BUS_Y} H836 Q846,{BUS_Y} 846,{BUS_Y - 10} V826 Q846,816 836,816 H802"
    dots = "".join(f'<circle cx="{cx + 22}" cy="{BUS_Y}" r="3.6" fill="{C["blue"]}" stroke="#16181b"/>' for _, cx, _ in FSRS[1:])
    v.wire("fsr-gnd", "g", C["blue"], " ".join(drops + [bus]),
           "The three FSR ground leads, joined and run to GND on the module's far header.", extra=dots)

    v.section("g", "Guitar unit",
              "FSRs have no polarity. Don't solder to an FSR's tail: heat melts it. Solder to a connector the tail plugs into.", [
                  *[(f"FSR {n} {name}", "one lead", f"<b>P0{n - 1}</b> on the PCF8575", [f"fsr{n}", f"fsr{n}-sig", "pcf"])
                    for n, _, name in FSRS],
                  ("FSR other leads", "all three, joined", "<b>GND</b> on the module", ["fsr-gnd", "pcf"]),
                  ("Address pins A0 A1 A2", "on the module", "<b>GND</b> · address 0x20", ["pcf"]),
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


def build():
    v = Version("guitar", "Guitar unit · FSRs", "FSR pads on the guitar",
                "Three FSR pads on the guitar, read by a PCF8575 and joined to the pedal by a 4-wire cable, "
                "plus the ¼″ output jack. The PCF8575 reads a pad as pressed or not, so there's no velocity.",
                980, 1045, STAGES, x0=-80)
    common.add_power(v)
    common.add_oled(v)
    common.add_pot(v)
    add_guitar_link(v)
    common.add_led(v)
    common.add_footswitches(v, 230, 360)
    add_guitar_unit(v)
    add_output(v)

    common.note_dip(v)
    v.note("Cable in, power off",
           "<p>Plug and unplug the guitar cable only while the pedal is unpowered. A connector slides across its "
           "neighbouring contacts on the way in, which shorts 3V3 to ground for a moment.</p>")
    v.note("Hands off KEY4 and KEY5",
           "<p>The onboard KEY4 and KEY5 buttons sit on IO23 and IO18, which now carry the guitar bus. "
           "Pressing either one stalls the pads until you let go.</p>")
    v.note("Pads are on or off",
           "<p>A pad fires once it's pressed past a threshold, about a firm finger tap. If one fires too easily, "
           "a 10k–47k resistor from its P pin to VCC makes it need a firmer hit.</p>"
           "<p>Velocity needs an ADS1015 alongside the PCF8575 later.</p>")
    v.note("Switches open at rest",
           "<p>Meter on continuity, nothing pressed: <code>i12</code> and <code>i16</code> against the bottom blue rail "
           "should be silent. An unpressed FSR reads open too; on the resistance setting a press shows a few kΩ.</p>")
    common.note_footswitch_lugs(v)
    common.note_led(v)
    v.note("Rails joined",
           "<p>Top blue against bottom blue should beep, and so should top red against bottom red. Never join red to blue.</p>")
    v.note("Check the output before the amp",
           "<p>Multimeter on DC volts across the ¼″ jack's T and S lugs, pedal on and idle: expect about 0 V. "
           "It's line level, so start with the pot low and use the amp's line input or FX return if it has one.</p>")
    v.note("Which firmware",
           "<p>This is the default build: <code>pio run -t upload</code>. At boot the serial log says whether the "
           "PCF8575 answered at 0x20; unplugging or replugging the guitar is logged too. For the button "
           "breadboard, flash <code>pio run -e buttons -t upload</code> instead.</p>")
    common.note_flash(v)

    svg = v.svg(esp32_board(set(v.header_pins.values())), breadboard())
    return v, svg
