"""Turns built versions into one standalone HTML page with a version switcher."""

import json
from html import escape

CAPTION = ("Top view, not to scale. The OLED is see-through because it sits over rows 1–5. "
           "The pot and LED are drawn lifted so their holes stay visible. Header positions on the boards are "
           "approximate, so match pins by their printed labels. Gold pins are the ones in use.")

STYLE = """
/* Layout: version tabs, then per version a bench-mat figure, and below it the checklist beside the pre-power notes. */
:root {
  --bg:#f3f4f1; --surface:#ffffff; --mat:#e7ebee; --grid:rgba(40,70,100,.07);
  --fg:#1b2127; --muted:#5a636d; --line:#d3d9df; --hover:#eef2f5;
  --bb:#f8f6f0; --bb-edge:#d6d0c2; --bb-trench:#e6e1d4; --case:rgba(16,20,26,.5);
  --accent:#1d6a86;
  --chip-bg:#ffffff; --chip-on:#e2e8ef; --chip-fg:#1b2127; --chip-border:#c0c8d4;
  --display:"Barlow Semi Condensed","Arial Narrow",sans-serif;
  --body:"IBM Plex Sans",system-ui,-apple-system,sans-serif;
  --mono:"IBM Plex Mono",ui-monospace,Menlo,monospace;
}
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) {
  --bg:#111417; --surface:#171b1f; --mat:#1a1f24; --grid:rgba(255,255,255,.035);
  --fg:#e4e7ea; --muted:#9ba4ad; --line:#2b3239; --hover:#20262c;
  --bb:#dedacf; --bb-edge:#b8b1a2; --bb-trench:#cdc7b8; --case:rgba(0,0,0,.6);
  --accent:#71b9d6; --chip-bg:#e9edf2; --chip-on:#c7d1dc; color-scheme:dark; } }
:root[data-theme="dark"] {
  --bg:#111417; --surface:#171b1f; --mat:#1a1f24; --grid:rgba(255,255,255,.035);
  --fg:#e4e7ea; --muted:#9ba4ad; --line:#2b3239; --hover:#20262c;
  --bb:#dedacf; --bb-edge:#b8b1a2; --bb-trench:#cdc7b8; --case:rgba(0,0,0,.6);
  --accent:#71b9d6; --chip-bg:#e9edf2; --chip-on:#c7d1dc; color-scheme:dark; }
* { box-sizing:border-box }
[hidden] { display:none !important }
body { margin:0; background:var(--bg); color:var(--fg); font:15px/1.55 var(--body); }
.wrap { max-width:1180px; margin:0 auto; padding-inline:16px; padding-block:28px 56px; display:grid; gap:22px }
header h1 { font:700 clamp(30px,5vw,44px)/1.05 var(--display); letter-spacing:.01em; margin:0 0 6px; text-wrap:balance }
header p { margin:0; color:var(--muted); max-width:68ch }
.tabs { display:flex; flex-wrap:wrap; gap:0; border:1px solid var(--chip-border); border-radius:10px; overflow:hidden; width:max-content; max-width:100% }
.tab { font:600 14px var(--body); color:var(--chip-fg); background:var(--chip-bg); border:0; border-right:1px solid var(--chip-border); padding:9px 16px; cursor:pointer }
.tab:last-child { border-right:0 }
.tab[aria-pressed="true"] { background:var(--chip-on) }
.version { display:grid; gap:18px }
.version > .blurb { margin:0; max-width:80ch }
.chips { display:flex; flex-wrap:wrap; gap:8px }
.chip { display:inline-flex; align-items:center; gap:7px; font:500 13.5px var(--body); color:var(--chip-fg);
  background:var(--chip-bg); border:1px solid var(--chip-border); border-radius:999px; padding:6px 13px; cursor:pointer }
.chip[aria-pressed="true"] { background:var(--chip-on); border-color:#8f9bab; font-weight:600 }
.tab:focus-visible, .chip:focus-visible, tr:focus-visible, [tabindex]:focus-visible { outline:2px solid var(--accent); outline-offset:2px }
.sw { width:11px; height:11px; border-radius:3px; display:inline-block; flex:none }
figure { margin:0; display:grid; gap:10px }
.mat { background:var(--mat); background-image:linear-gradient(var(--grid) 1px,transparent 1px),linear-gradient(90deg,var(--grid) 1px,transparent 1px);
  background-size:22px 22px; border:1px solid var(--line); border-radius:14px; overflow-x:auto; padding:10px }
.map { display:block; width:100%; min-width:740px; height:auto }
.info { font:500 14px var(--body); min-height:1.6em }
.info b { font-family:var(--mono); font-weight:600 }
.info .hint { color:var(--muted) }
figcaption { color:var(--muted); font-size:13px; max-width:90ch }
.t-bb { fill:#70747a; font:500 8px var(--mono) }
.t-rail { fill:#70747a; font:600 11px var(--mono) }
.t-silk { fill:#e8ecef; font:600 9.5px var(--mono) }
.t-silk2 { fill:#aab4be; font:500 8.5px var(--mono) }
.t-silk-big { fill:#e8ecef; font:700 14px var(--display); letter-spacing:.04em }
.t-can { fill:#3a4048; font:700 13px var(--display); letter-spacing:.04em }
.t-can2 { fill:#5e6670; font:500 9px var(--mono) }
.t-pin { font:600 7px var(--mono) }
.t-val { fill:#3d4148; font:700 8px var(--mono) }
.t-val-mat { fill:var(--fg); font:700 9px var(--mono) }
.t-pin-s { font:600 5.6px var(--mono); letter-spacing:-.02em }
.t-oled { fill:#2c4a6e; font:600 10px var(--mono); letter-spacing:.04em }
.t-cap { fill:#e7ebee; font:700 11px var(--mono) }
.t-padname { fill:#5b5f66; font:600 8.5px var(--mono); letter-spacing:.05em; text-transform:uppercase }
.t-led { fill:var(--fg); font:700 15px var(--mono) }
.t-lug { fill:var(--muted); font:600 11px var(--mono) }
.t-lbl { fill:var(--fg); font:700 17px var(--display); letter-spacing:.03em }
.t-sub { fill:var(--muted); font:500 11px var(--body) }
.t-zone { fill:var(--muted); font:700 11px var(--mono); letter-spacing:.12em }
.t-mod { fill:#e6eef8; font:600 8.5px var(--mono) }
.t-mod-s { fill:#b9cbe3; font:500 7px var(--mono) }
.t-chip { fill:#d6dbe0; font:600 8.5px var(--mono) }
.t-fsr { fill:#e7ebee; font:600 7.5px var(--mono); text-transform:uppercase; letter-spacing:.04em }
.t-inset { fill:var(--fg); font:600 13px var(--body) }
.t-inset-s { fill:var(--muted); font:500 11px var(--body) }
.wire .hit { fill:none; stroke:transparent; stroke-width:16; pointer-events:stroke }
.wire .case { fill:none; stroke:var(--case); stroke-width:8; stroke-linecap:round; stroke-linejoin:round }
.wire .core { fill:none; stroke-width:4.4; stroke-linecap:round; stroke-linejoin:round }
.wire .ring { opacity:0 }
.wire, .part { cursor:pointer; outline:none }
.map [data-stage] { transition:opacity .15s }
%FILTERS%
.map.focus [data-id]:not(.hot) { opacity:.1 }
.map .hot { opacity:1 !important }
.map .hot .core { stroke-width:5.6 }
.map .hot .ring { opacity:1 }
@media (prefers-reduced-motion: reduce) { .map [data-stage] { transition:none } }
.lower { display:grid; grid-template-columns:minmax(0,1.5fr) minmax(0,1fr); gap:28px; align-items:start }
@media (max-width:860px) { .lower { grid-template-columns:minmax(0,1fr) } }
h2 { font:700 24px/1.1 var(--display); letter-spacing:.02em; margin:0 0 4px }
.sub { color:var(--muted); margin:0 0 14px; font-size:14px }
.stage { margin-bottom:18px }
.stage h3 { display:flex; align-items:center; gap:8px; font:700 17px var(--display); letter-spacing:.03em; margin:0 0 2px }
.stage .note { margin:0 0 8px; color:var(--muted); font-size:13.5px; max-width:70ch }
.tbl { overflow-x:auto; border:1px solid var(--line); border-radius:10px; background:var(--surface) }
table { width:100%; border-collapse:collapse; font-size:14px }
th { text-align:left; font:600 11px var(--body); letter-spacing:.06em; text-transform:uppercase; color:var(--muted); padding:8px 10px; border-bottom:1px solid var(--line) }
td { padding:8px 10px; border-bottom:1px solid var(--line); vertical-align:top }
tbody tr:last-child td { border-bottom:0 }
tbody tr { cursor:pointer }
tbody tr:hover, tbody tr.hot { background:var(--hover) }
td.spot { font:500 13px var(--mono) }
td.dest b { font-family:var(--mono); font-weight:600 }
td.what { font-weight:500 }
.ck { width:34px }
.ck input { width:17px; height:17px; accent-color:var(--accent); margin:2px 0 0 }
tr.done td.what, tr.done td.spot, tr.done td.dest { color:var(--muted) }
.vh { position:absolute; width:1px; height:1px; overflow:hidden; clip:rect(0 0 0 0) }
.count { font:600 13px var(--mono); color:var(--muted) }
.notes { display:grid; gap:14px }
.card { background:var(--surface); border:1px solid var(--line); border-radius:12px; padding:14px 16px }
.card h3 { margin:0 0 4px; font:700 16px var(--display); letter-spacing:.03em }
.card p { margin:0; font-size:14px }
.card p + p { margin-top:6px }
.card code { font:500 13px var(--mono); background:var(--hover); padding:1px 5px; border-radius:4px }
.card svg { display:block; width:100%; max-width:340px; height:auto; margin:8px auto 2px }
.reset { font:500 13px var(--body); color:var(--chip-fg); background:var(--chip-bg); border:1px solid var(--chip-border); border-radius:8px; padding:5px 11px; cursor:pointer }
.head-row { display:flex; justify-content:space-between; align-items:baseline; gap:12px; flex-wrap:wrap }
"""

SCRIPT = """
(() => {
  const INFO = %INFO%;
  const HINT = '<span class="hint">Tap or hover a wire to see both ends.</span>';
  const esc = s => s.replace(/[&<>]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;'})[c]);
  const bold = s => s.replace(/(?<![\\w])(IO\\d+|P\\d\\d|[a-j]\\d{1,2})(?![\\w])/g, '<b>$1</b>');

  function setup(root) {
    const key = root.dataset.version, info = INFO[key];
    const map = root.querySelector('.map'), out = root.querySelector('.info');
    let pinned = null;
    const idsOf = el => el.dataset.ids ? el.dataset.ids.split(' ') : [el.dataset.id];
    function show(ids) {
      map.querySelectorAll('.hot').forEach(el => el.classList.remove('hot'));
      root.querySelectorAll('tbody tr.hot').forEach(el => el.classList.remove('hot'));
      if (!ids || !ids.length) { map.classList.remove('focus'); out.innerHTML = HINT; return; }
      map.classList.add('focus');
      ids.forEach(id => map.querySelectorAll('[data-id="' + id + '"]').forEach(el => el.classList.add('hot')));
      out.innerHTML = ids.filter(id => info[id]).map(id => bold(esc(info[id]))).join(' &nbsp;·&nbsp; ');
    }
    map.querySelectorAll('.wire, .part').forEach(el => {
      const toggle = () => { pinned = (pinned && pinned.join() === idsOf(el).join()) ? null : idsOf(el); show(pinned); };
      el.addEventListener('pointerenter', () => { if (!pinned) show(idsOf(el)); });
      el.addEventListener('pointerleave', () => show(pinned));
      el.addEventListener('click', toggle);
      el.addEventListener('keydown', e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); toggle(); } });
    });
    map.addEventListener('click', e => { if (!e.target.closest('.wire, .part')) { pinned = null; show(null); } });
    root.querySelectorAll('tbody tr').forEach(tr => {
      tr.addEventListener('pointerenter', () => { if (!pinned) { show(idsOf(tr)); tr.classList.add('hot'); } });
      tr.addEventListener('pointerleave', () => show(pinned));
      tr.addEventListener('focus', () => { show(idsOf(tr)); tr.classList.add('hot'); });
      tr.addEventListener('click', e => {
        if (e.target.matches('input')) return;
        pinned = idsOf(tr); show(pinned); tr.classList.add('hot');
        map.scrollIntoView({ block: 'nearest', behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth' });
      });
    });

    const chips = root.querySelectorAll('.chip');
    chips.forEach(chip => chip.addEventListener('click', () => {
      const f = chip.dataset.filter;
      chips.forEach(c => c.setAttribute('aria-pressed', String(c === chip)));
      if (f === 'all') delete map.dataset.filter; else map.dataset.filter = f;
      root.querySelectorAll('section.stage').forEach(s => { s.hidden = f !== 'all' && s.dataset.stage !== f; });
      pinned = null; show(null);
    }));

    // ticks are a per-browser convenience
    const store = 'drumpad-wiring:' + key;
    const boxes = [...root.querySelectorAll('tbody input[type=checkbox]')];
    const count = root.querySelector('.count');
    let saved = {};
    try { saved = JSON.parse(localStorage.getItem(store) || '{}') || {}; } catch (e) { saved = {}; }
    const refresh = () => {
      boxes.forEach(b => b.closest('tr').classList.toggle('done', b.checked));
      count.textContent = boxes.filter(b => b.checked).length + ' of ' + boxes.length + ' checked';
    };
    boxes.forEach(b => {
      b.checked = !!saved[b.id];
      b.addEventListener('change', () => {
        saved[b.id] = b.checked;
        try { localStorage.setItem(store, JSON.stringify(saved)); } catch (e) {}
        refresh();
      });
    });
    root.querySelector('.reset').addEventListener('click', () => {
      boxes.forEach(b => { b.checked = false; }); saved = {};
      try { localStorage.removeItem(store); } catch (e) {}
      refresh();
    });
    refresh();
  }

  const roots = [...document.querySelectorAll('.version')];
  roots.forEach(setup);
  const tabs = [...document.querySelectorAll('.tab')];
  function choose(key) {
    if (!roots.some(r => r.dataset.version === key)) key = roots[0].dataset.version;
    roots.forEach(r => { r.hidden = r.dataset.version !== key; });
    tabs.forEach(t => t.setAttribute('aria-pressed', String(t.dataset.version === key)));
    try { history.replaceState(null, '', '#' + key); } catch (e) {}
  }
  tabs.forEach(t => t.addEventListener('click', () => choose(t.dataset.version)));
  choose(location.hash.slice(1));
})();
"""


def _checklist(v):
    sw = {k: c for k, _, c in v.stages}
    out, n = [], 0
    for stage, title, note, rows in v.sections:
        trs = []
        for part, spot, dest, ids in rows:
            n += 1
            trs.append(f'<tr data-ids="{" ".join(ids)}" tabindex="0"><td class="ck"><input type="checkbox" id="{v.key}-ck{n}" '
                       f'aria-label="Checked on my board: {escape(part)}"></td><td class="what">{part}</td>'
                       f'<td class="spot">{spot}</td><td class="dest">{dest}</td></tr>')
        out.append(f'<section class="stage" data-stage="{stage}"><h3><span class="sw" style="background:{sw[stage]}"></span>{title}</h3>'
                   f'<p class="note">{note}</p><div class="tbl"><table><thead><tr><th class="ck"><span class="vh">Checked</span></th>'
                   f'<th>Part</th><th>Connects at</th><th>Goes to</th></tr></thead><tbody>{"".join(trs)}</tbody></table></div></section>')
    return "\n".join(out)


def _version(v, svg, first):
    chips = "".join(
        f'<button type="button" class="chip" data-filter="{k}" aria-pressed="{str(k == "all").lower()}">'
        + (f'<span class="sw" style="background:{c}"></span>' if c else "") + f"{label}</button>"
        for k, label, c in v.stages)
    notes = "".join(f'<div class="card"><h3>{t}</h3>{body}</div>' for t, body in v.notes)
    return f'''<section class="version" data-version="{v.key}" aria-label="{escape(v.title)}"{"" if first else " hidden"}>
  <p class="blurb">{v.blurb}</p>
  <div class="chips" role="group" aria-label="Show one stage">{chips}</div>
  <figure>
    <div class="mat"><svg class="map" viewBox="{v.x0} 0 {v.width} {v.height}" role="img" aria-label="{escape(v.title)}: top view of every wire, from the ESP32 board down to the breadboard and beyond.">
{svg}
    </svg></div>
    <div class="info" aria-live="polite"><span class="hint">Tap or hover a wire to see both ends.</span></div>
    <figcaption>{CAPTION}</figcaption>
  </figure>
  <div class="lower">
    <div>
      <div class="head-row"><h2>Every connection</h2><span class="count"></span></div>
      <p class="sub">Tick each row once you've confirmed it on your board. The ticks stay in this browser only.</p>
      {_checklist(v)}
      <button type="button" class="reset">Clear all ticks</button>
    </div>
    <aside class="notes"><h2>Before you power it</h2>{notes}</aside>
  </div>
</section>'''


def render(built):
    """built: [(Version, svg)] in tab order."""
    keys = sorted({k for v, _ in built for k, _, _ in v.stages if k != "all"})
    filters = "\n".join(f'.map[data-filter="{k}"] [data-stage]:not([data-stage="{k}"]) {{ opacity:.1 }}' for k in keys)
    tabs = "".join(f'<button type="button" class="tab" data-version="{v.key}" aria-pressed="{str(i == 0).lower()}">{v.tab}</button>'
                   for i, (v, _) in enumerate(built))
    info = json.dumps({v.key: v.info for v, _ in built}, ensure_ascii=False)
    return f'''<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Drumpad Wiring Map</title>
<!-- Generated by tools/wiring_map/build.py. Edit the generator, not this file. -->
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow+Semi+Condensed:wght@600;700&family=IBM+Plex+Mono:wght@500;600&family=IBM+Plex+Sans:wght@400;500;600&display=swap">
<style>{STYLE.replace("%FILTERS%", filters)}</style>
</head>
<body>
<div class="wrap">
<header>
  <h1>Drumpad Wiring Map</h1>
  <p>Every wire on the breadboard, the ESP32 board and beyond. Pick a version, then tap a wire, a part or a row in the list to see where both ends go.</p>
</header>
<div class="tabs" role="group" aria-label="Version">{tabs}</div>
{"".join(_version(v, svg, i == 0) for i, (v, svg) in enumerate(built))}
</div>
<script>{SCRIPT.replace("%INFO%", info)}</script>
</body>
</html>
'''
