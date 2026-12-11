#!/usr/bin/env python3
"""Builds docs/wiring-map.html from the version modules.

    python3 tools/wiring_map/build.py
"""

import pathlib

import buttons
import child
import guitar
import velocity
from page import render

OUT = pathlib.Path(__file__).resolve().parents[2] / "docs" / "wiring-map.html"


def versions():
    """Built versions in tab order. The page opens on the first one."""
    return [velocity.build(), child.build(), guitar.build(), buttons.build()]


def html():
    return render(versions())


def main():
    OUT.write_text(html(), encoding="utf-8")
    print(f"wrote {OUT.relative_to(OUT.parents[1])}")


if __name__ == "__main__":
    main()
