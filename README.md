# THE GRID para el M-VAVE FM-1

**THE GRID** convierte al **M-VAVE FM-1** en un sintetizador cinematográfico inspirado en
*TRON: Legacy* y Daft Punk. Combina pads supersaw al estilo CS-80/Juno, un sub-bajo analógico
saturado, un arpegiador *Berlin-school* en semicorcheas, armónicos cristalinos FM y una reverb de
catedral con *shimmer* y **FREEZE** infinito, todo acompañado por una interfaz neón con **Light
Cycles** reactivos al audio.

![Pantalla de THE GRID: arena Light Cycles](docs/img/screen-grid.png)

- **Pruébalo en tu navegador (gratis, sin FM-1):** <https://rexdoniz.github.io/theGrid-fm-1/emu/>
- **Sitio y previsualización en vivo:** <https://rexdoniz.github.io/theGrid-fm-1/>
- **Descarga de versiones (Releases):** [GitHub Releases](https://github.com/RexDoniz/theGrid-fm-1/releases)
- **Autor:** Rex
- **Versión actual:** `v0.1.0`
- **Hardware compatible:** M-VAVE FM-1 (flash `856014` y `B36014`)
- **Funciones:** Audio por USB (grabable directamente en tu computadora), MIDI In/Out con reloj
  MIDI, detección automática de audífonos/bocina y soporte para el
  [Lector de pantalla FM-1](https://charlesvestal.github.io/fm1-reader/)

> Instalar firmwares alternativos corre bajo tu propia responsabilidad, aunque es difícil quedar
> bloqueado: puedes volver en cualquier momento al firmware original de M-VAVE, y un FM-1 que falle
> al arrancar dos veces inicia en un modo seguro accesible por USB.

## Arquitectura sonora

El motor DSP (`app/dsp/grid.c`, aritmética pura de punto flotante de precisión simple a 44.1 kHz)
combina cinco capas:

1. **LEGACY PAD** — Supersaw estéreo PolyBLEP de 4 voces con dos timbres (`BRASS` estilo CS-80 y
   `STRINGS` estilo Adagio), filtro pasa-bajos resonante ZDF, vibrato retardado, respiración
   orgánica y *brass bloom*.
2. **GRID BASS** — Bajo monofónico con sub-oscilador senoidal (−1 octava) + diente de sierra
   PolyBLEP, filtro ZDF, saturación analógica asimétrica (`tanh`), *portamento glide*, soporte de
   bajo pedal y bombeo *sidechain*.
3. **LIGHT PULSE** — Arpegiador / secuenciador de semicorcheas con oscilador dual PolyBLEP +
   *FM ping*, control de *gate* y 6 patrones: `UP`, `DOWN`, `UP/DN`, `OCTAVE`, `BERLIN` (estilo
   *Son of Flynn*) y `DEREZZ`.
4. **DATA SPARKS** — Armónicos cristalinos FM de 2 voces (vidrio/celesta) que flotan sobre las
   escenas introspectivas y encienden destellos en pantalla.
5. **DIGITAL CATHEDRAL** — Cadena estéreo completa: *Juno Ensemble Chorus* → *Ping-Pong Delay*
   sincronizado al tempo (`1/8`, `1/8.`, `1/4`, `1/4.`, `1/2`) → Reverb de placa Dattorro con
   *Crystal Shimmer* (+1 octava) y **FREEZE** infinito.

## Visuales e interfaz neón

- **Arranque animado:** logotipo neón de **THE GRID** con barrido láser a lo largo de los 27 LEDs
  del teclado (pulsa cualquier tecla o botón para omitirlo).
- **Arena Light Cycles:** dos motos de luz reactivas en la pantalla de 240×240 — la moto *Cyan*
  reacciona al pulso del arpegiador y la moto naranja *Clu* al bajo y cambios de acorde, con
  estelas, destellos de colisión y visualizador de espectro.
- **Coreografía de LEDs:** las teclas iluminan la escala activa, el acorde actual, las notas del
  arpegiador y las teclas pulsadas en tiempo real.

## Escenas incluidas

THE GRID incluye **8 escenas** con progresiones cinematográficas de 8 acordes, escalas (`Minor`,
`Dorian`, `Phrygian`, `HarmMin`, `Lydian`, `PentMin`) y memoria independiente en flash:

| # | Escena | Tonalidad | BPM | Carácter |
|---|---|---|---|---|
| 01 | **THE GRID** | Re menor (`D Minor`) | 94 | Apertura majestuosa de metales CS-80 y tensión ascendente |
| 02 | **SOLAR SAILER** | Fa# menor (`F# Minor`) | 70 | Cuerdas introspectivas, bajo pedal y *Data Sparks* cristalinos |
| 03 | **SON OF FLYNN** | Re dórico (`D Dorian`) | 118 | Pulso *Berlin-school* en semicorcheas y delay con puntillo |
| 04 | **LIGHT CYCLE** | Mi frigio (`E Phrygian`) | 126 | Persecución estilo *Derezzed*, resonancia filosa y bajo saturado |
| 05 | **ENCOM** | La menor (`A Minor`) | 108 | Cibernética mainframe, pings armónicos y estéreo Juno amplio |
| 06 | **OUTLANDS** | Do menor armónica (`C HarmMin`) | 76 | Paisaje oscuro y cavernoso con metales graves profundos |
| 07 | **SEA OF SIM** | Mib lidio (`Eb Lydian`) | 64 | Catedral de cristal meditativa con *shimmer* y *sparks* al máximo |
| 08 | **FLYNN LIVES** | Sol lidio (`G Lydian`) | 102 | Clímax cinematográfico luminoso con metales y arpegios |

## Controles rápidos

| Control | Función |
|---|---|
| **27 teclas** | Teclado en vivo en modo `POLY` o `SMART CHORD` (acordes inteligentes) |
| **OCT− / OCT+** | Transposición de octava del teclado (`-2` a `+2`) |
| **PLAY** | Inicia o detiene el arpegiador *Light Pulse* y la progresión de acordes |
| **REC** | **FREEZE**: congela infinitamente *Digital Cathedral* y sostiene el pad |
| **SEL** | Alterna entre modo `POLY` y `SMART CHORD` |
| **EDIT** | Avanza inmediatamente al siguiente acorde de la escena |
| **PRESETS** | Selecciona entre las 8 escenas (`01 THE GRID` – `08 FLYNN LIVES`) |
| **ALGORITHM** | Cambia el patrón del arpegiador (en la página `SEQ`, cambia la escala) |
| **SELECT** | Cambia de página; manteniendo **HOME** + girando **SELECT**, ajusta el BPM (`55–150`) |
| **SAVE** | Guarda las 8 escenas en flash; mantenido **1.5 s**, restaura la escena actual a su receta original |

### Páginas y perillas (`KNOB 1–4`)

| Botón | Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|---|
| **HOME** | THE GRID | `CUTOFF` | `PULSE` | `SPACE` | `DETUNE` |
| **ENV** | LEGACY PAD | `PAD` | `SWELL` | `RELEASE` | `COLOR` (`BRASS` / `STRINGS`) |
| **ARP** | LIGHT PULSE | `LEVEL` | `PATTERN` | `GATE` | `TONE` |
| **LFO** | GRID BASS | `BASS` | `DRIVE` | `GLIDE` | `PUMP` |
| **SEQ** | IDENTITY DISC | `BPM` | `ROOT` | `SCALE` | `MODE` (`POLY` / `CHORD`) |
| **FX** | CATHEDRAL | `CHORUS` | `DELAY` | `TIME` | `SHIMMER` |
| **GLO** | SYSTEM | `TUNE` | `MIDI` | `LEDS` | `CPU` |

## Compilación e instalación

THE GRID es una aplicación sobre [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`,
submódulo de git); clona el repositorio con `--recursive`. Los requisitos y la configuración de la
cadena de herramientas están documentados en [BUILDING.md](BUILDING.md):

```sh
./build.sh                                              # compila app/build/tron.fwsc
./build.sh --release 0.1.0                              # compila app/build/tron-0.1.0.fwsc (identidad FM-1_8000100)
./build.sh --web                                        # compila el emulador web (app/build/emu/) con Emscripten
./build.sh --host                                       # compila el simulador de escritorio
python3 base/tools/fm1_install.py app/build/tron.fwsc   # instala el firmware en el FM-1 por USB
```

## Versionado y publicaciones

El proyecto sigue **Versionado Semántico (`vMAJOR.MINOR.PATCH`)**, compatible con el identificador
de paquete de `fm1-base` (`FM-1_8XXYYZZ`):

- **`0.1.0`** — Primera versión pública para pruebas (emulador web y firmware FM-1).
- **`0.1.x` (PATCH)** — Corrección de errores y ajustes finos de audio o interfaz.
- **`0.2.0`+ (MINOR)** — Nuevas funciones, escenas, efectos o mejoras visuales.
- **`1.0.0` (MAJOR)** — Primera versión estable consolidada en hardware físico.
- **`vX.Y.Z-beta1`** — Versiones preliminares marcadas automáticamente como *Pre-release*.

Cada `push` a `main` recompila y actualiza automáticamente el emulador web en GitHub Pages
(`.github/workflows/pages.yml`). Para publicar una nueva versión firmada del firmware y actualizar
el instalador web automáticamente:

```sh
git tag v0.1.0
git push origin v0.1.0
```

## Créditos y licencia

- **THE GRID** desarrollado por **Rex**.
- Construido sobre [fm1-base](https://github.com/charlesvestal/fm1-base) de Charles Vestal y
  [felucca-bsp](https://github.com/hugelton/felucca-bsp), provenientes de
  [Felucca](https://github.com/hugelton/Felucca) por Leo Kuroshita (Hügelton Instruments).
- Reverb de placa basada en el algoritmo de Jon Dattorro (*Effect Design, Part 1*, JAES 1997).
- La idea de ejecutar firmware del FM-1 en el navegador proviene de
  [Groove OS](https://www.groove-os.com/).
- Distribuido bajo licencia **MPL-2.0**; consulta [LICENSING.md](LICENSING.md) para más detalles.

M-VAVE, FM-1 y TRON son marcas registradas de sus respectivos propietarios. THE GRID es un proyecto
independiente y no está afiliado con M-VAVE, Disney ni Hügelton Instruments.
