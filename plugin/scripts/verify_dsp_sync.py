#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Verify synchronization between app/dsp/grid.h + grid.c and plugin/.

Checks:
  1. All P_* parameters declared in app/dsp/grid.h are referenced/exposed in plugin/src/GridUI.cpp.
  2. EN_NSCENES matches across app/dsp/grid.h and plugin expectations.
  3. app/dsp/grid.c does not use forbidden `double` types or `<math.h>` (libm).
  4. plugin/CMakeLists.txt links directly to ../app/dsp/grid.c (no duplicated copy in plugin/).
  5. Plugin version matches app/app.h EN_VERSION (warning only if diverged).
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GRID_H = ROOT / "app" / "dsp" / "grid.h"
GRID_C = ROOT / "app" / "dsp" / "grid.c"
APP_H = ROOT / "app" / "app.h"
PLUGIN_DIR = ROOT / "plugin"
GRID_UI = PLUGIN_DIR / "src" / "GridUI.cpp"
PLUGIN_INFO = PLUGIN_DIR / "src" / "DistrhoPluginInfo.h"
CMAKE_FILE = PLUGIN_DIR / "CMakeLists.txt"


def extract_params(header_text: str) -> list[str]:
    m = re.search(r"enum\s*\{([^}]*?)\bP_NPARAMS\b", header_text, re.S)
    if not m:
        raise ValueError("Could not locate P_* enum block ending in P_NPARAMS in app/dsp/grid.h")
    params = re.findall(r"\b(P_[A-Z0-9_]+)\b", m.group(1))
    # Preserve order, drop duplicates
    seen = set()
    out = []
    for p in params:
        if p != "P_NPARAMS" and p not in seen:
            seen.add(p)
            out.append(p)
    return out


def strip_c_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//.*", "", text)
    return text


def main() -> int:
    errors: list[str] = []
    warnings: list[str] = []

    grid_h_text = GRID_H.read_text(encoding="utf-8")
    grid_c_text = strip_c_comments(GRID_C.read_text(encoding="utf-8"))
    ui_text = GRID_UI.read_text(encoding="utf-8")
    cmake_text = CMAKE_FILE.read_text(encoding="utf-8")
    info_text = PLUGIN_INFO.read_text(encoding="utf-8")

    # 1. Check P_* params in GridUI.cpp
    params = extract_params(grid_h_text)
    missing_ui = [p for p in params if re.search(rf"\b{re.escape(p)}\b", ui_text) is None]
    if missing_ui:
        errors.append(
            "P_* parameters defined in app/dsp/grid.h but not exposed in plugin/src/GridUI.cpp: "
            + ", ".join(missing_ui)
        )

    # 2. Check EN_NSCENES
    m_sc = re.search(r"#define\s+EN_NSCENES\s+(\d+)", grid_h_text)
    if not m_sc:
        errors.append("Missing #define EN_NSCENES in app/dsp/grid.h")
    else:
        nscenes = int(m_sc.group(1))
        if nscenes != 24:
            warnings.append(f"EN_NSCENES is {nscenes} (expected 24 in 3-bank layout)")

    # 3. Check forbidden double / math.h in app/dsp/grid.c
    if re.search(r"\bdouble\b", grid_c_text):
        errors.append("Forbidden 'double' type found in app/dsp/grid.c (breaks pi32v2 float-only constraint)")
    if re.search(r'#\s*include\s*[<"]math\.h[>"]', grid_c_text):
        errors.append("Forbidden '#include <math.h>' found in app/dsp/grid.c (use fastmath.h)")

    # 4. Single source of truth check
    if "app/dsp/grid.c" not in cmake_text:
        errors.append("plugin/CMakeLists.txt does not reference ../app/dsp/grid.c")
    dup_dsp = list(PLUGIN_DIR.rglob("grid.c"))
    if dup_dsp:
        errors.append("Duplicated grid.c found inside plugin/: " + ", ".join(str(p) for p in dup_dsp))

    # 5. Version parity check
    m_fw_ver = re.search(r'#define\s+EN_VERSION\s+"([^"]+)"', APP_H.read_text(encoding="utf-8"))
    m_pl_ver = re.search(r'#define\s+GRID_PLUGIN_VER_STR\s+"([^"]+)"', info_text)
    if m_fw_ver and m_pl_ver and m_fw_ver.group(1) != m_pl_ver.group(1):
        warnings.append(
            f"Version mismatch: app/app.h EN_VERSION={m_fw_ver.group(1)} vs "
            f"plugin/src/DistrhoPluginInfo.h GRID_PLUGIN_VER_STR={m_pl_ver.group(1)}"
        )

    print(f"DSP params checked: {len(params)} ({', '.join(params)})")
    if m_sc:
        print(f"Scenes: {m_sc.group(1)}")
    if m_pl_ver:
        print(f"Plugin version: {m_pl_ver.group(1)}")

    for w in warnings:
        print(f"WARN: {w}", file=sys.stderr)
    if errors:
        for e in errors:
            print(f"FAIL: {e}", file=sys.stderr)
        return 1

    print("ok  verify_dsp_sync passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
