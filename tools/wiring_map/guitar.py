"""Version 2: FSR pads on the guitar, read by a PCF8575 as on or off, plus the ¼″ output jack."""

import common
import guitar_link
import parts
from board import breadboard, esp32_board
from parts import FSR_TOP, P0_Y, p0_pin, pcf_pin
from svg import COLORS as C, Version

FSRS = [(1, 610, "kick"), (2, 680, "snare"), (3, 750, "hat")]
BUS_Y = 1018                       # FSR ground leads join here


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


def build():
    v = Version("guitar", "Guitar unit · PCF8575", "FSR pads on the guitar, on or off",
                "Three FSR pads on the guitar, read by a PCF8575 and joined to the pedal by a 4-wire cable, "
                "plus the ¼″ output jack. The PCF8575 reads a pad as pressed or not, so every hit is full volume. "
                "The ADS1115 tab is the same cable with velocity.",
                980, 1045, guitar_link.STAGES, x0=-80)
    common.add_power(v)
    common.add_oled(v)
    common.add_pot(v)
    guitar_link.add_guitar_link(v, "pcf", "VCC", {k: pcf_pin(k.upper())[1] for k in ("vcc", "gnd", "scl", "sda")})
    common.add_led(v)
    common.add_footswitches(v, 230, 360)
    add_guitar_unit(v)
    guitar_link.add_output(v)

    common.note_dip(v)
    guitar_link.note_cable_power_off(v)
    guitar_link.note_keys(v)
    v.note("Pads are on or off",
           "<p>A pad fires once it's pressed past a threshold, about a firm finger tap. If one fires too easily, "
           "a 10k–47k resistor from its P pin to VCC makes it need a firmer hit.</p>"
           "<p>For velocity, build the ADS1115 unit instead: same cable, same breadboard.</p>")
    v.note("Switches open at rest",
           "<p>Meter on continuity, nothing pressed: each footswitch's lug A against its lug B should be silent. "
           "Test on the lugs before the leads go in. Once FS1's pull-up is in, row 12 also reaches the board's "
           "power circuitry, which can fool the meter. An unpressed FSR reads open too; on the resistance setting "
           "a press shows a few kΩ.</p>")
    common.note_footswitch_lugs(v)
    common.note_led(v)
    common.note_rails(v)
    guitar_link.note_output_check(v)
    v.note("Which firmware",
           "<p>The default build, <code>pio run -t upload</code>, drives either guitar unit. At boot the serial log "
           "says whether the PCF8575 answered at 0x20; unplugging or replugging the guitar is logged too. For the "
           "button breadboard, flash <code>pio run -e buttons -t upload</code> instead.</p>")
    common.note_flash(v)

    svg = v.svg(esp32_board(set(v.header_pins.values())), breadboard())
    return v, svg
