"""Every version's drawing data: ids, holes, header pins. Each check also runs on broken data."""

import unittest

from geometry import Y, gap, hole, main_pin
from svg import Version

from . import checks
from .checks import HOLES, built

BOARD_LEGS = {"oled": ["a1", "a2", "a3", "a4"], "led": ["a27", "a28"], "res": ["b28", "b30"],
              "pu-fs1": ["j12", "bottom red rail gap 11"],
              "p-rbridge": ["top red rail gap 28", "bottom red rail gap 28"]}
COMMON_LEGS = {**BOARD_LEGS, "pot": ["a8", "a9", "a10"]}
GUITAR_LINK = {"pu-sda": ["b18", "top red rail gap 17"], "pu-scl": ["b23", "top red rail gap 22"]}
LEGS = {
    "buttons": {**COMMON_LEGS, "pad1": ["e13", "f13", "e15", "f15"], "pad2": ["e18", "f18", "e20", "f20"],
                "pad3": ["e23", "f23", "e25", "f25"]},
    # the two modules put VCC and GND in opposite order, so their cable conductors swap columns
    "guitar": {**COMMON_LEGS, **GUITAR_LINK, "c-vcc": ["bottom red rail gap 25"], "c-gnd": ["bottom blue rail gap 26"]},
    "velocity": {**COMMON_LEGS, **GUITAR_LINK, "c-vcc": ["bottom red rail gap 26"], "c-gnd": ["bottom blue rail gap 25"]},
    # the pot is on the guitar, off the breadboard; the spare conductor still sits in e23
    "child": {**BOARD_LEGS, **GUITAR_LINK, "c-vcc": ["bottom red rail gap 26"], "c-gnd": ["bottom blue rail gap 25"],
              "c-sda": ["e18"], "c-scl": ["e23"], "pot": []},
}


class Builds(unittest.TestCase):
    def test_every_version_builds_velocity_first(self):
        self.assertEqual(list(built()), ["velocity", "child", "guitar", "buttons"])
        for key, (v, svg) in built().items():
            with self.subTest(version=key):
                self.assertEqual(v.key, key)
                self.assertIn('class="wire"', svg)
                self.assertTrue(v.sections)
                self.assertTrue(v.pins)


class SoundWiring(unittest.TestCase):
    def assertClean(self, check, with_svg=False):
        for key, (v, svg) in built().items():
            with self.subTest(version=key):
                self.assertEqual(check(v, svg) if with_svg else check(v), [])

    def test_checklist_rows_point_at_real_ids(self):
        self.assertClean(checks.dangling_rows)

    def test_every_id_has_info(self):
        self.assertClean(checks.blank_info)

    def test_every_id_drawn_once(self):
        self.assertClean(checks.id_problems, with_svg=True)

    def test_every_element_has_a_stage_chip(self):
        self.assertClean(checks.stray_stages, with_svg=True)

    def test_ends_and_legs_land_in_holes(self):
        self.assertClean(checks.off_board)

    def test_one_lead_per_hole(self):
        self.assertClean(checks.shared_holes)

    def test_wires_land_on_header_pins(self):
        self.assertClean(checks.off_header)

    def test_one_wire_per_header_pin(self):
        self.assertClean(checks.shared_header_pins)

    def test_breadboard_parts_report_their_legs(self):
        for key, legs in LEGS.items():
            v, _ = built()[key]
            for id_, names in legs.items():
                with self.subTest(version=key, part=id_):
                    self.assertEqual([HOLES.get(xy, xy) for xy in v.holes[id_]], names)


def broken():
    """A version with one of every mistake the checks look for."""
    v = Version("t", "T", "T", "", 100, 100, [("all", "All", None), ("s", "S", "#000"), ("idle", "Idle", "#000")])
    v.part("chip", "s", "a part", "", legs=[hole("a", 1)])
    v.wire("w-past", "s", "#000", "M0,0", "past row 30", ends=[hole("a", 31)])
    v.wire("w-gap", "s", "#000", "M0,0", "in a skipped rail gap", ends=[(gap(3), Y["rt"])])
    v.wire("w-share", "s", "#000", "M0,0", "shares a1", ends=[hole("a", 1), (gap(4), Y["rt"])])
    v.wire("w-pin1", "s", "#000", "M0,0", " ", pin=main_pin("21"))
    v.wire("w-pin2", "s", "#000", "M0,0", "same pin", pin=main_pin("21"))
    v.wire("w-air", "s", "#000", "M0,0", "pin in mid-air", pin=(0, 0))
    v.wire("w-air", "s", "#000", "M0,0", "same id again")
    v.part("ghost", "nochip", "stage without a chip", "")
    v.section("s", "Stage", "", [("Row", "", "", ["chip", "nope"]), ("Empty", "", "", [])])
    return v, v.svg()


class CatchesBrokenWiring(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.v, cls.svg = broken()

    def assertFlags(self, problems, *needles):
        self.assertEqual(len(problems), len(needles), problems)
        for needle in needles:
            self.assertTrue(any(needle in p for p in problems), f"{needle!r} not in {problems}")

    def test_off_board(self):
        self.assertFlags(checks.off_board(self.v), "w-past", "w-gap")

    def test_shared_hole(self):
        self.assertFlags(checks.shared_holes(self.v), "a1 holds chip, w-share")

    def test_off_header(self):
        self.assertFlags(checks.off_header(self.v), "w-air")

    def test_shared_header_pin(self):
        self.assertFlags(checks.shared_header_pins(self.v), "header pin 21 takes w-pin1, w-pin2")

    def test_blank_info(self):
        self.assertFlags(checks.blank_info(self.v), "w-pin1")

    def test_dangling_rows(self):
        self.assertFlags(checks.dangling_rows(self.v), "'nope'", "Empty: highlights nothing")

    def test_duplicate_id(self):
        self.assertFlags(checks.id_problems(self.v, self.svg), "w-air: drawn 2 times")

    def test_stray_stages(self):
        self.assertFlags(checks.stray_stages(self.v, self.svg), "ghost", "'idle' selects nothing")

    def test_signal_needs_a_gpio_pin(self):
        v = Version("t", "T", "T", "", 100, 100, [])
        for pin in [None, main_pin("GND"), (0, 0)]:
            with self.subTest(pin=pin), self.assertRaises(ValueError):
                v.wire("w", "s", "#000", "M0,0", "x", pin=pin, signal="led")
        self.assertEqual(v.pins, {})


if __name__ == "__main__":
    unittest.main()
