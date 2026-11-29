"""Breadboard and header coordinates, at the edges where off-by-ones hide."""

import unittest

from geometry import (GND_PIN, HEADER_PINS, JTAG, JTAG_GPIO, MAIN_GPIO, MAIN_GPIO_Y, MAIN_POWER, MAIN_POWER_Y, P,
                      PIN_PITCH, PIN_SIZE, V3_PIN, X1, Y, exit_left, exit_right, gap, gpio, hole, jtag_pin,
                      main_pin, rail_hole, xr)

from .checks import HOLES


class Rows(unittest.TestCase):
    def test_first_and_last_row(self):
        self.assertEqual(xr(1), X1)
        self.assertEqual(xr(30), X1 + 29 * P)

    def test_outer_gaps_flank_the_end_rows(self):
        self.assertEqual(gap(0), xr(1) - P / 2)
        self.assertEqual(gap(30), xr(30) + P / 2)

    def test_inner_gaps_sit_midway(self):
        for k in range(1, 30):
            self.assertEqual(gap(k), (xr(k) + xr(k + 1)) / 2, k)


class RailHoles(unittest.TestCase):
    def test_skipped_gaps(self):
        self.assertEqual([k for k in range(31) if not rail_hole(k)], [3, 9, 15, 21, 27])

    def test_end_gaps_have_holes(self):
        self.assertTrue(rail_hole(0))
        self.assertTrue(rail_hole(30))

    def test_groups_of_five_between_the_skips(self):
        runs = "".join("o" if rail_hole(k) else " " for k in range(31)).split()
        self.assertEqual([len(r) for r in runs], [3, 5, 5, 5, 5, 3])


class Holes(unittest.TestCase):
    def test_columns_a_and_j(self):
        self.assertEqual(hole("a", 1), (xr(1), Y["a"]))
        self.assertEqual(hole("j", 30), (xr(30), Y["j"]))

    def test_columns_run_top_to_bottom_across_the_trench(self):
        ys = [Y[c] for c in "abcdefghij"]
        self.assertEqual(ys, sorted(ys))
        self.assertGreater(Y["f"] - Y["e"], P)
        self.assertLess(Y["bt"], Y["a"])
        self.assertGreater(Y["bb"], Y["j"])

    def test_unknown_column_raises(self):
        with self.assertRaises(KeyError):
            hole("k", 1)

    def test_hole_count(self):
        self.assertEqual(len(HOLES), 10 * 30 + 4 * 26)

    def test_off_grid_points_are_not_holes(self):
        for xy in [hole("a", 0), hole("j", 31), (gap(3), Y["rt"]), (gap(27), Y["rb"]), (gap(31), Y["bt"]),
                   (gap(5), Y["a"])]:
            self.assertNotIn(xy, HOLES)

    def test_end_rail_holes_exist(self):
        self.assertIn((gap(0), Y["rt"]), HOLES)
        self.assertIn((gap(30), Y["rb"]), HOLES)


class Header(unittest.TestCase):
    def test_every_pin_has_its_own_position(self):
        self.assertEqual(len(HEADER_PINS), len(MAIN_GPIO) + len(MAIN_POWER) + len(JTAG))

    def test_board_is_drawn_turned_round(self):
        # Turned 180° so the headers face the breadboard: each header reads backwards.
        self.assertLess(main_pin("5")[0], main_pin("21")[0])
        self.assertEqual([gpio(jtag_pin(name)) for name in JTAG], [14, 12, 13, 15])
        self.assertLess(MAIN_GPIO_Y, MAIN_POWER_Y)  # GPIO row behind the power row

    def test_power_and_ground_pins_are_front_row_ends(self):
        self.assertEqual(HEADER_PINS[V3_PIN], "3V3")
        self.assertEqual(HEADER_PINS[GND_PIN], "GND")
        self.assertEqual(V3_PIN[1], MAIN_POWER_Y)
        self.assertEqual(GND_PIN[1], MAIN_POWER_Y)

    def test_back_row_exits_pass_between_front_row_pins(self):
        front = [xy[0] for xy in HEADER_PINS if xy[1] == MAIN_POWER_Y]
        for label in MAIN_GPIO:
            for x in (exit_left(main_pin(label)), exit_right(main_pin(label))):
                with self.subTest(label=label, x=x):
                    gap_to_pin = min(abs(x - f) for f in front)
                    self.assertGreaterEqual(gap_to_pin, PIN_SIZE // 2 + 4)
                    self.assertEqual(abs(x - main_pin(label)[0]), PIN_PITCH // 2)

    def test_gpio_reads_the_label(self):
        self.assertEqual(gpio(main_pin("21")), 21)
        self.assertEqual(gpio(main_pin("5")), 5)
        self.assertEqual(gpio(jtag_pin("MTDO")), 15)
        self.assertEqual(gpio(jtag_pin("MTMS")), 14)

    def test_jtag_names_are_the_esp32_jtag_signals(self):
        self.assertEqual(JTAG_GPIO, {"MTMS": 14, "MTDI": 12, "MTCK": 13, "MTDO": 15})
        self.assertEqual(sorted(JTAG), sorted(JTAG_GPIO))

    def test_gpio_rejects_pins_without_a_number(self):
        for pin in [main_pin("GND"), V3_PIN, (0, 0), None]:
            with self.subTest(pin=pin), self.assertRaises(ValueError):
                gpio(pin)

    def test_label_on_the_other_header_raises(self):
        with self.assertRaises(ValueError):
            main_pin("13")
        with self.assertRaises(ValueError):
            jtag_pin("21")
        with self.assertRaises(ValueError):
            jtag_pin("13")  # the board prints names, not numbers


if __name__ == "__main__":
    unittest.main()
