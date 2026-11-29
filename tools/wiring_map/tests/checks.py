"""Wiring checks. Each returns a list of problems, empty when the version is sound."""

import functools
import re
from collections import Counter, defaultdict

import build
from geometry import HEADER_PINS, Y, gap, hole, rail_hole

RAILS = {"rt": "top red rail", "bt": "top blue rail", "bb": "bottom blue rail", "rb": "bottom red rail"}


def _holes():
    grid = {hole(col, row): f"{col}{row}" for col in "abcdefghij" for row in range(1, 31)}
    rails = {(gap(k), Y[r]): f"{name} gap {k}" for r, name in RAILS.items() for k in range(31) if rail_hole(k)}
    return {**grid, **rails}


HOLES = _holes()                    # (x, y) → name, for every hole the breadboard really has


@functools.lru_cache(maxsize=None)
def built():
    """{key: (Version, svg)} in tab order, built once per test run."""
    return {v.key: (v, svg) for v, svg in build.versions()}


def _users(pairs):
    users = defaultdict(list)
    for id_, xy in pairs:
        users[xy].append(id_)
    return {xy: ids for xy, ids in users.items() if len(ids) > 1}


def off_board(v):
    """Wire ends and part legs that miss every hole."""
    return [f"{id_}: {xy} is not a breadboard hole" for id_, holes in v.holes.items() for xy in holes if xy not in HOLES]


def shared_holes(v):
    """Holes holding more than one lead."""
    pairs = [(id_, xy) for id_, holes in v.holes.items() for xy in holes]
    return [f"{HOLES.get(xy, xy)} holds {', '.join(ids)}" for xy, ids in _users(pairs).items()]


def off_header(v):
    return [f"{id_}: {xy} is not a header pin" for id_, xy in v.header_pins.items() if xy not in HEADER_PINS]


def shared_header_pins(v):
    return [f"header pin {HEADER_PINS.get(xy, xy)} takes {', '.join(ids)}"
            for xy, ids in _users(v.header_pins.items()).items()]


def blank_info(v):
    return [f"{id_}: no info" for id_, info in v.info.items() if not info.strip()]


def dangling_rows(v):
    """Checklist rows that highlight nothing, or an id the drawing lacks."""
    out = []
    for _, title, _, rows in v.sections:
        for part, _, _, ids in rows:
            if not ids:
                out.append(f"{title} / {part}: highlights nothing")
            out += [f"{title} / {part}: no part or wire {id_!r}" for id_ in ids if id_ not in v.info]
    return out


def drawn(svg):
    """(stage, id) of every part and wire in the drawing."""
    return re.findall(r'data-stage="([^"]*)" data-id="([^"]*)"', svg)


def id_problems(v, svg):
    """Ids drawn twice, and ids with info but no drawing."""
    counts = Counter(id_ for _, id_ in drawn(svg))
    return ([f"{id_}: drawn {n} times" for id_, n in counts.items() if n > 1]
            + [f"{id_}: not drawn" for id_ in v.info if id_ not in counts])


def stray_stages(v, svg):
    """Elements no filter chip selects, and chips that select nothing."""
    chips = {k for k, _, _ in v.stages if k != "all"}
    used = {stage for stage, _ in drawn(svg)}
    return ([f"{id_}: stage {stage!r} has no chip" for stage, id_ in drawn(svg) if stage not in chips]
            + [f"chip {k!r} selects nothing" for k in sorted(chips - used)])
