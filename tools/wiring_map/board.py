"""The two fixed backgrounds: the ESP32-Audio-Kit board and the breadboard."""

from geometry import (BB0, JTAG, JTAG_GPIO, JTAG_X0, JTAG_Y, MAIN_GPIO, MAIN_GPIO_Y, MAIN_POWER, MAIN_POWER_Y,
                      MAIN_X0, PIN_PITCH, PIN_SIZE, Y, gap, hole, rail_hole, xr)
from svg import COLORS, circle, path, rect, text

GOLD = ("#d8b45a", "#20242a")
IDLE = ("#3a424c", "#9aa4ae")


def _header_pin(x, y, label, used, width=PIN_SIZE, cls="t-pin"):
    fill, fg = GOLD if used else IDLE
    return (rect(x - width / 2, y - PIN_SIZE / 2, width, PIN_SIZE, rx=2.5, fill=fill)
            + f'<text x="{x}" y="{y + 2.5}" class="{cls}" text-anchor="middle" fill="{fg}">{label}</text>')


def _header_row(x0, y, labels, used, **kw):
    return [_header_pin(x0 + PIN_PITCH * i, y, lbl, (x0 + PIN_PITCH * i, y) in used, **kw)
            for i, lbl in enumerate(labels)]


def esp32_board(used):
    """Drawn turned 180° so the headers face the breadboard: power on the right,
    PHONES on the left. used: positions of the header pins that carry a wire."""
    s = ['<g class="board">', rect(130, 14, 640, 200, rx=10, fill="#1d242c", stroke="#46525f", stroke_width=1.5)]

    # 3.5 mm jacks on the left edge
    for y, label in [(50, "LINE IN"), (98, "PHONES")]:
        s += [rect(118, y, 30, 24, rx=4, fill="#2a3037", stroke="#7d8792"),
              circle(118, y + 12, 7, fill="#9aa3ad", stroke="#5e6670"),
              circle(118, y + 12, 3, fill="#1d242c"),
              text(156, y + 16, label, "t-silk", "start")]

    # micro-USB ports on the right edge
    for y, label, sub in [(54, "POWER", ""), (106, "UART", "flash here")]:
        s += [rect(760, y, 24, 16, rx=3, fill="#b9c0c8", stroke="#7d8792"),
              rect(765, y + 5, 14, 6, rx=1.5, fill="#4b535c"),
              text(750, y + 12, label, "t-silk", "end")]
        if sub:
            s.append(text(750, y + 25, sub, "t-silk2", "end"))
    s.append(text(750, 154, "micro-USB", "t-silk2", "end"))

    # ESP32-A1S module, antenna end towards the headers
    s.append(rect(420, 28, 140, 114, rx=4, fill="#27303a", stroke="#55606c"))
    s += [rect(428, 34, 124, 84, rx=3, fill="#c4cad1", stroke="#8b949e"),
          text(490, 74, "ESP32-A1S", "t-can"), text(490, 90, "module", "t-can2")]
    s += [path(f"M{432 + i * 20},136 v-12 h10 v12", fill="none", stroke="#b99a4f", stroke_width=1.6) for i in range(6)]

    # DIP switch block, upside down: reads 5 4 3 2 1 and ON points down
    s.append(rect(262, 44, 82, 52, rx=3, fill="#c4362f", stroke="#8e241f"))
    for i in range(5):
        x = 269 + i * 15
        number = 5 - i
        on = number >= 4
        s += [rect(x, 51, 10, 38, rx=1.5, fill="#f2efe8"),
              rect(x + 1.5, 70 if on else 53, 7, 17, rx=1.5, fill="#3a3f45"),
              text(x + 5, 38, str(number), "t-silk")]
    s += [text(344, 108, "ON ↓", "t-silk2", "end"), text(262, 108, "DIP", "t-silk", "start"),
          text(303, 124, "1·2·3 off  4·5 ON", "t-silk2"),
          text(576, 42, "ESP32-Audio-Kit V2.2", "t-silk-big", "start")]

    # main header (2 × 7) bottom left, JTAG (1 × 4) bottom right
    pad = PIN_PITCH // 2
    s += [rect(MAIN_X0 - pad, MAIN_GPIO_Y - pad, PIN_PITCH * 7, MAIN_POWER_Y - MAIN_GPIO_Y + 2 * pad, rx=3, fill="#111519"),
          text(MAIN_X0 + 3 * PIN_PITCH, MAIN_GPIO_Y - pad - 6, "MAIN HEADER", "t-silk2")]
    s += _header_row(MAIN_X0, MAIN_GPIO_Y, MAIN_GPIO, used) + _header_row(MAIN_X0, MAIN_POWER_Y, MAIN_POWER, used)
    # JTAG is printed with signal names; the GPIO each one is goes above it
    s += [rect(JTAG_X0 - pad, JTAG_Y - pad, PIN_PITCH * 4, 2 * pad, rx=3, fill="#111519"),
          text(JTAG_X0 + 1.5 * PIN_PITCH, JTAG_Y - pad - 16, "JTAG", "t-silk2")]
    s += [text(JTAG_X0 + PIN_PITCH * i, JTAG_Y - pad - 3, f"IO{JTAG_GPIO[name]}", "t-silk2")
          for i, name in enumerate(JTAG)]
    s += _header_row(JTAG_X0, JTAG_Y, JTAG, used, width=PIN_PITCH - 3, cls="t-pin-s")
    s.append("</g>")
    return "\n".join(s)


def breadboard():
    s = ['<g class="breadboard">',
         rect(40, BB0, 710, 370, rx=8, fill="var(--bb)", stroke="var(--bb-edge)", stroke_width=1.5),
         rect(40, BB0 + 178, 710, 12, fill="var(--bb-trench)")]
    for y, c in [(BB0 + 7, "blue"), (BB0 + 45, "red"), (BB0 + 323, "blue"), (BB0 + 361, "red")]:
        s.append(f'<line x1="56" y1="{y}" x2="734" y2="{y}" stroke="{COLORS[c]}" stroke-width="1.6"/>')
    for y, sign in [(Y["rt"], "+"), (Y["bt"], "−"), (Y["bb"], "−"), (Y["rb"], "+")]:
        s += [text(49, y + 4, sign, "t-rail"), text(742, y + 4, sign, "t-rail")]

    holes = [f"M{gap(k) - 2.75},{y - 2.75}h5.5v5.5h-5.5z"
             for y in (Y["rt"], Y["bt"], Y["bb"], Y["rb"]) for k in range(31) if rail_hole(k)]
    holes += [f"M{x - 2.75},{y - 2.75}h5.5v5.5h-5.5z"
              for col in "abcdefghij" for x, y in (hole(col, r) for r in range(1, 31))]
    s.append(path("".join(holes), fill="#4a4e54"))

    for r in range(1, 31):
        s += [text(xr(r), BB0 + 60, str(r), "t-bb"), text(xr(r), BB0 + 314, str(r), "t-bb")]
    for col in "abcdefghij":
        s += [text(55, Y[col] + 3, col, "t-bb"), text(735, Y[col] + 3, col, "t-bb")]
    s.append("</g>")
    return "\n".join(s)
