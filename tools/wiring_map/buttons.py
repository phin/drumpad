"""Version 1: the breadboard build from docs/wiring.md, tact switches as pads."""

import common
import parts
from board import breadboard, esp32_board
from geometry import Y, down, exit_right, gap, hole, into, jog, lane, main_pin, xr
from svg import COLORS as C, Version

STAGES = [("all", "Everything", None), ("base", "Board links", C["blue"]), ("s1", "1 · OLED", C["s1"]),
          ("s2", "2 · Pot", C["s2"]), ("s3", "3 · Pads", C["s3"]), ("s4", "4 · LED", C["s4"]),
          ("s5", "5 · Footswitches", C["s5"])]

PADS = [(1, 13, "kick", "19", 316), (2, 18, "snare", "23", 300), (3, 23, "hat", "18", 288)]


def add_pads(v):
    for n, row, name, io, lane_y in PADS:
        v.part(f"pad{n}", "s3", f"Pad {n} ({name}). Legs e{row} e{row + 2} f{row} f{row + 2}, straddling the trench.",
               *parts.tact_pad(n, row, name))
        target = hole("a", row)
        route = jog if n == 1 else lane
        v.wire(f"d{n}-sig", "s3", C["s3"], route(main_pin(io), lane_y, xr(row), into(xr(row), target), exit_right(main_pin(io))),
               f"a{row} → IO{io} on the main header. Pad {n} signal.", ends=[target], pin=main_pin(io),
               signal=f"pad{n}")
        v.wire(f"d{n}-gnd", "s3", C["blue"], down(hole("j", row), gap(row), Y["bb"]),
               f"j{row} → bottom blue rail. Pad {n} ground side.", ends=[hole("j", row), (gap(row), Y["bb"])])
    v.section("s3", "Stage 3 · Pads", "Each tact switch straddles the trench. Signal on the a side, ground on the j side.", [
        row for n, r, name, io, _ in PADS for row in (
            (f"Pad {n} {name} · signal", f"legs e{r} e{r + 2} f{r} f{r + 2} · jumper a{r}", f"<b>IO{io}</b> · main header", [f"pad{n}", f"d{n}-sig"]),
            (f"Pad {n} {name} · ground", f"jumper j{r}", "<b>bottom blue rail</b>", [f"pad{n}", f"d{n}-gnd"]),
        )
    ])


def build():
    v = Version("buttons", "Breadboard · buttons", "Breadboard with tact-switch pads",
                "The five stages from docs/wiring.md, with tact switches standing in for the pads.",
                820, 880, STAGES)
    common.add_power(v)
    common.add_oled(v)
    common.add_pot(v)
    add_pads(v)
    common.add_led(v)
    common.add_footswitches(v, 300, 440)

    common.note_dip(v)
    v.note("Every switch is open at rest",
           "<p>Meter on continuity, nothing pressed. Pads: <code>a13</code>↔<code>j13</code>, <code>a18</code>↔<code>j18</code>, "
           "<code>a23</code>↔<code>j23</code>. Footswitches: <code>i12</code> and <code>i16</code> against the bottom blue rail.</p>"
           "<p>Silent at rest, beep while pressed, silent again on release. Still beeping after release means a latching footswitch, which won't work.</p>")
    common.note_footswitch_lugs(v)
    common.note_led(v)
    v.note("Ground rails joined",
           "<p>Probe the top blue rail against the bottom blue rail: it should beep. Only join blue to blue, never red to blue. "
           "Nothing uses the bottom red rail.</p>")
    common.note_flash(v)

    svg = v.svg(esp32_board(set(v.header_pins.values())), breadboard())
    return v, svg
