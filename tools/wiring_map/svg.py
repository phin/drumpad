"""SVG primitives and the Version container that collects one drawing."""

from html import escape

from geometry import gpio

COLORS = {
    "red": "#d63b33",      # 3V3
    "blue": "#2c66cc",     # GND
    "s1": "#d9a300",       # OLED
    "s2": "#e2680f",       # pot
    "s3": "#8146d3",       # pads / guitar bus data
    "s3b": "#b07ce8",      # guitar bus clock
    "s4": "#d23a86",       # LED
    "s5": "#14946a",       # footswitches
    "g": "#1a9bb0",        # guitar unit
    "out": "#8a939d",      # output jack
    "tip": "#f1eee6",      # audio left / tip conductor
    "braid": "#a3abb4",    # audio shield
}

METAL = dict(fill="#c9d0d7", stroke="#7a838d")
LEAD = "#a7b0ba"


def attrs(**kw):
    return " ".join(f'{k.rstrip("_").replace("_", "-")}="{v}"' for k, v in kw.items())


def rect(x, y, w, h, **kw):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" {attrs(**kw)}/>'


def circle(cx, cy, r, **kw):
    return f'<circle cx="{cx}" cy="{cy}" r="{r}" {attrs(**kw)}/>'


def path(d, **kw):
    return f'<path d="{d}" {attrs(**kw)}/>'


def text(x, y, s, cls, anchor="middle", **kw):
    return f'<text x="{x}" y="{y}" class="{cls}" text-anchor="{anchor}" {attrs(**kw)}>{s}</text>'


def pin_head(x, y, color):
    return rect(x - 4, y - 4, 8, 8, rx=1.5, fill="#262b31", stroke=color, stroke_width=1.6)


def dot(x, y, color):
    """Where wires join."""
    return f'<circle cx="{x}" cy="{y}" r="3.6" fill="{color}" stroke="#16181b"/>'


def leg_end(x, y):
    return rect(x - 3.5, y - 3.5, 7, 7, rx=1, **METAL)


class Version:
    """One variant of the pedal: its drawing, checklist and notes."""

    def __init__(self, key, tab, title, blurb, width, height, stages, x0=0):
        self.key, self.tab, self.title, self.blurb = key, tab, title, blurb
        self.x0, self.width, self.height = x0, width, height  # viewBox; x0 < 0 adds room on the left
        self.stages = stages            # [(key, label, swatch colour or None)]
        self.info = {}
        self.sections = []              # (stage, title, note, rows)
        self.notes = []                 # (title, html)
        self.holes = {}                 # id → breadboard holes its ends or legs sit in
        self.header_pins = {}           # wire id → header pin it lands on
        self.pins = {}                  # function → GPIO, read off that header pin
        self._parts, self._wires, self._top = [], [], []

    def part(self, id_, stage, info, body, legs=(), top=False):
        self.info[id_] = info
        self.holes[id_] = list(legs)
        g = (f'<g class="part" data-stage="{stage}" data-id="{id_}" tabindex="0" '
             f'role="button" aria-label="{escape(info)}">{body}</g>')
        (self._top if top else self._parts).append(g)

    def wire(self, id_, stage, color, d, info, ends=(), pin=None, extra="", signal=None):
        """`signal` names the function this wire carries; its GPIO comes from `pin`."""
        self.info[id_] = info
        self.holes[id_] = list(ends)
        if signal:
            self.pins[signal] = gpio(pin)
        heads = "".join(pin_head(x, y, color) for x, y in ends)
        ring = ""
        if pin:
            self.header_pins[id_] = pin
            px, py = pin
            ring = rect(px - 13, py - 10, 26, 20, rx=4, fill="none", stroke=color,
                        stroke_width=2.4, class_="ring")
        self._wires.append(
            f'<g class="wire" data-stage="{stage}" data-id="{id_}" tabindex="0" role="button" '
            f'aria-label="{escape(info)}"><path class="hit" d="{d}"/><path class="case" d="{d}"/>'
            f'<path class="core" d="{d}" stroke="{color}"/>{extra}{heads}{ring}</g>')

    def section(self, stage, title, note, rows):
        """rows: (part, connects at, goes to, [ids to highlight])"""
        self.sections.append((stage, title, note, rows))

    def note(self, title, html):
        self.notes.append((title, html))

    def svg(self, *background):
        """Background layers first, then parts, wires, and parts that sit on wires."""
        return "\n".join([*background, *self._parts, *self._wires, *self._top])
