"""Version 3: FSR pads on the guitar, read by an ADS1115 so each hit has a velocity, plus the ¼″ output jack.

The cable and the breadboard are the guitar unit's. Only the module differs: each
pad is the bottom leg of a divider, a 5.1 kΩ resistor from its A pin up to VDD and
the FSR from that pin down to ground.
"""

import common
import guitar_link
import parts
from board import breadboard, esp32_board
from parts import ADS_BOTTOM, ads_pin
from svg import COLORS as C, Version

FSR_TOP = ADS_BOTTOM + 42         # the FSRs hang below the module
FSRS = [(1, 640, "kick"), (2, 710, "snare"), (3, 780, "hat")]
BUS_Y = FSR_TOP + 80               # FSR ground leads join here, under the pads
RES_X0, RES_X1 = 772, 832          # the 5.1 kΩ resistors, right of the module; 3V3 runs down RES_X1
# Each FSR's signal lead climbs to its A pin round the module's left edge, the first pad outermost,
# so the three never cross: (riser x, horizontal y) for A0, A1, A2.
SIG_ROUTE = [(564, ADS_BOTTOM + 24), (573, ADS_BOTTOM + 15), (582, ADS_BOTTOM + 6)]
FACE_X = 610                       # wires across the module's face leave a pin here, clear of its pad


def dot(x, y, color):
    return f'<circle cx="{x}" cy="{y}" r="3.6" fill="{color}" stroke="#16181b"/>'


def add_module(v):
    v.part("ads", "g", "ADS1115 on the guitar, address 0x48 with ADDR tied to GND. Pin order on your module may differ: "
           "go by the labels. An ADS1015 wires up the same.",
           parts.ads1115({"VDD", "GND", "SCL", "SDA", "ADDR", "A0", "A1", "A2"})
           + '<text x="675" y="784" class="t-zone" text-anchor="middle">ON THE GUITAR</text>')
    _, gnd_y = ads_pin("GND")
    _, addr_y = ads_pin("ADDR")
    v.wire("addr-gnd", "g", C["blue"],
           f"M{FACE_X},{gnd_y} H644 Q650,{gnd_y} 650,{gnd_y + 6} V{addr_y - 6} Q650,{addr_y} 644,{addr_y} H{FACE_X}",
           "Short link from GND to ADDR on the module. Sets the address to 0x48, and grounds the FSRs, which join at ADDR.")

    vdd_y = ads_pin("VDD")[1]
    a_ys = [ads_pin(f"A{n}")[1] for n in range(3)]
    v.wire("r-vdd", "g", C["red"],
           f"M{FACE_X},{vdd_y} H{RES_X1 - 10} Q{RES_X1},{vdd_y} {RES_X1},{vdd_y + 10} V{a_ys[-1]}",
           "VDD → the far ends of the three 5.1 kΩ resistors: 3V3 for the dividers.",
           extra="".join(dot(RES_X1, y, C["red"]) for y in a_ys[:-1]))
    for n, y in enumerate(a_ys, 1):
        body = parts.resistor_inline(RES_X0, RES_X1, y, "5k1")
        if n == 3:
            body += f'<text x="{(RES_X0 + RES_X1) // 2}" y="{y + 22}" class="t-val-mat" text-anchor="middle">5.1 kΩ each</text>'
        v.part(f"r{n}", "g", f"5.1 kΩ resistor from A{n - 1} up to VDD. Anything from 4.7 to 10 kΩ works. The top half of pad {n}'s divider.", body)
        v.wire(f"a{n}-r", "g", C["g"], f"M{FACE_X},{y} H{RES_X0}", f"A{n - 1} → its 5.1 kΩ resistor.")


def add_fsrs(v):
    drops = []
    for (n, cx, name), (rx, hy) in zip(FSRS, SIG_ROUTE):
        px, py = ads_pin(f"A{n - 1}")
        v.part(f"fsr{n}", "g", f"FSR {n} ({name}). Either lead to A{n - 1}, the other to ground.", parts.fsr(cx, name, FSR_TOP))
        v.wire(f"fsr{n}-sig", "g", C["g"],
               f"M{cx - 4},{FSR_TOP} V{hy + 10} Q{cx - 4},{hy} {cx - 14},{hy} H{rx + 10} Q{rx},{hy} {rx},{hy - 10} "
               f"V{py + 10} Q{rx},{py} {rx + 10},{py} H{px - 6}",
               f"FSR {n} ({name}) → A{n - 1} on the ADS1115, from the pin's other side to its resistor.")
        drops.append(f"M{cx + 4},{FSR_TOP} Q{cx + 22},{FSR_TOP} {cx + 22},{FSR_TOP + 12} V{BUS_Y}")
    ax, ay = ads_pin("ADDR")
    last = FSRS[-1][1] + 22
    bus = f"M{last},{BUS_Y} H558 Q548,{BUS_Y} 548,{BUS_Y - 10} V{ay + 10} Q548,{ay} 558,{ay} H{ax - 6}"
    v.wire("fsr-gnd", "g", C["blue"], " ".join(drops + [bus]),
           "The three FSR ground leads, joined and run to ADDR, which the short link ties to GND.",
           extra="".join(dot(cx + 22, BUS_Y, C["blue"]) for _, cx, _ in FSRS[:-1]))


def add_guitar_unit(v):
    add_module(v)
    add_fsrs(v)
    v.section("g", "Guitar unit",
              "FSRs have no polarity. Solder to a connector the FSR's tail plugs into, never the tail: heat melts it.", [
                  ("Address link", "<b>ADDR</b>", "<b>GND</b> · address 0x48", ["addr-gnd", "ads"]),
                  *[(f"5.1 kΩ, pad {n} ({name})", f"<b>A{n - 1}</b>", "<b>VDD</b>, by the red wire", [f"r{n}", f"a{n}-r", "r-vdd", "ads"])
                    for n, _, name in FSRS],
                  *[(f"FSR {n} {name}", "one lead", f"<b>A{n - 1}</b> on the ADS1115", [f"fsr{n}", f"fsr{n}-sig", "ads"])
                    for n, _, name in FSRS],
                  ("FSR other leads", "all three, joined", "<b>ADDR</b>, grounded by the link", ["fsr-gnd", "addr-gnd", "ads"]),
              ])


def build():
    v = Version("velocity", "Guitar unit · ADS1115", "FSR pads on the guitar, with velocity",
                "Three FSR pads on the guitar, read by an ADS1115 so the harder you hit, the louder the drum. "
                "Same 4-wire cable and breadboard as the PCF8575 unit, plus a 5.1 kΩ resistor per pad. "
                "Also the ¼″ output jack.",
                980, BUS_Y + 22, guitar_link.STAGES, x0=-80)
    common.add_power(v)
    common.add_oled(v)
    common.add_pot(v)
    pins = {"vcc": ads_pin("VDD")[1], **{k: ads_pin(k.upper())[1] for k in ("gnd", "scl", "sda")}}
    guitar_link.add_guitar_link(v, "ads", "VDD", pins)
    common.add_led(v)
    common.add_footswitches(v, 230, 360)
    add_guitar_unit(v)
    guitar_link.add_output(v)

    common.note_dip(v)
    guitar_link.note_cable_power_off(v)
    guitar_link.note_keys(v)
    v.note("Harder hits, louder",
           "<p>At rest an FSR is open, so its A pin sits near 3.3 V. A hit pulls the pin down, further the harder "
           "you hit, and the drum plays up to 24 dB quieter for a soft tap. The resting reading counts as silence, "
           "so there's no calibration, but don't lean on a pad while the pedal boots.</p>"
           "<p>The serial log prints each hit's velocity, 1 to 255. If soft taps don't register or hard hits never "
           "reach 255, the thresholds are <code>ON_PRESSURE</code> and <code>FULL_PRESSURE</code> in "
           "<code>src/strike.h</code>.</p>")
    v.note("Pads, before power",
           "<p>Meter on resistance, guitar unplugged. A0 to VDD on the module reads about 5.1 kΩ: that's the resistor. "
           "A0 to GND reads very high at rest and drops to a few kΩ while you press the kick pad. A1 is the snare, "
           "A2 the hat. A pad that already reads low at rest is pinched by its mounting: it still works, with less "
           "range.</p>")
    v.note("Switches open at rest",
           "<p>Meter on continuity, nothing pressed: each footswitch's lug A against its lug B should be silent. "
           "Test on the lugs before the leads go in. Once FS1's pull-up is in, row 12 also reaches the board's "
           "power circuitry, which can fool the meter.</p>")
    common.note_footswitch_lugs(v)
    common.note_led(v)
    common.note_rails(v)
    guitar_link.note_output_check(v)
    v.note("Which firmware",
           "<p>The default build: <code>pio run -t upload</code>. Plug the guitar in <em>before</em> powering up: "
           "the pedal looks for the ADS1115 only at boot, and otherwise listens for a PCF8575. The serial log should "
           "say <code>guitar: ADS1115 answering at 0x48, pads sense how hard they're hit</code>. For the button "
           "breadboard, flash <code>pio run -e buttons -t upload</code> instead.</p>")
    common.note_flash(v)

    svg = v.svg(esp32_board(set(v.header_pins.values())), breadboard())
    return v, svg
