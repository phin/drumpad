"""Each version's pin map against src/pins.h, and the parser that reads it."""

import re
import unittest

import child

from . import pins_h
from .checks import built

SHARED = {"oled_sda": "PIN_OLED_SDA", "oled_scl": "PIN_OLED_SCL", "fs_primary": "PIN_FS_PRIMARY",
          "fs_stop": "PIN_FS_STOP", "pot": "PIN_POT", "led": "PIN_LED"}
FIRMWARE = {
    "buttons": {**SHARED, "pad1": "PIN_PAD1", "pad2": "PIN_PAD2", "pad3": "PIN_PAD3"},
    "guitar": {**SHARED, "guitar_sda": "PIN_GUITAR_SDA", "guitar_scl": "PIN_GUITAR_SCL"},
    "velocity": {**SHARED, "guitar_sda": "PIN_GUITAR_SDA", "guitar_scl": "PIN_GUITAR_SCL"},
    # the pot moves to the guitar, so IO13 is free; IO18's jumper stays but carries nothing
    "child": {**{k: v for k, v in SHARED.items() if k != "pot"}, "child_rx": "PIN_CHILD_RX"},
}
# The DevKit on the guitar, in the child unit.
CHILD_BOARD = {"pad1": "PIN_CHILD_PAD1", "pad2": "PIN_CHILD_PAD2", "pad3": "PIN_CHILD_PAD3",
               "knob": "PIN_CHILD_KNOB", "tx": "PIN_CHILD_TX"}


class PinMapsMatchFirmware(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.pins = pins_h.parse(pins_h.PATH.read_text(encoding="utf-8"))

    def test_versions_wire_what_pins_h_says(self):
        self.assertEqual(set(FIRMWARE), set(built()))
        for key, names in FIRMWARE.items():
            with self.subTest(version=key):
                self.assertEqual(built()[key][0].pins, pins_h.lookup(self.pins, names))

    def test_child_board_wires_what_pins_h_says(self):
        self.assertEqual(child.PINS, pins_h.lookup(self.pins, CHILD_BOARD))

    def test_child_board_draws_its_gpios(self):
        _, svg = built()["child"]
        labels = re.findall(r'class="t-mod" text-anchor="start" >(\w+)</text>', svg)
        self.assertEqual(labels, ["3V3", "GND", *(str(child.PINS[k]) for k in ("tx", "knob", "pad3", "pad2", "pad1")), "GND"])
        self.assertEqual(len(set(child.PINS.values())), len(child.PINS))

    def test_no_gpio_does_two_jobs(self):
        for key, (v, _) in built().items():
            with self.subTest(version=key):
                self.assertEqual(len(set(v.pins.values())), len(v.pins), v.pins)


class Parser(unittest.TestCase):
    def test_reads_aligned_and_commented_lines(self):
        text = ("constexpr int PIN_LED = 12;\n"
                "constexpr int     PIN_GUITAR_SDA = 23;  // trailing comment\n"
                "\tconstexpr int PIN_POT=13;\n"
                "constexpr uint8_t PIN_PAD3 = 18;\n"
                "constexpr uint8_t OLED_ADDR = 0x3C;\n")
        self.assertEqual(pins_h.parse(text), {"PIN_LED": 12, "PIN_GUITAR_SDA": 23, "PIN_POT": 13, "PIN_PAD3": 18})

    def test_empty_file_reads_nothing(self):
        self.assertEqual(pins_h.parse(""), {})

    def test_skips_commented_out_and_malformed_lines(self):
        text = ("// constexpr int PIN_LED = 12;\n"
                "constexpr int PIN_POT = ;\n"
                "constexpr int PIN_PAD1 = 0x13;\n"
                "constexpr int PIN_PAD2 = 23\n"
                "int PIN_PAD3 = 18;\n")
        self.assertEqual(pins_h.parse(text), {})

    def test_duplicate_constant_raises(self):
        with self.assertRaisesRegex(ValueError, "PIN_LED twice"):
            pins_h.parse("constexpr int PIN_LED = 12;\nconstexpr int PIN_LED = 15;\n")

    def test_missing_constant_names_every_gap(self):
        with self.assertRaisesRegex(LookupError, "PIN_FS_STOP, PIN_LED"):
            pins_h.lookup({"PIN_POT": 13}, {"pot": "PIN_POT", "led": "PIN_LED", "fs_stop": "PIN_FS_STOP"})

    def test_empty_file_fails_lookup(self):
        with self.assertRaises(LookupError):
            pins_h.lookup(pins_h.parse(""), FIRMWARE["guitar"])


if __name__ == "__main__":
    unittest.main()
