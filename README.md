# THE GRID

Sintetizador cinematográfico inspirado en *TRON: Legacy* para el **M-VAVE FM-1**.

![THE GRID — Arena Light Cycles](docs/img/screen-grid.png)

- **Emulador en el navegador** (sin FM-1): <https://rexdoniz.github.io/theGrid-fm-1/emu/>
- **Plugin DAW (VST3 / CLAP / Standalone):** <https://rexdoniz.github.io/theGrid-fm-1/vst/> · [Guía de instalación](https://rexdoniz.github.io/theGrid-fm-1/vst/#instalacion)
- **Instalador web y guía de flasheo FM-1** (Chrome / Edge por USB): <https://rexdoniz.github.io/theGrid-fm-1/#instalar-fm1>
- **Descargas y novedades:** [Releases](https://github.com/RexDoniz/theGrid-fm-1/releases) · [Historial de versiones](CHANGELOG.md)

## Motor sonoro

Motor DSP en punto flotante simple a 44.1 kHz (`app/dsp/grid.c`) con cinco capas, protección automática de bocina interna (techo seguro y filtro pasa-altos al usar la bocina, rango completo en audífonos/línea), audio grabable por USB, MIDI In/Out (notas, reloj, Program Change y CC) y soporte para el [Lector de pantalla FM-1](https://charlesvestal.github.io/fm1-reader/):

- **Legacy Pad** — Supersaw estéreo PolyBLEP de 4 voces (`BRASS` estilo CS-80 / `STRINGS` Adagio), filtro pasa-bajos resonante ZDF y vibrato orgánico.
- **Grid Bass** — Sub-oscilador senoidal (−1 oct) + diente de sierra PolyBLEP, filtro ZDF, saturación analógica (`tanh`), *glide*, bajo pedal y *sidechain pump*.
- **Light Pulse** — Arpegiador de semicorcheas con 6 patrones (`UP`, `DOWN`, `UP/DN`, `OCTAVE`, `BERLIN`, `DEREZZ`), oscilador dual PolyBLEP y *FM ping*.
- **Data Sparks** — Armónicos cristalinos FM de 2 voces que flotan en las escenas introspectivas.
- **Digital Cathedral** — *Juno Stereo Ensemble Chorus* → *Ping-Pong Delay* sincronizado al tempo → Reverb de placa Dattorro con *Shimmer* (+1 oct) y **FREEZE** infinito.

La pantalla de 240×240 incluye encendido estilo televisor CRT de los 80 (con animación y audio procedural de estática), arena reactiva de **Light Cycles**, espectro en vivo y coreografía en los 27 LEDs del teclado. Al encender, el FM-1 inicia en pausa hasta pulsar **PLAY** o tocar las teclas.

## Escenas

Veinticuatro escenas originales con **8 motores de síntesis dedicados**, máscaras rítmicas de 16 pasos propias y micro-percusión sintetizada opcional, organizadas en tres bancos cronológicos (`01–08 TRON '82` 8-bit/Wendy Carlos en azul eléctrico/amarillo, `09–16 TRON: Legacy` en cian/ámbar y `17–24 TRON: Ares` industrial estilo Nine Inch Nails en rojo láser/acero), 6 escalas (`Minor`, `Dorian`, `Phrygian`, `HarmMin`, `Lydian`, `PentMin`) y guardado independiente en flash:

| # | Banco | Escena | Tonalidad | BPM |
|---|---|---|---|---|
| 01 | `1982` | **FLYNN ARCADE** | D Minor | 112 |
| 02 | `1982` | **LIGHT CYCLE 82** | E Phrygian | 138 |
| 03 | `1982` | **SPACE PARANOID** | A Minor | 128 |
| 04 | `1982` | **MCP TOWER** | C HarmMin | 82 |
| 05 | `1982` | **RECOGNIZER 82** | F Minor | 92 |
| 06 | `1982` | **SOLAR SAILER 82** | Eb Lydian | 74 |
| 07 | `1982` | **BIT YES NO** | G Dorian | 120 |
| 08 | `1982` | **ENCOM 1982** | D Lydian | 106 |
| 09 | `LEGACY` | **THE GRID** | D Minor | 94 |
| 10 | `LEGACY` | **SOLAR SAILER** | F# Minor | 70 |
| 11 | `LEGACY` | **SON OF FLYNN** | D Dorian | 118 |
| 12 | `LEGACY` | **LIGHT CYCLE** | E Phrygian | 126 |
| 13 | `LEGACY` | **ENCOM** | A Minor | 108 |
| 14 | `LEGACY` | **OUTLANDS** | C HarmMin | 76 |
| 15 | `LEGACY` | **SEA OF SIM** | Eb Lydian | 64 |
| 16 | `LEGACY` | **FLYNN LIVES** | G Lydian | 102 |
| 17 | `ARES` | **ARES PROTOCOL** | C# Phrygian | 122 |
| 18 | `ARES` | **DILLINGER** | F Minor | 86 |
| 19 | `ARES` | **RED GRID** | D Phrygian | 132 |
| 20 | `ARES` | **GHOST IN CODE** | A HarmMin | 68 |
| 21 | `ARES` | **ZERO DAY** | E Phrygian | 114 |
| 22 | `ARES` | **BLACK ICE** | G Minor | 74 |
| 23 | `ARES` | **MACHINE GOD** | B Phrygian | 126 |
| 24 | `ARES` | **RED SUNRISE** | C HarmMin | 98 |

## Controles

| Control | Función |
|---|---|
| **27 teclas** | Teclado en vivo en modo `POLY` o `SMART CHORD` |
| **OCT− / OCT+** | Octava del teclado (`-2` a `+2`) |
| **PLAY · REC · EDIT** | Iniciar/pausar pulso · **FREEZE** infinito · siguiente acorde |
| **SEL · PRESETS · ALGORITHM** | Alternar `POLY`/`CHORD` · elegir escena (01–24 en 3 bancos) · patrón de arpegio (en `SEQ`: escala) |
| **SELECT** | Cambiar de página (manteniendo **HOME**: BPM `55–150`) |
| **SAVE** | Guardar las 24 escenas en flash (mantener **1.5 s**: restablecer escena actual) |
| **MIDI In / Out (USB / Web)** | Teclas (Canal 1), arpegiador (Canal 16), reloj MIDI, `Program Change` (escenas), `CC 64` (Sustain), **25 parámetros `P_*` por MIDI CC** (`GLO → MIDI = ON`), `PLAY` (`CC 102`), `FREEZE` (`CC 103`), `NEXT` (`CC 104`) y página (`CC 105`) |

| Botón | Página | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|---|
| **HOME** | THE GRID | `CUTOFF` | `PULSE` | `SPACE` | `DETUNE` |
| **ENV** | LEGACY PAD | `PAD` | `SWELL` | `RELEASE` | `COLOR` |
| **ARP** | LIGHT PULSE | `LEVEL` | `PATTERN` | `GATE` | `TONE` |
| **LFO** | GRID BASS | `BASS` | `DRIVE` | `GLIDE` | `PUMP` |
| **SEQ** | IDENTITY DISC | `BPM` | `ROOT` | `SCALE` | `MODE` |
| **FX** | CATHEDRAL | `CHORUS` | `DELAY` | `TIME` | `SHIMMER` |
| **GLO** | SYSTEM | `TUNE` | `MIDI` | `LEDS` | `CPU` |

## Compilación

Clona el repositorio con submódulos (`git clone --recursive`). Requisitos y toolchain en [BUILDING.md](BUILDING.md):

```sh
./build.sh                                              # compila app/build/tron.fwsc
./build.sh --web                                        # compila el emulador WebAssembly (app/build/emu/)
python3 base/tools/fm1_install.py app/build/tron.fwsc   # instala el firmware por USB
powershell -File plugin/scripts/sync_and_build.ps1      # compila VST3 / CLAP / Standalone (Windows x64)
```

## Créditos y licencia

Desarrollado por **Rex** sobre [fm1-base](https://github.com/charlesvestal/fm1-base) y [felucca-bsp](https://github.com/hugelton/felucca-bsp) (de [Felucca](https://github.com/hugelton/Felucca) por Leo Kuroshita / Hügelton Instruments). Reverb basada en Jon Dattorro (JAES 1997). Licencia **MPL-2.0** ([LICENSING.md](LICENSING.md)).

M-VAVE, FM-1 y TRON son marcas registradas de sus respectivos propietarios. Proyecto independiente sin afiliación oficial.
