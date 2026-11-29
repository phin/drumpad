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


# ESP32 board headers. The board is drawn turned 180° from how it reads — power
# on the right, PHONES on the left — so both headers face the breadboard. Seen
# this way each header reads backwards, and the main header's GPIO row sits
# behind its power row.
MAIN_GPIO = ["GND", "5", "18", "23", "19", "22", "21"]       # back row, left to right as drawn
MAIN_POWER = ["3V3", "3V3", "RXD", "TXD", "RST", "0", "GND"]  # front row, nearest the breadboard
# The JTAG header is printed with signal names rather than GPIO numbers.
JTAG = ["MTMS", "MTDI", "MTCK", "MTDO"]                       # left to right as drawn
JTAG_GPIO = {"MTMS": 14, "MTDI": 12, "MTCK": 13, "MTDO": 15}
PIN_PITCH = 26
PIN_SIZE = 16
MAIN_X0, MAIN_GPIO_Y, MAIN_POWER_Y = 210, 172, 198
JTAG_X0, JTAG_Y = 560, 198


def main_pin(label):
    """A pin on the main header's GPIO (back) row."""
    return (MAIN_X0 + PIN_PITCH * MAIN_GPIO.index(label), MAIN_GPIO_Y)


def jtag_pin(name):
    """A JTAG pin by its printed name, e.g. "MTCK" for IO13."""
    return (JTAG_X0 + PIN_PITCH * JTAG.index(name), JTAG_Y)


def exit_left(pin):
    """x of the gap between front-row pins just left of a back-row pin."""
    return pin[0] - PIN_PITCH // 2


def exit_right(pin):
    return pin[0] + PIN_PITCH // 2


V3_PIN = (MAIN_X0, MAIN_POWER_Y)                     # the 3V3 pin that is wired
GND_PIN = (MAIN_X0 + PIN_PITCH * 6, MAIN_POWER_Y)    # the GND pin that is wired

HEADER_PINS = {
    **{main_pin(label): label for label in MAIN_GPIO},
    **{(MAIN_X0 + PIN_PITCH * i, MAIN_POWER_Y): label for i, label in enumerate(MAIN_POWER)},
    **{jtag_pin(label): label for label in JTAG},
}


def gpio(pin):
    """GPIO number of the header pin drawn at `pin`, read off its printed label."""
    label = HEADER_PINS.get(pin, "")
    if label in JTAG_GPIO:
        return JTAG_GPIO[label]
    if not label.isdigit():
        raise ValueError(f"no GPIO header pin at {pin}")
    return int(label)


# ---------------------------------------------------------------- paths

def _start(pin, exit_x):
    """Path start under a header pin. A back-row pin first slips sideways into
    the gap between the front-row pins below it."""
    px, py = pin
    half = PIN_SIZE // 2
    if exit_x is None:
        return px, f"M{px},{py + half}"
    return exit_x, f"M{px},{py + half} C{px},{py + 13} {exit_x},{py + 13} {exit_x},{py + 18}"


def lane(pin, lane_y, riser_x, tail, exit_x=None):
    """Header pin → down to its lane → across → down the riser, then `tail`."""
    sx, d = _start(pin, exit_x)
    r = 10
    s = 1 if riser_x > sx else -1
    return (f"{d} V{lane_y - r} Q{sx},{lane_y} {sx + s * r},{lane_y} "
            f"H{riser_x - s * r} Q{riser_x},{lane_y} {riser_x},{lane_y + r} {tail}")


def jog(pin, jog_y, riser_x, tail, exit_x=None):
    """Header pin → small S-bend onto a riser a few px away, then `tail`."""
    sx, d = _start(pin, exit_x)
    return f"{d} V{jog_y - 8} C{sx},{jog_y} {riser_x},{jog_y} {riser_x},{jog_y + 8} {tail}"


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
