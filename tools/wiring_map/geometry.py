"""Coordinates for the wiring map, and the path helpers every wire uses.

The breadboard is drawn with rows 1–30 running left to right and columns a–j
top to bottom, so the a–e half faces the ESP32 board drawn above it. All values
are SVG user units.
"""

P = 22          # hole pitch
X1 = 76         # x of row 1
BB0 = 340       # breadboard top edge

Y = {
    "bt": BB0 + 17, "rt": BB0 + 35,                    # top rails from the edge in: blue −, red +
    "a": BB0 + 72, "b": BB0 + 94, "c": BB0 + 116, "d": BB0 + 138, "e": BB0 + 160,
    "f": BB0 + 208, "g": BB0 + 230, "h": BB0 + 252, "i": BB0 + 274, "j": BB0 + 296,
    "bb": BB0 + 333, "rb": BB0 + 351,                  # bottom rails: blue −, red +
}


def xr(row):
    return X1 + (row - 1) * P


def gap(k):
    """x of the gap left of row k+1. Rail holes and rising jumpers sit here."""
    return X1 - P // 2 + k * P


def hole(col, row):
    return (xr(row), Y[col])


def rail_hole(k):
    """Rail holes come in groups of five; every sixth gap has none."""
    return k % 6 != 3


# ESP32 board headers, as printed on the board.
MAIN_TOP = ["GND", "0", "RST", "TXD", "RXD", "3V3", "3V3"]
MAIN_BOTTOM = ["21", "22", "19", "23", "18", "5", "GND"]
JTAG = ["15", "13", "12", "14"]
PIN_PITCH = 24
MAIN_X0, MAIN_TOP_Y, MAIN_BOTTOM_Y = 300, 174, 198
JTAG_X0 = 560


def main_pin(label):
    return (MAIN_X0 + PIN_PITCH * MAIN_BOTTOM.index(label), MAIN_BOTTOM_Y)


def jtag_pin(label):
    return (JTAG_X0 + PIN_PITCH * JTAG.index(label), MAIN_BOTTOM_Y)


V3_PIN = (MAIN_X0 + PIN_PITCH * 6, MAIN_TOP_Y)    # the 3V3 pin that is wired

HEADER_PINS = {
    **{(MAIN_X0 + PIN_PITCH * i, MAIN_TOP_Y): label for i, label in enumerate(MAIN_TOP)},
    **{main_pin(label): label for label in MAIN_BOTTOM},
    **{jtag_pin(label): label for label in JTAG},
}


def gpio(pin):
    """GPIO number of the header pin drawn at `pin`, read off its printed label."""
    label = HEADER_PINS.get(pin, "")
    if not label.isdigit():
        raise ValueError(f"no GPIO header pin at {pin}")
    return int(label)


# ---------------------------------------------------------------- paths

def lane(pin, lane_y, riser_x, tail):
    """Header pin → down to its lane → across → down the riser, then `tail`."""
    px, py = pin
    r = 10
    s = 1 if riser_x > px else -1
    return (f"M{px},{py + 10} V{lane_y - r} Q{px},{lane_y} {px + s * r},{lane_y} "
            f"H{riser_x - s * r} Q{riser_x},{lane_y} {riser_x},{lane_y + r} {tail}")


def jog(pin, jog_y, riser_x, tail):
    """Header pin → small S-bend onto a riser a few px away, then `tail`."""
    px, py = pin
    return f"M{px},{py + 10} V{jog_y - 8} C{px},{jog_y} {riser_x},{jog_y} {riser_x},{jog_y + 8} {tail}"


def into(riser_x, target):
    """Finish a riser in `target`, hooking sideways when it rose in a gap."""
    hx, hy = target
    return f"V{hy}" if hx == riser_x else f"V{hy - 10} Q{riser_x},{hy} {hx},{hy}"


def up(start, rail_x, rail_y):
    """Short jumper from a hole up to a top-rail hole in the neighbouring gap."""
    hx, hy = start
    return f"M{hx},{hy} Q{rail_x},{hy} {rail_x},{hy - 10} V{rail_y}"


def down(start, rail_x, rail_y):
    """Short jumper from a hole down to a bottom-rail hole in the neighbouring gap."""
    hx, hy = start
    return f"M{hx},{hy} Q{rail_x},{hy} {rail_x},{hy + 10} V{rail_y}"


def lead(lug, riser_x, tail):
    """A lead soldered to a lug below the breadboard, rising to `riser_x`."""
    lx, ly = lug
    return f"M{lx},{ly} C{lx},{ly - 26} {riser_x},{ly - 18} {riser_x},{ly - 44} {tail}"


def rail_bridge(k, top_y, bottom_y, reach):
    """Jumper looping round the right-hand end from a top rail to a bottom rail."""
    x = gap(k)
    return f"M{x},{top_y} C{reach},{top_y} {reach},{bottom_y} {x},{bottom_y}"
