"""Drawings of the components. Each function returns the SVG body of one part.

Parts that plug into the breadboard return `(body, legs)`, legs being the holes they occupy.
"""

import math

from geometry import Y, gap, hole, xr
from svg import LEAD, METAL, circle, leg_end, path, rect, text

BANDS = {"220": ["#c4302a", "#c4302a", "#7a4a22"], "2k": ["#c4302a", "#1d1f22", "#c4302a"],
         "1k": ["#7a4a22", "#1d1f22", "#c4302a"], "5k1": ["#2f8a45", "#7a4a22", "#c4302a"]}
VALUES = {"220": "220 Ω", "2k": "2 kΩ", "1k": "1 kΩ", "5k1": "5.1 kΩ"}
GOLD_BAND = "#c8a640"


def oled():
    """Pins in a1–a4; the module overhangs rows 1–5, so it's drawn see-through."""
    legs = [hole("a", r) for r in range(1, 5)]
    s = [rect(57, 400, 104, 306, rx=5, fill="#1f3550", fill_opacity=".14", stroke="#2c4a6e",
              stroke_width=1.5, stroke_dasharray="5 4"),
         rect(66, 444, 86, 246, rx=2, fill="#0b1522", fill_opacity=".12")]
    s += [rect(x - 4, y - 4, 8, 8, rx=1, fill="#d8b45a", stroke="#8a6d27") for x, y in legs]
    s.append('<text x="109" y="566" class="t-oled" text-anchor="middle" '
             'transform="rotate(-90 109 566)">OLED · sits over rows 1–5</text>')
    return "".join(s), legs


POT_C = (219, 270)   # knob centre, between the 3V3 riser and the IO13 riser


def pot():
    """Panel pot lifted above the board, its three legs in a8 a9 a10."""
    cx, cy = POT_C
    legs = [hole("a", r) for r in (8, 9, 10)]
    s = []
    for lx, (tx, ty) in zip((cx - 11, cx, cx + 11), legs):
        s += [path(f"M{lx},{cy + 20} C{lx},{cy + 54} {tx},{cy + 38} {tx},{cy + 78} V{ty}", fill="none",
                   stroke=LEAD, stroke_width=2.4, stroke_linecap="round"),
              leg_end(tx, ty), rect(lx - 3, cy + 14, 6, 9, rx=1, **METAL)]
    s += [circle(cx, cy, 19, fill="#2c3238", stroke="#596370", stroke_width=3, stroke_dasharray="2 2.2"),
          circle(cx, cy, 12, fill="#3a424b"),
          f'<line x1="{cx}" y1="{cy}" x2="{cx}" y2="{cy - 13}" stroke="#e8ecef" stroke-width="2.4" stroke-linecap="round"/>',
          text(cx - 16, cy + 30, "B10k", "t-val-mat", "end")]
    return "".join(s), legs


def tact_pad(n, row, name):
    """4-leg tact switch straddling the trench, legs in e/f of `row` and `row + 2`."""
    cx, cy = xr(row) + 22, (Y["e"] + Y["f"]) // 2
    legs = [hole(col, r) for r in (row, row + 2) for col in "ef"]
    s = [rect(x - 3, y - 4, 6, 8, rx=1, **METAL) for x, y in legs]
    s += [rect(cx - 20, cy - 20, 40, 40, rx=4, fill="#30363d", stroke="#1d2126"),
          circle(cx, cy, 11.5, fill="#4b545e", stroke="#1d2126"),
          text(cx, cy + 4, str(n), "t-cap"), text(cx, Y["f"] + 15, name, "t-padname")]
    return "".join(s), legs


def led():
    """LED lifted above the board: − leg (flat rim side) in a27, + leg in a28."""
    s = [path(f"M652,306 L{xr(27)},330 V{Y['a']}", fill="none", stroke=LEAD, stroke_width=2.2),
         path(f"M666,306 L{xr(28)},330 V{Y['a']}", fill="none", stroke=LEAD, stroke_width=2.2),
         path("M647,287.8 A14,14 0 1,1 647,302.2 Z", fill="#e2483f", stroke="#9e2a24", stroke_width=1.5),
         '<ellipse cx="664" cy="290" rx="4" ry="3" fill="#ffffff" fill-opacity=".45"/>',
         text(634, 318, "−", "t-led"), text(684, 318, "+", "t-led")]
    legs = [hole("a", r) for r in (27, 28)]
    s += [leg_end(x, y) for x, y in legs]
    return "".join(s), legs


def _bands(along, across, horizontal, value):
    """Colour bands on a resistor body that starts at `along` and is 12 wide from `across`."""
    out = []
    for i, c in enumerate(BANDS[value] + [GOLD_BAND]):
        o = along + 6 + i * 5 + (2 if i == 3 else 0)
        out.append(rect(o - 1.5, across, 3, 12, fill=c) if horizontal else rect(across, o - 1.5, 12, 3, fill=c))
    return out


def resistor_along_b(row_a, row_b, value):
    """Resistor lying in column b from `row_a` to `row_b`."""
    xa, y = hole("b", row_a)
    xb, _ = hole("b", row_b)
    mid = (xa + xb) / 2
    s = [path(f"M{xa},{y} H{xb}", stroke=LEAD, stroke_width=2.2),
         rect(mid - 13, y - 6, 26, 12, rx=5, fill="#e3cfa2", stroke="#a88d55")]
    s += _bands(mid - 13, y - 6, True, value)
    s.append(text(mid, y + 18, VALUES[value], "t-val"))  # under the body, between rows b and c
    legs = [(xa, y), (xb, y)]
    s += [leg_end(x, y) for x, y in legs]
    return "".join(s), legs


def pullup(row, value="2k"):
    """Resistor from b`row` up to the top red rail in the gap left of the row."""
    hx, hy = hole("b", row)
    rx = gap(row - 1)
    s = [path(f"M{hx},{hy} Q{rx},{hy} {rx},{hy - 10} V{Y['rt']}", fill="none", stroke=LEAD, stroke_width=2.2),
         rect(rx - 6, Y["rt"] + 6, 12, 26, rx=5, fill="#e3cfa2", stroke="#a88d55")]
    s += _bands(Y["rt"] + 6, rx - 6, False, value)
    s.append(text(hx + 10, hy + 18, VALUES[value], "t-val", "start"))  # beside the leg in row b
    legs = [(hx, hy), (rx, Y["rt"])]
    s += [leg_end(x, y) for x, y in legs]
    return "".join(s), legs


def pullup_below(row, value):
    """Resistor from j`row` down to the bottom red rail in the gap left of the row.
    Its body lies over the bottom blue rail, which it steps across without touching."""
    hx, hy = hole("j", row)
    rx = gap(row - 1)
    top = Y["bb"] - 17
    s = [path(f"M{hx},{hy} Q{rx},{hy} {rx},{hy + 10} V{Y['rb']}", fill="none", stroke=LEAD, stroke_width=2.2),
         rect(rx - 6, top, 12, 26, rx=5, fill="#e3cfa2", stroke="#a88d55")]
    s += _bands(top, rx - 6, False, value)
    s.append(text(rx - 4, Y["i"] + 18, VALUES[value], "t-val", "end"))  # between rows i and j, left of the leg
    legs = [(hx, hy), (rx, Y["rb"])]
    s += [leg_end(x, y) for x, y in legs]
    return "".join(s), legs


def footswitch(cx, cy, a_x, b_x, name, sub):
    """Stomp switch seen from the lug side, lugs A and B on top."""
    s = []
    for lx in (a_x, b_x):
        s += [rect(lx - 5, cy - 40, 10, 18, rx=2, **METAL),
              circle(lx, cy - 36, 3.2, fill="#b8bec5", stroke="#8a929b")]
    hexagon = " ".join(f"{cx + 27 * math.cos(math.radians(a)):.1f},{cy + 27 * math.sin(math.radians(a)):.1f}"
                       for a in range(0, 360, 60))
    s += [f'<polygon points="{hexagon}" fill="#aab2bb" stroke="#717a84" stroke-width="1.5"/>',
          circle(cx, cy, 17, fill="#3b424b", stroke="#22272d", stroke_width=1.5),
          circle(cx, cy, 9, fill="#555e68")]
    for lx, other, label in [(a_x, b_x, "A"), (b_x, a_x, "B")]:
        right = lx > other
        s.append(text(lx + (14 if right else -14), cy - 26, label, "t-lug", "start" if right else "end"))
    s += [text(cx, cy + 48, name, "t-lbl"), text(cx, cy + 64, sub, "t-sub")]
    return "".join(s)


# ---------------------------------------------------------------- guitar unit

PCF_LEFT = 604                                  # x of the cable-side header
PCF_RIGHT = 796                                 # x of the far header
PCF_HEADER = ["GND", "VCC", "SCL", "SDA", "INT"]
PCF_HEADER_Y = [816 + 18 * i for i in range(5)]
P0_Y = 910                                      # P00–P07 along the bottom edge


def pcf_pin(label, side="left"):
    return (PCF_LEFT if side == "left" else PCF_RIGHT, PCF_HEADER_Y[PCF_HEADER.index(label)])


def p0_pin(n):
    return (640 + 18 * n, P0_Y)


def pcf8575(used_left, used_right, used_p0):
    gold, idle = ("#d8b45a", "#20242a"), ("#33507a", "#a9bfdc")

    def pin(x, y, used):
        fill, _ = gold if used else idle
        return rect(x - 5, y - 5, 10, 10, rx=2, fill=fill)

    s = [rect(590, 796, 220, 124, rx=6, fill="#1f5aa6", stroke="#163f75", stroke_width=1.5)]
    for x, used, anchor, dx in [(PCF_LEFT, used_left, "start", 10), (PCF_RIGHT, used_right, "end", -10)]:
        for lbl, y in zip(PCF_HEADER, PCF_HEADER_Y):
            s += [pin(x, y, lbl in used), text(x + dx, y + 3, lbl, "t-mod", anchor)]
    for n in range(8):
        x, y = p0_pin(n)
        s += [pin(x, y, n in used_p0), pin(x, 806, False)]
        if n in used_p0:
            s.append(text(x, y - 11, f"P0{n}", "t-mod-s"))
    s += [text(722, 899, "P03–P07", "t-mod-s"), text(703, 823, "P10–P17", "t-mod-s"),
          rect(676, 836, 58, 30, rx=2, fill="#16181b"), text(705, 855, "PCF8575", "t-chip"),
          text(705, 882, "A0 A1 A2 → GND", "t-mod-s")]
    return "".join(s)


# The ADS1115 module: one 10-pin header down its left edge, in the order the
# Adafruit and generic boards print it. Wires leave most pins on both sides, so
# each label sits just above its pin, and the pitch is wide enough that a label
# is plainly nearer its own pin than the one above.
ADS_X = 604
ADS_HEADER = ["VDD", "GND", "SCL", "SDA", "ADDR", "ALRT", "A0", "A1", "A2", "A3"]
ADS_Y = [816 + 24 * i for i in range(len(ADS_HEADER))]
ADS_TOP, ADS_BOTTOM = 792, ADS_Y[-1] + 24
ADS_RIGHT = 760                                 # the board's right edge


def ads_pin(label):
    return (ADS_X, ADS_Y[ADS_HEADER.index(label)])


def ads1115(used):
    """Labels sit above each pin's line, so wires can leave a pin across the board."""
    gold, idle = "#d8b45a", "#33507a"
    s = [rect(590, ADS_TOP, ADS_RIGHT - 590, ADS_BOTTOM - ADS_TOP, rx=6, fill="#4b2f7a", stroke="#33205a", stroke_width=1.5)]
    for lbl, y in zip(ADS_HEADER, ADS_Y):
        s += [rect(ADS_X - 5, y - 5, 10, 10, rx=2, fill=gold if lbl in used else idle),
              text(ADS_X + 10, y - 6, lbl, "t-mod", "start")]
    s += [rect(680, 872, 64, 30, rx=2, fill="#16181b"), text(712, 891, "ADS1115", "t-chip"),
          text(712, 924, "ADDR → GND · 0x48", "t-mod-s")]
    return "".join(s)


# The classic ESP32 DevKit on the guitar, for the child unit: one header down its left edge with only the pins
# the unit uses. The cable lands on the top three from the left, the pads from below round the left edge, and
# wires to the pot leave across the board's face. USB is at the top: the GPIO run reads 27 → 32 from that end.
DEVKIT_X = 604
DEVKIT_TOP, DEVKIT_RIGHT = 792, 760


def devkit(header, bottom):
    """`header`: (label, y) per pin, top to bottom. Labels sit above their pins, clear of wires either side."""
    s = [rect(590, DEVKIT_TOP, DEVKIT_RIGHT - 590, bottom - DEVKIT_TOP, rx=6, fill="#22262b", stroke="#0f1215",
              stroke_width=1.5),
         rect(684, DEVKIT_TOP, 40, 13, rx=2, **METAL)]                 # micro-USB, at the top end
    for lbl, y in header:
        s += [rect(DEVKIT_X - 5, y - 5, 10, 10, rx=2, fill="#d8b45a"), text(DEVKIT_X + 10, y - 6, lbl, "t-mod", "start")]
    s += [text(704, 852, "ESP32 DevKit", "t-chip"),
          circle(668, 875, 3.2, fill="#3d7bff", stroke="#1d2126"), text(676, 878, "LED · IO2", "t-mod-s", "start"),
          rect(664, 922, 80, 70, rx=3, **METAL), text(704, 962, "ESP32", "t-can")]
    return "".join(s)


def pot_on_side(cx, cy, value):
    """Panel pot seen from the side, legs pointing left. Returns (body, leg ends top to bottom); the wiper is the middle."""
    ends = [(cx - 39, cy + dy) for dy in (-11, 0, 11)]
    s = []
    for ex, ey in ends:
        s += [path(f"M{cx - 20},{ey} H{ex}", fill="none", stroke=LEAD, stroke_width=2.4, stroke_linecap="round"),
              rect(cx - 25, ey - 3, 9, 6, rx=1, **METAL), leg_end(ex, ey)]
    s += [circle(cx, cy, 19, fill="#2c3238", stroke="#596370", stroke_width=3, stroke_dasharray="2 2.2"),
          circle(cx, cy, 12, fill="#3a424b"),
          f'<line x1="{cx}" y1="{cy}" x2="{cx}" y2="{cy - 13}" stroke="#e8ecef" stroke-width="2.4" stroke-linecap="round"/>',
          text(cx, cy - 28, value, "t-val-mat")]
    return "".join(s), ends


def resistor_inline(x0, x1, y, value):
    """Free-standing resistor with straight leads from x0 to x1, for parts off the breadboard."""
    mid = (x0 + x1) / 2
    s = [path(f"M{x0},{y} H{x1}", stroke=LEAD, stroke_width=2.2),
         rect(mid - 13, y - 6, 26, 12, rx=5, fill="#e3cfa2", stroke="#a88d55")]
    s += _bands(mid - 13, y - 6, True, value)
    return "".join(s)


FSR_TOP = 940                                   # y where the FSR's two leads leave its connector


def fsr(cx, name, top=FSR_TOP):
    s = [rect(cx - 3, top + 10, 6, 20, fill="#d9cfa9", stroke="#a99c6b"),
         rect(cx - 8, top, 16, 10, rx=1.5, fill="#16181b"),
         circle(cx, top + 47, 18, fill="#2a2f35", stroke="#c9b97a", stroke_width=2),
         circle(cx, top + 47, 11, fill="none", stroke="#59616b", stroke_width=1.2),
         text(cx, top + 50, name, "t-fsr")]
    return "".join(s)


def cable_jacket(x0, x1, y0, y1):
    return "".join([rect(x0, y0, x1 - x0, y1 - y0, rx=7, fill="#454c55", fill_opacity=".92", stroke="#2c3238"),
                    path(f"M{x0 + 4},{(y0 + y1) / 2 - 3} q5,-5 10,0 t10,0 t10,0 t10,0", fill="none",
                         stroke="#c9d0d7", stroke_width=1.6),
                    path(f"M{x0 + 4},{(y0 + y1) / 2 + 4} q5,-5 10,0 t10,0 t10,0 t10,0", fill="none",
                         stroke="#c9d0d7", stroke_width=1.6)])


# ---------------------------------------------------------------- output jack

def phones_plug():
    """3.5 mm TRS plug in the board's PHONES jack (left edge), cable leading off to the left."""
    return "".join([rect(98, 106, 20, 8, rx=2, fill="#c4cad1", stroke="#7a838d"),
                    rect(72, 101, 26, 18, rx=4, fill="#2a2f35", stroke="#121518"),
                    path("M72,110 H50 Q40,110 40,120 V140", fill="none", stroke="#2a2f35", stroke_width=9,
                         stroke_linecap="round"),
                    text(85, 94, "3.5 mm plug", "t-sub", "middle")])


JACK_C = (-10, 214)                             # centre of the ¼" jack, left of the board


def quarter_jack():
    cx, cy = JACK_C
    hexagon = " ".join(f"{cx + 24 * math.cos(math.radians(a + 30)):.1f},{cy + 24 * math.sin(math.radians(a + 30)):.1f}"
                       for a in range(0, 360, 60))
    s = [rect(cx - 17, 168, 12, 26, rx=2, **METAL), rect(cx + 5, 168, 12, 26, rx=2, **METAL),
         text(cx - 21, 186, "T", "t-lug", "end"), text(cx + 21, 186, "S", "t-lug", "start"),
         f'<polygon points="{hexagon}" fill="#aab2bb" stroke="#717a84" stroke-width="1.5"/>',
         circle(cx, cy, 14, fill="#3b424b", stroke="#22272d"), circle(cx, cy, 6, fill="#1d2126"),
         text(cx, cy + 44, "¼″ OUT", "t-lbl"), text(cx, cy + 60, "to the amp", "t-sub")]
    return "".join(s)
