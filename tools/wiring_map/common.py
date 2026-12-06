"""Wiring both versions share: power, OLED, pot, LED and footswitches, plus shared notes."""

import parts
from geometry import (GND_PIN, V3_PIN, Y, exit_left, exit_right, gap, hole, into, jog, jtag_pin, lane, lead,
                      main_pin, rail_bridge, up)
from svg import COLORS as C

FS_Y = 800                       # footswitch body centre


def add_power(v):
    v.wire("p-3v3", "base", C["red"], lane(V3_PIN, 220, gap(5), f"V{Y['rt']}"),
           "3V3 pin (main header, front row, left end as drawn) → top red rail. Powers everything.",
           ends=[(gap(5), Y["rt"])], pin=V3_PIN)
    v.wire("p-gnd", "base", C["blue"], jog(GND_PIN, 320, gap(14), f"V{Y['bt']}"),
           "GND pin (main header, front row, right end as drawn) → top blue rail.",
           ends=[(gap(14), Y["bt"])], pin=GND_PIN)
    v.wire("p-bridge", "base", C["blue"], rail_bridge(29, Y["bt"], Y["bb"], 792),
           "Top blue rail ↔ bottom blue rail. Everything on the lower half grounds on the bottom one.",
           ends=[(gap(29), Y["bt"]), (gap(29), Y["bb"])])
    v.wire("p-rbridge", "base", C["red"], rail_bridge(28, Y["rt"], Y["rb"], 812),
           "Top red rail ↔ bottom red rail. Anything on the lower half that needs 3V3 takes it from the bottom one.",
           ends=[(gap(28), Y["rt"]), (gap(28), Y["rb"])])
    v.section("base", "Board links", "Power and ground from the ESP32 board, plus the jumpers that join the top rails to the bottom ones.", [
        ("3V3", "main header, front row, left end", "<b>top red rail</b>", ["p-3v3"]),
        ("GND", "main header, front row, right end", "<b>top blue rail</b>", ["p-gnd"]),
        ("Blue rail bridge", "top blue rail", "<b>bottom blue rail</b>", ["p-bridge"]),
        ("Red rail bridge", "top red rail", "<b>bottom red rail</b>", ["p-rbridge"]),
    ])


def add_oled(v):
    v.part("oled", "s1", "OLED module, pins in a1–a4. Drawn see-through: it sits over rows 1–5.", *parts.oled())
    v.wire("o-gnd", "s1", C["blue"], up(hole("b", 1), gap(0), Y["bt"]),
           "b1 → top blue rail. Grounds the OLED's GND pin in a1.", ends=[hole("b", 1), (gap(0), Y["bt"])])
    v.wire("o-vcc", "s1", C["red"], up(hole("b", 2), gap(1), Y["rt"]),
           "b2 → top red rail. Powers the OLED's 3V3/VCC pin in a2.", ends=[hole("b", 2), (gap(1), Y["rt"])])
    v.wire("o-scl", "s1", C["s1"], lane(main_pin("5"), 228, gap(2), into(gap(2), hole("b", 3)), exit_left(main_pin("5"))),
           "b3 → IO5 on the main header. OLED clock (SCL/SCK) from a3.", ends=[hole("b", 3)], pin=main_pin("5"),
           signal="oled_scl")
    v.wire("o-sda", "s1", C["s1"], lane(main_pin("22"), 240, gap(4), into(gap(4), hole("b", 4)), exit_right(main_pin("22"))),
           "b4 → IO22 on the main header. OLED data (SDA) from a4.", ends=[hole("b", 4)], pin=main_pin("22"),
           signal="oled_sda")
    v.section("s1", "Stage 1 · OLED", "Module pins in column a. If its silkscreen reads 3V3 GND SCL SDA instead, swap where b1 and b2 go.", [
        ("OLED GND", "a1 · jumper b1", "<b>top blue rail</b>", ["oled", "o-gnd"]),
        ("OLED 3V3 / VCC", "a2 · jumper b2", "<b>top red rail</b>", ["oled", "o-vcc"]),
        ("OLED SCL", "a3 · jumper b3", "<b>IO5</b> · main header", ["oled", "o-scl"]),
        ("OLED SDA", "a4 · jumper b4", "<b>IO22</b> · main header", ["oled", "o-sda"]),
    ])


def add_pot(v):
    v.part("pot", "s2", "Volume pot, B10k (10 kΩ, linear taper). Its three legs go in a8, a9 (middle leg) and a10.", *parts.pot())
    v.wire("k-top", "s2", C["red"], up(hole("b", 8), gap(7), Y["rt"]),
           "b8 → top red rail. One outer leg of the pot to 3V3.", ends=[hole("b", 8), (gap(7), Y["rt"])])
    v.wire("k-wiper", "s2", C["s2"], lane(jtag_pin("MTCK"), 252, gap(9), into(gap(9), hole("b", 9))),
           "b9 → IO13, the JTAG pin printed MTCK. The pot's middle leg (wiper).", ends=[hole("b", 9)], pin=jtag_pin("MTCK"),
           signal="pot")
    v.wire("k-bot", "s2", C["blue"], up(hole("b", 10), gap(10), Y["bt"]),
           "b10 → top blue rail. The other outer leg of the pot to GND.", ends=[hole("b", 10), (gap(10), Y["bt"])])
    v.section("s2", "Stage 2 · Pot", "A B10k pot: 10 kΩ, linear taper. Needs DIP switch 4 ON. The middle leg is the one that matters; swapping the outer two only flips the knob's direction.", [
        ("B10k pot, outer leg", "a8 · jumper b8", "<b>top red rail</b>", ["pot", "k-top"]),
        ("B10k pot, middle leg", "a9 · jumper b9", "<b>IO13</b> · JTAG MTCK", ["pot", "k-wiper"]),
        ("B10k pot, other outer leg", "a10 · jumper b10", "<b>top blue rail</b>", ["pot", "k-bot"]),
    ])


def add_led(v):
    v.part("led", "s4", "Status LED. − leg (short, flat rim) in a27, + leg (long) in a28.", *parts.led())
    v.part("res", "s4", "220 Ω resistor from b28 to b30. Joins the LED's + row to row 30.",
           *parts.resistor_along_b(28, 30, "220"))
    v.wire("l-gnd", "s4", C["blue"], up(hole("b", 27), gap(26), Y["bt"]),
           "b27 → top blue rail. The LED's − side to ground.", ends=[hole("b", 27), (gap(26), Y["bt"])])
    v.wire("l-sig", "s4", C["s4"], lane(jtag_pin("MTDI"), 228, gap(30), into(gap(30), hole("c", 30))),
           "c30 → IO12, the JTAG pin printed MTDI. Drives the LED through the resistor.", ends=[hole("c", 30)], pin=jtag_pin("MTDI"),
           signal="led")
    v.section("s4", "Stage 4 · LED", "Nothing but this LED ever goes on IO12.", [
        ("LED − leg (short, flat rim)", "a27 · jumper b27", "<b>top blue rail</b>", ["led", "l-gnd"]),
        ("LED + leg (long)", "a28", "row 28 → the resistor", ["led", "res"]),
        ("220 Ω resistor", "b28 → b30", "joins row 28 to row 30", ["res"]),
        ("LED signal", "jumper c30", "<b>IO12</b> · JTAG MTDI", ["l-sig", "res"]),
    ])


def add_footswitches(v, fs1_x, fs2_x):
    """Bodies are drawn at fs1_x / fs2_x; their leads always land in rows 10–17."""
    lug_y = FS_Y - 38
    for n, cx, a_x, b_x, sub, info in [
        (1, fs1_x, fs1_x + 10, fs1_x - 10, "REC/PLAY · hold UNDO", "FS1: REC/PLAY on tap, UNDO on a 600 ms hold."),
        (2, fs2_x, fs2_x - 10, fs2_x + 10, "STOP · hold CLEAR", "FS2: STOP on tap, CLEAR on a 600 ms hold."),
    ]:
        v.part(f"fs{n}", "s5", info, parts.footswitch(cx, FS_Y, a_x, b_x, f"FS{n}", sub))

    g12, g16 = hole("g", 12), hole("g", 16)
    v.wire("f1-a", "s5", C["s5"], lead((fs1_x + 10, lug_y), gap(12), f"V{g12[1] + 10} Q{gap(12)},{g12[1]} {g12[0]},{g12[1]}"),
           "FS1 lug A → g12. Its jumper in h12 carries it to IO21.", ends=[g12])
    v.wire("f1-jump", "s5", C["s5"], lane(main_pin("21"), 264, gap(11), into(gap(11), hole("h", 12)), exit_right(main_pin("21"))),
           "h12 → IO21, the right end of the main header's back row as drawn. FS1 signal.", ends=[hole("h", 12)], pin=main_pin("21"),
           signal="fs_primary")
    v.wire("f1-b", "s5", C["blue"], lead((fs1_x - 10, lug_y), gap(10), f"V{Y['bb']}"),
           "FS1 lug B → bottom blue rail (ground).", ends=[(gap(10), Y["bb"])])
    v.part("pu-fs1", "s5", "1 kΩ pull-up from j12 to the bottom red rail, stepping over the blue rail. IO21 also enables "
           "the board's speaker amp, and that circuit's pull-down to ground (R46, R51) beats the ESP32's weak internal "
           "pull-up, so without this FS1 reads pressed at rest.", *parts.pullup_below(12, "1k"))
    v.wire("f2-a", "s5", C["s5"], lead((fs2_x - 10, lug_y), gap(15), f"V{g16[1] + 10} Q{gap(15)},{g16[1]} {g16[0]},{g16[1]}"),
           "FS2 lug A → g16. Its jumper in h16 carries it to IO14.", ends=[g16])
    v.wire("f2-jump", "s5", C["s5"], lane(jtag_pin("MTMS"), 276, gap(16), into(gap(16), hole("h", 16))),
           "h16 → IO14, the JTAG pin printed MTMS. FS2 signal.", ends=[hole("h", 16)], pin=jtag_pin("MTMS"),
           signal="fs_stop")
    v.wire("f2-b", "s5", C["blue"], lead((fs2_x + 10, lug_y), gap(17), f"V{Y['bb']}"),
           "FS2 lug B → bottom blue rail (ground).", ends=[(gap(17), Y["bb"])])
    v.section("s5", "Stage 5 · Footswitches",
              "Lugs have no polarity. Lug B goes straight into the rail, so the doc's rows 14 and 18 aren't needed. "
              "FS1 needs the 1 kΩ pull-up: the board pulls IO21 low through the speaker amp's enable.", [
        ("FS1 lug A", "lead into g12 · jumper h12", "<b>IO21</b> · main header", ["fs1", "f1-a", "f1-jump"]),
        ("FS1 lug B", "lead", "<b>bottom blue rail</b>", ["fs1", "f1-b"]),
        ("FS1 pull-up, 1 kΩ", "j12", "<b>bottom red rail</b>", ["pu-fs1"]),
        ("FS2 lug A", "lead into g16 · jumper h16", "<b>IO14</b> · JTAG MTMS", ["fs2", "f2-a", "f2-jump"]),
        ("FS2 lug B", "lead", "<b>bottom blue rail</b>", ["fs2", "f2-b"]),
    ])


# ---------------------------------------------------------------- notes

FS_INSET = f'''<svg viewBox="0 0 300 150" role="img" aria-label="Footswitch lugs: on a 2-lug switch use both; on a 9-lug switch use the middle lug of one column plus the end lug of that column that is silent at rest.">
  <g transform="translate(70 62)">
    <circle r="34" fill="#3b424b"/><circle r="22" fill="#555e68"/>
    <rect x="-14" y="-12" width="10" height="24" rx="2" fill="{C['s5']}"/><rect x="4" y="-12" width="10" height="24" rx="2" fill="{C['blue']}"/>
    <text x="-9" y="30" class="t-inset-s" text-anchor="middle">A</text><text x="9" y="30" class="t-inset-s" text-anchor="middle">B</text>
  </g>
  <text x="70" y="124" class="t-inset" text-anchor="middle">2 lugs</text>
  <text x="70" y="140" class="t-inset-s" text-anchor="middle">either way round</text>
  <g transform="translate(220 62)">
    <circle r="40" fill="#3b424b"/>
    {"".join(f'<rect x="{-26 + c * 20}" y="{-32 + r * 20}" width="12" height="12" rx="2" fill="{C["s5"] if (c, r) == (0, 1) else C["blue"] if (c, r) == (0, 0) else "#7d8792"}"/>' for c in range(3) for r in range(3))}
    <text x="-20" y="-40" class="t-inset-s" text-anchor="middle">B?</text>
    <text x="-46" y="5" class="t-inset-s" text-anchor="end">A</text>
  </g>
  <text x="220" y="124" class="t-inset" text-anchor="middle">9 lugs (3PDT)</text>
  <text x="220" y="140" class="t-inset-s" text-anchor="middle">one column only</text>
</svg>'''

LED_INSET = '''<svg viewBox="0 0 300 150" role="img" aria-label="LED legs: the long leg is plus and goes in a28; the short leg, on the flat side of the rim, is minus and goes in a27.">
  <path d="M128,70 V44 A22,22 0 0,1 172,44 V70 Z" fill="#e2483f" stroke="#9e2a24" stroke-width="1.5"/>
  <rect x="122" y="68" width="56" height="7" rx="2" fill="#c9372f"/>
  <line x1="124" y1="66" x2="124" y2="76" stroke="#f6d3cf" stroke-width="3"/>
  <line x1="141" y1="75" x2="141" y2="116" stroke="#a7b0ba" stroke-width="3"/>
  <line x1="159" y1="75" x2="159" y2="136" stroke="#a7b0ba" stroke-width="3"/>
  <text x="112" y="104" class="t-inset" text-anchor="end">− short leg</text>
  <text x="112" y="120" class="t-inset-s" text-anchor="end">flat rim side · a27</text>
  <text x="188" y="122" class="t-inset" text-anchor="start">+ long leg</text>
  <text x="188" y="138" class="t-inset-s" text-anchor="start">toward resistor · a28</text>
</svg>'''


def note_dip(v):
    v.note("DIP switches", "<p><b>1, 2, 3 OFF · 4, 5 ON.</b> Go by the numbers printed on the block, not by which end looks like the start.</p>")


def note_footswitch_lugs(v):
    v.note("Which footswitch lugs", FS_INSET + "<p>On a 9-lug switch, lug A is the middle lug of one column. "
           "Lug B is whichever end lug of that same column stays silent until pressed. Leave the other six empty.</p>")


def note_led(v):
    v.note("LED the right way round", LED_INSET + "<p>To be sure: meter on the diode symbol, LED out of the board. "
           "The way round that shows a number (about 1.6–2.0 for red) has the red probe on +.</p>")


def note_rails(v):
    v.note("Rails joined",
           "<p>Top blue against bottom blue should beep, and so should top red against bottom red. "
           "Only join blue to blue and red to red, never red to blue.</p>")


def note_flash(v):
    v.note("To flash", "<p>A micro-USB <em>data</em> cable into the port marked UART, with a USB-A to USB-C adapter on the Mac end. "
           "If the board lights up but <code>ls /dev/cu.usbserial*</code> lists nothing, the cable only charges.</p>")
