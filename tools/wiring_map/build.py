#!/usr/bin/env python3
"""Builds docs/wiring-map.html from the version modules.

    python3 tools/wiring_map/build.py
"""

import pathlib

import buttons
import guitar
from page import render

OUT = pathlib.Path(__file__).resolve().parents[2] / "docs" / "wiring-map.html"


def main():
    OUT.write_text(render([buttons.build(), guitar.build()]), encoding="utf-8")
    print(f"wrote {OUT.relative_to(OUT.parents[1])}")


if __name__ == "__main__":
    main()
