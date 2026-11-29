"""Reads the GPIO constants out of src/pins.h."""

import pathlib
import re

PATH = pathlib.Path(__file__).resolve().parents[3] / "src" / "pins.h"
_CONST = re.compile(r"^[ \t]*constexpr[ \t]+\w+[ \t]+(PIN_\w+)[ \t]*=[ \t]*(\d+)[ \t]*;", re.M)


def parse(text):
    """{name: GPIO} for each `constexpr <type> PIN_X = N;` line. Commented-out lines don't count."""
    pins = {}
    for name, value in _CONST.findall(text):
        if name in pins:
            raise ValueError(f"pins.h defines {name} twice")
        pins[name] = int(value)
    return pins


def lookup(pins, names):
    """names: {function: constant}. Raises naming every constant pins.h lacks."""
    missing = sorted(set(names.values()) - pins.keys())
    if missing:
        raise LookupError(f"src/pins.h has no {', '.join(missing)}")
    return {fn: pins[const] for fn, const in names.items()}
