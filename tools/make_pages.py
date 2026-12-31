#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build THE GRID static site for GitHub Pages (https://rexdoniz.github.io/theGrid-fm-1/):

  index.html                  Animated TRON: Legacy landing page (Spanish)
  vst/index.html              Dedicated THE GRID VST3 / CLAP / Standalone downloads & guide
  emu/                        THE GRID interactive WebAssembly emulator (from ./build.sh --web)
  fonts/                      Barlow webfonts loaded by emu/ and pages
  words/                      FM-1 Screen Reader words files (app/web/words)
  img/                        Screenshots (docs/img/screen-grid.png)
  install/index.html          Web MIDI installer (only when --pkg and --version are provided)
  firmware/tron-VERSION.fwsc  Release firmware package + m-bootloader (when --pkg is provided)

Usage:
  python3 tools/make_pages.py --emu-only --out app/build/pages
  python3 tools/make_pages.py --pkg app/build/tron-0.2.0.fwsc --version 0.2.0 --out app/build/pages
  python3 tools/make_pages.py app/build/tron-0.2.0.fwsc 0.2.0 app/build/pages
"""
import argparse
import hashlib
import html
import json
import re
import shutil
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
BASE = SRC / "base"
sys.path.insert(0, str(BASE / "tools"))
from make_site import MBOOT_VERSION, product_of, read_conf, strip_module  # noqa: E402

REPO = "https://github.com/RexDoniz/theGrid-fm-1"
REPO_SLUG = "RexDoniz/theGrid-fm-1"


def load_rex_sig_json() -> str:
    """Parse app/rex_sig.h 2-bit bitmap so web pages render the exact creator signature."""
    sig_h = SRC / "app" / "rex_sig.h"
    if not sig_h.is_file():
        return json.dumps({"w": 0, "h": 0, "data": []})
    txt = sig_h.read_text(encoding="utf-8")
    mw = re.search(r"#define\s+REX_SIG_W\s+(\d+)", txt)
    mh = re.search(r"#define\s+REX_SIG_H\s+(\d+)", txt)
    vals = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]+)u?", txt)]
    if not mw or not mh or not vals:
        return json.dumps({"w": 0, "h": 0, "data": []})
    return json.dumps({"w": int(mw.group(1)), "h": int(mh.group(1)), "data": vals}, separators=(",", ":"))


SHARED_CSS = """
:root {
  --bg: #000000;
  --panel: rgba(4, 19, 32, 0.88);
  --panel-hi: rgba(8, 34, 54, 0.94);
  --grid: #003b5c;
  --grid-hi: #0080b2;
  --cyan: #00f0ff;
  --cyan-hot: #d7feff;
  --clu: #ff6a00;
  --clu-hot: #ffe8b9;
  --text: #e4faff;
  --muted: #82b0c9;
  --chamfer: polygon(12px 0, 100% 0, 100% calc(100% - 12px), calc(100% - 12px) 100%, 0 100%, 0 12px);
  --chamfer-sm: polygon(8px 0, 100% 0, 100% calc(100% - 8px), calc(100% - 8px) 100%, 0 100%, 0 8px);
  color-scheme: dark;
}
* { box-sizing: border-box; }
html { scroll-behavior: smooth; }
body {
  margin: 0;
  min-height: 100vh;
  background: #000000;
  color: var(--text);
  font: 400 16px/1.6 "Barlow", system-ui, -apple-system, sans-serif;
  padding: 36px 18px 64px;
  overflow-x: hidden;
  position: relative;
}
#tron-bg {
  position: fixed;
  inset: 0;
  width: 100%;
  height: 100%;
  z-index: 0;
  pointer-events: none;
  opacity: 0.92;
}
.scanlines {
  position: fixed;
  inset: 0;
  z-index: 1;
  pointer-events: none;
  background: repeating-linear-gradient(
    to bottom,
    rgba(0, 240, 255, 0.018) 0px,
    rgba(0, 240, 255, 0.018) 1px,
    transparent 1px,
    transparent 4px
  );
}
main {
  position: relative;
  z-index: 2;
  max-width: 58rem;
  margin: 0 auto;
}
.topbar-nav {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 18px;
  animation: tronReveal 0.45s cubic-bezier(.16,1,.3,1) both;
}
.topbar-nav a {
  text-decoration: none;
  font: 600 0.8rem/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: 0.1em;
  text-transform: uppercase;
  color: var(--muted);
  border: 1px solid var(--grid);
  background: rgba(2, 12, 22, 0.82);
  padding: 7px 12px;
  clip-path: var(--chamfer-sm);
  transition: color .18s, border-color .18s, background .18s, transform .18s;
}
.topbar-nav a:hover, .topbar-nav a.active {
  color: var(--cyan-hot);
  border-color: var(--cyan);
  background: rgba(0, 59, 92, 0.45);
  transform: translateY(-1px);
}
.badge {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  font: 600 .78rem/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .16em;
  text-transform: uppercase;
  color: var(--cyan);
  border: 1px solid var(--grid-hi);
  background: rgba(0, 240, 255, .08);
  padding: 7px 14px;
  margin-bottom: 14px;
  clip-path: var(--chamfer-sm);
  backdrop-filter: blur(6px);
  animation: tronReveal 0.4s ease both;
}
.beacon {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: var(--cyan);
  box-shadow: 0 0 8px var(--cyan), 0 0 16px var(--cyan);
  animation: beaconPulse 2s ease-in-out infinite;
}
.beacon.amber {
  background: var(--clu);
  box-shadow: 0 0 8px var(--clu), 0 0 16px var(--clu);
}
h1 {
  font: 700 clamp(2.6rem, 7vw, 4.3rem)/0.98 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .15em;
  margin: 0 0 .35rem;
  color: var(--cyan-hot);
  text-shadow: 0 0 16px rgba(0, 240, 255, .58), 0 0 42px rgba(0, 128, 178, .38);
  animation: tronReveal 0.55s cubic-bezier(.16,1,.3,1) 0.05s both, titleGlow 4.5s ease-in-out infinite alternate;
}
.sub {
  font: 600 .96rem/1.4 "Barlow Semi Condensed", sans-serif;
  text-transform: uppercase;
  letter-spacing: .15em;
  color: var(--clu);
  margin: 0 0 1.2rem;
  padding-bottom: 1rem;
  position: relative;
  animation: tronReveal 0.55s ease 0.1s both;
}
.sub::after {
  content: "";
  position: absolute;
  left: 0;
  right: 0;
  bottom: 0;
  height: 2px;
  background: linear-gradient(90deg, transparent, var(--cyan), var(--cyan-hot), var(--clu), transparent);
  background-size: 220% 100%;
  box-shadow: 0 0 12px rgba(0, 240, 255, .65);
  animation: laserSweep 4.8s linear infinite;
}
.hero {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 24px;
  align-items: center;
  margin-bottom: 1.8rem;
  padding: 20px;
  background: var(--panel);
  border: 1px solid rgba(0, 128, 178, 0.72);
  clip-path: var(--chamfer);
  backdrop-filter: blur(8px);
  box-shadow: inset 0 0 36px rgba(0, 240, 255, 0.06);
  animation: tronReveal 0.6s cubic-bezier(.16,1,.3,1) 0.12s both;
}
.hero img {
  width: 220px;
  height: 220px;
  image-rendering: pixelated;
  border: 1px solid var(--cyan);
  box-shadow: 0 0 26px rgba(0, 240, 255, .28), 0 0 2px #fff;
  transition: transform 0.3s ease, box-shadow 0.3s ease;
}
.hero img:hover {
  transform: scale(1.035);
  box-shadow: 0 0 34px rgba(0, 240, 255, .52), 0 0 14px rgba(255, 106, 0, .28);
}
@media (max-width: 720px) {
  .hero { grid-template-columns: 1fr; }
  .hero img { width: 200px; height: 200px; }
}
.lede { font-size: 1.07rem; color: var(--text); max-width: 44rem; margin: 0; }
.ways {
  display: grid;
  gap: 12px;
  margin: 0 0 2.2rem;
  animation: tronReveal 0.65s cubic-bezier(.16,1,.3,1) 0.18s both;
}
.ways a, .dl-card {
  position: relative;
  display: block;
  overflow: hidden;
  text-decoration: none;
  color: var(--text);
  background: var(--panel);
  border: 1px solid var(--grid-hi);
  padding: 16px 20px;
  clip-path: var(--chamfer);
  backdrop-filter: blur(8px);
  transition: border-color .2s, background .2s, transform .2s, box-shadow .2s;
}
.ways a::before, .dl-card::before {
  content: "";
  position: absolute;
  top: 0;
  left: -120%;
  width: 60%;
  height: 100%;
  background: linear-gradient(120deg, transparent, rgba(0, 240, 255, 0.18), transparent);
  transform: skewX(-22deg);
  transition: left 0.55s ease;
  pointer-events: none;
}
.ways a:hover::before, .dl-card:hover::before {
  left: 160%;
}
.ways a.primary {
  background: linear-gradient(135deg, rgba(0, 240, 255, .20), rgba(0, 44, 72, .72));
  border-color: var(--cyan);
  box-shadow: 0 0 24px rgba(0, 240, 255, .18);
}
.ways a.vst-cta {
  background: linear-gradient(135deg, rgba(255, 106, 0, .18), rgba(4, 24, 42, .86) 55%, rgba(0, 240, 255, .12));
  border-color: rgba(255, 106, 0, .82);
  box-shadow: 0 0 22px rgba(255, 106, 0, .16);
}
.ways a:hover, .ways a:focus-visible, .dl-card:hover, .dl-card:focus-visible {
  background: var(--panel-hi);
  border-color: var(--cyan);
  transform: translateY(-2px);
  box-shadow: 0 0 28px rgba(0, 240, 255, .28);
  outline: none;
}
.ways a.primary:hover, .ways a.vst-cta:hover, .dl-card.featured:hover {
  border-color: var(--clu);
  box-shadow: 0 0 30px rgba(255, 106, 0, .34);
}
.ways strong, .dl-card strong {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  font: 700 1.15rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .07em;
  text-transform: uppercase;
  color: var(--cyan-hot);
  margin-bottom: 4px;
}
.ways a.primary strong { color: var(--cyan); }
.ways a.vst-cta strong { color: var(--clu-hot); }
.pill {
  font: 600 0.68rem/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  padding: 4px 8px;
  border: 1px solid var(--cyan);
  color: var(--cyan-hot);
  background: rgba(0, 240, 255, 0.12);
}
.pill.amber {
  border-color: var(--clu);
  color: var(--clu-hot);
  background: rgba(255, 106, 0, 0.18);
}
.ways span, .dl-card span { display: block; color: var(--muted); font-size: .95rem; }
h2 {
  font: 700 1.18rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .13em;
  text-transform: uppercase;
  color: var(--cyan);
  margin: 2.3rem 0 .95rem;
  padding-top: .95rem;
  border-top: 1px solid var(--grid);
  text-shadow: 0 0 12px rgba(0, 240, 255, .28);
}
.grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(225px, 1fr));
  gap: 12px;
}
.dl-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(245px, 1fr));
  gap: 14px;
  margin-bottom: 1.4rem;
}
.dl-card .meta {
  margin-top: 8px;
  font: 600 0.78rem/1.2 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  color: var(--cyan);
}
.dl-card.featured {
  border-color: rgba(0, 240, 255, 0.9);
  background: linear-gradient(145deg, rgba(0, 240, 255, 0.13), rgba(4, 19, 32, 0.92));
}
.dl-card.checksum {
  border-color: rgba(255, 106, 0, 0.55);
}
.dl-card.checksum .meta { color: var(--clu-hot); }
.card {
  background: var(--panel);
  border: 1px solid var(--grid);
  padding: 15px 17px;
  clip-path: var(--chamfer-sm);
  backdrop-filter: blur(6px);
  transition: border-color .2s, transform .2s, box-shadow .2s;
}
.card:hover {
  border-color: var(--cyan);
  transform: translateY(-2px);
  box-shadow: 0 0 20px rgba(0, 240, 255, 0.15);
}
.card h3 {
  margin: 0 0 5px;
  font: 700 .98rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .09em;
  text-transform: uppercase;
  color: var(--clu-hot);
}
.card p { margin: 0; font-size: .92rem; color: var(--muted); }
.card code { display: inline-block; margin-top: 4px; word-break: break-all; }
table {
  width: 100%;
  border-collapse: collapse;
  font-size: .94rem;
  background: var(--panel);
  border: 1px solid var(--grid);
  backdrop-filter: blur(6px);
}
th, td {
  text-align: left;
  padding: 10px 13px;
  border-bottom: 1px solid rgba(0, 59, 92, .7);
}
th {
  font: 600 .82rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .1em;
  text-transform: uppercase;
  color: var(--cyan);
  background: rgba(0, 59, 92, .42);
}
code {
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-size: .87em;
  color: var(--cyan-hot);
  background: rgba(0, 59, 92, .48);
  padding: 1px 5px;
}
ol.steps {
  margin: 0 0 1.2rem;
  padding: 16px 18px 16px 36px;
  background: var(--panel);
  border: 1px solid var(--grid);
  clip-path: var(--chamfer-sm);
  backdrop-filter: blur(6px);
}
ol.steps li { margin: 0 0 .55rem; color: var(--text); }
ol.steps li:last-child { margin-bottom: 0; }
.note {
  background: rgba(255, 106, 0, .10);
  border: 1px solid rgba(255, 106, 0, .55);
  padding: 12px 16px;
  font-size: .93rem;
  color: var(--clu-hot);
  margin: 0 0 1.2rem;
  clip-path: var(--chamfer-sm);
  backdrop-filter: blur(6px);
}
.details-box {
  background: var(--panel);
  border: 1px solid var(--grid);
  padding: 12px 16px;
  margin: 0 0 1rem;
  clip-path: var(--chamfer-sm);
  backdrop-filter: blur(6px);
}
.details-box summary {
  cursor: pointer;
  font: 600 .98rem/1.3 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .06em;
  text-transform: uppercase;
  color: var(--cyan);
}
.details-box p, .details-box pre { margin: .7rem 0 0; font-size: .92rem; color: var(--muted); }
.details-box pre {
  background: rgba(2, 9, 18, 0.94);
  border: 1px solid var(--grid);
  padding: 10px 12px;
  overflow-x: auto;
  color: var(--cyan-hot);
}
.vst-banner {
  position: relative;
  width: 100%;
  height: 118px;
  border: 1px solid rgba(0, 240, 255, 0.65);
  background: #00040d;
  clip-path: var(--chamfer);
  overflow: hidden;
  margin-bottom: 1.5rem;
  box-shadow: 0 0 28px rgba(0, 240, 255, 0.16);
}
#vst-spec { width: 100%; height: 100%; display: block; }
.rel-list { display: grid; gap: 12px; margin: 0 0 1rem; }
.rel-item {
  background: var(--panel);
  border: 1px solid var(--grid-hi);
  clip-path: var(--chamfer-sm);
  backdrop-filter: blur(8px);
  overflow: hidden;
}
.rel-item.latest {
  border-color: rgba(0, 240, 255, 0.85);
  box-shadow: 0 0 20px rgba(0, 240, 255, 0.12);
}
.rel-item summary {
  list-style: none;
  cursor: pointer;
  padding: 13px 16px;
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  transition: background .18s;
}
.rel-item summary::-webkit-details-marker { display: none; }
.rel-item summary:hover { background: var(--panel-hi); }
.rel-head {
  display: flex;
  align-items: center;
  gap: 10px;
  font: 700 1.05rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .08em;
  text-transform: uppercase;
  color: var(--cyan-hot);
}
.rel-date { font: 400 0.82rem/1 "Barlow", sans-serif; color: var(--muted); letter-spacing: 0.02em; text-transform: none; }
.rel-badges { display: flex; flex-wrap: wrap; gap: 6px; }
.rel-body {
  padding: 4px 16px 15px;
  border-top: 1px solid rgba(0, 59, 92, 0.72);
  color: var(--text);
  font-size: 0.92rem;
}
.rel-body h3, .rel-body h4 {
  font: 700 0.92rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: 0.09em;
  text-transform: uppercase;
  color: var(--clu-hot);
  margin: 0.9rem 0 0.35rem;
}
.rel-body p { margin: 0.45rem 0; color: var(--muted); }
.rel-body ul, .rel-body ol { margin: 0.35rem 0 0.65rem; padding-left: 1.35rem; color: var(--text); }
.rel-body li { margin: 0.22rem 0; }
.rel-body a { color: var(--cyan); }
.rel-link {
  display: inline-block;
  margin-top: 8px;
  font: 600 0.82rem/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: 0.09em;
  text-transform: uppercase;
  color: var(--clu-hot);
  text-decoration: none;
}
.rel-link:hover { color: var(--cyan-hot); }
footer {
  margin-top: 2.8rem;
  padding-top: 1.2rem;
  border-top: 1px solid var(--grid);
  color: var(--muted);
  font-size: .88rem;
  display: flex;
  flex-wrap: wrap;
  gap: 18px;
  align-items: center;
  justify-content: space-between;
}
footer p { margin: 0; max-width: 42rem; }
footer a { color: var(--cyan); }
.rex-credit {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 4px;
  padding: 6px 10px;
  border: 1px solid rgba(255, 106, 0, 0.35);
  background: rgba(18, 8, 0, 0.55);
  clip-path: var(--chamfer-sm);
}
.rex-credit span {
  font: 600 0.66rem/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: 0.18em;
  text-transform: uppercase;
  color: var(--clu-hot);
}
canvas.rex-sig { display: block; width: 76px; height: 65px; }
@keyframes tronReveal {
  from { opacity: 0; transform: translateY(14px); }
  to { opacity: 1; transform: translateY(0); }
}
@keyframes laserSweep {
  0% { background-position: 0% 50%; }
  100% { background-position: 220% 50%; }
}
@keyframes beaconPulse {
  0%, 100% { transform: scale(1); opacity: 1; }
  50% { transform: scale(1.38); opacity: 0.65; }
}
@keyframes titleGlow {
  from { text-shadow: 0 0 14px rgba(0, 240, 255, .50), 0 0 36px rgba(0, 128, 178, .32); }
  to   { text-shadow: 0 0 22px rgba(0, 240, 255, .82), 0 0 56px rgba(0, 240, 255, .42), 0 0 4px rgba(255, 106, 0, .28); }
}
@media (prefers-reduced-motion: reduce) {
  *, *::before, *::after {
    animation-duration: 0.01ms !important;
    animation-iteration-count: 1 !important;
    transition-duration: 0.01ms !important;
  }
}
"""

SHARED_JS = """
(function() {
  const reduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  /* 1. Render glowing REX creator signature directly from app/rex_sig.h bytes */
  const SIG = __REX_SIG_JSON__;
  document.querySelectorAll('canvas.rex-sig').forEach(cv => {
    if (!SIG.w || !SIG.h) return;
    const pad = 4;
    const W = SIG.w + pad * 2, H = SIG.h + pad * 2;
    cv.width = W * 2; cv.height = H * 2;
    const ctx = cv.getContext('2d');
    const img = ctx.createImageData(W, H);
    const sample = (x, y) => {
      if (x < 0 || y < 0 || x >= SIG.w || y >= SIG.h) return 0;
      const idx = y * SIG.w + x;
      return (SIG.data[idx >> 2] >> ((idx & 3) * 2)) & 3;
    };
    for (let oy = 0; oy < H; oy++) {
      for (let ox = 0; ox < W; ox++) {
        const x = ox - pad, y = oy - pad;
        const lvl = sample(x, y);
        let r = 0, g = 0, b = 0, a = 0;
        if (lvl === 3) { r = 255; g = 236; b = 190; a = 255; }
        else if (lvl === 2) { r = 255; g = 148; b = 28; a = 240; }
        else if (lvl === 1) { r = 215; g = 92; b = 0; a = 155; }
        else {
          let glow = 0;
          for (let dy = -2; dy <= 2; dy++) {
            for (let dx = -2; dx <= 2; dx++) {
              const n = sample(x + dx, y + dy);
              if (n >= 2) {
                const d2 = dx * dx + dy * dy;
                if (d2 <= 1) glow += (n === 3 ? 46 : 24);
                else if (d2 <= 4) glow += (n === 3 ? 18 : 9);
              }
            }
          }
          if (glow > 0) { r = 255; g = 106; b = 0; a = Math.min(155, glow); }
        }
        const p = (oy * W + ox) * 4;
        img.data[p] = r; img.data[p + 1] = g; img.data[p + 2] = b; img.data[p + 3] = a;
      }
    }
    const off = document.createElement('canvas');
    off.width = W; off.height = H;
    off.getContext('2d').putImageData(img, 0, 0);
    ctx.imageSmoothingEnabled = true;
    ctx.drawImage(off, 0, 0, cv.width, cv.height);
  });

  /* 2. Full-viewport animated TRON: Legacy 3D Grid + Dual Racing Light Cycles */
  const canvas = document.getElementById('tron-bg');
  if (!canvas) return;
  const ctx = canvas.getContext('2d');
  let W = 0, H = 0, dpr = 1, boost = 0;
  function resize() {
    dpr = Math.min(window.devicePixelRatio || 1, 2);
    W = window.innerWidth; H = window.innerHeight;
    canvas.width = Math.floor(W * dpr);
    canvas.height = Math.floor(H * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }
  resize();
  window.addEventListener('resize', resize);

  document.querySelectorAll('.ways a, .dl-card').forEach(el => {
    el.addEventListener('mouseenter', () => { boost = 1.0; });
  });

  const makeBike = (x, y, dx, dy, color, hot) => ({
    x, y, dx, dy, color, hot, trail: [{ x, y }], cool: 0
  });
  let bikes = [
    makeBike(W * 0.22, H * 0.72, 2.4, 0, '#00f0ff', '#d7feff'),
    makeBike(W * 0.78, H * 0.80, -2.4, 0, '#ff6a00', '#ffe8b9')
  ];
  const stars = Array.from({ length: 28 }, () => ({
    x: Math.random(), y: Math.random() * 0.42, p: Math.random() * Math.PI * 2, s: 0.6 + Math.random() * 1.4
  }));
  let sparks = [];
  let gridPhase = 0;

  function turnBike(b, horizY) {
    const step = 2.4 + boost * 1.6;
    if (Math.abs(b.dx) > 0.1) {
      const up = b.y - horizY > (H - b.y) + 40 ? true : (H - b.y > b.y - horizY + 40 ? false : Math.random() < 0.5);
      b.dx = 0; b.dy = up ? -step : step;
    } else {
      const left = b.x > W - b.x + 80 ? true : (W - b.x > b.x + 80 ? false : Math.random() < 0.5);
      b.dx = left ? -step : step; b.dy = 0;
    }
    b.trail.push({ x: b.x, y: b.y });
    if (b.trail.length > 26) b.trail.shift();
    b.cool = 28;
  }

  function frame() {
    const horizY = H * 0.52;
    ctx.fillStyle = '#000000';
    ctx.fillRect(0, 0, W, H);

    /* Atmospheric sky gradient */
    const sky = ctx.createLinearGradient(0, 0, 0, horizY);
    sky.addColorStop(0, '#00030b');
    sky.addColorStop(0.65, '#001128');
    sky.addColorStop(1, '#002c4d');
    ctx.fillStyle = sky;
    ctx.fillRect(0, 0, W, horizY);

    /* Twinkling Data Sparks */
    const now = performance.now() * 0.001;
    for (const st of stars) {
      const a = 0.25 + 0.55 * (0.5 + 0.5 * Math.sin(now * 2.2 + st.p));
      ctx.fillStyle = `rgba(180,248,255,${a.toFixed(3)})`;
      ctx.fillRect(st.x * W, st.y * H, st.s, st.s);
    }

    /* Distant horizon glow */
    const hg = ctx.createLinearGradient(0, horizY, 0, horizY + 95);
    hg.addColorStop(0, `rgba(0,240,255,${(0.18 + boost * 0.14).toFixed(3)})`);
    hg.addColorStop(1, 'rgba(0,0,0,0)');
    ctx.fillStyle = hg;
    ctx.fillRect(0, horizY, W, 95);

    /* Perspective 3D grid lines */
    const lines = 16;
    ctx.lineWidth = 1;
    for (let i = -lines; i <= lines; i++) {
      ctx.beginPath();
      ctx.moveTo(W * 0.5 + i * 32, horizY);
      ctx.lineTo(W * 0.5 + i * 185, H);
      ctx.strokeStyle = i === 0 ? 'rgba(0,240,255,0.42)' : 'rgba(0,115,165,0.28)';
      ctx.stroke();
    }
    gridPhase = (gridPhase + (reduced ? 0 : 0.0085 + boost * 0.012)) % 1;
    for (let i = 0; i < 12; i++) {
      const t = (i + gridPhase) / 12;
      const y = horizY + t * t * (H - horizY);
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.lineTo(W, y);
      ctx.strokeStyle = `rgba(0,160,210,${(0.08 + t * 0.34).toFixed(3)})`;
      ctx.stroke();
    }

    /* Blazing horizon beam */
    ctx.fillStyle = 'rgba(0,240,255,0.35)';
    ctx.fillRect(0, horizY - 1.5, W, 3);
    ctx.fillStyle = 'rgba(215,254,255,0.75)';
    ctx.fillRect(0, horizY - 0.5, W, 1);

    /* Light Cycles */
    if (!reduced) {
      for (const b of bikes) {
        if (b.cool > 0) b.cool--;
        b.x += b.dx * (1 + boost * 0.5);
        b.y += b.dy * (1 + boost * 0.5);
        if (b.x < 18 || b.x > W - 18 || b.y < horizY + 14 || b.y > H - 16) {
          turnBike(b, horizY);
          b.x = Math.max(18, Math.min(W - 18, b.x));
          b.y = Math.max(horizY + 14, Math.min(H - 16, b.y));
        } else if (b.cool <= 0 && Math.random() < 0.016) {
          turnBike(b, horizY);
        }
        b.trail[b.trail.length - 1] = { x: b.x, y: b.y };
        ctx.lineCap = 'round';
        for (let i = 0; i < b.trail.length - 1; i++) {
          const a = (i + 1) / b.trail.length;
          ctx.beginPath();
          ctx.moveTo(b.trail[i].x, b.trail[i].y);
          ctx.lineTo(b.trail[i + 1].x, b.trail[i + 1].y);
          ctx.strokeStyle = b.color;
          ctx.globalAlpha = a * 0.28;
          ctx.lineWidth = 6;
          ctx.stroke();
          ctx.globalAlpha = a * 0.85;
          ctx.lineWidth = 1.6;
          ctx.stroke();
        }
        ctx.globalAlpha = 1;
        const rad = ctx.createRadialGradient(b.x, b.y, 1, b.x, b.y, 18);
        rad.addColorStop(0, b.hot);
        rad.addColorStop(0.4, b.color);
        rad.addColorStop(1, 'rgba(0,0,0,0)');
        ctx.fillStyle = rad;
        ctx.beginPath();
        ctx.arc(b.x, b.y, 18, 0, Math.PI * 2);
        ctx.fill();
      }
      const dx = bikes[0].x - bikes[1].x, dy = bikes[0].y - bikes[1].y;
      if (dx * dx + dy * dy < 3200 && sparks.length < 18) {
        const cx = (bikes[0].x + bikes[1].x) * 0.5, cy = (bikes[0].y + bikes[1].y) * 0.5;
        for (let k = 0; k < 10; k++) {
          const ang = (k / 10) * Math.PI * 2;
          sparks.push({ x: cx, y: cy, vx: Math.cos(ang) * 2.8, vy: Math.sin(ang) * 2.2, ttl: 26, c: k % 2 ? '#00f0ff' : '#ff6a00' });
        }
      }
      sparks = sparks.filter(s => {
        s.x += s.vx; s.y += s.vy; s.ttl--;
        ctx.fillStyle = s.c;
        ctx.globalAlpha = Math.max(0, s.ttl / 26);
        ctx.fillRect(s.x - 1.5, s.y - 1.5, 3, 3);
        ctx.globalAlpha = 1;
        return s.ttl > 0;
      });
    }

    boost = Math.max(0, boost - 0.025);
    if (!reduced) requestAnimationFrame(frame);
  }
  frame();

  /* 3. Safe lightweight Markdown renderer for GitHub Release notes */
  function escHtml(s) {
    return String(s || '').replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
  }
  function fmtInline(s) {
    let t = escHtml(s);
    t = t.replace(/`([^`]+)`/g, '<code>$1</code>');
    t = t.replace(/\\*\\*([^*]+)\\*\\*/g, '<strong>$1</strong>');
    t = t.replace(/(^|[^*])\\*([^*]+)\\*/g, '$1<em>$2</em>');
    t = t.replace(/\\[([^\\]]+)\\]\\((https:\\/\\/[^)\\s]+)\\)/g, '<a href="$2" target="_blank" rel="noopener">$1</a>');
    return t;
  }
  window.__gridRenderMd = function(rawMd) {
    const cleaned = String(rawMd || '').replace(/<!--[\\s\\S]*?-->/g, '');
    const lines = cleaned.split(/\\r?\\n/);
    let out = '', inList = '', inCode = false;
    const closeList = () => { if (inList) { out += '</' + inList + '>'; inList = ''; } };
    for (const rawLine of lines) {
      const line = rawLine.trimEnd();
      const tr = line.trim();
      if (tr.startsWith('```')) {
        closeList();
        if (!inCode) { out += '<pre>'; inCode = true; }
        else { out += '</pre>'; inCode = false; }
        continue;
      }
      if (inCode) { out += escHtml(line) + '\\n'; continue; }
      if (tr === '---') { closeList(); out += '<hr style="border:0;border-top:1px solid rgba(0,59,92,.7);margin:0.75rem 0">'; continue; }
      if (!tr || tr.startsWith('|')) { closeList(); continue; }
      if (tr.startsWith('#### ')) { closeList(); out += '<h4>' + fmtInline(tr.slice(5)) + '</h4>'; }
      else if (tr.startsWith('### ')) { closeList(); out += '<h4>' + fmtInline(tr.slice(4)) + '</h4>'; }
      else if (tr.startsWith('## ')) { closeList(); out += '<h3>' + fmtInline(tr.slice(3)) + '</h3>'; }
      else if (/^[-*]\\s+/.test(tr)) {
        if (inList !== 'ul') { closeList(); out += '<ul>'; inList = 'ul'; }
        out += '<li>' + fmtInline(tr.replace(/^[-*]\\s+/, '')) + '</li>';
      } else if (/^\\d+\\.\\s+/.test(tr)) {
        if (inList !== 'ol') { closeList(); out += '<ol>'; inList = 'ol'; }
        out += '<li>' + fmtInline(tr.replace(/^\\d+\\.\\s+/, '')) + '</li>';
      } else {
        closeList();
        out += '<p>' + fmtInline(tr) + '</p>';
      }
    }
    closeList();
    if (inCode) out += '</pre>';
    return out;
  };
  window.__gridEscHtml = escHtml;
})();
"""

LANDING = """<!doctype html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>THE GRID · Sintetizador TRON: Legacy para M-VAVE FM-1 y VST3/CLAP</title>
<meta name="description" content="THE GRID convierte al M-VAVE FM-1 en un sintetizador cinematográfico inspirado en TRON: Legacy y Daft Punk, y también está disponible como plugin VST3 / CLAP / Standalone y emulador web.">
<meta name="theme-color" content="#000000">
<link rel="stylesheet" href="fonts/fonts.css">
<style>__SHARED_CSS__</style>
</head>
<body>
<canvas id="tron-bg" aria-hidden="true"></canvas>
<div class="scanlines" aria-hidden="true"></div>
<main>
  <nav class="topbar-nav" aria-label="Navegación principal">
    <a class="active" href="./">Inicio</a>
    <a href="emu/">Emulador Web</a>
    <a href="vst/">VST / CLAP</a>
    <a href="#instalar-fm1">Instalar FM-1</a>
    <a href="#novedades">Novedades</a>
    <a href="__REPO__">GitHub</a>
  </nav>
  <span class="badge"><span class="beacon"></span>M-VAVE FM-1 · Firmware __BADGE__</span>
  <h1>THE GRID</h1>
  <p class="sub">Sintetizador cinematográfico inspirado en TRON: Legacy · por Rex</p>
  <div class="hero">
    <p class="lede">
      THE GRID transforma el M-VAVE FM-1 en un sintetizador cinematográfico con pads supersaw estilo CS-80/Juno,
      sub-bajo analógico saturado, arpegiador <em>Berlin-school</em> en semicorcheas, armónicos cristalinos FM,
      reverb de catedral con <em>shimmer</em> y <strong>FREEZE</strong> infinito, y una arena reactiva de
      <strong>Light Cycles</strong> en su pantalla de 240×240.
    </p>
    <img src="img/screen-grid.png" width="240" height="240" alt="Pantalla de THE GRID mostrando la arena Light Cycles">
  </div>

  <nav class="ways" aria-label="Acciones de THE GRID">
    <a class="primary" href="emu/">
      <strong><span>Probar en el navegador (Emulador en vivo)</span><span class="pill">WebAssembly</span></strong>
      <span>Ejecuta el mismo código C del FM-1 compilado a WebAssembly con audio en tiempo real, pantalla Light Cycles y soporte Web MIDI (pulsa <em>MIDI ports</em> para tocarlo con tu FM-1 o cualquier teclado MIDI USB).</span>
    </a>
    <a class="vst-cta" href="vst/">
      <strong><span>THE GRID VST3 / CLAP / Standalone (Plugin DAW)</span><span class="pill amber">Win · macOS · Linux</span></strong>
      <span>El mismo motor DSP del FM-1 dentro de tu DAW (Ableton, FL Studio, REAPER, Cubase, Bitwig, Logic) con resampling 44.1–96 kHz, 26 parámetros automatizables, 24 escenas en orden cronológico (TRON '82, LEGACY y ARES), teclado MIDI de 4 octavas, MIDI y FREEZE.</span>
    </a>
    __RELEASE_LINKS__
    <a href="__REPO__">
      <strong><span>Código fuente y documentación en GitHub</span><span class="pill">MPL-2.0</span></strong>
      <span>Código completo del firmware, emulador web y plugin DAW, guía de compilación y versiones.</span>
    </a>
  </nav>

  <h2 id="instalar-fm1">Cómo instalar (flashear) en tu M-VAVE FM-1</h2>
  <p class="note">
    <strong>Importante:</strong> usa un cable <strong>USB de datos</strong> conectado directo a la computadora, cierra otros programas o pestañas que usen MIDI y <strong>no desconectes el cable ni apagues el FM-1</strong> durante la escritura.
  </p>
  <ol class="steps">
    <li>Abre el <strong><a href="install/" style="color:var(--cyan)">instalador web</a></strong> en <strong>Google Chrome</strong> o <strong>Microsoft Edge</strong> (otros navegadores como Safari o Firefox no soportan Web MIDI).</li>
    <li>Conecta tu M-VAVE FM-1 encendido por USB. <em>(Si el instalador no lo detecta, apaga el FM-1 y vuelve a encenderlo manteniendo pulsado <code>REC</code> para entrar en modo actualización).</em></li>
    <li>Pulsa <strong>Install</strong> y acepta el permiso de acceso MIDI cuando el navegador lo solicite.</li>
    <li>Espera sin desconectar el cable mientras la pantalla muestra <code>UPDATING</code> (o permanece apagada) hasta que aparezca el mensaje de confirmación.</li>
    <li>El FM-1 se reiniciará automáticamente ejecutando <strong>THE GRID</strong>.</li>
  </ol>

  <details class="details-box">
    <summary>Instalación manual por línea de comandos (usando el archivo .fwsc)</summary>
    <p>Si prefieres flashear desde terminal en Windows, macOS o Linux, descarga el archivo <code>.fwsc</code> desde los botones superiores o <a href="__REPO__/releases" style="color:var(--cyan)">GitHub Releases</a>, instala Python 3 y ejecuta:</p>
    <pre>git clone --recursive __REPO__.git
cd theGrid-fm-1
pip install mido python-rtmidi
python3 base/tools/fm1_install.py tron-X.Y.Z.fwsc</pre>
  </details>

  <details class="details-box">
    <summary>Cómo volver al firmware original de M-VAVE (y modo seguro)</summary>
    <p>En la parte inferior del <a href="install/" style="color:var(--cyan)">instalador web</a> encontrarás la sección <strong>Back to the stock firmware</strong>: descarga el archivo <code>FM-1.fwsc</code> oficial desde el enlace de esa misma página, selecciónalo y pulsa el botón para restaurar el firmware de fábrica por USB (también funciona <strong>M-UPGRADE 3.11+</strong> de M-VAVE).</p>
    <p>Si en algún momento el FM-1 falla al iniciar dos veces seguidas, arranca automáticamente en modo seguro accesible desde el instalador web.</p>
  </details>

  <h2>Arquitectura sonora (5 capas)</h2>
  <div class="grid">
    <div class="card"><h3>1. Legacy Pad</h3><p>Supersaw estéreo PolyBLEP de 4 voces (BRASS estilo CS-80 y STRINGS Adagio), filtro ZDF resonante y vibrato orgánico.</p></div>
    <div class="card"><h3>2. Grid Bass</h3><p>Sub-bajo senoidal (−1 oct) + sierra PolyBLEP, saturación analógica <code>tanh</code>, portamento, bajo pedal y sidechain pump.</p></div>
    <div class="card"><h3>3. Light Pulse</h3><p>Arpegiador de semicorcheas con 6 patrones (<code>UP</code>, <code>DOWN</code>, <code>UP/DN</code>, <code>OCTAVE</code>, <code>BERLIN</code>, <code>DEREZZ</code>) y FM ping.</p></div>
    <div class="card"><h3>4. Data Sparks</h3><p>Armónicos cristalinos FM de 2 voces (vidrio/celesta) que flotan en escenas introspectivas y encienden estrellas en pantalla.</p></div>
    <div class="card"><h3>5. Digital Cathedral</h3><p>Juno Stereo Ensemble Chorus → Ping-Pong Delay sincronizado al tempo → Reverb Dattorro con +1 oct Shimmer y FREEZE infinito.</p></div>
  </div>

  <h2>Controles rápidos en el emulador y en el FM-1</h2>
  <table>
    <thead><tr><th>Control</th><th>Acción</th></tr></thead>
    <tbody>
      <tr><td><strong>27 teclas</strong></td><td>Toca en modo <code>POLY</code> o <code>SMART CHORD</code> (acordes inteligentes)</td></tr>
      <tr><td><strong>PLAY · REC · EDIT</strong></td><td>Iniciar/pausar pulso · <strong>FREEZE</strong> infinito · siguiente acorde</td></tr>
      <tr><td><strong>SEL · PRESETS · ALGORITHM</strong></td><td>Alternar POLY/CHORD · elegir entre las 24 escenas (<code>01–08 TRON '82</code> · <code>09–16 LEGACY</code> · <code>17–24 ARES</code>) · patrón de arpegio / escala</td></tr>
      <tr><td><strong>HOME · ENV · ARP · LFO · SEQ · FX · GLO</strong></td><td>Las 7 páginas del sintetizador; gira <strong>KNOB 1–4</strong> para editar sus parámetros</td></tr>
      <tr><td><strong>SELECT · OCT− / OCT+ · SAVE</strong></td><td>Cambiar de página (con HOME: BPM) · octava · guardar escenas (1.5 s: resetear escena)</td></tr>
      <tr><td><strong>MIDI In / Out (USB / Web)</strong></td><td>Usa tu FM-1 (<code>GLO → MIDI = ON</code>) como controlador hardware: 27 teclas (Canal 1), arpegiador (Canal 16), reloj MIDI, <code>Program Change</code> (escenas), <code>CC 64</code> Sustain, los 25 parámetros <code>P_*</code> por MIDI CC, <code>PLAY</code> (<code>CC 102</code>), <code>FREEZE</code> (<code>CC 103</code>), <code>NEXT</code> (<code>CC 104</code>) y página (<code>CC 105</code>).</td></tr>
    </tbody>
  </table>

  <h2 id="novedades">Historial de versiones y novedades</h2>
  <div id="release-changelog" class="rel-list">
    <p class="note">Consultando las últimas notas de actualización en <a href="__REPO__/releases" style="color:var(--clu-hot)">GitHub Releases</a>…</p>
  </div>

  <footer>
    <p>
      Construido por <strong>REX</strong> sobre <a href="https://github.com/charlesvestal/fm1-base">fm1-base</a> y
      <a href="https://github.com/hugelton/felucca-bsp">felucca-bsp</a> (de
      <a href="https://github.com/hugelton/Felucca">Felucca</a> por Leo Kuroshita / Hügelton Instruments).
      M-VAVE, FM-1 y TRON son marcas registradas de sus respectivos propietarios; THE GRID es un proyecto independiente bajo licencia MPL-2.0.
    </p>
    <div class="rex-credit" aria-label="Firma del creador REX">
      <canvas class="rex-sig" width="152" height="130"></canvas>
      <span>BY REX</span>
    </div>
  </footer>
</main>
<script>__SHARED_JS__</script>
<script>
(function() {
  const box = document.getElementById('release-changelog');
  if (!box) return;
  const esc = window.__gridEscHtml || (s => String(s || ''));
  const renderMd = window.__gridRenderMd || (s => '<p>' + esc(s) + '</p>');
  fetch('https://api.github.com/repos/__REPO_SLUG__/releases?per_page=6')
    .then(r => r.ok ? r.json() : [])
    .then(list => {
      const rels = (Array.isArray(list) ? list : []).filter(x => !x.draft).slice(0, 5);
      if (!rels.length) {
        box.innerHTML = '<p class="note">Aún no hay notas publicadas. Visita <a href="__REPO__/releases" style="color:var(--clu-hot)">GitHub Releases</a>.</p>';
        return;
      }
      box.innerHTML = rels.map((rel, idx) => {
        const assets = Array.isArray(rel.assets) ? rel.assets : [];
        const hasFw = assets.some(a => /\\.fwsc$/i.test(a.name));
        const hasWin = assets.some(a => /-windows\\.zip$/i.test(a.name));
        const hasMac = assets.some(a => /-macos\\.zip$/i.test(a.name));
        const hasLin = assets.some(a => /-linux\\.zip$/i.test(a.name));
        const pills = [];
        if (idx === 0) pills.push('<span class="pill">Última</span>');
        if (hasFw) pills.push('<span class="pill">FM-1 .fwsc</span>');
        if (hasWin || hasMac || hasLin) pills.push('<span class="pill amber">VST / CLAP</span>');
        const dt = rel.published_at ? new Date(rel.published_at).toLocaleDateString('es-MX', { year: 'numeric', month: 'short', day: 'numeric' }) : '';
        return '<details class="rel-item' + (idx === 0 ? ' latest' : '') + '"' + (idx === 0 ? ' open' : '') + '>' +
          '<summary><div class="rel-head"><span>' + esc(rel.name || rel.tag_name) + '</span>' +
          (dt ? '<span class="rel-date">' + esc(dt) + '</span>' : '') + '</div>' +
          '<div class="rel-badges">' + pills.join('') + '</div></summary>' +
          '<div class="rel-body">' + renderMd(rel.body || 'Sin notas adicionales.') +
          '<a class="rel-link" href="' + esc(rel.html_url) + '" target="_blank" rel="noopener">Ver release y descargas en GitHub →</a>' +
          '</div></details>';
      }).join('');
    })
    .catch(() => {
      box.innerHTML = '<p class="note">No se pudo cargar el historial en vivo. Consulta todas las notas en <a href="__REPO__/releases" style="color:var(--clu-hot)">GitHub Releases</a>.</p>';
    });
})();
</script>
</body>
</html>
"""

VST_PAGE = """<!doctype html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>THE GRID VST3 / CLAP / Standalone · Plugin DAW TRON: Legacy</title>
<meta name="description" content="Descarga THE GRID VST3, CLAP y Standalone para Windows, macOS (Universal) y Linux. Mismo motor DSP del sintetizador FM-1 dentro de tu DAW.">
<meta name="theme-color" content="#000000">
<link rel="stylesheet" href="../fonts/fonts.css">
<style>__SHARED_CSS__</style>
</head>
<body>
<canvas id="tron-bg" aria-hidden="true"></canvas>
<div class="scanlines" aria-hidden="true"></div>
<main>
  <nav class="topbar-nav" aria-label="Navegación principal">
    <a href="../">← Inicio</a>
    <a href="../emu/">Emulador Web</a>
    <a class="active" href="./">VST / CLAP / Standalone</a>
    <a href="#instalacion">Instalación</a>
    <a href="../#novedades">Novedades</a>
    <a href="../install/">Instalador FM-1</a>
    <a href="__REPO__">GitHub</a>
  </nav>

  <span class="badge"><span class="beacon amber"></span><span id="vst-badge">Plugin DAW · Última versión (__BADGE__)</span></span>
  <h1>THE GRID VST</h1>
  <p class="sub">VST3 · CLAP · Standalone · Windows / macOS / Linux · por Rex</p>

  <div class="vst-banner" aria-hidden="true">
    <canvas id="vst-spec"></canvas>
  </div>

  <div class="hero">
    <p class="lede">
      La versión para DAW de <strong>THE GRID</strong> compila directamente el mismo motor DSP en C de punto flotante simple
      del <strong>M-VAVE FM-1</strong> (<code>app/dsp/grid.c</code>). Conserva el timbre exacto de sus 5 capas mediante
      resampling cúbico interno de 44.1 kHz al <em>sample rate</em> de tu sesión (<strong>44.1 / 48 / 88.2 / 96 kHz</strong>),
      con interfaz vectorial a 60 FPS, <strong>26 parámetros automatizables</strong> y <strong>24 escenas</strong> en tres bancos cronológicos (<strong>TRON '82</strong> chiptune azul/amarillo + <strong>LEGACY</strong> cian/ámbar + <strong>ARES</strong> industrial rojo láser).
    </p>
    <img src="../img/screen-grid.png" width="240" height="240" alt="Vista previa de la arena Light Cycles de THE GRID">
  </div>

  <h2 id="descargas">Descargas (última versión en GitHub Releases)</h2>
  <p id="release-status" class="note">
    Consultando la última versión publicada en <a href="__REPO__/releases/latest" style="color:var(--clu-hot)">GitHub Releases</a>…
    Si el navegador bloquea la API, los botones abren directamente el último Release oficial.
  </p>
  <div class="dl-grid">
    <a id="dl-windows" class="dl-card featured" href="__REPO__/releases/latest">
      <strong><span>Windows (x64)</span><span class="pill">ZIP</span></strong>
      <span>Incluye <code>THE-GRID.vst3</code>, <code>THE-GRID.clap</code> y Standalone <code>THE-GRID.exe</code>.</span>
      <span class="meta" id="meta-windows">Ver último Release →</span>
    </a>
    <a id="dl-macos" class="dl-card featured" href="__REPO__/releases/latest">
      <strong><span>macOS (Universal)</span><span class="pill">arm64 + x64</span></strong>
      <span>Incluye <code>THE-GRID.vst3</code>, <code>THE-GRID.clap</code> y <code>THE GRID.app</code> firmado ad-hoc.</span>
      <span class="meta" id="meta-macos">Ver último Release →</span>
    </a>
    <a id="dl-linux" class="dl-card featured" href="__REPO__/releases/latest">
      <strong><span>Linux (x64)</span><span class="pill">ZIP</span></strong>
      <span>Incluye <code>THE-GRID.vst3</code>, <code>THE-GRID.clap</code> y binario Standalone (ALSA/Pulse/JACK).</span>
      <span class="meta" id="meta-linux">Ver último Release →</span>
    </a>
    <a id="dl-sums" class="dl-card checksum" href="__REPO__/releases/latest">
      <strong><span>SHA-256 Checksums</span><span class="pill amber">Verificar</span></strong>
      <span>Archivo <code>THE-GRID-VST-SHA256SUMS.txt</code> para validar la integridad de cada paquete descargado.</span>
      <span class="meta" id="meta-sums">THE-GRID-VST-SHA256SUMS.txt</span>
    </a>
  </div>

  <details id="vst-changelog-box" class="details-box" open style="margin-bottom:1.6rem">
    <summary>Novedades y notas de esta versión</summary>
    <div id="vst-changelog" class="rel-body" style="padding:8px 2px 2px;border-top:0">
      <p>Cargando notas del release desde GitHub…</p>
    </div>
  </details>

  <h2>Compatibilidad con DAWs y sistemas operativos</h2>
  <table>
    <thead><tr><th>Plataforma</th><th>Arquitectura</th><th>Formatos</th><th>DAWs probados / compatibles</th></tr></thead>
    <tbody>
      <tr><td><strong>Windows 10 / 11</strong></td><td>x64 (64-bit)</td><td><code>VST3</code> · <code>CLAP</code> · <code>.exe</code></td><td>Ableton Live, FL Studio, REAPER, Cubase, Bitwig, Studio One</td></tr>
      <tr><td><strong>macOS 11+</strong></td><td>Universal (<code>arm64</code> + <code>x86_64</code>)</td><td><code>VST3</code> · <code>CLAP</code> · <code>.app</code></td><td>Ableton Live, REAPER, Cubase, Bitwig, Studio One, FL Studio <em>(Logic Pro vía Standalone o puente VST3)</em></td></tr>
      <tr><td><strong>Linux</strong></td><td>x86_64</td><td><code>VST3</code> · <code>CLAP</code> · Standalone</td><td>REAPER, Bitwig Studio, Ardour, Carla, Qtractor</td></tr>
    </tbody>
  </table>

  <h2 id="instalacion">Guía de instalación paso a paso</h2>
  <div class="grid" style="margin-bottom:1rem">
    <div class="card">
      <h3>Windows (x64)</h3>
      <p>Descomprime el <code>.zip</code> y copia los archivos:</p>
      <p><code>C:\\Program Files\\Common Files\\VST3\\THE-GRID.vst3</code></p>
      <p><code>C:\\Program Files\\Common Files\\CLAP\\THE-GRID.clap</code></p>
      <p style="margin-top:6px">Re-escanea plugins en tu DAW. El Standalone <code>THE-GRID.exe</code> usa audio nativo WASAPI y MIDI WinMM sin requerir JACK.</p>
    </div>
    <div class="card">
      <h3>macOS (Universal)</h3>
      <p>Descomprime el <code>.zip</code> y copia los bundles:</p>
      <p><code>~/Library/Audio/Plug-Ins/VST3/THE-GRID.vst3</code></p>
      <p><code>~/Library/Audio/Plug-Ins/CLAP/THE-GRID.clap</code></p>
      <p><code>/Applications/THE GRID.app</code></p>
      <p style="margin-top:6px">Si Gatekeeper muestra aviso (firma ad-hoc), ejecuta en Terminal:<br><code>xattr -cr ~/Library/Audio/Plug-Ins/VST3/THE-GRID.vst3</code><br><code>xattr -cr ~/Library/Audio/Plug-Ins/CLAP/THE-GRID.clap</code><br><code>xattr -cr "/Applications/THE GRID.app"</code></p>
    </div>
    <div class="card">
      <h3>Linux (x64)</h3>
      <p>Descomprime el <code>.zip</code> y copia los binarios:</p>
      <p><code>~/.vst3/THE-GRID.vst3</code></p>
      <p><code>~/.clap/THE-GRID.clap</code></p>
      <p style="margin-top:6px">Re-escanea plugins en tu DAW, o ejecuta <code>./THE-GRID</code> directamente como Standalone (ALSA / PulseAudio / JACK).</p>
    </div>
  </div>
  <details class="details-box">
    <summary>Verificación de integridad (SHA-256)</summary>
    <p>Cada paquete <code>.zip</code> incluye un archivo <code>README-INSTALL.txt</code>. Para validar la integridad de la descarga contra <code>THE-GRID-VST-SHA256SUMS.txt</code>:</p>
    <pre># macOS / Linux
sha256sum -c THE-GRID-VST-SHA256SUMS.txt

# Windows (PowerShell)
Get-FileHash -Algorithm SHA256 .\\THE-GRID-VST-*-windows.zip</pre>
  </details>

  <h2>Funciones incluidas en el plugin</h2>
  <div class="grid">
    <div class="card"><h3>Motor DSP idéntico al FM-1</h3><p>Compilado directamente desde <code>app/dsp/grid.c</code> (sin duplicación) con resampling interno para sesiones 44.1 / 48 / 88.2 / 96 kHz.</p></div>
    <div class="card"><h3>26 parámetros + 24 Escenas (8 motores)</h3><p>Todos los controles <code>P_*</code> automatizables desde el DAW, más <strong>24 escenas originales</strong> con <strong>8 motores de síntesis distintos</strong>, ritmos de 16 pasos propios y micro-percusión sintetizada opcional en tres bancos cronológicos (<code>01–08 TRON '82</code>, <code>09–16 TRON: Legacy</code> y <code>17–24 TRON: Ares</code>), <strong>FREEZE</strong> y <strong>NEXT CHORD</strong>.</p></div>
    <div class="card"><h3>MIDI y Sync con el DAW</h3><p>Entrada MIDI polifónica o <em>Smart TRON Chord</em>, control completo desde un FM-1 físico (<code>GLO → MIDI = ON</code>: los 25 parámetros <code>P_*</code> por MIDI CC, <code>PLAY</code>/<code>FREEZE</code>/<code>NEXT</code>, teclas en Canal 1 y <code>Program Change</code>), <code>CC 64</code> Sustain, salida MIDI del arpegiador en Canal 16 y sincronización opcional al BPM / Play-Stop del host.</p></div>
    <div class="card"><h3>Interfaz HD en tiempo real</h3><p>Vista reactiva con arena de <strong>Light Cycles</strong>, espectro en vivo de 24 barras, resaltado automático de la sección activa del FM-1 (<code>K1–K4</code>), teclado digital de <strong>4 octavas (<code>C2–C6</code>)</strong> con notas MIDI en vivo y guardado completo de estado dentro de tus proyectos DAW.</p></div>
  </div>

  <footer>
    <p>
      Desarrollado por <strong>REX</strong> con <a href="https://github.com/DISTRHO/DPF">DISTRHO Plugin Framework (DPF)</a>
      bajo licencia <strong>MPL-2.0</strong>. Comparte núcleo DSP con el firmware de <a href="../">THE GRID para M-VAVE FM-1</a>.
      M-VAVE, FM-1 y TRON son marcas registradas de sus respectivos propietarios.
    </p>
    <div class="rex-credit" aria-label="Firma del creador REX">
      <canvas class="rex-sig" width="152" height="130"></canvas>
      <span>BY REX</span>
    </div>
  </footer>
</main>
<script>__SHARED_JS__</script>
<script>
(function() {
  /* Animated miniature neon spectrum banner inside /vst/ hero */
  const cv = document.getElementById('vst-spec');
  const reduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  if (cv) {
    const ctx = cv.getContext('2d');
    const resize = () => {
      const r = cv.getBoundingClientRect();
      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      cv.width = Math.max(1, Math.floor(r.width * dpr));
      cv.height = Math.max(1, Math.floor(r.height * dpr));
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    };
    resize();
    window.addEventListener('resize', resize);
    const draw = (t) => {
      const r = cv.getBoundingClientRect();
      const W = r.width, H = r.height;
      const hy = H * 0.68;
      ctx.clearRect(0, 0, W, H);
      const bg = ctx.createLinearGradient(0, 0, 0, H);
      bg.addColorStop(0, '#000816'); bg.addColorStop(0.68, '#002744'); bg.addColorStop(1, '#000000');
      ctx.fillStyle = bg; ctx.fillRect(0, 0, W, H);
      const bars = 24;
      const bw = Math.min(18, (W * 0.72) / bars - 4);
      const gap = bw + 6;
      const cx = W * 0.5;
      for (let i = 0; i < 12; i++) {
        const wave = 0.25 + 0.65 * Math.abs(Math.sin(t * 0.0022 + i * 0.45) * Math.cos(t * 0.0011 - i * 0.28));
        const bh = wave * (hy - 18);
        const xl = cx - gap * 0.5 - i * gap - bw * 0.5;
        const xr = cx + gap * 0.5 + i * gap - bw * 0.5;
        const col = i < 3 ? '#ff6a00' : '#00f0ff';
        const hot = i < 3 ? '#ffe8b9' : '#d7feff';
        ctx.fillStyle = col; ctx.globalAlpha = 0.68;
        ctx.fillRect(xl, hy - bh, bw, bh);
        ctx.fillRect(xr, hy - bh, bw, bh);
        ctx.fillStyle = hot; ctx.globalAlpha = 1;
        ctx.fillRect(xl, hy - bh, bw, 2);
        ctx.fillRect(xr, hy - bh, bw, 2);
        ctx.fillStyle = col; ctx.globalAlpha = 0.2;
        ctx.fillRect(xl, hy + 2, bw, bh * 0.32);
        ctx.fillRect(xr, hy + 2, bw, bh * 0.32);
      }
      ctx.globalAlpha = 1;
      ctx.fillStyle = '#00f0ff'; ctx.fillRect(0, hy - 1, W, 2);
      ctx.fillStyle = '#d7feff'; ctx.fillRect(0, hy - 0.5, W, 1);
      if (!reduced) requestAnimationFrame(draw);
    };
    draw(0);
  }

  /* Hydrate download cards with latest GitHub Release containing THE-GRID-VST-* assets */
  const API_BASE = 'https://api.github.com/repos/__REPO_SLUG__/releases';
  const fmtSize = (b) => b >= 1024 * 1024 ? (b / (1024 * 1024)).toFixed(2) + ' MB'
    : b >= 1024 ? (b / 1024).toFixed(1) + ' KB' : b + ' B';

  function applyRelease(rel, pendingTag) {
    if (!rel || !Array.isArray(rel.assets)) return false;
    const find = (re) => rel.assets.find(a => re.test(a.name));
    const win  = find(/^THE-GRID-VST-.*-windows\\.zip$/i);
    const mac  = find(/^THE-GRID-VST-.*-macos\\.zip$/i);
    const lin  = find(/^THE-GRID-VST-.*-linux\\.zip$/i);
    const sums = find(/^THE-GRID-VST-SHA256SUMS\\.txt$/i);
    if (!win && !mac && !lin) return false;

    const tag = rel.tag_name || 'latest';
    const badge = document.getElementById('vst-badge');
    if (badge) badge.textContent = 'Plugin DAW · Última versión (' + tag + ')';

    const status = document.getElementById('release-status');
    if (status) {
      if (pendingTag && pendingTag !== tag) {
        status.innerHTML = 'Mostrando descargas de <strong>' + tag +
          '</strong> (los paquetes VST de <strong>' + pendingTag +
          '</strong> están compilándose en GitHub Actions) · <a href="' + rel.html_url +
          '" style="color:var(--clu-hot)">Ver release →</a>';
      } else {
        status.innerHTML = 'Mostrando descargas directas del release <strong>' + tag +
          '</strong> · <a href="' + rel.html_url + '" style="color:var(--clu-hot)">Ver notas de la versión →</a>';
      }
    }
    const setCard = (id, metaId, asset) => {
      const a = document.getElementById(id);
      const m = document.getElementById(metaId);
      if (a && asset) a.href = asset.browser_download_url;
      if (m && asset) m.textContent = asset.name + ' · ' + fmtSize(asset.size);
    };
    setCard('dl-windows', 'meta-windows', win);
    setCard('dl-macos',   'meta-macos',   mac);
    setCard('dl-linux',   'meta-linux',   lin);
    setCard('dl-sums',    'meta-sums',    sums);
    const chBox = document.getElementById('vst-changelog');
    if (chBox && window.__gridRenderMd) {
      chBox.innerHTML = window.__gridRenderMd(rel.body || 'Sin notas adicionales.') +
        '<a class="rel-link" href="' + (window.__gridEscHtml ? window.__gridEscHtml(rel.html_url) : rel.html_url) +
        '" target="_blank" rel="noopener">Abrir release completo en GitHub →</a>';
    }
    return true;
  }

  fetch(API_BASE + '/latest')
    .then(r => r.ok ? r.json() : null)
    .then(rel => {
      if (applyRelease(rel, null)) return;
      const latestTag = (rel && rel.tag_name) ? rel.tag_name : null;
      return fetch(API_BASE + '?per_page=8')
        .then(r => r.ok ? r.json() : [])
        .then(list => {
          for (const item of (Array.isArray(list) ? list : [])) {
            if (!item.draft && applyRelease(item, latestTag)) return;
          }
          const st = document.getElementById('release-status');
          if (st) {
            st.innerHTML = 'El primer paquete VST3/CLAP/Standalone se publicará automáticamente al crear el próximo tag de Release. ' +
              'Consulta <a href="__REPO__/releases" style="color:var(--clu-hot)">GitHub Releases</a> o compila localmente con <code>plugin/scripts/sync_and_build.ps1</code>.';
          }
        });
    })
    .catch(() => {
      const st = document.getElementById('release-status');
      if (st) {
        st.innerHTML = 'No se pudo consultar la API de GitHub ahora mismo. Usa los enlaces para abrir <a href="__REPO__/releases/latest" style="color:var(--clu-hot)">el último Release oficial</a>.';
      }
    });
})();
</script>
</body>
</html>
"""


def render_template(tpl: str, **kwargs: str) -> str:
    out = tpl
    for k, v in kwargs.items():
        out = out.replace(f"__{k}__", v)
    return out


def build_site(out: Path, pkg: Path | None = None, version: str | None = None):
    conf = read_conf(SRC / "app" / "fm1.toml")
    repo = conf.get("repo", REPO)
    id_prefix = conf.get("id_prefix", "FM-1_8")
    rex_sig_json = load_rex_sig_json()
    shared_js = SHARED_JS.replace("__REX_SIG_JSON__", rex_sig_json)

    emu = SRC / "app" / "build" / "emu"
    if not (emu / "app.wasm").exists():
        raise SystemExit("no app/build/emu/app.wasm: run ./build.sh --web (needs Emscripten)")

    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    release_links = ""
    badge = "Vista previa"

    if pkg is not None:
        if not version:
            raise SystemExit("--version is required when --pkg is given")
        raw = pkg.read_bytes()
        product = product_of(raw)
        if not re.fullmatch(re.escape(id_prefix) + r"\d{6}", product):
            raise SystemExit(
                f"{pkg}: identity {product!r} does not match release format {id_prefix}XXYYZZ "
                f"(build with ./build.sh --release {version})"
            )
        if b"FELUCCA-LOADER-1" not in raw:
            raise SystemExit(f"{pkg}: no update loader in it")

        safe_ver = re.sub(r"[^A-Za-z0-9.-]", "-", version)
        pkg_name = f"tron-{safe_ver}.fwsc"
        (out / "install").mkdir()
        (out / "firmware").mkdir()
        shutil.copy(pkg, out / "firmware" / pkg_name)

        # Web MIDI installer (from fm1-base)
        page = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
        lib = "\n".join(
            strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
            for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js")
        )
        boot = BASE / "web" / "m-bootloader" / f"fm1-uboot-{MBOOT_VERSION}.fwsc"
        boot_name = f"m-bootloader-{MBOOT_VERSION}.fwsc"
        shutil.copy(boot, out / "firmware" / boot_name)
        shutil.copy(BASE / "web" / "m-bootloader" / "LICENSE", out / "firmware" / "m-bootloader-LICENSE.txt")

        meta = json.dumps({
            "version": version,
            "product": product,
            "pkg": "../firmware/" + pkg_name,
            "backup": bool(conf.get("backup")),
            "boot": {
                "pkg": "../firmware/" + boot_name,
                "version": MBOOT_VERSION,
                "sha256": hashlib.sha256(boot.read_bytes()).hexdigest(),
            },
        })
        for mark in ("/*LIB*/", "/*META*/", "/*APP*/"):
            if page.count(mark) != 1:
                raise SystemExit(f"base/web/installer.html must contain {mark} once")
        for key, val in (
            ("NAME", "THE GRID"),
            ("REPO", repo),
            ("REPO_SHORT", re.sub(r"^https?://", "", repo)),
            ("LICENSE", conf.get("licence", "MPL-2.0")),
            ("CREDITS", " " + conf.get("credits", "")),
        ):
            page = page.replace("{{" + key + "}}", val)
        app_js = (SRC / "app" / conf["install_app"]).read_text(encoding="utf-8") if conf.get("install_app") else "null"
        (out / "install" / "index.html").write_text(
            page.replace("/*LIB*/", lib).replace("/*META*/", meta).replace("/*APP*/", app_js),
            encoding="utf-8",
        )

        esc_ver = html.escape(version)
        badge = f"v{esc_ver}"
        release_links = (
            f'<a href="install/"><strong><span>Instalar en FM-1 (v{esc_ver})</span><span class="pill">Web MIDI</span></strong>'
            f'<span>Conecta tu FM-1 por USB e instálalo desde Chrome o Edge usando Web MIDI. También permite volver al firmware oficial de M-VAVE.</span></a>\n'
            f'    <a href="firmware/{pkg_name}"><strong><span>Descargar {pkg_name}</span><span class="pill">.fwsc</span></strong>'
            f'<span>Paquete firmado para instalación manual: <code>python3 base/tools/fm1_install.py {pkg_name}</code></span></a>'
        )
    else:
        release_links = (
            f'<a href="{repo}/releases"><strong><span>Descargar firmware (GitHub Releases)</span><span class="pill">.fwsc</span></strong>'
            f'<span>Encuentra aquí los paquetes <code>.fwsc</code> oficiales firmados para instalar en tu M-VAVE FM-1.</span></a>'
        )

    shutil.copytree(emu, out / "emu", ignore=shutil.ignore_patterns("*.o", "o2"))
    shutil.copytree(SRC / "app" / "web" / "words", out / "words")
    shutil.copytree(BASE / "web" / "fonts", out / "fonts")
    (out / "img").mkdir(exist_ok=True)
    shot = SRC / "docs" / "img" / "screen-grid.png"
    if shot.is_file():
        shutil.copy(shot, out / "img" / "screen-grid.png")

    (out / "index.html").write_text(
        render_template(
            LANDING,
            SHARED_CSS=SHARED_CSS,
            SHARED_JS=shared_js,
            BADGE=badge,
            RELEASE_LINKS=release_links,
            REPO=repo,
            REPO_SLUG=REPO_SLUG,
        ),
        encoding="utf-8",
    )

    (out / "vst").mkdir(exist_ok=True)
    (out / "vst" / "index.html").write_text(
        render_template(
            VST_PAGE,
            SHARED_CSS=SHARED_CSS,
            SHARED_JS=shared_js,
            BADGE=badge,
            REPO=repo,
            REPO_SLUG=REPO_SLUG,
        ),
        encoding="utf-8",
    )
    (out / ".nojekyll").write_text("", encoding="utf-8")

    mode = f"release v{version} ({product})" if pkg is not None else "emu-only preview"
    print(f"site: {out} [{mode}]: index.html, vst/, emu/, fonts/, words/" + (", install/, firmware/" if pkg else ""))


def main():
    if len(sys.argv) == 4 and not sys.argv[1].startswith("-"):
        build_site(Path(sys.argv[3]), Path(sys.argv[1]), sys.argv[2])
        return

    ap = argparse.ArgumentParser(description="Build THE GRID static preview/installer site")
    ap.add_argument("--emu-only", action="store_true", help="Build preview site with emulator only (no .fwsc)")
    ap.add_argument("--pkg", type=Path, help="Release .fwsc package path (from ./build.sh --release X.Y.Z)")
    ap.add_argument("--version", help="Release version string (e.g. 0.2.0)")
    ap.add_argument("--out", type=Path, required=True, help="Output directory")
    args = ap.parse_args()

    if not args.emu_only and args.pkg is None:
        ap.error("specify either --emu-only or --pkg PATH --version VER")
    build_site(args.out, None if args.emu_only else args.pkg, args.version)


if __name__ == "__main__":
    main()
