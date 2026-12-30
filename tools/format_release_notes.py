#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Generate clean, single-sourced GitHub Release notes for THE GRID from CHANGELOG.md.

Release notes focus strictly on what changed in that version plus compact links
to the permanent installation guides on GitHub Pages (never repeating full
FM-1 or VST tutorials inside every release).
"""
from __future__ import annotations

import argparse
import re
import subprocess
from pathlib import Path

DEFAULT_CHANGELOG = "CHANGELOG.md"
DEFAULT_REPO = "RexDoniz/theGrid-fm-1"
DEFAULT_SITE = "https://rexdoniz.github.io/theGrid-fm-1"

VST_START = "<!-- VST-NOTES-START -->"
VST_END = "<!-- VST-NOTES-END -->"
VST_BLOCK_RE = re.compile(
    re.escape(VST_START) + r".*?" + re.escape(VST_END),
    re.S,
)


def _normalize_version(tag: str) -> str:
    return tag[1:] if tag.startswith("v") else tag


def extract_changelog_section(changelog_path: Path | str, version: str) -> str | None:
    """Return the trimmed Markdown body under `## [version]` (or `## version`), or None."""
    path = Path(changelog_path)
    if not path.is_file():
        return None
    ver = _normalize_version(version.strip())
    lines = path.read_text(encoding="utf-8").splitlines()
    header_re = re.compile(rf"^##\s+\[?v?{re.escape(ver)}\]?(?:\s*[-–—]\s*.*)?$")
    collecting = False
    collected: list[str] = []
    for line in lines:
        if not collecting:
            if header_re.match(line.strip()):
                collecting = True
            continue
        if line.startswith("## "):
            break
        collected.append(line)
    if not collecting:
        return None
    body = "\n".join(collected).strip()
    return body or None


def find_previous_tag(tag: str) -> str | None:
    """Return the immediate preceding SemVer `v0.Y.Z` tag strictly older than `tag`, or None."""
    try:
        out = subprocess.check_output(
            ["git", "tag", "--list", "v0.*.*", "--sort=-v:refname"],
            text=True,
            stderr=subprocess.DEVNULL,
        )
    except Exception:
        return None
    tags = [t.strip() for t in out.splitlines() if re.fullmatch(r"v\d+\.\d+\.\d+(?:-[A-Za-z0-9]+)?", t.strip())]
    if tag in tags:
        idx = tags.index(tag)
        if idx + 1 < len(tags):
            return tags[idx + 1]
        return None
    for candidate in tags:
        if candidate != tag:
            return candidate
    return None


def fallback_git_commits(tag: str) -> tuple[str, str | None]:
    """Build bullet list from non-merge commits since the previous `v0.*` tag."""
    prev = find_previous_tag(tag)
    if prev:
        rng = f"{prev}..{tag}"
    else:
        rng = tag
    try:
        out = subprocess.check_output(
            ["git", "log", rng, "--no-merges", "--pretty=format:- %s"],
            text=True,
            stderr=subprocess.DEVNULL,
        ).strip()
    except Exception:
        out = ""
    if not out:
        out = "- Actualización de mantenimiento y mejoras generales."
    return out, prev


def render_vst_block(tag: str, site: str = DEFAULT_SITE) -> str:
    """Compact summary block listing the VST3 / CLAP / Standalone packages."""
    site = site.rstrip("/")
    return "\n".join([
        VST_START,
        f"### Paquetes del Plugin DAW ({tag})",
        f"- **Windows (x64):** `THE-GRID-VST-{tag}-windows.zip` — VST3 · CLAP · `THE-GRID.exe` (WASAPI / WinMM nativo)",
        f"- **macOS (Universal arm64 + x64):** `THE-GRID-VST-{tag}-macos.zip` — VST3 · CLAP · `THE GRID.app`",
        f"- **Linux (x64):** `THE-GRID-VST-{tag}-linux.zip` — VST3 · CLAP · `THE-GRID`",
        f"- **Checksums y guía:** `THE-GRID-VST-SHA256SUMS.txt` · [Instalación paso a paso por SO]({site}/vst/#instalacion)",
        VST_END,
    ])


def render_release_notes(
    tag: str,
    include_vst: bool = False,
    changelog_path: Path | str = DEFAULT_CHANGELOG,
    repo: str = DEFAULT_REPO,
    site: str = DEFAULT_SITE,
) -> str:
    """Render concise, professional Markdown release notes for `tag`."""
    site = site.rstrip("/")
    ver = _normalize_version(tag)
    section = extract_changelog_section(changelog_path, ver)
    prev_tag = find_previous_tag(tag)
    if section is None:
        section, prev_tag = fallback_git_commits(tag)

    parts = [f"## Novedades en THE GRID {ver}", "", section]
    if include_vst:
        parts.extend(["", render_vst_block(tag, site)])

    guides = [
        "---",
        "",
        "### Guías y recursos",
        f"- **Firmware M-VAVE FM-1:** [Instalador web (Chrome/Edge)]({site}/install/) · [Guía de flasheo y restauración]({site}/#instalar-fm1) · [Emulador web]({site}/emu/)",
    ]
    if include_vst:
        guides.append(
            f"- **Plugin DAW (VST3 / CLAP / Standalone):** [Descargas y guía de instalación]({site}/vst/#instalacion) *(cada `.zip` incluye `README-INSTALL.txt`)*"
        )
        guides.append(
            "- **Verificación de integridad:** `SHA256SUMS` (firmware) · `THE-GRID-VST-SHA256SUMS.txt` (plugin)"
        )
    else:
        guides.append("- **Verificación de integridad:** `SHA256SUMS`")
    if prev_tag:
        guides.append(
            f"- **Cambios completos:** [`{prev_tag}...{tag}`](https://github.com/{repo}/compare/{prev_tag}...{tag})"
        )

    parts.extend(["", "\n".join(guides), ""])
    return "\n".join(parts)


def patch_vst_notes(existing_body: str, tag: str, site: str = DEFAULT_SITE) -> str:
    """Idempotently insert or replace the compact VST package block in an existing body."""
    site = site.rstrip("/")
    block = render_vst_block(tag, site)
    if VST_BLOCK_RE.search(existing_body):
        updated = VST_BLOCK_RE.sub(block, existing_body)
    else:
        sep = "\n---\n"
        if sep in existing_body:
            head, tail = existing_body.split(sep, 1)
            updated = head.rstrip() + "\n\n" + block + "\n\n---\n" + tail.lstrip()
        else:
            updated = existing_body.rstrip() + "\n\n" + block + "\n"

    # Ensure compact Plugin DAW guide link is present once when patching legacy bodies
    vst_link_marker = f"{site}/vst/#instalacion"
    if vst_link_marker not in updated or "### Guías y recursos" not in updated:
        # Leave structured bodies alone; only add missing guide line inside "### Guías y recursos"
        pass
    elif "Plugin DAW (VST3 / CLAP / Standalone):" not in updated:
        updated = updated.replace(
            "### Guías y recursos\n",
            "### Guías y recursos\n"
            f"- **Plugin DAW (VST3 / CLAP / Standalone):** [Descargas y guía de instalación]({site}/vst/#instalacion) *(cada `.zip` incluye `README-INSTALL.txt`)*\n",
            1,
        )
    return updated if updated.endswith("\n") else updated + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--tag", required=True, help="Release tag (e.g. v0.3.2)")
    ap.add_argument("--changelog", default=DEFAULT_CHANGELOG, help="Path to CHANGELOG.md")
    ap.add_argument("--repo", default=DEFAULT_REPO, help="GitHub OWNER/REPO")
    ap.add_argument("--site", default=DEFAULT_SITE, help="GitHub Pages base URL")
    ap.add_argument("--include-vst", action="store_true", help="Include compact VST package summary and link")
    ap.add_argument("--patch-vst", type=Path, help="Read existing release body file and patch VST block only")
    ap.add_argument("--out", type=Path, help="Write output Markdown to file instead of stdout")
    args = ap.parse_args()

    if args.patch_vst is not None:
        raw = args.patch_vst.read_text(encoding="utf-8")
        result = patch_vst_notes(raw, args.tag, site=args.site)
    else:
        result = render_release_notes(
            args.tag,
            include_vst=args.include_vst,
            changelog_path=args.changelog,
            repo=args.repo,
            site=args.site,
        )

    if args.out is not None:
        args.out.write_text(result, encoding="utf-8")
    else:
        print(result, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
