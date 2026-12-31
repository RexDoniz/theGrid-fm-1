# Historial de cambios — THE GRID

Todas las mejoras y correcciones relevantes de **THE GRID** (Firmware **M-VAVE FM-1** y Plugin DAW **VST3 / CLAP / Standalone**).

Las guías permanentes de instalación están en:
- **Firmware FM-1:** <https://rexdoniz.github.io/theGrid-fm-1/#instalar-fm1> · [Instalador web](https://rexdoniz.github.io/theGrid-fm-1/install/)
- **Plugin DAW (VST3 / CLAP / Standalone):** <https://rexdoniz.github.io/theGrid-fm-1/vst/#instalacion>

## [0.8.0] - 2026-12-31
- **Mejorado (8 motores de síntesis dedicados para las 24 escenas):** Cada escena ahora usa su propio motor de síntesis en `app/dsp/grid.c` (100 % original, sin samples): **Arcade Chiptune 8-bit** (`01–03, 07`), **Órgano aditivo Moog/Crumar GDS** (`06, 08`), **Ring-Mod oscuro MCP** (`04, 05`), **Brass CS-80** (`09, 13, 16`), **Cuerdas Adagio** (`10, 14, 15`), **Electro/Acid-303** (`11, 12`), **Industrial Wavefolder + Diodo** (`17–19, 21, 23`) y **Elegía / Piano de cinta lo-fi** (`20, 22, 24`).
- **Añadido (Ritmos únicos por escena, *chord-trill* chiptune y micro-percusión sintetizada):** Cada escena estrena su propia máscara rítmica de 16 pasos con silencios y síncopas reales, groove/octavado de bajo, duración de acorde independiente (`1, 2, 4, 6` u `8` compases), trinos rápidos de acorde estilo NES/C64 (`FLYNN ARCADE`, `BIT YES NO`), chispas láser descendentes (`SPACE PARANOID`), mezclas extremas (escenas ultra-secas sin pad frente a catedrales orquestales sin arpegiador) y **micro-percusión sintetizada opcional** (`8-bit NES`, `Electro 4×4` e `Industrial LFSR`).
- **Mejorado (Actualización automática de recetas `v5`):** Al actualizar desde `v1–v4`, el FM-1 carga automáticamente las nuevas 24 escenas `v0.8.0` conservando tus ajustes globales (`TUNE`, `MIDI`, `OCT`, `LEDS` y escena seleccionada).

## [0.7.1] - 2026-12-31
- **Mejorado (Orden cronológico de la trilogía TRON):** Reordenados los tres bancos de 24 escenas en secuencia histórica exacta tanto en el firmware FM-1 como en el emulador web y el plugin VST3/CLAP/Standalone: **`01–08 TRON '82`** *(azul eléctrico / amarillo)* → **`09–16 TRON: Legacy`** *(cian / ámbar)* → **`17–24 TRON: Ares`** *(rojo láser / acero)*.
- **Mejorado (Migración automática de flash `v1`/`v2`/`v3` → `v4`):** Actualizado `PROJ_FORMAT` a `4` en `app/project.c` remapeando automáticamente las escenas guardadas en `v3` (`LEGACY / ARES / '82`) al nuevo orden cronológico (`'82 / LEGACY / ARES`) sin pérdida de datos.

## [0.7.0] - 2026-12-31
- **Añadido (Banco `TRON 1982` — 8 escenas 8-bit / Wendy Carlos, 24 escenas totales):** Completada la trilogía TRON con las escenas `17 FLYNN ARCADE`, `18 LIGHT CYCLE 82`, `19 SPACE PARANOID`, `20 MCP TOWER`, `21 RECOGNIZER 82`, `22 SOLAR SAILER 82`, `23 BIT YES NO` y `24 ENCOM 1982`. Nuevo carácter DSP retro dedicado en `app/dsp/grid.c` (pulso 12.5%/25% chiptune con PolyBLEP, bajo triangular cuantizado de 4 bits, blips binarios en *Data Sparks* y sala digital más nítida) con estética azul eléctrico, amarillo Light Cycle y acentos MCP `#FF3D1A` (FM-1, emulador web y plugin DAW con selector de 3 bancos `LEGACY` / `ARES` / `'82`).
- **Añadido (Animaciones exclusivas por perilla × era en Knobs 1–4):** Al manipular `CUTOFF`, `PULSE`, `SPACE` o `DETUNE`, tanto el FM-1 (`240×240`) como el plugin HD muestran una animación temática distinta según la película activa: *Portal del Grid / Escáner Láser Ares / Cono MCP* (`CUTOFF`), *Identity Disc / Disco Triangular Ares / Bit YES-NO* (`PULSE`), *Catedral Digital / Túnel Monolítico / Recognizer '82* (`SPACE`) y *Estelas Gemelas / Glitch Digital / Carriles CRT* (`DETUNE`).
- **Añadido (Plugin VST3 / CLAP / Standalone — teclado digital de 4 octavas y resaltado de sección FM-1):** Ampliado el teclado inferior del plugin a **4 octavas completas (`C2–C6`, 49 teclas)** con iluminación MIDI en tiempo real y barra indicadora del rango físico del FM-1; añadida sincronización visual instantánea de la página activa del FM-1 (`EN_CC_VIEW` / `CC 105`) resaltando el panel correspondiente, píldora `FM-1: <SECCIÓN>` y etiquetas **`K1–K4`** en los 4 controles activos.
- **Mejorado (Migración automática de memoria flash `v1`/`v2` → `v3`):** Actualizado `PROJ_FORMAT` a `3` en `app/project.c` preservando sin pérdida tanto las 8 escenas `v1` como las 16 escenas `v2` previamente guardadas en el FM-1.

## [0.6.0] - 2026-12-31
- **Añadido (Banco `TRON: ARES` — 8 escenas estilo Nine Inch Nails, 16 escenas totales):** Incorporado el segundo banco completo (`09 ARES PROTOCOL`, `10 DILLINGER`, `11 RED GRID`, `12 GHOST IN CODE`, `13 ZERO DAY`, `14 BLACK ICE`, `15 MACHINE GOD`, `16 RED SUNRISE`) con carácter industrial dedicado en `app/dsp/grid.c` (saturación asimétrica de diodo balanceada en DC para pad y bajo, sub-cuadrado industrial, arpegio FM inarmónico metálico, campanas oscuras de hierro en *Data Sparks* y cámara de reverb brutalista) manteniendo las 8 escenas `TRON: LEGACY` (`01–08`) intactas.
- **Añadido (Estética dinámica `TRON: ARES` + selector de banco `LEGACY` / `ARES`):** Al cargar cualquier escena `09–16`, tanto el FM-1 (`240×240`) y el emulador web como el plugin VST3/CLAP/Standalone cambian automáticamente a paleta rojo láser y acero frío (horizonte, espectro, haz del portal, Motos de Luz rojo/acero, perillas y subtítulo); el plugin incluye selector de banco `LEGACY` / `ARES` en la barra superior.
- **Mejorado (Migración automática de memoria flash):** Actualizado `PROJ_FORMAT` a `2` en `app/project.c` con migración sin pérdida desde `v1`, conservando tus 8 escenas `LEGACY` guardadas y añadiendo las 8 escenas `ARES` de fábrica.

## [0.5.0] - 2026-12-31
- **Corregido (MIDI en Standalone y DAW VST3):** El modo Standalone (`THE-GRID.exe` / `.app`) ahora llama automáticamente a `requestMIDI()` al iniciar e incluye botón **`MIDI ON / OFF`** en la barra superior para re-escanear puertos USB-MIDI en caliente; se añadió `EN_CC_SCENE` (`CC 106`) como respaldo de cambio de escena para hosts VST3 que filtran `Program Change` y protección anti-bucle en el reloj MIDI (`0xF8` solo cuando `!en_ext`).
- **Corregido (`OCT− / OCT+` en modo `SMART CHORD`):** Eliminado el encierro de octava (`48..60`) al tocar acordes inteligentes con el teclado o por MIDI; ahora cada cambio de octava desplaza fielmente ±12 semitonos reales usando división *floor* respecto a `ROOT` (desde graves profundos hasta registros agudos) manteniendo las progresiones automáticas en su registro cinematográfico.
- **Mejorado (Motos de Luz hiper-reactivas):** Tanto en el firmware FM-1 (`240×240`) / emulador web como en el plugin HD, las **Motos de Luz** ahora responden con velocidad turbo y estelas dinámicas al audio real (`outPeak`, `bassLevel`, `arpGlow`, `DRIVE`), giran con carril vertical según la nota/octava al tocar cada tecla, disparan ondas expansivas y virajes direccionales al mover cualquier perilla o botón (`PLAY`, `FREEZE`, `NEXT`, `OCT−/OCT+`, `POLY/CHORD`, `PRESETS`).

## [0.4.0] - 2026-12-30
- **Añadido (Controlador hardware FM-1 por USB-MIDI):** Con `GLO → MIDI = ON`, el M-VAVE FM-1 ahora envía las 27 teclas físicas (`Note On/Off` en Canal 1), cambios de escena (`Program Change`), botones de rendimiento (`PLAY` CC 102, `FREEZE` CC 103, `NEXT CHORD` CC 104, cambio de página CC 105) y los 25 parámetros `P_*` por MIDI CC con mapeo sin pérdida y protección anti-eco; las notas automáticas del arpegiador salen limpiamente por el Canal 16 (`0x9F`/`0x8F`) con `Note Off` para evitar dobles disparos.
- **Añadido (Emulador Web y Plugin DAW VST3/CLAP/Standalone):** Sincronización bidireccional completa con el mapa MIDI CC compartido en `app/dsp/grid.h`; mover perillas, botones, escenas o teclas en tu FM-1 físico controla y anima en tiempo real tanto el emulador en el navegador (`MIDI ports → MIDI in`) como el plugin VST3/CLAP/Standalone.

## [0.3.2] - 2026-12-30
- **Corregido (Firmware FM-1 y Plugin DAW):** Resuelto el bloqueo por acumulación DC en la Reverb Dattorro con *Shimmer* alto (especialmente en `SEA OF SIM`) que dejaba el sintetizador sin audio tras varios minutos hasta reiniciar; añadidos filtros pasa-altos / bloqueadores de DC (~18 Hz en tanques y delay, ~240 Hz en shimmer), limitador suave de tanque y calibración de realimentación en `app/dsp/grid.c`, más prueba de regresión de estabilidad prolongada en `tests/host/grid_test.c`.
- **Corregido (Plugin Standalone Windows):** Compilación con MinGW-w64 UCRT64 y `FORCE_NATIVE_AUDIO_FALLBACK` + enlace estático del runtime; `THE-GRID.exe` ahora usa audio WASAPI y MIDI WinMM nativos sin requerir JACK ni DLLs externas.

## [0.3.1] - 2026-12-30
- **Unificado:** Primera versión unificada con firmware FM-1 (`tron-0.3.1.fwsc` / `.rfm1`) y binarios completos del plugin DAW (**VST3**, **CLAP** y **Standalone**) para Windows x64, macOS Universal (`arm64` + `x86_64`) y Linux x64 publicados en el mismo Release.
- **Sitio web y CI:** Corregido el flujo de compilación multiplataforma en `.github/workflows/release-vst.yml`, añadido historial en vivo (`#novedades`) en GitHub Pages y notas de versión desplegables en `/vst/`.

## [0.3.0] - 2026-12-30
- **Añadido (Plugin DAW):** Versión **VST3 / CLAP / Standalone** en `plugin/` compartiendo directamente el motor DSP `app/dsp/grid.c` (sin duplicación), con resampling cúbico interno (`44.1 / 48 / 88.2 / 96 kHz`), 26 parámetros automatizables, 8 escenas TRON, MIDI Poly/Smart Chord, `FREEZE`, `NEXT CHORD`, sincronización con el DAW e interfaz vectorial a 60 FPS.
- **Añadido (GitHub Pages):** Apartado dedicado `/vst/` con descargas dinámicas desde GitHub Releases y rediseño visual animado para la portada.

## [0.2.0] - 2026-12-30
- **Añadido (Firmware FM-1):** Animación y audio procedural de encendido estilo televisor CRT de los 80, arranque en pausa por defecto con LED `PLAY` sincronizado y soporte ampliado de MIDI CC (`CC 1` Mod, `CC 64` Sustain, `CC 74` Cutoff, `Program Change`).
- **Mejorado (Audio y seguridad):** Protección automática de la bocina interna (techo seguro y filtro pasa-altos suave, manteniendo rango completo en audífonos/línea) y soporte de puertos Web MIDI en el emulador del navegador.

## [0.1.0] - 2026-12-29
- **Lanzamiento inicial:** Sintetizador cinematográfico **THE GRID** para M-VAVE FM-1 con motor DSP de 5 capas (`Legacy Pad`, `Grid Bass`, `Light Pulse`, `Data Sparks`, `Digital Cathedral`), 8 escenas, pantalla reactiva Light Cycles de 240×240, emulador WebAssembly e instalador web por USB-MIDI.
