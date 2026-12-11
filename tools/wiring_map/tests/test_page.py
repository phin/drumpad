"""The rendered page: deterministic, committed copy current, ADS1115 tab first."""

import os
import pathlib
import re
import subprocess
import sys
import unittest

import build

STALE = "docs/wiring-map.html is stale. Rebuild it: python3 tools/wiring_map/build.py"


class Page(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.html = build.html()

    def test_committed_page_is_current(self):
        if build.OUT.read_text(encoding="utf-8") != self.html:
            self.fail(STALE)

    def test_render_ignores_hash_seed(self):
        for seed in ("0", "1"):
            with self.subTest(seed=seed):
                run = subprocess.run([sys.executable, "-c", "import sys, build; sys.stdout.write(build.html())"],
                                     cwd=pathlib.Path(build.__file__).parent, capture_output=True,
                                     check=True, env={**os.environ, "PYTHONHASHSEED": seed, "PYTHONIOENCODING": "utf-8"})
                if run.stdout.decode("utf-8") != self.html:
                    self.fail(f"output differs under PYTHONHASHSEED={seed}")

    def test_velocity_tab_opens_first(self):
        tabs = re.findall(r'class="tab" data-version="(\w+)" aria-pressed="(\w+)"', self.html)
        self.assertEqual(tabs, [("velocity", "true"), ("child", "false"), ("guitar", "false"), ("buttons", "false")])
        shown = re.findall(r'<section class="version" data-version="(\w+)" aria-label="[^"]*"( hidden)?>', self.html)
        self.assertEqual(shown, [("velocity", ""), ("child", " hidden"), ("guitar", " hidden"), ("buttons", " hidden")])

    def test_checkbox_ids_unique(self):
        ids = re.findall(r'type="checkbox" id="([^"]+)"', self.html)
        self.assertTrue(ids)
        self.assertEqual(len(ids), len(set(ids)))


if __name__ == "__main__":
    unittest.main()
