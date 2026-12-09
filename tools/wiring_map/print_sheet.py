#!/usr/bin/env python3
"""Renders docs/wiring-<version>.pdf: a print-ready wiring sheet per version.

    python3 tools/wiring_map/print_sheet.py

Page 1 is the drawing, page 2 the connection list with tick boxes. The page is
210 × 279.4 mm, which fits on both A4 and US Letter at 100%. Needs Google
Chrome; run build.py first and refresh the PDFs whenever the wiring changes.
"""

import pathlib
import tempfile
from html import escape

import build
from chrome import headless
from page import CAPTION, STYLE

ROOT = pathlib.Path(__file__).resolve().parents[2]
DOCS = ROOT / "docs"

ORIENTATION = ("ESP32 board turned 180°: POWER on the right, PHONES on the left, both headers facing the "
               "breadboard. Breadboard rows 1–30 run left to right.")
FOOTER = "github.com/phin/drumpad · tap-to-trace version: docs/wiring-map.html"

PRINT_STYLE = """
@page { size:210mm 279.4mm; margin:8mm 10mm }
html { -webkit-print-color-adjust:exact; print-color-adjust:exact }
body { background:#fff; font:9.5pt/1.4 var(--body) }
.sheet { break-after:page }
.sheet:last-child { break-after:auto }
.top { display:flex; justify-content:space-between; align-items:flex-end; gap:6mm;
  border-bottom:1.5px solid var(--fg); padding-bottom:3mm; margin-bottom:3.5mm }
h1 { font:700 21pt/1.05 var(--display); letter-spacing:.01em; margin:0 }
.top p { margin:1.5mm 0 0; color:var(--muted); font-size:8.5pt; max-width:125mm }
.dip { flex:none; border:1.5px solid var(--fg); border-radius:2mm; padding:2mm 3mm; width:56mm }
.dip h3 { margin:0; font:700 8pt var(--body); letter-spacing:.08em; text-transform:uppercase; color:var(--muted) }
.dip p { margin:.5mm 0 0; font-size:7.5pt; line-height:1.3; color:var(--muted) }
.dip b { display:block; margin-bottom:.8mm; font:700 9.5pt var(--mono); color:var(--fg); white-space:nowrap }
.board { border:1px solid var(--line); border-radius:3mm; padding:1.5mm }
svg.drawing { display:block; width:100%; height:auto; max-height:186mm }
.legend { display:flex; flex-wrap:wrap; gap:1.5mm 5mm; margin:3mm 0 1.5mm; font:500 8.5pt var(--body) }
.legend span { display:inline-flex; align-items:center; gap:1.5mm }
.caption { margin:0; color:var(--muted); font-size:7.5pt }
.foot { margin-top:3mm; color:var(--muted); font:500 7pt var(--mono) }
h2 { font:700 16pt/1.1 var(--display); letter-spacing:.02em; margin:0 }
.lead { margin:1mm 0 0; color:var(--muted); font-size:8.5pt }
table.rows { width:100%; margin-top:2.5mm; border-collapse:collapse; font-size:7.6pt; line-height:1.2; table-layout:fixed }
table.rows th { text-align:left; font:600 6.5pt var(--body); letter-spacing:.06em; text-transform:uppercase; color:var(--muted);
  padding:.6mm 1.6mm; border-bottom:1px solid var(--fg) }
table.rows td { padding:.4mm 1.6mm; border-bottom:.5px solid var(--line); vertical-align:top }
table.rows tbody { break-inside:avoid }
table.rows tr.group td { padding-top:1.5mm; border-bottom:1px solid var(--fg) }
tr.group b { font:700 10.5pt var(--display); letter-spacing:.03em; margin:0 1.2mm }
tr.group span.note { color:var(--muted); font-size:7pt }
tr.group .sw { vertical-align:-.3mm }
table.rows .ck { width:6mm; padding-right:0 }
table.rows .what { width:32% }
table.rows .spot { width:31%; font:500 7.1pt var(--mono) }
.box { display:inline-block; width:3.1mm; height:3.1mm; border:1px solid var(--fg); border-radius:.6mm; vertical-align:-.5mm }
"""


def _legend(v):
    return "".join(f'<span><span class="sw" style="background:{c}"></span>{label}</span>'
                   for k, label, c in v.stages if k != "all")


def _dip(v):
    body = dict(v.notes).get("DIP switches")
    return f'<div class="dip"><h3>DIP switches</h3>{body}</div>' if body else ""


def _drawing_page(v, svg):
    return f'''<section class="sheet">
  <div class="top"><div><h1>Drumpad wiring · {v.title}</h1><p>{v.blurb}</p><p>{ORIENTATION}</p></div>{_dip(v)}</div>
  <div class="board"><svg class="drawing" viewBox="{v.x0} 0 {v.width} {v.height}" role="img" aria-label="{escape(v.title)}">
{svg}
  </svg></div>
  <div class="legend">{_legend(v)}</div>
  <p class="caption">{CAPTION}</p>
  <div class="foot">{FOOTER}</div>
</section>'''


def _stage(sw, stage, title, note, rows):
    """One stage as a table body: a heading row, then a row per connection."""
    trs = "".join(f'<tr><td class="ck"><span class="box"></span></td><td class="what">{part}</td>'
                  f'<td class="spot">{spot}</td><td>{dest}</td></tr>' for part, spot, dest, _ in rows)
    return (f'<tbody><tr class="group"><td colspan="4"><span class="sw" style="background:{sw[stage]}"></span>'
            f'<b>{title}</b><span class="note">{note}</span></td></tr>{trs}</tbody>')


def _list_page(v):
    sw = {k: c for k, _, c in v.stages}
    stages = "\n".join(_stage(sw, *s) for s in v.sections)
    return f'''<section class="sheet">
  <h2>Every connection · {v.title}</h2>
  <p class="lead">Tick each row once you've checked it on your board, with the power off.</p>
  <table class="rows"><thead><tr><th class="ck"></th><th class="what">Part</th><th class="spot">Connects at</th><th>Goes to</th></tr></thead>
  {stages}
  </table>
</section>'''


def html(v, svg):
    """One version's print sheet: a standalone page with no script and no form controls."""
    return f'''<!doctype html>
<html lang="en" data-theme="light">
<head>
<meta charset="utf-8">
<title>Drumpad wiring · {escape(v.title)}</title>
<!-- Generated by tools/wiring_map/print_sheet.py. Edit the generator, not this file. -->
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow+Semi+Condensed:wght@600;700&family=IBM+Plex+Mono:wght@500;600&family=IBM+Plex+Sans:wght@400;500;600&display=swap">
<style>{STYLE.replace("%FILTERS%", "")}{PRINT_STYLE}</style>
</head>
<body>
{_drawing_page(v, svg)}
{_list_page(v)}
</body>
</html>
'''


def main():
    with tempfile.TemporaryDirectory() as tmp:
        for v, svg in build.versions():
            page = pathlib.Path(tmp) / f"{v.key}.html"
            page.write_text(html(v, svg), encoding="utf-8")
            out = DOCS / f"wiring-{v.key}.pdf"
            headless(page.as_uri(), "--no-pdf-header-footer", f"--print-to-pdf={out}")
            print(f"wrote {out.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
