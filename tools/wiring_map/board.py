"""The two fixed backgrounds: the ESP32-Audio-Kit board and the breadboard."""

from geometry import (BB0, JTAG, JTAG_X0, MAIN_BOTTOM, MAIN_BOTTOM_Y, MAIN_TOP, MAIN_TOP_Y,
                      MAIN_X0, PIN_PITCH, Y, gap, hole, rail_hole, xr)
from svg import COLORS, circle, path, rect, text

GOLD = ("#d8b45a", "#20242a")
IDLE = ("#3a424c", "#9aa4ae")


def _header_pin(x, y, label, used):
    fill, fg = GOLD if used else IDLE
    return (rect(x - 10, y - 10, 20, 20, rx=3, fill=fill)
            + f'<text x="{x}" y="{y + 3}" class="t-pin" text-anchor="middle" fill="{fg}">{label}</text>')


def esp32_board(used_main, used_jtag):
    """used_main: labels on the main header's bottom row that carry a wire."""
    s = ['<g class="board">', rect(130, 14, 640, 200, rx=10, fill="#1d242c", stroke="#46525f", stroke_width=1.5)]

    # micro-USB ports
    for y, label, sub in [(54, "UART", "flash here"), (106, "POWER", "")]:
        s += [rect(116, y, 24, 16, rx=3, fill="#b9c0c8", stroke="#7d8792"),
              rect(121, y + 5, 14, 6, rx=1.5, fill="#4b535c"),
              text(150, y + 12, label, "t-silk", "start")]
        if sub:
            s.append(text(150, y + 25, sub, "t-silk2", "start"))
    s.append(text(150, 160, "micro-USB", "t-silk2", "start"))

    # ESP32-A1S module
    s.append(rect(210, 28, 140, 114, rx=4, fill="#27303a", stroke="#55606c"))
    s += [path(f"M{222 + i * 20},34 v12 h10 v-12", fill="none", stroke="#b99a4f", stroke_width=1.6) for i in range(6)]
    s += [rect(218, 52, 124, 84, rx=3, fill="#c4cad1", stroke="#8b949e"),
          text(280, 92, "ESP32-A1S", "t-can"), text(280, 108, "module", "t-can2")]

    # DIP switch block: 1 2 3 off, 4 5 on
    s.append(rect(392, 44, 82, 52, rx=3, fill="#c4362f", stroke="#8e241f"))
    for i in range(5):
        x = 399 + i * 15
        on = i >= 3
        s += [rect(x, 51, 10, 38, rx=1.5, fill="#f2efe8"),
              rect(x + 1.5, 53 if on else 70, 7, 17, rx=1.5, fill="#3a3f45"),
              text(x + 5, 108, str(i + 1), "t-silk")]
    s += [text(392, 38, "ON ↑", "t-silk2", "start"), text(474, 38, "DIP", "t-silk", "end"),
          text(433, 124, "1·2·3 off  4·5 ON", "t-silk2"),
          text(500, 42, "ESP32-Audio-Kit V2.2", "t-silk-big", "start")]

    # 3.5 mm jacks
    for y, label in [(50, "PHONES"), (98, "LINE IN")]:
        s += [rect(752, y, 30, 24, rx=4, fill="#2a3037", stroke="#7d8792"),
              circle(782, y + 12, 7, fill="#9aa3ad", stroke="#5e6670"),
              circle(782, y + 12, 3, fill="#1d242c"),
              text(744, y + 16, label, "t-silk", "end")]

    # main header (2 × 7) and JTAG (1 × 4)
    s += [rect(MAIN_X0 - 12, 162, 168, 48, rx=3, fill="#111519"), text(372, 156, "MAIN HEADER", "t-silk2")]
    s += [_header_pin(MAIN_X0 + PIN_PITCH * i, MAIN_TOP_Y, lbl, i == 6) for i, lbl in enumerate(MAIN_TOP)]
    s += [_header_pin(MAIN_X0 + PIN_PITCH * i, MAIN_BOTTOM_Y, lbl, lbl in used_main) for i, lbl in enumerate(MAIN_BOTTOM)]
    s += [rect(JTAG_X0 - 12, 186, 96, 24, rx=3, fill="#111519"), text(596, 178, "JTAG", "t-silk2"),
          text(JTAG_X0 - 19, 202, "1", "t-silk2", "end")]
    s += [_header_pin(JTAG_X0 + PIN_PITCH * i, MAIN_BOTTOM_Y, lbl, lbl in used_jtag) for i, lbl in enumerate(JTAG)]
    s.append("</g>")
    return "\n".join(s)


def breadboard():
    s = ['<g class="breadboard">',
         rect(40, BB0, 710, 370, rx=8, fill="var(--bb)", stroke="var(--bb-edge)", stroke_width=1.5),
         rect(40, BB0 + 178, 710, 12, fill="var(--bb-trench)")]
    for y, c in [(BB0 + 7, "red"), (BB0 + 45, "blue"), (BB0 + 323, "blue"), (BB0 + 361, "red")]:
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
