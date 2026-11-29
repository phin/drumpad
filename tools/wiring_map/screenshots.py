#!/usr/bin/env python3
"""Renders docs/images/wiring-<version>.png from docs/wiring-map.html.

    python3 tools/wiring_map/screenshots.py

Needs Google Chrome and Pillow (`pip3 install pillow`). Run build.py first; the
README and pull requests show these images, so refresh them whenever the
wiring changes. Set CHROME to use a browser somewhere other than the macOS
default.
"""

import os
import pathlib
import subprocess
import tempfile

from PIL import Image

import build

ROOT = pathlib.Path(__file__).resolve().parents[2]
PAGE = ROOT / "docs" / "wiring-map.html"
IMAGES = ROOT / "docs" / "images"
CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
WIDTH = 1600  # px of the saved image


def capture(key, out):
    """Full-page screenshot of one tab, light theme, at 2x."""
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                    "--force-device-scale-factor=2", "--blink-settings=preferredColorScheme=1",
                    "--window-size=1280,1800", "--virtual-time-budget=4000",
                    f"--screenshot={out}", f"{PAGE.as_uri()}#{key}"],
                   check=True, capture_output=True)


def crop_to_drawing(path):
    """The drawing sits on the tallest block that differs from the page background."""
    im = Image.open(path).convert("RGB")
    bg = im.getpixel((10, 10))
    rows = [y for y in range(im.height)
            if sum(abs(a - b) for a, b in zip(im.getpixel((200, y)), bg)) > 12]
    runs, start = [], rows[0]
    for a, b in zip(rows, rows[1:]):
        if b != a + 1:
            runs.append((start, a))
            start = b
    runs.append((start, rows[-1]))
    top, bottom = max(runs, key=lambda r: r[1] - r[0])
    drawing = im.crop((100, top, im.width - 100, bottom + 1))
    drawing.thumbnail((WIDTH, 10 * WIDTH))
    return drawing


def main():
    IMAGES.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for v, _ in build.versions():
            raw = pathlib.Path(tmp) / f"{v.key}.png"
            capture(v.key, raw)
            out = IMAGES / f"wiring-{v.key}.png"
            crop_to_drawing(raw).save(out, optimize=True)
            print(f"wrote {out.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
