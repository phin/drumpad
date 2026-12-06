"""The print sheet: the whole drawing, every connection, nothing interactive, a page that fits A4 and Letter."""

import re
import unittest

import print_sheet
from svg import Version

from .checks import built


def rows(v):
    return [row for _, _, _, stage_rows in v.sections for row in stage_rows]


class PrintSheet(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.sheets = {key: (v, svg, print_sheet.html(v, svg)) for key, (v, svg) in built().items()}

    def test_carries_the_whole_drawing(self):
        for key, (v, svg, html) in self.sheets.items():
            with self.subTest(version=key):
                self.assertIn(svg, html)
                self.assertIn(f'viewBox="{v.x0} 0 {v.width} {v.height}"', html)

    def test_lists_every_connection_with_a_tick_box(self):
        for key, (v, _, html) in self.sheets.items():
            with self.subTest(version=key):
                listed = re.findall(r'<td class="what">(.*?)</td>', html)
                self.assertEqual(listed, [part for part, _, _, _ in rows(v)])
                self.assertEqual(html.count('<span class="box"></span>'), len(rows(v)))

    def test_one_table_body_per_stage(self):
        for key, (v, _, html) in self.sheets.items():
            with self.subTest(version=key):
                self.assertEqual(html.count('<tbody><tr class="group">'), len(v.sections))

    def test_nothing_interactive(self):
        for key, (_, _, html) in self.sheets.items():
            with self.subTest(version=key):
                self.assertNotIn("<script", html)
                self.assertNotIn("<input", html)
                self.assertNotIn("<button", html)

    def test_page_fits_a4_and_letter_in_light_theme(self):
        for key, (_, _, html) in self.sheets.items():
            with self.subTest(version=key):
                width, height = map(float, re.search(r"@page \{ size:([\d.]+)mm ([\d.]+)mm", html).groups())
                self.assertLessEqual(width, 210)      # A4 is the narrower sheet
                self.assertLessEqual(height, 279.4)   # Letter is the shorter one
                self.assertIn('<html lang="en" data-theme="light">', html)

    def test_legend_has_every_stage_but_everything(self):
        for key, (v, _, html) in self.sheets.items():
            with self.subTest(version=key):
                legend = re.search(r'<div class="legend">(.*?)</div>', html).group(1)
                labels = re.findall(r'</span>([^<]+)</span>', legend)
                self.assertEqual(labels, [label for k, label, _ in v.stages if k != "all"])

    def test_dip_setting_in_the_header(self):
        for key, (_, _, html) in self.sheets.items():
            with self.subTest(version=key):
                self.assertIn('<div class="dip"><h3>DIP switches</h3><p><b>1, 2, 3 OFF · 4, 5 ON.</b>', html)

    def test_no_dip_box_without_a_dip_note(self):
        v = Version("bare", "Bare", "Bare board", "", 100, 100, [("all", "Everything", None)])
        html = print_sheet.html(v, "")
        self.assertNotIn('class="dip"', html)
        self.assertNotIn("<tbody>", html)


if __name__ == "__main__":
    unittest.main()
