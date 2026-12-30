#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build THE GRID static site for GitHub Pages (https://rexdoniz.github.io/theGrid-fm-1/):

  index.html                  TRON: Legacy neon landing page (Spanish)
  emu/                        THE GRID interactive WebAssembly emulator (from ./build.sh --web)
  fonts/                      Barlow webfonts loaded by emu/ (../fonts/fonts.css)
  words/                      FM-1 Screen Reader words files (app/web/words)
  install/index.html          Web MIDI installer (only when --pkg and --version are provided)
  firmware/tron-VERSION.fwsc  Release firmware package + m-bootloader (when --pkg is provided)

Usage:
  python3 tools/make_pages.py --emu-only --out app/build/pages
  python3 tools/make_pages.py --pkg app/build/tron-0.1.0.fwsc --version 0.1.0 --out app/build/pages
  python3 tools/make_pages.py app/build/tron-0.1.0.fwsc 0.1.0 app/build/pages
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

LANDING = """<!doctype html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>THE GRID · Sintetizador TRON: Legacy para M-VAVE FM-1</title>
<meta name="description" content="THE GRID convierte al M-VAVE FM-1 en un sintetizador cinematográfico inspirado en TRON: Legacy y Daft Punk. Pruébalo gratis en el navegador sin necesitar hardware.">
<meta name="theme-color" content="#000000">
<link rel="stylesheet" href="fonts/fonts.css">
<style>
:root {
  --bg: #000000;
  --panel: #041320;
  --panel-hi: #082236;
  --grid: #003b5c;
  --grid-hi: #0080b2;
  --cyan: #00f0ff;
  --cyan-hot: #d7feff;
  --clu: #ff6a00;
  --clu-hot: #ffe8b9;
  --text: #e4faff;
  --muted: #7aa8c2;
  color-scheme: dark;
}
* { box-sizing: border-box; }
body {
  margin: 0;
  min-height: 100vh;
  background:
    radial-gradient(circle at 50% -10%, rgba(0, 240, 255, .14), transparent 52%),
    linear-gradient(180deg, #00040e 0%, #000000 38%, #020b14 100%);
  color: var(--text);
  font: 400 16px/1.6 "Barlow", system-ui, -apple-system, sans-serif;
  padding: 40px 18px 64px;
}
main { max-width: 52rem; margin: 0 auto; }
.badge {
  display: inline-block;
  font: 600 .78rem/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .16em;
  text-transform: uppercase;
  color: var(--cyan);
  border: 1px solid var(--grid-hi);
  background: rgba(0, 240, 255, .07);
  padding: 6px 12px;
  margin-bottom: 14px;
}
h1 {
  font: 700 clamp(2.6rem, 7vw, 4rem)/1 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .14em;
  margin: 0 0 .35rem;
  color: var(--cyan-hot);
  text-shadow: 0 0 18px rgba(0, 240, 255, .55), 0 0 40px rgba(0, 128, 178, .35);
}
.sub {
  font: 600 .95rem/1.4 "Barlow Semi Condensed", sans-serif;
  text-transform: uppercase;
  letter-spacing: .14em;
  color: var(--clu);
  margin: 0 0 1.4rem;
  padding-bottom: 1rem;
  border-bottom: 1px solid var(--grid);
}
.hero {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 24px;
  align-items: center;
  margin-bottom: 1.8rem;
}
.hero img {
  width: 220px;
  height: 220px;
  image-rendering: pixelated;
  border: 1px solid var(--cyan);
  box-shadow: 0 0 24px rgba(0, 240, 255, .22);
}
@media (max-width: 680px) {
  .hero { grid-template-columns: 1fr; }
  .hero img { width: 200px; height: 200px; }
}
.lede { font-size: 1.08rem; color: var(--text); max-width: 44rem; margin: 0; }
.ways { display: grid; gap: 12px; margin: 0 0 2.2rem; }
.ways a {
  display: block;
  text-decoration: none;
  color: var(--text);
  background: var(--panel);
  border: 1px solid var(--grid-hi);
  padding: 15px 18px;
  transition: border-color .15s, background .15s, transform .15s, box-shadow .15s;
}
.ways a.primary {
  background: linear-gradient(135deg, rgba(0, 240, 255, .18), rgba(0, 59, 92, .45));
  border-color: var(--cyan);
  box-shadow: 0 0 22px rgba(0, 240, 255, .16);
}
.ways a:hover, .ways a:focus-visible {
  background: var(--panel-hi);
  border-color: var(--cyan);
  transform: translateY(-1px);
  outline: none;
}
.ways a.primary:hover, .ways a.primary:focus-visible {
  border-color: var(--clu);
  box-shadow: 0 0 26px rgba(255, 106, 0, .25);
}
.ways strong {
  display: block;
  font: 700 1.15rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .07em;
  text-transform: uppercase;
  color: var(--cyan-hot);
  margin-bottom: 4px;
}
.ways a.primary strong { color: var(--cyan); }
.ways span { display: block; color: var(--muted); font-size: .95rem; }
h2 {
  font: 700 1.15rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .12em;
  text-transform: uppercase;
  color: var(--cyan);
  margin: 2.2rem 0 .9rem;
  padding-top: .9rem;
  border-top: 1px solid var(--grid);
}
.grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
  gap: 12px;
}
.card {
  background: var(--panel);
  border: 1px solid var(--grid);
  padding: 14px 16px;
}
.card h3 {
  margin: 0 0 4px;
  font: 700 .98rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .08em;
  text-transform: uppercase;
  color: var(--clu-hot);
}
.card p { margin: 0; font-size: .92rem; color: var(--muted); }
table {
  width: 100%;
  border-collapse: collapse;
  font-size: .94rem;
  background: var(--panel);
  border: 1px solid var(--grid);
}
th, td {
  text-align: left;
  padding: 9px 12px;
  border-bottom: 1px solid rgba(0, 59, 92, .7);
}
th {
  font: 600 .82rem/1.2 "Barlow Semi Condensed", sans-serif;
  letter-spacing: .1em;
  text-transform: uppercase;
  color: var(--cyan);
  background: rgba(0, 59, 92, .35);
}
code {
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-size: .88em;
  color: var(--cyan-hot);
  background: rgba(0, 59, 92, .45);
  padding: 1px 5px;
}
ol.steps {
  margin: 0 0 1.2rem;
  padding: 16px 18px 16px 36px;
  background: var(--panel);
  border: 1px solid var(--grid);
}
ol.steps li { margin: 0 0 .55rem; color: var(--text); }
ol.steps li:last-child { margin-bottom: 0; }
.note {
  background: rgba(255, 106, 0, .08);
  border: 1px solid rgba(255, 106, 0, .45);
  padding: 12px 16px;
  font-size: .93rem;
  color: var(--clu-hot);
  margin: 0 0 1.2rem;
}
.details-box {
  background: var(--panel);
  border: 1px solid var(--grid);
  padding: 12px 16px;
  margin: 0 0 1rem;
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
  background: #020912;
  border: 1px solid var(--grid);
  padding: 10px 12px;
  overflow-x: auto;
  color: var(--cyan-hot);
}
footer {
  margin-top: 2.6rem;
  padding-top: 1rem;
  border-top: 1px solid var(--grid);
  color: var(--muted);
  font-size: .88rem;
}
footer a { color: var(--cyan); }
</style>
</head>
<body>
<main>
  <span class="badge">M-VAVE FM-1 · Firmware __BADGE__</span>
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
      <strong>Probar en el navegador (Emulador en vivo)</strong>
      <span>Ejecuta el mismo código C del FM-1 compilado a WebAssembly con audio en tiempo real, pantalla Light Cycles y soporte Web MIDI (pulsa <em>MIDI ports</em> para tocarlo con tu FM-1 o cualquier teclado MIDI USB).</span>
    </a>
    __RELEASE_LINKS__
    <a href="__REPO__">
      <strong>Código fuente y documentación en GitHub</strong>
      <span>Licencia MPL-2.0 · Código completo, guía de compilación y versiones.</span>
    </a>
  </nav>

  <h2>Cómo instalar (flashear) en tu M-VAVE FM-1</h2>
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
      <tr><td><strong>SEL · PRESETS · ALGORITHM</strong></td><td>Alternar POLY/CHORD · cambiar entre las 8 escenas · patrón de arpegio / escala</td></tr>
      <tr><td><strong>HOME · ENV · ARP · LFO · SEQ · FX · GLO</strong></td><td>Las 7 páginas del sintetizador; gira <strong>KNOB 1–4</strong> para editar sus parámetros</td></tr>
      <tr><td><strong>SELECT · OCT− / OCT+ · SAVE</strong></td><td>Cambiar de página (con HOME: BPM) · octava · guardar escenas (1.5 s: resetear escena)</td></tr>
      <tr><td><strong>MIDI In (USB / Web)</strong></td><td>Notas, reloj MIDI, <code>Program Change</code> (escenas), <code>CC 64</code> Sustain, <code>CC 1</code> Mod y <code>CC 74</code> Cutoff</td></tr>
    </tbody>
  </table>

  <footer>
    <p>
      Construido sobre <a href="https://github.com/charlesvestal/fm1-base">fm1-base</a> y
      <a href="https://github.com/hugelton/felucca-bsp">felucca-bsp</a> (de
      <a href="https://github.com/hugelton/Felucca">Felucca</a> por Leo Kuroshita / Hügelton Instruments).
      M-VAVE, FM-1 y TRON son marcas registradas de sus respectivos propietarios; THE GRID es un proyecto independiente bajo licencia MPL-2.0.
    </p>
  </footer>
</main>
</body>
</html>
"""


def build_site(out: Path, pkg: Path | None = None, version: str | None = None):
    conf = read_conf(SRC / "app" / "fm1.toml")
    repo = conf.get("repo", REPO)
    id_prefix = conf.get("id_prefix", "FM-1_8")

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
            f'<a href="install/"><strong>Instalar en FM-1 (v{esc_ver})</strong>'
            f'<span>Conecta tu FM-1 por USB e instálalo desde Chrome o Edge usando Web MIDI. También permite volver al firmware oficial de M-VAVE.</span></a>\n'
            f'    <a href="firmware/{pkg_name}"><strong>Descargar {pkg_name}</strong>'
            f'<span>Paquete firmado para instalación manual: <code>python3 base/tools/fm1_install.py {pkg_name}</code></span></a>'
        )
    else:
        release_links = (
            f'<a href="{repo}/releases"><strong>Descargar firmware (GitHub Releases)</strong>'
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
        LANDING
        .replace("__BADGE__", badge)
        .replace("__RELEASE_LINKS__", release_links)
        .replace("__REPO__", repo),
        encoding="utf-8",
    )
    (out / ".nojekyll").write_text("", encoding="utf-8")

    mode = f"release v{version} ({product})" if pkg is not None else "emu-only preview"
    print(f"site: {out} [{mode}]: index.html, emu/, fonts/, words/" + (", install/, firmware/" if pkg else ""))


def main():
    # Support both flag mode (--emu-only / --pkg) and legacy positional mode (PKG VERSION OUT_DIR)
    if len(sys.argv) == 4 and not sys.argv[1].startswith("-"):
        build_site(Path(sys.argv[3]), Path(sys.argv[1]), sys.argv[2])
        return

    ap = argparse.ArgumentParser(description="Build THE GRID static preview/installer site")
    ap.add_argument("--emu-only", action="store_true", help="Build preview site with emulator only (no .fwsc)")
    ap.add_argument("--pkg", type=Path, help="Release .fwsc package path (from ./build.sh --release X.Y.Z)")
    ap.add_argument("--version", help="Release version string (e.g. 0.1.0)")
    ap.add_argument("--out", type=Path, required=True, help="Output directory")
    args = ap.parse_args()

    if not args.emu_only and args.pkg is None:
        ap.error("specify either --emu-only or --pkg PATH --version VER")
    build_site(args.out, None if args.emu_only else args.pkg, args.version)


if __name__ == "__main__":
    main()
