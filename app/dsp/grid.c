/* SPDX-License-Identifier: MPL-2.0 */
/* THE GRID: TRON: Legacy / Daft Punk inspired cinematic synthesizer engine for M-VAVE FM-1.
 * Single compilation unit compiled at -O2. Pure single-precision float + fastmath.h (no double, no libm). */
#include "grid.h"
#include "fastmath.h"

#if defined EN_HOST || defined PLAT_HOST
#define EN_POOL
#else
#define EN_POOL __attribute__((section(".pool")))
#endif
#ifdef _MSC_VER
#include <intrin.h>
#define BARRIER() _ReadWriteBarrier()
#else
#define BARRIER() __asm__ volatile("" ::: "memory")
#endif

/* ----------------------------------------------------------- metadata --- */
const char *const EN_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

const char *const EN_SCALE_NAME[EN_NSCALES] = {"Minor", "Dorian", "Phrygian", "HarmMin", "Lydian", "PentMin"};
#define SB(a, b, c, d, e, f, g) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d) | 1u << (e) | 1u << (f) | 1u << (g))
const uint16_t EN_SCALE_POOL[EN_NSCALES] = {
    SB(0, 2, 3, 5, 7, 8, 10),   /* Natural Minor (Aeolian) */
    SB(0, 2, 3, 5, 7, 9, 10),   /* Dorian (Son of Flynn) */
    SB(0, 1, 3, 5, 7, 8, 10),   /* Phrygian (Light Cycle / Derezzed) */
    SB(0, 2, 3, 5, 7, 8, 11),   /* Harmonic Minor (Adagio cinema) */
    SB(0, 2, 4, 6, 7, 9, 11),   /* Lydian (Flynn Lives / Sea of Sim) */
    SB(0, 3, 5, 7, 10, 10, 10), /* Pentatonic Minor */
};
#undef SB

const char *const EN_ARPPAT_NAME[EN_NARPPAT] = {"UP", "DOWN", "UP/DN", "OCTAVE", "BERLIN", "DEREZZ"};
const char *const EN_DTIME_NAME[EN_NDTIMES] = {"1/8", "1/8.", "1/4", "1/4.", "1/2"};
static const float DTIME_BEATS[EN_NDTIMES] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};

static const en_param_t PARAMS[P_NPARAMS] = {
    {"Cutoff",   0, 100, 56},
    {"Pulse",    0, 100, 56},
    {"Space",    0, 100, 68},
    {"Detune",   0, 100, 54},

    {"Pad",      0, 100, 80},
    {"Swell",    0, 100, 50},
    {"Release",  0, 100, 68},
    {"Color",    0,   1,  0},

    {"Pattern",  0, EN_NARPPAT - 1, 4},
    {"Gate",    10, 100, 48},
    {"Tone",     0, 100, 64},

    {"Bass",     0, 100, 76},
    {"Drive",    0, 100, 44},
    {"Glide",    0, 100, 30},
    {"Mod/Pump", 0, 100, 45},

    {"Tempo",   55, 150, 96},
    {"Root",     0,  11,  2},
    {"Scale",    0, EN_NSCALES - 1, 0},
    {"Mode",     0,   1,  1},

    {"Chorus",   0, 100, 60},
    {"Delay",    0, 100, 48},
    {"Time",     0, EN_NDTIMES - 1, 1},
    {"Shimmer",  0, 100, 38},

    {"Tune",   -50,  50,  0},
    {"MIDI out", 0,   1,  1},
    {"Octave",  -2,   2,  0},
};
const en_param_t *en_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }

/* Collision-free MIDI CC map (exact P_* enum order; -1 = local only) */
static const int8_t PARAM_CC[P_NPARAMS] = {
    74, 20, 91, 94,  /* HOME: Cutoff, Pulse, Space, Detune */
    21, 73, 72, 22,  /* ENV:  Pad, Swell, Release, Color */
    23, 24, 71,      /* ARP:  Pattern, Gate, Tone */
    25, 26,  5,  1,  /* LFO:  Bass, Drive, Glide, Mod/Pump */
    27, 28, 29, 30,  /* SEQ:  Tempo, Root, Scale, Mode */
    93, 92, 31, 95,  /* FX:   Chorus, Delay, Time, Shimmer */
    85, -1, 86       /* GLO:  Tune, MIDI out (local), Octave */
};

int en_param_cc(int param)
{
    return (param >= 0 && param < P_NPARAMS) ? (int)PARAM_CC[param] : -1;
}

int en_cc_to_param(int cc)
{
    int i;
    if (cc < 0 || cc > 127) return -1;
    for (i = 0; i < P_NPARAMS; i++)
        if ((int)PARAM_CC[i] == cc) return i;
    return -1;
}

int en_param_to_cc(int param, int value)
{
    const en_param_t *info;
    int span;
    if (param < 0 || param >= P_NPARAMS) return 0;
    info = &PARAMS[param];
    if (value < info->lo) value = info->lo;
    if (value > info->hi) value = info->hi;
    span = (int)info->hi - (int)info->lo;
    if (span <= 0) return 0;
    if (info->lo == 0 && info->hi == 1) return value ? 127 : 0;
    return ((value - (int)info->lo) * 127 + span / 2) / span;
}

int en_param_from_cc(int param, int cc_val)
{
    const en_param_t *info;
    int span;
    if (param < 0 || param >= P_NPARAMS) return 0;
    info = &PARAMS[param];
    if (cc_val < 0) cc_val = 0;
    if (cc_val > 127) cc_val = 127;
    span = (int)info->hi - (int)info->lo;
    if (span <= 0) return (int)info->lo;
    if (info->lo == 0 && info->hi == 1) return cc_val >= 64 ? 1 : 0;
    return (int)info->lo + (cc_val * span + 63) / 127;
}

/* 24 original TRON trilogy scenes (chronological: 01-08 '82, 09-16 Legacy, 17-24 Ares).
 * 8 dedicated synthesis engines + custom 16-step rhythms + optional synthesized micro-percussion. */
enum {
    ENG_CHIP_ARCADE = 0,   /* 1982 NES/arcade chiptune: 12.5%/25% pulse, 4-bit stepped triangle bass, laser sparks */
    ENG_CARLOS_ORGAN,      /* 1982 Wendy Carlos Moog/Crumar GDS additive pipe-organ harmonics & clean digital chimes */
    ENG_MCP_RINGMOD,       /* 1982 MCP / Recognizer dark ring-modulated drone & hollow mechanical pulse */
    ENG_LEGACY_BRASS,      /* 2010 Daft Punk CS-80 stereo supersaw brass with warm bloom */
    ENG_LEGACY_STRINGS,    /* 2010 Adagio dual-formant bowed cyber-strings & glass celesta */
    ENG_LEGACY_ELECTRO,    /* 2010 French electro / Derezzed resonant acid-303 bass & sharp lead */
    ENG_ARES_INDUSTRIAL,   /* 2025 NIN wavefolder + diode grit, fuzz sub-square & clangorous metallic FM */
    ENG_ARES_ELEGY         /* 2025 Reznor/Ross haunted lo-fi tape piano/organ & dark iron chimes */
};

enum {
    PERC_NONE = 0,
    PERC_8BIT,             /* NES pitch-sweep kick + 8-bit LFSR noise snare/hat */
    PERC_ELECTRO,          /* Punchy French-house 4x4 kick + crisp filtered offbeat hat */
    PERC_INDUSTRIAL        /* Distorted industrial sub-stomp + metallic clank snare & ticks */
};

/* Order: Cut Pul Rev Det | Pad Atk Rel Col | Pat Gat ATn | Bas Drv Gli Mod | Bpm Rt Sc ChM | Cho Dly DTm Shm | Tun MI Oct */
static const struct {
    const char *name;
    int16_t v[P_NPARAMS];
    uint8_t prog[8];         /* 8-chord cinematic arc in scale degrees */
    uint8_t flavor[8];       /* voicing color: 0=triad+oct, 1=add9/sus2, 2=min7/maj7, 3=open 5th+9th */
    uint8_t introspective;
    uint8_t pedal_bass;
    uint8_t spark_prob;
    uint8_t theme;           /* 0 = TRON: Legacy (Cyan/Amber), 1 = TRON: Ares (Red/Steel), 2 = TRON '82 (Blue/Yellow) */
    uint8_t engine;          /* ENG_* dedicated synthesis engine */
    uint8_t chord_bars;      /* bars per chord change (1, 2, 4, 6, 8) */
    uint16_t arp_mask;       /* custom 16-step arp rhythm mask */
    uint16_t bass_mask;      /* custom 16-step bass groove/retrigger mask */
    uint8_t perc_mode;       /* PERC_* optional synthesized micro-percussion */
    uint8_t chord_arp;       /* 1 = fast C64/NES 3-note chord trill */
} SCENES[EN_NSCENES] = {
    /* =================== BANK 1: TRON (1982) / 8-BIT & WENDY CARLOS (01-08) =================== */
    /* 01 FLYNN ARCADE: Bright arcade cabinet groove, C64 chord trill, 8-bit percussion */
    {"FLYNN ARCADE",
     {74, 88, 18, 22,  36, 10, 26, 0,  2, 38, 86,  78, 38,  8, 42,  114,  2, 0, 1,  14, 24, 0, 18,  0, 1, 0},
     {0, 5, 3, 4,  0, 2, 5, 4}, {0, 1, 0, 0,  0, 2, 1, 0}, 0, 0, 56, 2,
     ENG_CHIP_ARCADE, 2, 0xF5F5u, 0x5555u, PERC_8BIT, 1},
    /* 02 LIGHT CYCLE 82: Pad-free ultra-dry 142 BPM arcade chase + octave bassline */
    {"LIGHT CYCLE 82",
     {86, 96, 10, 26,   0,  8, 18, 0,  5, 28, 94,  90, 62,  6, 58,  142,  4, 2, 1,   6, 18, 0, 10,  0, 1, 0},
     {0, 1, 0, 6,  5, 1, 4, 0}, {3, 0, 3, 0,  3, 1, 0, 3}, 0, 0, 45, 2,
     ENG_CHIP_ARCADE, 1, 0xFFFFu, 0xAAAAu, PERC_8BIT, 0},
    /* 03 SPACE PARANOID: Tank shooter cabinet, syncopated pulse + chirping laser sparks */
    {"SPACE PARANOID",
     {76, 90, 22, 30,  42, 12, 28, 0,  4, 34, 88,  84, 52, 12, 50,  128,  9, 0, 1,  16, 36, 0, 24,  0, 1, 0},
     {0, 6, 5, 4,  0, 3, 6, 4}, {0, 0, 3, 0,  0, 1, 2, 0}, 0, 0, 72, 2,
     ENG_CHIP_ARCADE, 2, 0xD5B5u, 0x9595u, PERC_8BIT, 0},
    /* 04 MCP TOWER: No arp, menacing dark ring-modulated Master Control Program drone */
    {"MCP TOWER",
     {34,  0, 68, 56,  92, 62, 80, 0,  1, 60, 48,  94, 68, 60, 36,   80,  0, 3, 1,  42, 38, 2, 34,  0, 1, 0},
     {0, 0, 5, 4,  0, 6, 3, 4}, {3, 2, 3, 0,  3, 1, 2, 3}, 1, 1, 50, 2,
     ENG_MCP_RINGMOD, 4, 0x0000u, 0x0001u, PERC_NONE, 0},
    /* 05 RECOGNIZER 82: Colossal stomping geometric machine, sparse pulse & industrial clank */
    {"RECOGNIZER 82",
     {46, 68, 48, 48,  74, 36, 56, 0,  3, 44, 62,  94, 72, 28, 48,   90,  5, 0, 1,  32, 46, 2, 22,  0, 1, 0},
     {0, 5, 0, 6,  3, 5, 4, 0}, {3, 0, 3, 2,  3, 1, 0, 3}, 0, 1, 34, 2,
     ENG_MCP_RINGMOD, 4, 0x1111u, 0x1111u, PERC_INDUSTRIAL, 0},
    /* 06 SOLAR SAILER 82: Ethereal Wendy Carlos / Crumar GDS organ gliding across the data beam */
    {"SOLAR SAILER 82",
     {58, 30, 84, 42,  88, 70, 88, 1,  0, 68, 64,  58, 12, 48, 18,   74,  3, 4, 1,  56, 58, 3, 76,  0, 1, 0},
     {0, 4, 1, 5,  0, 2, 4, 0}, {1, 2, 1, 3,  2, 1, 2, 1}, 1, 1, 92, 2,
     ENG_CARLOS_ORGAN, 6, 0x4444u, 0x0001u, PERC_NONE, 0},
    /* 07 BIT YES NO: Ultra-dry staccato binary blips + chord trill, almost zero pad */
    {"BIT YES NO",
     {78, 96, 16, 14,  14,  8, 16, 1,  3, 18, 96,  62, 24,  6, 38,  122,  7, 1, 1,   8, 44, 1, 52,  0, 1, 0},
     {0, 3, 4, 0,  6, 3, 5, 0}, {0, 1, 2, 0,  1, 0, 2, 1}, 0, 0, 94, 2,
     ENG_CHIP_ARCADE, 2, 0xA492u, 0x4040u, PERC_NONE, 1},
    /* 08 ENCOM 1982: Majestic baroque Moog pipe-organ triumph */
    {"ENCOM 1982",
     {78, 56, 74, 38,  94, 42, 76, 0,  2, 54, 74,  78, 22, 20, 30,  104,  2, 4, 1,  48, 44, 1, 66,  0, 1, 0},
     {0, 4, 5, 3,  0, 1, 4, 0}, {1, 0, 2, 1,  3, 2, 1, 1}, 0, 0, 74, 2,
     ENG_CARLOS_ORGAN, 4, 0x5555u, 0x0101u, PERC_NONE, 0},

    /* ========================== BANK 2: TRON: LEGACY (2010) (09-16) ========================== */
    /* 09 THE GRID: Iconic monumental CS-80 brass opening with deep pulse & slow tension */
    {"THE GRID",
     {54, 36, 72, 60,  90, 62, 78, 0,  4, 50, 56,  84, 44, 38, 36,   94,  2, 0, 1,  66, 46, 1, 46,  0, 1, 0},
     {0, 0, 5, 3,  0, 6, 5, 4}, {3, 1, 2, 1,  0, 1, 2, 3}, 0, 0, 42, 0,
     ENG_LEGACY_BRASS, 4, 0x1111u, 0x0001u, PERC_NONE, 0},
    /* 10 SOLAR SAILER: Pure Adagio strings + glass celesta, zero arp, deep emotion */
    {"SOLAR SAILER",
     {46,  0, 90, 74,  92, 84, 94, 1,  0, 76, 38,  72, 14, 70, 20,   68,  6, 0, 1,  80, 56, 3, 84,  0, 1, 0},
     {0, 3, 5, 0,  2, 3, 4, 0}, {1, 2, 1, 3,  2, 1, 3, 1}, 1, 1, 92, 0,
     ENG_LEGACY_STRINGS, 6, 0x0000u, 0x0001u, PERC_NONE, 0},
    /* 11 SON OF FLYNN: Hypnotic Berlin-school electro + punchy 4x4 French kick */
    {"SON OF FLYNN",
     {68, 92, 42, 42,  38, 22, 44, 0,  4, 38, 82,  82, 58, 14, 74,  118,  2, 1, 1,  42, 64, 1, 24,  0, 1, 0},
     {0, 6, 3, 5,  0, 2, 6, 4}, {0, 1, 2, 1,  3, 2, 1, 0}, 0, 0, 28, 0,
     ENG_LEGACY_ELECTRO, 2, 0xF77Fu, 0x5555u, PERC_ELECTRO, 0},
    /* 12 LIGHT CYCLE: Dry acid-303 bass chase + sharp electro club beat */
    {"LIGHT CYCLE",
     {80, 96, 22, 58,  22, 12, 26, 0,  5, 28, 92,  92, 84, 10, 86,  128,  4, 2, 1,  26, 36, 0, 12,  0, 1, 0},
     {0, 1, 0, 5,  6, 1, 4, 0}, {3, 0, 3, 2,  1, 0, 3, 3}, 0, 0, 14, 0,
     ENG_LEGACY_ELECTRO, 1, 0xDD7Du, 0xAAAAu, PERC_ELECTRO, 0},
    /* 13 ENCOM: Crisp mainframe cybernetics, balanced brass + gentle electro groove */
    {"ENCOM",
     {62, 80, 62, 52,  62, 42, 62, 1,  2, 52, 74,  68, 30, 22, 52,  108,  9, 0, 1,  74, 62, 1, 56,  0, 1, 0},
     {0, 2, 5, 4,  0, 3, 6, 4}, {1, 2, 1, 0,  2, 1, 2, 3}, 0, 0, 64, 0,
     ENG_LEGACY_BRASS, 2, 0xB7B7u, 0x1111u, PERC_ELECTRO, 0},
    /* 14 OUTLANDS: Vast dark brooding wasteland, 8-bar swells, zero arp */
    {"OUTLANDS",
     {30,  0, 88, 72,  90, 86, 94, 0,  3, 70, 32,  92, 52, 78, 24,   70,  0, 3, 1,  64, 52, 4, 56,  0, 1, 0},
     {0, 5, 0, 6,  3, 5, 4, 0}, {3, 1, 3, 2,  1, 2, 3, 3}, 1, 1, 54, 0,
     ENG_LEGACY_STRINGS, 8, 0x0000u, 0x0001u, PERC_NONE, 0},
    /* 15 SEA OF SIM: Weightless crystal shimmer levitation, minimal bass, zero arp */
    {"SEA OF SIM",
     {50,  0, 95, 82,  92, 90, 96, 1,  0, 80, 42,  30,  8, 76, 16,   62,  3, 4, 1,  88, 66, 4, 96,  0, 1, 0},
     {0, 4, 1, 5,  0, 2, 4, 0}, {1, 2, 1, 2,  3, 1, 2, 1}, 1, 1, 98, 0,
     ENG_LEGACY_STRINGS, 6, 0x0000u, 0x0001u, PERC_NONE, 0},
    /* 16 FLYNN LIVES: Glorious emotional sunrise brass finale */
    {"FLYNN LIVES",
     {74, 68, 78, 70,  94, 54, 84, 0,  4, 56, 70,  78, 38, 28, 44,  102,  7, 4, 1,  74, 54, 1, 76,  0, 1, 0},
     {0, 4, 5, 3,  0, 1, 4, 0}, {1, 0, 2, 1,  3, 2, 1, 1}, 0, 0, 80, 0,
     ENG_LEGACY_BRASS, 4, 0xF5F5u, 0x0101u, PERC_NONE, 0},

    /* =================== BANK 3: TRON: ARES (2025) / NINE INCH NAILS (17-24) =================== */
    /* 17 ARES PROTOCOL: Syncopated industrial wavefolder assault + sub-stomp percussion */
    {"ARES PROTOCOL",
     {68, 86, 28, 56,  48, 18, 38, 0,  4, 34, 88,  92, 90, 16, 76,  122,  1, 2, 1,  32, 42, 1, 24,  0, 1, 0},
     {0, 1, 0, 5,  0, 1, 4, 1}, {3, 0, 3, 2,  3, 0, 1, 0}, 0, 0, 32, 1,
     ENG_ARES_INDUSTRIAL, 2, 0xD55Du, 0x9249u, PERC_INDUSTRIAL, 0},
    /* 18 DILLINGER: Slow suffocating corporate dread & distant industrial machinery */
    {"DILLINGER",
     {36, 32, 58, 66,  86, 60, 76, 0,  1, 52, 46,  94, 78, 56, 42,   84,  5, 0, 1,  52, 48, 2, 40,  0, 1, 0},
     {0, 0, 5, 4,  0, 6, 3, 4}, {3, 1, 2, 3,  3, 2, 1, 3}, 0, 1, 44, 1,
     ENG_ARES_INDUSTRIAL, 4, 0x1010u, 0x1001u, PERC_INDUSTRIAL, 0},
    /* 19 RED GRID: Ultra-dry 134 BPM laser fury, wavefolded bass & full industrial beat */
    {"RED GRID",
     {82, 96, 16, 62,  18, 10, 24, 0,  5, 26, 94,  94, 96, 10, 86,  134,  2, 2, 1,  20, 34, 0, 14,  0, 1, 0},
     {0, 1, 6, 1,  0, 5, 4, 1}, {3, 0, 3, 0,  3, 2, 0, 3}, 0, 0, 22, 1,
     ENG_ARES_INDUSTRIAL, 1, 0xFFFFu, 0xAAAAu, PERC_INDUSTRIAL, 0},
    /* 20 GHOST IN CODE: Fragile lo-fi tape piano & iron chimes, zero arp, zero beat */
    {"GHOST IN CODE",
     {42,  0, 86, 62,  92, 32, 92, 1,  0, 72, 36,  54, 18, 62, 18,   66,  9, 3, 1,  62, 58, 3, 76,  0, 1, 0},
     {0, 5, 3, 4,  0, 6, 5, 4}, {1, 2, 1, 3,  2, 1, 2, 3}, 1, 1, 92, 1,
     ENG_ARES_ELEGY, 6, 0x0000u, 0x0001u, PERC_NONE, 0},
    /* 21 ZERO DAY: Cold mechanical mainframe intrusion, tight syncopated pulse */
    {"ZERO DAY",
     {62, 90, 28, 44,  28, 18, 34, 0,  3, 30, 86,  86, 82, 16, 68,  116,  4, 2, 1,  28, 56, 1, 28,  0, 1, 0},
     {0, 1, 0, 6,  5, 1, 4, 0}, {0, 3, 1, 2,  3, 0, 2, 3}, 0, 1, 40, 1,
     ENG_ARES_INDUSTRIAL, 2, 0xB56Du, 0x5555u, PERC_INDUSTRIAL, 0},
    /* 22 BLACK ICE: Vast abyssal 8-bar dark tape drone, zero arp, zero beat */
    {"BLACK ICE",
     {34,  0, 92, 82,  92, 90, 96, 1,  2, 70, 38,  84, 38, 82, 26,   72,  7, 0, 1,  82, 64, 4, 84,  0, 1, 0},
     {0, 3, 5, 2,  0, 6, 4, 0}, {2, 1, 3, 2,  1, 2, 3, 1}, 1, 1, 88, 1,
     ENG_ARES_ELEGY, 8, 0x0000u, 0x0001u, PERC_NONE, 0},
    /* 23 MACHINE GOD: Massive wall-of-sound industrial stomp + crimson cathedral */
    {"MACHINE GOD",
     {72, 90, 64, 74,  86, 30, 64, 0,  4, 40, 88,  96, 96, 20, 78,  126, 11, 2, 1,  52, 50, 1, 56,  0, 1, 0},
     {0, 1, 5, 4,  0, 6, 1, 4}, {3, 0, 2, 3,  3, 1, 0, 3}, 0, 0, 48, 1,
     ENG_ARES_INDUSTRIAL, 2, 0xF77Fu, 0x5555u, PERC_INDUSTRIAL, 0},
    /* 24 RED SUNRISE: Cathartic apocalyptic finale, saturated elegy keys + iron shimmer */
    {"RED SUNRISE",
     {72, 56, 84, 70,  94, 52, 88, 0,  2, 56, 68,  80, 56, 34, 46,   96,  0, 3, 1,  74, 56, 1, 84,  0, 1, 0},
     {0, 5, 3, 6,  0, 5, 4, 0}, {1, 2, 1, 3,  2, 1, 3, 1}, 0, 0, 82, 1,
     ENG_ARES_ELEGY, 4, 0x5555u, 0x0101u, PERC_NONE, 0},
};

const char *en_scene_name(int i) { return SCENES[(unsigned)i < EN_NSCENES ? i : 0].name; }
int en_scene_theme(int i) { return (int)SCENES[(unsigned)i < EN_NSCENES ? i : 0].theme; }

void en_scene(int i, int16_t *par, uint16_t *pool)
{
    int p;
    i = (unsigned)i < EN_NSCENES ? i : 0;
    for (p = 0; p < P_NPARAMS; p++)
        par[p] = SCENES[i].v[p];
    *pool = EN_SCALE_POOL[SCENES[i].v[P_SCALE]];
}

static char *itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg) v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
    return b;
}

void en_param_text(int i, int v, char *b)
{
    static const char *const ONOFF[2] = {"Off", "On"};
    static const char *const PCLR[2] = {"BRASS", "STRINGS"};
    static const char *const CMOD[2] = {"POLY", "CHORD"};
    const char *s = 0;
    if (i == P_PADCOLOR) s = PCLR[v ? 1 : 0];
    else if (i == P_CHORDMODE) s = CMOD[v ? 1 : 0];
    else if (i == P_ARPPAT) s = EN_ARPPAT_NAME[(unsigned)v < EN_NARPPAT ? v : 0];
    else if (i == P_DTIME) s = EN_DTIME_NAME[(unsigned)v < EN_NDTIMES ? v : 0];
    else if (i == P_SCALE) s = EN_SCALE_NAME[(unsigned)v < EN_NSCALES ? v : 0];
    else if (i == P_ROOT) s = EN_NOTE_NAME[(unsigned)v < 12u ? v : 0];
    else if (i == P_MIDI) s = ONOFF[v ? 1 : 0];
    if (s) {
        int k = 0;
        while (s[k] && k < 9) { b[k] = s[k]; k++; }
        b[k] = 0;
        return;
    }
    if ((i == P_TUNE || i == P_OCT) && v > 0) *b++ = '+';
    b = itoa_s(v, b);
    if (i == P_GATE) { *b++ = '%'; *b = 0; }
}

/* ----------------------------------------------------- scale & chords --- */
int en_scale_notes(uint32_t pool, int *steps)
{
    int i, n = 0;
    for (i = 0; i < 12; i++)
        if (pool >> i & 1u)
            steps[n++] = i;
    return n;
}

const char *en_chord_name(const int *pcs, int n, char *buf)
{
    static const struct {
        uint16_t mask;
        const char *q;
    } T[] = {
        {0x091u, ""},     {0x089u, "m"},    {0x491u, "7"},    {0x891u, "M7"},   {0x489u, "m7"},
        {0x291u, "6"},    {0x289u, "m6"},   {0x095u, "add9"}, {0x08Du, "m9"},   {0x111u, "aug"},
        {0x049u, "dim"},  {0x085u, "sus2"}, {0x0A1u, "sus4"}, {0x081u, "5"},
    };
    uint32_t m = 0;
    int i, r = pcs[0], best = -1, best_s = -100;
    char *p = buf;
    while (r < 0) r += 12;
    while (r >= 12) r -= 12;
    const char *s = EN_NOTE_NAME[r];
    for (i = 0; i < n; i++) {
        int d = pcs[i] - r;
        while (d < 0) d += 12;
        while (d >= 12) d -= 12;
        m |= 1u << (uint32_t)d;
    }
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) {
        uint32_t tm = T[i].mask;
        if ((m & tm) == tm) {
            int extra = 0, b;
            for (b = 0; b < 12; b++)
                if ((m & ~tm) >> b & 1u)
                    extra++;
            int sc = -extra * 3 + (tm > 0x100u ? 2 : 0);
            if (sc > best_s) { best_s = sc; best = i; }
        }
    }
    while (*s) *p++ = *s++;
    if (best >= 0) {
        s = T[best].q;
        while (*s) *p++ = *s++;
    }
    *p = 0;
    return buf;
}

/* ------------------------------------------------------ command queue --- */
enum { C_SET = 1, C_POOL, C_PLAY, C_NEXT, C_FREEZE, C_SEED, C_PANIC, C_SCENE, C_NOTEON, C_NOTEOFF, C_CLK, C_SUSTAIN, C_SPK, C_BOOTFX };
#define QN 64u
static uint32_t q[QN];
static volatile uint32_t qw, qr;

static void post(uint32_t cmd, uint32_t a, int b)
{
    uint32_t w = qw, nw = (w + 1u) & (QN - 1u);
    if (nw == qr) return;
    q[w] = cmd | (a & 0xFFu) << 8 | (uint32_t)(b & 0xFFFF) << 16;
    BARRIER();
    qw = nw;
}

void en_set(int param, int value) { post(C_SET, (uint32_t)param, value); }
void en_pool(uint32_t pool) { post(C_POOL, 0, (int)(pool & 0xFFFu)); }
void en_play(int on) { post(C_PLAY, 0, on ? 1 : 0); }
void en_next(void) { post(C_NEXT, 0, 0); }
void en_freeze(int on) { post(C_FREEZE, 0, on ? 1 : 0); }
void en_seed(uint32_t s) { post(C_SEED, 0, (int)(s & 0xFFFFu)); }
void en_panic(void) { post(C_PANIC, 0, 0); }
void en_scene_load(int scene) { post(C_SCENE, (uint32_t)scene, 0); }
void en_note_on(int midi_note, int vel) { post(C_NOTEON, (uint32_t)midi_note, vel); }
void en_note_off(int midi_note) { post(C_NOTEOFF, (uint32_t)midi_note, 0); }
void en_clock(int msg) { post(C_CLK, (uint32_t)msg, 0); }
void en_sustain(int on) { post(C_SUSTAIN, 0, on ? 1 : 0); }
void en_speaker_mode(int on) { post(C_SPK, 0, on ? 1 : 0); }
void en_boot_fx(int on) { post(C_BOOTFX, 0, on ? 1 : 0); }

/* ----------------------------------------------------- telemetry (UI) --- */
volatile uint8_t en_playing, en_frozen, en_ext;
volatile uint8_t en_chord[EN_NPAD];
volatile uint8_t en_chord_root;
volatile uint8_t en_arp_step;
volatile uint8_t en_arp_note;
volatile uint8_t en_bass_note;
volatile uint32_t en_bars;
volatile uint32_t en_pulse_cnt;
volatile uint32_t en_bass_cnt;
volatile uint32_t en_spark_cnt;
volatile uint32_t en_key_cnt;
volatile uint8_t en_last_key;
volatile float en_pad_level;
volatile float en_bass_level;
volatile float en_arp_glow;
volatile float en_spark_glow;
volatile float en_lfo_val;
volatile float en_pump_val;
volatile float en_beat_phase;
volatile float en_out_peak;
volatile float en_spec[12];
volatile uint8_t en_pad_note[EN_NPAD];
volatile float en_pad_amp[EN_NPAD];
volatile uint16_t en_arp_mask;

/* ------------------------------------------------------ synth helpers --- */
#define BLK 64u

static uint32_t rng = 0x20101217u;
static inline float frand(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float)(rng & 0xFFFFu) * (1.0f / 65536.0f);
}

static int16_t par[P_NPARAMS];
static uint32_t scale_pool = 0x05ADu;
static int scale_n = 7, scale_steps[12];
static int cur_scene = 0;
static int prog_idx = 0;
static uint32_t auto_bar_steps = 0;

static float tune_mul = 1.0f;
static inline float m2f(float midi)
{
    return 440.0f * fm_exp2f((midi - 69.0f) * (1.0f / 12.0f)) * tune_mul;
}

static inline float poly_blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

typedef struct {
    float ic1eq, ic2eq;
} svf_t;

static inline float svf_lp(svf_t *f, float x, float g, float k)
{
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = x - f->ic2eq;
    float v1 = a1 * f->ic1eq + a2 * v3;
    float v2 = f->ic2eq + a2 * f->ic1eq + a3 * v3;
    f->ic1eq = fm_flush(2.0f * v1 - f->ic1eq);
    f->ic2eq = fm_flush(2.0f * v2 - f->ic2eq);
    return v2;
}

static inline float svf_bp(svf_t *f, float x, float g, float k)
{
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    float v3 = x - f->ic2eq;
    float v1 = a1 * f->ic1eq + a2 * v3;
    float v2 = f->ic2eq + a2 * f->ic1eq + a3 * v3;
    f->ic1eq = fm_flush(2.0f * v1 - f->ic1eq);
    f->ic2eq = fm_flush(2.0f * v2 - f->ic2eq);
    return v1;
}

/* ------------------------------------------- Layer 1: LEGACY PAD (4v) --- */
typedef struct {
    float ph[3];         /* 3 PolyBLEP saws (center, detune- L, detune+ R) */
    float ph_oct;        /* upper octave air saw (strings / open brass) */
    float freq, freq_t;
    float env, fenv;     /* amplitude env & CS-80 brass filter bloom env */
    float drift_ph, drift_inc;
    float breath_ph, breath_inc; /* unequal introspective bow-swell tide */
    float vib_ph;        /* delayed orchestral / CS-80 aftertouch vibrato */
    svf_t lp;
    svf_t form1, form2;  /* dual orchestral string body resonators (620 Hz & 2100 Hz) */
    uint8_t note;
    uint8_t gate;
    uint8_t held_key;
    uint32_t age;
} pad_v_t;

static pad_v_t pad[EN_NPAD];
static uint32_t voice_age = 1u;
static const float PAD_PAN[EN_NPAD] = {-0.68f, -0.24f, 0.24f, 0.68f};
static const float BREATH_HZ[EN_NPAD] = {0.091f, 0.071f, 0.059f, 0.047f}; /* unequal 11s..21s tides */

/* ------------------------------------------ Layer 2: GRID BASS (mono) --- */
static struct {
    float ph_sub, ph_saw;
    float freq, freq_t;
    float env, fenv;
    svf_t lp;
    uint8_t note;
    uint8_t gate;
} bass;

/* ----------------------------------------- Layer 3: LIGHT PULSE (arp) --- */
static struct {
    float ph1, ph2, ph_fm;
    float freq;
    float env, fenv;
    float pan;
    svf_t lp;
    uint8_t note;
    uint8_t midi_note;
    uint8_t gate;
    uint32_t gate_rem;
    uint8_t accent;
    uint32_t trill_cnt;
    uint8_t trill_idx;
    float trill_f[3];
} arp;

/* Optional synthesized micro-percussion (zero samples: NES / French Electro / Industrial) */
static struct {
    float k_ph, k_freq, k_env;
    float n_env, n_hp_x, n_hp_y, n_tone, n_ph;
    float k_gain, n_gain;
    uint32_t lfsr;
    uint8_t is_snare;
} perc;

static void perc_clear(void)
{
    perc.k_ph = perc.k_freq = perc.k_env = 0.0f;
    perc.n_env = perc.n_hp_x = perc.n_hp_y = perc.n_tone = perc.n_ph = 0.0f;
    perc.k_gain = perc.n_gain = 0.0f;
    perc.lfsr = 0xACE1u;
    perc.is_snare = 0;
}

static void perc_trigger(int mode, int s)
{
    int kick = 0, snare = 0, hat = 0;
    if (mode == PERC_8BIT) {
        kick  = (s == 0 || s == 8 || (s == 10 && par[P_TEMPO] >= 130));
        snare = (s == 4 || s == 12);
        hat   = (s & 1) == 0 && !kick && !snare;
        if (kick)  { perc.k_freq = 148.0f; perc.k_env = 1.0f; perc.k_gain = 0.34f; }
        if (snare) { perc.n_env = 1.0f; perc.n_gain = 0.24f; perc.is_snare = 1; perc.n_tone = 190.0f; }
        else if (hat) { perc.n_env = 0.55f; perc.n_gain = 0.12f; perc.is_snare = 0; }
    } else if (mode == PERC_ELECTRO) {
        kick  = (s == 0 || s == 4 || s == 8 || s == 12);
        hat   = (s == 2 || s == 6 || s == 10 || s == 14);
        if (kick) { perc.k_freq = 162.0f; perc.k_env = 1.0f; perc.k_gain = 0.38f; }
        if (hat)  { perc.n_env = 0.80f; perc.n_gain = 0.18f; perc.is_snare = 0; }
    } else if (mode == PERC_INDUSTRIAL) {
        kick  = (s == 0 || s == 6 || s == 8 || s == 12);
        snare = (s == 4 || s == 12);
        hat   = !kick && !snare && ((s & 1) == 0 || s == 15);
        if (kick)  { perc.k_freq = 132.0f; perc.k_env = 1.0f; perc.k_gain = 0.38f; }
        if (snare) { perc.n_env = 1.0f; perc.n_gain = 0.26f; perc.is_snare = 1; perc.n_tone = 520.0f; }
        else if (hat) { perc.n_env = 0.50f; perc.n_gain = 0.14f; perc.is_snare = 0; }
    }
    if (kick) {
        perc.k_ph = 0.0f;
        en_bass_cnt++;
    }
}

static void arp_midi_off(void)
{
    if (arp.midi_note) {
        if (par[P_MIDI])
            en_midi_out(0x8Fu, (uint32_t)arp.midi_note, 0u);
        arp.midi_note = 0;
    }
}

/* ---------------------------------- Layer 4: DATA SPARKS (2v chimes) --- */
#define NSPK 2
typedef struct {
    float ph_c, ph_m;
    float dt_c, dt_m;
    float env, mod_env;
    float pan;
    uint8_t on;
} spark_v_t;
static spark_v_t spk[NSPK];
static int spk_rr = 0;

/* Active chord / keyboard state */
static uint8_t held_notes[8];
static int held_cnt = 0;
static uint8_t sustain_on = 0;
static uint8_t chord_notes[EN_NPAD] = {50, 57, 62, 65};
static uint8_t chord_root_pc = 2;
static uint8_t user_override = 0;
static uint32_t user_idle_steps = 0;

/* Built-in speaker protection (115 Hz HPF + safe volume ceiling when plat_headphones() == 0) */
static uint8_t spk_mode = 0;
static float spk_mix = 0.0f;
static float spk_hp_xl = 0.0f, spk_hp_yl = 0.0f;
static float spk_hp_xr = 0.0f, spk_hp_yr = 0.0f;

/* 80s CRT TV power-on procedural SFX (~1.15 s at 44.1 kHz) */
#define BOOT_FX_LEN 50715u
static uint8_t boot_fx_on = 0;
static uint8_t boot_fx_stopping = 0;
static uint32_t boot_fx_s = 0;
static float boot_fx_fade = 1.0f;
static float boot_thump_ph = 0.0f, boot_fly_ph = 0.0f, boot_hum_ph = 0.0f;
static float boot_hp_x = 0.0f, boot_hp_y = 0.0f, boot_lp_y = 0.0f;

/* Clock, slow introspective tide & modulation */
static float step_len = EN_SR * 60.0f / (96.0f * 4.0f);
static float pulse_left = 0.0f;
static uint32_t step_cnt = 0;
static uint32_t clk_ticks = 0, ext_age = 0;
static float lfo_ph = 0.0f;
static float tide_ph = 0.0f; /* slow 35-second emotional arc */
static float pump_phase = 0.0f;

/* Smooth parameters */
static float sm_cutoff = 0.56f, sm_detune = 0.54f, sm_pad = 0.80f;
static float sm_bass = 0.76f, sm_pulse = 0.56f, sm_rev = 0.68f;
static float sm_dly = 0.48f, sm_cho = 0.60f, sm_shim = 0.38f;
static float rev_in_gain = 1.0f;

/* ---------------------------------- Layer 5: DIGITAL CATHEDRAL FX --- */
#define CHO_N 1024
#define CHO_MASK (CHO_N - 1)
static float cho_l[CHO_N] EN_POOL;
static float cho_r[CHO_N] EN_POOL;
static int cho_w = 0;
static float cho_lfo = 0.0f;

static inline float cho_read(const float *buf, float d)
{
    int k = (int)d;
    float f = d - (float)k;
    int i0 = (cho_w - k) & CHO_MASK;
    int i1 = (i0 - 1) & CHO_MASK;
    return buf[i0] + (buf[i1] - buf[i0]) * f;
}

#define DLY_N 20000
static int16_t dly_l[DLY_N] EN_POOL;
static int16_t dly_r[DLY_N] EN_POOL;
static int dly_w = 0, dly_half = 0;
static float dly_len = 7000.0f, dly_len_t = 7000.0f;
static float dly_lp_l = 0.0f, dly_lp_r = 0.0f;
static float dly_prev_l = 0.0f, dly_prev_r = 0.0f;
static float dly_cur_l = 0.0f, dly_cur_r = 0.0f;
static float dly_dc_xl = 0.0f, dly_dc_yl = 0.0f;
static float dly_dc_xr = 0.0f, dly_dc_yr = 0.0f;

static inline float safe_f(float x)
{
    return (x == x) ? fm_clampf(fm_flush(x), -4.0f, 4.0f) : 0.0f;
}

static inline float dly_tap(const int16_t *b, float d)
{
    int k = (int)d;
    float f = d - (float)k;
    int i0 = dly_w - k;
    if (i0 < 0) i0 += DLY_N;
    int i1 = i0 - 1;
    if (i1 < 0) i1 += DLY_N;
    return ((float)b[i0] + ((float)b[i1] - (float)b[i0]) * f) * (1.0f / 32000.0f);
}

#define DS(n) (((n) * 14818 + 5000) / 10000)
#define PRE_N 1323
#define EXC DS(16)
enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
static const int DL_LEN[L_N] = {PRE_N, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};
#define DL_TOTAL (PRE_N + DS(142) + DS(107) + DS(379) + DS(277) + DS(672) + DS(4453) + DS(1800) + DS(3720) + DS(908) + \
                  DS(4217) + DS(2656) + DS(3163) + 2 * (EXC + 2))
static float pl_buf[DL_TOTAL] EN_POOL;
typedef struct {
    float *b;
    int n, i;
} dl_t;
static dl_t dl[L_N];
static float pl_bw, pl_damp_l, pl_damp_r, pl_decay = 0.72f, pl_decay_t = 0.72f, pl_dd2 = 0.5f;
static float pl_lfo_s = 0.0f, pl_lfo_c = 1.0f;

#define SHIM_N 2048
#define SHIM_MASK (SHIM_N - 1)
static float shim_buf[SHIM_N] EN_POOL;
static int shim_w = 0;
static float shim_ph = 0.0f;
static float shim_lp = 0.0f;
static float shim_hp_x = 0.0f, shim_hp_y = 0.0f;
static float rev_dc_xl = 0.0f, rev_dc_yl = 0.0f;
static float rev_dc_xr = 0.0f, rev_dc_yr = 0.0f;

static inline float shim_step(float in)
{
    float p1, p2, w1, w2, d1, d2, s1, s2, out, hp;
    int k;
    float f;
    shim_buf[shim_w] = in;
    p1 = shim_ph;
    p2 = p1 + 0.5f;
    if (p2 >= 1.0f) p2 -= 1.0f;
    d1 = (1.0f - p1) * 1400.0f + 16.0f;
    d2 = (1.0f - p2) * 1400.0f + 16.0f;
    w1 = 0.5f - 0.5f * fm_cosf(p1 * FM_TWO_PI);
    w2 = 0.5f - 0.5f * fm_cosf(p2 * FM_TWO_PI);
    k = (int)d1; f = d1 - (float)k;
    s1 = shim_buf[(shim_w - k) & SHIM_MASK] * (1.0f - f) + shim_buf[(shim_w - k - 1) & SHIM_MASK] * f;
    k = (int)d2; f = d2 - (float)k;
    s2 = shim_buf[(shim_w - k) & SHIM_MASK] * (1.0f - f) + shim_buf[(shim_w - k - 1) & SHIM_MASK] * f;
    shim_w = (shim_w + 1) & SHIM_MASK;
    shim_ph += 1.0f / 1400.0f;
    if (shim_ph >= 1.0f) shim_ph -= 1.0f;
    out = s1 * w1 + s2 * w2;
    shim_lp += 0.25f * (out - shim_lp);
    shim_lp = safe_f(shim_lp);
    /* ~240 Hz 1-pole HPF: eliminates DC feedback & low-end mud from +1 oct shimmer */
    hp = shim_lp - shim_hp_x + 0.966f * shim_hp_y;
    shim_hp_x = shim_lp;
    shim_hp_y = safe_f(hp);
    return shim_hp_y;
}

static inline float tap(const dl_t *d, int k)
{
    int j = d->i - k;
    return d->b[j < 0 ? j + d->n : j];
}
static inline void push(dl_t *d, float x)
{
    d->b[d->i] = x;
    if (++d->i >= d->n) d->i = 0;
}
static inline float allpass(dl_t *d, int len, float x, float g)
{
    float z = tap(d, len), v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}
static inline float allpass_mod(dl_t *d, float len, float x, float g)
{
    int k = (int)len;
    float f = len - (float)k;
    float z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f;
    float v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}

static inline void reverb_step(float in, float *ol, float *or_)
{
    float x, a, b, damp, fb_l, fb_r, sh, dcl, dcr;
    fb_l = tap(&dl[L_D2R], DS(3163));
    fb_r = tap(&dl[L_D2L], DS(3720));
    /* ~18 Hz DC blockers + transparent soft limiter prevent runaway DC-lock in tank/shimmer loop */
    dcl = fb_l - rev_dc_xl + 0.9974f * rev_dc_yl;
    rev_dc_xl = safe_f(fb_l);
    rev_dc_yl = safe_f(dcl);
    dcr = fb_r - rev_dc_xr + 0.9974f * rev_dc_yr;
    rev_dc_xr = safe_f(fb_r);
    rev_dc_yr = safe_f(dcr);
    fb_l = fm_tanhf(rev_dc_yl * 0.72f) * 1.3888889f;
    fb_r = fm_tanhf(rev_dc_yr * 0.72f) * 1.3888889f;

    sh = shim_step((fb_l + fb_r) * 0.5f);
    float shim_amt = en_frozen ? 0.0f : (sm_shim * sm_shim * 0.19f);
    push(&dl[L_PRE], safe_f(in + sh * shim_amt));
    x = tap(&dl[L_PRE], PRE_N);
    pl_bw = safe_f(pl_bw + 0.68f * (x - pl_bw));
    x = allpass(&dl[L_IN1], DS(142), pl_bw, 0.75f);
    x = allpass(&dl[L_IN2], DS(107), x, 0.75f);
    x = allpass(&dl[L_IN3], DS(379), x, 0.625f);
    x = allpass(&dl[L_IN4], DS(277), x, 0.625f);
    {
        float s = pl_lfo_s + 0.00011f * pl_lfo_c;
        float c = pl_lfo_c - 0.00011f * s;
        float n2 = s * s + c * c;
        if (n2 > 1.02f || n2 < 0.98f) {
            float inv = fm_rsqrtf(n2 > 0.0001f ? n2 : 1.0f);
            s *= inv;
            c *= inv;
        }
        pl_lfo_s = fm_clampf(s, -1.0f, 1.0f);
        pl_lfo_c = fm_clampf(c, -1.0f, 1.0f);
    }
    {
        int th = SCENES[cur_scene].theme;
        damp = en_frozen ? 0.92f :
               (th == 1 ? (0.24f + 0.34f * sm_shim) :
               (th == 2 ? (0.44f + 0.40f * sm_shim) :
                          (0.34f + 0.46f * sm_shim)));
    }
    a = allpass_mod(&dl[L_APL], (float)DS(672) + (float)EXC * pl_lfo_s, x + pl_decay * fb_l, -0.7f);
    push(&dl[L_D1L], a);
    b = tap(&dl[L_D1L], DS(4453));
    pl_damp_l = safe_f(pl_damp_l + damp * (b - pl_damp_l));
    b = allpass(&dl[L_AP2L], DS(1800), pl_damp_l * pl_decay, pl_dd2);
    push(&dl[L_D2L], b);

    a = allpass_mod(&dl[L_APR], (float)DS(908) + (float)EXC * pl_lfo_c, x + pl_decay * fb_r, -0.7f);
    push(&dl[L_D1R], a);
    b = tap(&dl[L_D1R], DS(4217));
    pl_damp_r = safe_f(pl_damp_r + damp * (b - pl_damp_r));
    b = allpass(&dl[L_AP2R], DS(2656), pl_damp_r * pl_decay, pl_dd2);
    push(&dl[L_D2R], b);

    *ol = 0.58f * (tap(&dl[L_D1R], DS(266)) + tap(&dl[L_D1R], DS(2974)) - tap(&dl[L_AP2R], DS(1913)) +
                   tap(&dl[L_D2R], DS(1996)) - tap(&dl[L_D1L], DS(1990)) - tap(&dl[L_AP2L], DS(187)) -
                   tap(&dl[L_D2L], DS(1066)));
    *or_ = 0.58f * (tap(&dl[L_D1L], DS(353)) + tap(&dl[L_D1L], DS(3627)) - tap(&dl[L_AP2L], DS(1228)) +
                    tap(&dl[L_D2L], DS(2673)) - tap(&dl[L_D1R], DS(2111)) - tap(&dl[L_AP2R], DS(335)) -
                    tap(&dl[L_D2R], DS(121)));
}

static void fx_clear(void)
{
    int i;
    float *p = pl_buf;
    for (i = 0; i < L_N; i++) {
        dl[i].b = p;
        dl[i].n = DL_LEN[i];
        dl[i].i = 0;
        p += DL_LEN[i];
    }
    for (i = 0; i < DL_TOTAL; i++) pl_buf[i] = 0.0f;
    for (i = 0; i < CHO_N; i++) cho_l[i] = cho_r[i] = 0.0f;
    for (i = 0; i < DLY_N; i++) dly_l[i] = dly_r[i] = 0;
    for (i = 0; i < SHIM_N; i++) shim_buf[i] = 0.0f;
    pl_bw = pl_damp_l = pl_damp_r = 0.0f;
    pl_lfo_s = 0.0f;
    pl_lfo_c = 1.0f;
    dly_lp_l = dly_lp_r = dly_prev_l = dly_prev_r = dly_cur_l = dly_cur_r = 0.0f;
    dly_dc_xl = dly_dc_yl = dly_dc_xr = dly_dc_yr = 0.0f;
    rev_dc_xl = rev_dc_yl = rev_dc_xr = rev_dc_yr = 0.0f;
    shim_lp = shim_hp_x = shim_hp_y = 0.0f;
}

/* ------------------------------------------- Data Sparks (crystal FM) --- */
static void trigger_spark(int midi_note)
{
    int eng = SCENES[cur_scene].engine;
    spark_v_t *v = &spk[spk_rr];
    spk_rr = (spk_rr + 1) % NSPK;
    if (eng == ENG_ARES_INDUSTRIAL || eng == ENG_ARES_ELEGY) {
        while (midi_note < 56) midi_note += 12;
        while (midi_note > 80) midi_note -= 12;
    } else if (eng == ENG_MCP_RINGMOD) {
        while (midi_note < 48) midi_note += 12;
        while (midi_note > 72) midi_note -= 12;
    } else {
        while (midi_note < 72) midi_note += 12;
        while (midi_note > 96) midi_note -= 12;
    }
    float f = m2f((float)midi_note);
    v->ph_c = 0.0f;
    v->ph_m = 0.0f;
    v->dt_c = f * (1.0f / EN_SR);
    if (eng == ENG_ARES_INDUSTRIAL || eng == ENG_ARES_ELEGY)
        v->dt_m = v->dt_c * ((frand() > 0.45f) ? 1.414f : 2.756f);
    else if (eng == ENG_MCP_RINGMOD)
        v->dt_m = v->dt_c * 1.3348f;
    else if (eng == ENG_CHIP_ARCADE)
        v->dt_m = v->dt_c * ((frand() > 0.50f) ? 2.0f : 4.0f);
    else
        v->dt_m = v->dt_c * ((frand() > 0.45f) ? 2.0f : 3.005f);
    if (v->dt_m > 0.45f) v->dt_m = 0.45f;
    v->env = 1.0f;
    v->mod_env = 1.0f;
    v->pan = (frand() - 0.5f) * 1.4f;
    v->on = 1;
    en_spark_glow = 1.0f;
    en_spark_cnt++;
}

/* ------------------------------------------- chord & voice allocation --- */
static void update_scale(void)
{
    scale_n = en_scale_notes(scale_pool, scale_steps);
    if (scale_n < 3) {
        scale_pool = EN_SCALE_POOL[0];
        scale_n = en_scale_notes(scale_pool, scale_steps);
    }
}

static inline int floor_div12(int x)
{
    return (x >= 0) ? (x / 12) : ((x - 11) / 12);
}

/* Build a cinematic 4-voice TRON voicing with selectable flavor (triad, add9/sus2, 7th, open 5th+9th) */
static void build_degree_chord(int deg, int flavor, int base_oct_midi, int clamp_lo, int clamp_hi,
                               uint8_t out[EN_NPAD], uint8_t *out_root_pc)
{
    int root_pc = par[P_ROOT];
    int d0 = ((deg % scale_n) + scale_n) % scale_n;
    int d1 = (d0 + 1) % scale_n; /* 2nd / 9th */
    int d2 = (d0 + 2) % scale_n; /* 3rd */
    int d4 = (d0 + 4) % scale_n; /* 5th */
    int d6 = (d0 + 6) % scale_n; /* 7th */

    int n0 = base_oct_midi + scale_steps[d0];
    int n5 = base_oct_midi + scale_steps[d4] + (d4 < d0 ? 12 : 0);
    int n3 = base_oct_midi + 12 + scale_steps[d2] + (d2 < d0 ? 12 : 0);
    int n9 = base_oct_midi + 12 + scale_steps[d1] + (d1 < d0 ? 12 : 0);
    int n7 = base_oct_midi + 12 + scale_steps[d6] + (d6 < d0 ? 12 : 0);

    while (n0 < clamp_lo) { n0 += 12; n5 += 12; n3 += 12; n9 += 12; n7 += 12; }
    while (n0 > clamp_hi) { n0 -= 12; n5 -= 12; n3 -= 12; n9 -= 12; n7 -= 12; }
    while (n5 > 94) n5 -= 12;
    while (n3 > 96) n3 -= 12;
    while (n9 > 96) n9 -= 12;
    while (n7 > 96) n7 -= 12;

    out[0] = (uint8_t)n0;
    out[1] = (uint8_t)n5;
    if (flavor == 1) {       /* lush add9 / sus2 cinema voicing */
        out[2] = (uint8_t)n3;
        out[3] = (uint8_t)n9;
    } else if (flavor == 2) { /* wistful min7 / maj7 */
        out[2] = (uint8_t)n3;
        out[3] = (uint8_t)n7;
    } else if (flavor == 3) { /* monumental open 5th + oct + 9th (Solar Sailer / Outlands!) */
        out[2] = (uint8_t)(n0 + 12 <= 96 ? n0 + 12 : n0);
        out[3] = (uint8_t)n9;
    } else {                  /* classic brass triad + octave */
        out[2] = (uint8_t)n3;
        out[3] = (uint8_t)(n0 + 12 <= 96 ? n0 + 12 : n0);
    }
    *out_root_pc = (uint8_t)((root_pc + scale_steps[d0]) % 12);
}

static void trigger_bass(uint8_t midi_note, int retrigger)
{
    int bn = (int)midi_note;
    while (bn > 55) bn -= 12;
    while (bn < 28) bn += 12;
    bass.note = (uint8_t)bn;
    bass.freq_t = m2f((float)bn);
    if (bass.freq <= 1.0f || !bass.gate)
        bass.freq = bass.freq_t;
    bass.gate = 1;
    if (retrigger)
        bass.fenv = 1.0f;
    en_bass_note = bass.note;
    en_bass_cnt++;
}

static void apply_chord_to_pad(const uint8_t notes[EN_NPAD], uint8_t root_pc, int retrigger, int use_pedal, int gate_on)
{
    int i;
    chord_root_pc = root_pc;
    en_chord_root = root_pc;
    for (i = 0; i < EN_NPAD; i++) {
        chord_notes[i] = notes[i];
        en_chord[i] = notes[i];
        pad[i].note = notes[i];
        pad[i].freq_t = m2f((float)notes[i]);
        if (pad[i].freq <= 1.0f)
            pad[i].freq = pad[i].freq_t;
        pad[i].held_key = 0;
        if (gate_on) {
            pad[i].gate = 1;
            if (retrigger)
                pad[i].fenv = fm_minf(pad[i].fenv, SCENES[cur_scene].introspective ? 0.45f : 0.22f);
        } else if (held_cnt == 0 && !sustain_on) {
            pad[i].gate = 0;
        }
        en_pad_note[i] = notes[i];
    }
    if (gate_on) {
        if (use_pedal)
            trigger_bass((uint8_t)(36 + par[P_ROOT]), retrigger);
        else
            trigger_bass(notes[0], retrigger);
    } else {
        int bn = use_pedal ? (36 + par[P_ROOT]) : (int)notes[0];
        while (bn > 47) bn -= 12;
        while (bn < 31) bn += 12;
        bass.note = (uint8_t)bn;
        bass.freq_t = m2f((float)bn);
        if (bass.freq <= 1.0f) bass.freq = bass.freq_t;
        en_bass_note = bass.note;
        if (held_cnt == 0 && !sustain_on)
            bass.gate = 0;
    }
}

static void advance_auto_chord(int gate_on)
{
    uint8_t notes[EN_NPAD];
    uint8_t rpc;
    int idx = prog_idx & 7;
    int deg = SCENES[cur_scene].prog[idx];
    int flv = SCENES[cur_scene].flavor[idx];
    int base = 48 + par[P_ROOT];
    int pedal = SCENES[cur_scene].pedal_bass && (idx != 6); /* lift pedal on climax chord 6! */
    build_degree_chord(deg, flv, base, 48, 60, notes, &rpc);
    apply_chord_to_pad(notes, rpc, 1, pedal, gate_on);
    /* Drop an ethereal crystal spark on chord changes only when actively playing */
    if (gate_on && SCENES[cur_scene].spark_prob >= 40 && par[P_SHIMMER] > 20)
        trigger_spark(notes[3] + 12);
    prog_idx = (prog_idx + 1) & 7;
}

static void update_arp_mask(void)
{
    static const uint16_t MASKS[EN_NARPPAT] = {
        0xFFFFu, 0xFFFFu, 0xFFFFu, 0xAAAAu, 0xF77Fu, 0xDD7Du,
    };
    int p = par[P_ARPPAT];
    if (p == SCENES[cur_scene].v[P_ARPPAT] && SCENES[cur_scene].arp_mask != 0u)
        en_arp_mask = SCENES[cur_scene].arp_mask;
    else
        en_arp_mask = MASKS[(unsigned)p < EN_NARPPAT ? p : 0];
}

static void update_timing(void)
{
    float bpm = (float)par[P_TEMPO];
    int dt = par[P_DTIME];
    if (bpm < 55.0f) bpm = 55.0f;
    step_len = EN_SR * 60.0f / (bpm * 4.0f);
    float beats = DTIME_BEATS[(unsigned)dt < EN_NDTIMES ? dt : 1];
    float d = beats * (60.0f / bpm) * (EN_SR * 0.5f);
    dly_len_t = fm_clampf(d, 400.0f, (float)(DLY_N - 16));
}

static void handle_note_on(int note, int vel)
{
    int i;
    (void)vel;
    if (note < 24 || note > 108) return;
    if (boot_fx_on) boot_fx_stopping = 1;
    int found = 0;
    for (i = 0; i < held_cnt; i++)
        if (held_notes[i] == (uint8_t)note) found = 1;
    if (!found && held_cnt < 8)
        held_notes[held_cnt++] = (uint8_t)note;
    user_override = 1;
    user_idle_steps = 0;
    en_last_key = (uint8_t)note;
    en_key_cnt++;
    en_pulse_cnt++;

    if (par[P_CHORDMODE]) {
        int rel = ((note - par[P_ROOT]) % 12 + 12) % 12;
        int best_deg = 0, best_d = 99;
        for (i = 0; i < scale_n; i++) {
            int d = rel - scale_steps[i];
            if (d < 0) d = -d;
            if (d > 6) d = 12 - d;
            if (d < best_d) { best_d = d; best_deg = i; }
        }
        int base_oct = floor_div12(note - par[P_ROOT]) * 12 + par[P_ROOT];
        uint8_t notes[EN_NPAD];
        uint8_t rpc;
        build_degree_chord(best_deg, (best_deg & 1) ? 1 : 2, base_oct, 36, 79, notes, &rpc);
        apply_chord_to_pad(notes, rpc, 1, 0, 1);
        if (par[P_SHIMMER] > 35)
            trigger_spark(notes[3] + 12);
    } else {
        int slot = -1;
        for (i = 0; i < EN_NPAD; i++)
            if (pad[i].held_key == (uint8_t)note) { slot = i; break; }
        if (slot < 0) {
            for (i = 0; i < EN_NPAD; i++)
                if (!pad[i].gate) { slot = i; break; }
        }
        if (slot < 0) {
            uint32_t oldest = 0xFFFFFFFFu;
            slot = 0;
            for (i = 0; i < EN_NPAD; i++)
                if (pad[i].age < oldest) { oldest = pad[i].age; slot = i; }
        }
        pad[slot].note = (uint8_t)note;
        pad[slot].held_key = (uint8_t)note;
        pad[slot].freq_t = m2f((float)note);
        pad[slot].freq = pad[slot].freq_t;
        pad[slot].gate = 1;
        pad[slot].fenv = 0.1f;
        pad[slot].age = ++voice_age;
        chord_notes[slot] = (uint8_t)note;
        en_chord[slot] = (uint8_t)note;
        en_pad_note[slot] = (uint8_t)note;
        uint8_t lo = held_notes[0];
        for (i = 1; i < held_cnt; i++)
            if (held_notes[i] < lo) lo = held_notes[i];
        chord_root_pc = (uint8_t)(lo % 12u);
        en_chord_root = chord_root_pc;
        trigger_bass(lo, 1);
    }
}

static void handle_note_off(int note)
{
    int i, j;
    for (i = 0; i < held_cnt; i++) {
        if (held_notes[i] == (uint8_t)note) {
            for (j = i; j < held_cnt - 1; j++)
                held_notes[j] = held_notes[j + 1];
            held_cnt--;
            break;
        }
    }
    if (!par[P_CHORDMODE]) {
        for (i = 0; i < EN_NPAD; i++)
            if (pad[i].held_key == (uint8_t)note) {
                pad[i].held_key = 0;
                if (!en_playing && !en_frozen && !sustain_on)
                    pad[i].gate = 0;
            }
        if (held_cnt == 0 && !en_playing && !en_frozen && !sustain_on)
            bass.gate = 0;
    } else if (held_cnt == 0 && !en_playing && !en_frozen && !sustain_on) {
        for (i = 0; i < EN_NPAD; i++) pad[i].gate = 0;
        bass.gate = 0;
    }
}

/* ------------------------------------------- Light Pulse 16th-step --- */
static void step_sixteenth(void)
{
    static const uint8_t BERLIN_IDX[8] = {0, 2, 1, 3, 2, 3, 1, 2};
    static const uint8_t DEREZZ_IDX[8] = {0, 0, 2, 1, 3, 0, 2, 3};
    int s = (int)(step_cnt & 15u);
    int pat = par[P_ARPPAT];
    int intro = SCENES[cur_scene].introspective;
    int note_out = -1;
    int accent = 0;

    en_arp_step = (uint8_t)s;
    en_bars = step_cnt;

    /* Per-scene chord duration in 16th steps (1, 2, 4, 6 or 8 bars!) */
    uint32_t chord_len = (uint32_t)(SCENES[cur_scene].chord_bars > 0 ? SCENES[cur_scene].chord_bars : 4) * 16u;
    if (en_playing && !en_frozen) {
        if (held_cnt == 0) {
            if (user_override) {
                if (++user_idle_steps >= chord_len) {
                    user_override = 0;
                    user_idle_steps = 0;
                }
            } else if (++auto_bar_steps >= chord_len) {
                auto_bar_steps = 0;
                advance_auto_chord(1);
            }
        }
    }

    if ((s & 3) == 0) {
        pump_phase = 0.0f;
        if (s == 0) en_bass_cnt++;
    }

    /* Per-scene bass groove retrigger & octave jump on driving chase scenes */
    if (en_playing && !en_frozen && held_cnt == 0 && s != 0 && ((SCENES[cur_scene].bass_mask >> s) & 1u)) {
        int b_oct = (SCENES[cur_scene].bass_mask == 0xAAAAu && (s & 1) &&
                     (SCENES[cur_scene].engine == ENG_LEGACY_ELECTRO || SCENES[cur_scene].engine == ENG_CHIP_ARCADE ||
                      SCENES[cur_scene].engine == ENG_ARES_INDUSTRIAL)) ? 12 : 0;
        int bn = (int)bass.note + b_oct;
        if (bn > 60) bn -= 12;
        bass.freq_t = m2f((float)bn);
        bass.fenv = (s & 3) == 0 ? 1.0f : 0.78f;
    }

    /* Optional synthesized micro-percussion (zero samples) */
    if (en_playing && !en_frozen && SCENES[cur_scene].perc_mode != PERC_NONE &&
        (par[P_PULSE] > 10 || par[P_BASS] > 10)) {
        perc_trigger(SCENES[cur_scene].perc_mode, s);
    }

    /* Sparse crystalline Data Sparks floating in introspective / spacious scenes */
    if (en_playing && (s == 2 || s == 7 || s == 11 || s == 14) && par[P_SHIMMER] > 18) {
        float prob = (float)SCENES[cur_scene].spark_prob * 0.0042f * ((float)par[P_SHIMMER] * 0.01f);
        if (frand() < prob) {
            int pick = (int)(frand() * 4.0f) & 3;
            int sn = chord_notes[pick] + ((frand() > 0.35f) ? 12 : 24);
            trigger_spark(sn);
        }
    }

    uint8_t pool[4];
    int n_pool = 4, i;
    if (!par[P_CHORDMODE] && held_cnt > 0) {
        n_pool = held_cnt < 4 ? held_cnt : 4;
        for (i = 0; i < n_pool; i++) pool[i] = held_notes[i];
    } else {
        for (i = 0; i < 4; i++) pool[i] = chord_notes[i];
    }
    for (i = 0; i < n_pool - 1; i++) {
        int j;
        for (j = i + 1; j < n_pool; j++) {
            if (pool[j] < pool[i]) {
                uint8_t t = pool[i]; pool[i] = pool[j]; pool[j] = t;
            }
        }
    }

    /* Per-scene custom 16-step rhythm mask rest support */
    int use_scene_mask = (par[P_ARPPAT] == SCENES[cur_scene].v[P_ARPPAT] && SCENES[cur_scene].arp_mask != 0u);
    int mask_rest = use_scene_mask && (((SCENES[cur_scene].arp_mask >> s) & 1u) == 0u);
    int skip_intro = intro && (par[P_PULSE] < 45) && ((s & 1) != 0);

    if (en_playing && par[P_PULSE] > 0 && !skip_intro && !mask_rest) {
        int idx = 0;
        switch (pat) {
        case 0:
            idx = s % n_pool;
            note_out = pool[idx] + ((s / n_pool) & 1 ? 12 : 0);
            accent = (s % 4) == 0;
            break;
        case 1:
            idx = (n_pool - 1) - (s % n_pool);
            note_out = pool[idx] + (((s / n_pool) & 1) == 0 ? 12 : 0);
            accent = (s % 4) == 0;
            break;
        case 2: {
            int cycle = n_pool > 1 ? (2 * n_pool - 2) : 1;
            int k = s % cycle;
            idx = k < n_pool ? k : (cycle - k);
            note_out = pool[idx] + ((s & 8) ? 12 : 0);
            accent = (k == 0 || k == n_pool - 1);
            break;
        }
        case 3:
            note_out = pool[0] + ((s & 1) ? 12 : 0);
            accent = (s % 4) == 2;
            break;
        case 4:
            if (s == 7 || s == 15) {
                note_out = -1;
            } else {
                idx = BERLIN_IDX[s & 7] % n_pool;
                note_out = pool[idx] + ((s >= 8 && (s & 1)) ? 12 : 0);
                accent = (s % 3) == 0;
            }
            break;
        case 5:
            if (s == 5 || s == 11) {
                note_out = -1;
            } else {
                idx = DEREZZ_IDX[s & 7] % n_pool;
                note_out = pool[idx] + ((s & 2) ? 12 : 0);
                accent = (s == 0 || s == 3 || s == 6 || s == 10 || s == 14);
            }
            break;
        }

        if (note_out > 0) {
            if (note_out > 92) note_out -= 12;
            if (note_out < 48) note_out += 12;
            arp_midi_off();
            arp.note = (uint8_t)note_out;
            arp.freq = m2f((float)note_out);
            arp.gate = 1;
            arp.fenv = accent ? 1.0f : 0.72f;
            arp.accent = (uint8_t)accent;
            arp.pan = ((s & 1) ? 0.36f : -0.36f) * (accent ? 1.2f : 0.8f);
            float gfrac = (float)par[P_GATE] * 0.01f;
            arp.gate_rem = (uint32_t)(step_len * (intro ? gfrac * 1.4f : gfrac));
            if (arp.gate_rem < 128u) arp.gate_rem = 128u;
            if (SCENES[cur_scene].chord_arp && n_pool >= 3) {
                arp.trill_f[0] = m2f((float)note_out);
                arp.trill_f[1] = m2f((float)(note_out + (pool[1] - pool[0])));
                arp.trill_f[2] = m2f((float)(note_out + (pool[2] - pool[0])));
                arp.trill_cnt = 960u;
                arp.trill_idx = 0u;
            } else {
                arp.trill_cnt = 0u;
            }
            en_arp_note = (uint8_t)note_out;
            en_arp_glow = accent ? 1.0f : 0.72f;
            en_pulse_cnt++;
            if (par[P_MIDI]) {
                en_midi_out(0x9Fu, (uint32_t)note_out, accent ? 112u : 84u);
                arp.midi_note = (uint8_t)note_out;
            }
        } else {
            arp.gate = 0;
            arp_midi_off();
        }
    } else if (mask_rest || skip_intro || par[P_PULSE] <= 0) {
        arp.gate = 0;
        arp_midi_off();
    }
    step_cnt++;
}

static void clock_pulse(void)
{
    if (par[P_MIDI] && !en_ext) en_midi_out(0xF8u, 0, 0);
    if (clk_ticks % 6u == 0u) step_sixteenth();
    clk_ticks++;
}

/* ----------------------------------------------------- command drain --- */
static void drain(void)
{
    while (qr != qw) {
        uint32_t w = q[qr];
        uint32_t cmd = w & 0xFFu;
        uint32_t a = (w >> 8) & 0xFFu;
        int b = (int16_t)(w >> 16);
        BARRIER();
        qr = (qr + 1u) & (QN - 1u);
        switch (cmd) {
        case C_SET:
            if (a < P_NPARAMS) {
                par[a] = (int16_t)b;
                if (a == P_TUNE) tune_mul = fm_exp2f((float)b * (1.0f / 1200.0f));
                else if (a == P_TEMPO || a == P_DTIME) update_timing();
                else if (a == P_ARPPAT) update_arp_mask();
                else if (a == P_SCALE) {
                    scale_pool = EN_SCALE_POOL[(unsigned)b < EN_NSCALES ? b : 0];
                    update_scale();
                }
            }
            break;
        case C_POOL:
            scale_pool = (uint32_t)b & 0xFFFu;
            update_scale();
            break;
        case C_PLAY:
            en_playing = (uint8_t)(b ? 1 : 0);
            if (en_playing) {
                if (boot_fx_on) boot_fx_stopping = 1;
                pulse_left = 0.0f;
                clk_ticks = 0;
                step_cnt = 0;
                auto_bar_steps = 0;
                apply_chord_to_pad(chord_notes, chord_root_pc, 0, SCENES[cur_scene].pedal_bass, 1);
            } else if (!en_frozen && held_cnt == 0 && !sustain_on) {
                int i;
                for (i = 0; i < EN_NPAD; i++) pad[i].gate = 0;
                bass.gate = 0;
                arp.gate = 0;
                arp_midi_off();
            } else {
                arp.gate = 0;
                arp_midi_off();
            }
            break;
        case C_NEXT:
            user_override = 0;
            auto_bar_steps = 0;
            advance_auto_chord((en_playing || en_frozen) ? 1 : 0);
            break;
        case C_FREEZE:
            en_frozen = (uint8_t)(b ? 1 : 0);
            if (en_frozen) {
                int i;
                for (i = 0; i < EN_NPAD; i++) pad[i].gate = 1;
            } else if (!en_playing && held_cnt == 0 && !sustain_on) {
                int i;
                for (i = 0; i < EN_NPAD; i++) pad[i].gate = 0;
                bass.gate = 0;
            }
            break;
        case C_SEED:
            rng ^= (uint32_t)b * 2654435761u + 1u;
            break;
        case C_SCENE:
            cur_scene = (int)((unsigned)a < EN_NSCENES ? a : 0);
            prog_idx = 0;
            auto_bar_steps = 0;
            user_override = 0;
            en_frozen = 0;
            perc_clear();
            update_arp_mask();
            if (!en_playing)
                arp.gate = 0;
            advance_auto_chord(en_playing ? 1 : 0);
            break;
        case C_NOTEON:
            handle_note_on((int)a, b);
            break;
        case C_NOTEOFF:
            handle_note_off((int)a);
            break;
        case C_PANIC: {
            int i;
            held_cnt = 0;
            sustain_on = 0;
            en_playing = 0;
            en_frozen = 0;
            boot_fx_on = 0;
            boot_fx_stopping = 0;
            for (i = 0; i < EN_NPAD; i++) { pad[i].gate = 0; pad[i].env = 0.0f; }
            for (i = 0; i < NSPK; i++) { spk[i].on = 0; spk[i].env = 0.0f; }
            bass.gate = 0; bass.env = 0.0f;
            arp.gate = 0; arp.env = 0.0f;
            arp_midi_off();
            perc_clear();
            fx_clear();
            break;
        }
        case C_CLK:
            if (a == EN_CLK_TICK) {
                en_ext = 1; ext_age = 0;
                if (en_playing) clock_pulse();
            } else if (a == EN_CLK_START || a == EN_CLK_CONTINUE) {
                en_ext = 1; ext_age = 0; en_playing = 1;
                if (boot_fx_on) boot_fx_stopping = 1;
                if (a == EN_CLK_START) { clk_ticks = 0; step_cnt = 0; }
                apply_chord_to_pad(chord_notes, chord_root_pc, 0, SCENES[cur_scene].pedal_bass, 1);
            } else if (a == EN_CLK_STOP) {
                en_playing = 0;
                arp.gate = 0;
                arp_midi_off();
                if (!en_frozen && held_cnt == 0 && !sustain_on) {
                    int i;
                    for (i = 0; i < EN_NPAD; i++) pad[i].gate = 0;
                    bass.gate = 0;
                }
            }
            break;
        case C_SUSTAIN:
            sustain_on = (uint8_t)(b ? 1 : 0);
            if (!sustain_on && !en_playing && !en_frozen && held_cnt == 0) {
                int i;
                for (i = 0; i < EN_NPAD; i++) pad[i].gate = 0;
                bass.gate = 0;
            }
            break;
        case C_SPK:
            spk_mode = (uint8_t)(b ? 1 : 0);
            break;
        case C_BOOTFX:
            if (b) {
                boot_fx_on = 1;
                boot_fx_stopping = 0;
                boot_fx_s = 0;
                boot_fx_fade = 1.0f;
                boot_thump_ph = boot_fly_ph = boot_hum_ph = 0.0f;
                boot_hp_x = boot_hp_y = boot_lp_y = 0.0f;
            } else if (boot_fx_on) {
                boot_fx_stopping = 1;
            }
            break;
        }
    }
}

/* ----------------------------------------------------------- init --- */
void en_init(void)
{
    int i;
    qr = qw = 0;
    en_playing = en_frozen = en_ext = 0;
    en_arp_step = en_arp_note = 0;
    en_bars = en_pulse_cnt = en_bass_cnt = en_spark_cnt = en_key_cnt = 0;
    en_last_key = 0;
    en_pad_level = en_bass_level = en_arp_glow = en_spark_glow = en_out_peak = 0.0f;
    for (i = 0; i < 12; i++) en_spec[i] = 0.0f;
    held_cnt = 0;
    sustain_on = 0;
    spk_mode = 0;
    spk_mix = 0.0f;
    spk_hp_xl = spk_hp_yl = spk_hp_xr = spk_hp_yr = 0.0f;
    boot_fx_on = 0;
    boot_fx_stopping = 0;
    boot_fx_s = 0;
    boot_fx_fade = 1.0f;
    cur_scene = 0;
    prog_idx = 0;
    for (i = 0; i < P_NPARAMS; i++) par[i] = SCENES[0].v[i];
    scale_pool = EN_SCALE_POOL[par[P_SCALE]];
    update_scale();
    update_timing();
    update_arp_mask();
    dly_len = dly_len_t;
    fx_clear();
    for (i = 0; i < EN_NPAD; i++) {
        pad[i].ph[0] = frand();
        pad[i].ph[1] = frand();
        pad[i].ph[2] = frand();
        pad[i].ph_oct = frand();
        pad[i].drift_ph = frand();
        pad[i].drift_inc = (0.13f + 0.06f * (float)i) * (1.0f / EN_SR);
        pad[i].breath_ph = (float)i * 0.27f;
        pad[i].breath_inc = BREATH_HZ[i] * (1.0f / EN_SR);
        pad[i].vib_ph = frand();
        pad[i].env = pad[i].fenv = 0.0f;
        pad[i].lp.ic1eq = pad[i].lp.ic2eq = 0.0f;
        pad[i].form1.ic1eq = pad[i].form1.ic2eq = 0.0f;
        pad[i].form2.ic1eq = pad[i].form2.ic2eq = 0.0f;
        pad[i].gate = 0;
        pad[i].held_key = 0;
    }
    for (i = 0; i < NSPK; i++) { spk[i].on = 0; spk[i].env = 0.0f; }
    bass.ph_sub = bass.ph_saw = 0.0f;
    bass.env = bass.fenv = 0.0f;
    bass.lp.ic1eq = bass.lp.ic2eq = 0.0f;
    bass.gate = 0;
    arp.ph1 = arp.ph2 = arp.ph_fm = 0.0f;
    arp.env = arp.fenv = 0.0f;
    arp.lp.ic1eq = arp.lp.ic2eq = 0.0f;
    arp.gate = 0;
    arp.midi_note = 0;
    arp.trill_cnt = 0u;
    arp.trill_idx = 0u;
    perc_clear();
    advance_auto_chord(0);
}

/* Procedural 80s CRT TV power-on SFX: switch click + degauss thump + subtle flyback whine + static burst */
static float boot_fx_step(void)
{
    if (!boot_fx_on) return 0.0f;
    if (boot_fx_s >= BOOT_FX_LEN) {
        boot_fx_on = 0;
        return 0.0f;
    }
    if (boot_fx_stopping) {
        boot_fx_fade -= 0.0018f; /* ~12 ms click-free fade out */
        if (boot_fx_fade <= 0.0f) {
            boot_fx_on = 0;
            boot_fx_stopping = 0;
            return 0.0f;
        }
    }

    float t = (float)boot_fx_s * (1.0f / EN_SR);
    float s = 0.0f;

    /* 1. Power switch micro-click + warm degauss coil thump (0.00..0.14 s) */
    if (t < 0.14f) {
        float click = (t < 0.0025f) ? ((frand() * 2.0f - 1.0f) * (1.0f - t * 400.0f) * 0.42f) : 0.0f;
        float tf = 72.0f - t * 240.0f;
        if (tf < 38.0f) tf = 38.0f;
        boot_thump_ph += tf * (1.0f / EN_SR);
        if (boot_thump_ph >= 1.0f) boot_thump_ph -= 1.0f;
        float tenv = fm_expf(-t * 28.0f);
        s += click + fm_sin_turns(boot_thump_ph) * tenv * 0.40f;
    }

    /* 2. Classic 80s CRT flyback high-voltage warm-up whine (0.04..0.92 s, gentle & authentic) */
    if (t >= 0.04f && t < 0.92f) {
        float u = (t - 0.04f) * (1.0f / 0.88f);
        float fly_hz = 5200.0f + 4600.0f * (1.0f - fm_expf(-u * 4.2f));
        boot_fly_ph += fly_hz * (1.0f / EN_SR);
        if (boot_fly_ph >= 1.0f) boot_fly_ph -= 1.0f;
        float att = fm_clampf((t - 0.04f) * 14.0f, 0.0f, 1.0f);
        float rel = fm_clampf((0.92f - t) * 2.4f, 0.0f, 1.0f);
        s += fm_sin_turns(boot_fly_ph) * att * rel * rel * 0.052f;
    }

    /* 3. Band-limited CRT static snow burst + crisp electric crackle (0.16..0.82 s) */
    if (t >= 0.16f && t < 0.82f) {
        float wn = frand() * 2.0f - 1.0f;
        /* Crisp 1-pole HP (~1.2 kHz) + LP (~4.8 kHz) for authentic TV static hiss */
        float hp = wn - boot_hp_x + 0.84f * boot_hp_y;
        boot_hp_x = wn;
        boot_hp_y = fm_flush(hp);
        boot_lp_y += 0.45f * (hp - boot_lp_y);
        boot_lp_y = fm_flush(boot_lp_y);

        float att = fm_clampf((t - 0.16f) * 9.5f, 0.0f, 1.0f);
        float rel = fm_clampf((0.82f - t) * 3.0f, 0.0f, 1.0f);
        float crackle = (frand() > 0.9965f) ? ((frand() * 2.0f - 1.0f) * 0.55f) : 0.0f;
        s += (boot_lp_y * 0.34f + crackle) * att * rel * rel;
    }

    /* 4. Subtle warm phosphor hum tail resolving cleanly to silence (0.45..1.15 s) */
    if (t >= 0.45f) {
        boot_hum_ph += 110.0f * (1.0f / EN_SR);
        if (boot_hum_ph >= 1.0f) boot_hum_ph -= 1.0f;
        float att = fm_clampf((t - 0.45f) * 5.0f, 0.0f, 1.0f);
        float rel = fm_clampf((1.15f - t) * 2.2f, 0.0f, 1.0f);
        float h = fm_sin_turns(boot_hum_ph) * 0.65f + fm_sin_turns(boot_hum_ph * 2.0f) * 0.35f;
        s += h * att * rel * rel * 0.09f;
    }

    boot_fx_s++;
    return s * boot_fx_fade;
}

/* ------------------------------------------------------ audio render --- */
static float padl[BLK], padr[BLK], dryl[BLK], dryr[BLK], dlysend_l[BLK], dlysend_r[BLK], revsend[BLK];

static void render_chunk(int32_t *out, uint32_t n, float gain)
{
    uint32_t j;
    int v;
    int intro = SCENES[cur_scene].introspective;

    float k_sm = (float)n * (1.0f / 400.0f);
    if (k_sm > 0.25f) k_sm = 0.25f;
    sm_cutoff += ((float)par[P_CUTOFF] * 0.01f - sm_cutoff) * k_sm;
    sm_detune += ((float)par[P_DETUNE] * 0.01f - sm_detune) * k_sm;
    sm_pad    += ((float)par[P_PAD] * 0.01f    - sm_pad) * k_sm;
    sm_bass   += ((float)par[P_BASS] * 0.01f   - sm_bass) * k_sm;
    sm_pulse  += ((float)par[P_PULSE] * 0.01f  - sm_pulse) * k_sm;
    sm_rev    += ((float)par[P_REVERB] * 0.01f - sm_rev) * k_sm;
    sm_dly    += ((float)par[P_DELAY] * 0.01f  - sm_dly) * k_sm;
    sm_cho    += ((float)par[P_CHORUS] * 0.01f - sm_cho) * k_sm;
    sm_shim   += ((float)par[P_SHIMMER] * 0.01f - sm_shim) * k_sm;

    /* Slow LFO + 35-second emotional tide */
    float mod_amt = (float)par[P_MOD] * 0.01f;
    lfo_ph += (0.16f + 0.52f * mod_amt) * ((float)n / EN_SR);
    if (lfo_ph >= 1.0f) lfo_ph -= 1.0f;
    float lfo = fm_sin_turns(lfo_ph);
    en_lfo_val = lfo;

    tide_ph += 0.028f * ((float)n / EN_SR);
    if (tide_ph >= 1.0f) tide_ph -= 1.0f;
    float tide = fm_sin_turns(tide_ph); /* -1..+1 slow emotional arc */

    float beat_samples = step_len * 4.0f;
    pump_phase += (float)n / (beat_samples > 100.0f ? beat_samples : 100.0f);
    if (pump_phase >= 1.0f) pump_phase -= fm_floorf(pump_phase);
    en_beat_phase = pump_phase;
    float pump_curve = fm_clampf(pump_phase * 2.4f, 0.0f, 1.0f);
    pump_curve = pump_curve * (2.0f - pump_curve);
    float pump_depth = (en_playing && par[P_PULSE] > 18 && !intro) ? (mod_amt * 0.58f) : 0.0f;
    float pump_gain = 1.0f - pump_depth * (1.0f - pump_curve);
    en_pump_val = pump_gain;

    pl_decay_t = (0.58f + 0.34f * (0.4f * sm_rev + 0.6f * sm_shim)) * (SCENES[cur_scene].theme == 2 ? 0.90f : 1.0f);
    pl_decay += ((en_frozen ? 0.9994f : pl_decay_t) - pl_decay) * 0.018f;
    pl_dd2 = fm_clampf(pl_decay + 0.14f, 0.25f, 0.52f);
    rev_in_gain += ((en_frozen ? 0.0f : 1.0f) - rev_in_gain) * 0.035f;
    dly_len += (dly_len_t - dly_len) * 0.012f;

    for (j = 0; j < n; j++)
        padl[j] = padr[j] = dryl[j] = dryr[j] = dlysend_l[j] = dlysend_r[j] = revsend[j] = 0.0f;

    /* ---- LAYER 1: LEGACY PAD (Stereo CS-80 Brass / Adagio Cyber Strings) ---- */
    float att_s = 0.020f + 3.2f * ((float)par[P_ATTACK] * 0.01f) * ((float)par[P_ATTACK] * 0.01f);
    float rel_s = 0.14f  + 5.8f * ((float)par[P_RELEASE] * 0.01f) * ((float)par[P_RELEASE] * 0.01f);
    float att_c = 1.0f - fm_expf(-1.0f / (att_s * EN_SR));
    float rel_c = 1.0f - fm_expf(-1.0f / (rel_s * EN_SR));
    float fbloom_c = 1.0f - fm_expf(-1.0f / ((0.08f + att_s * 0.95f) * EN_SR));
    float det_spread = 0.0014f + 0.0120f * sm_detune * sm_detune;
    int is_strings = par[P_PADCOLOR] != 0;
    int th = SCENES[cur_scene].theme;
    int eng = SCENES[cur_scene].engine;
    int ares = (th == 1);
    int is_82 = (th == 2);
    float pad_qmix = (eng == ENG_CHIP_ARCADE) ? (0.28f + 0.40f * ((float)par[P_DRIVE] * 0.01f)) : 0.0f;
    float pad_grit = (eng == ENG_ARES_INDUSTRIAL) ? (0.45f + 0.55f * ((float)par[P_DRIVE] * 0.01f))
                   : (ares ? (0.18f + 0.52f * ((float)par[P_DRIVE] * 0.01f)) : 0.0f);
    float pad_grit_g = 1.0f + 1.35f * pad_grit;
    float pad_grit_dc = ares ? fm_tanhf(0.14f * pad_grit * pad_grit_g) : 0.0f;
    float base_cut_hz = 155.0f * fm_exp2f(sm_cutoff * 6.0f + lfo * mod_amt * 0.50f + tide * (intro ? 0.42f : 0.18f));
    float pad_k = is_strings ? 1.50f : (1.72f - 0.85f * sm_detune * 0.5f - 0.42f * (float)par[P_DRIVE] * 0.01f);
    if (pad_k < 0.58f) pad_k = 0.58f;
    float pad_sum = 0.0f;

    for (v = 0; v < EN_NPAD; v++) {
        pad_v_t *pv = &pad[v];
        if (!pv->gate && pv->env < 0.0004f) {
            en_pad_amp[v] = 0.0f;
            continue;
        }
        float pan = PAD_PAN[v];
        /* Independent organic breathing tide per voice (stronger in introspective scenes!) */
        pv->breath_ph += pv->breath_inc * (float)n;
        if (pv->breath_ph >= 1.0f) pv->breath_ph -= 1.0f;
        float breath_d = intro ? 0.34f : 0.14f;
        float breath = 1.0f - breath_d * (0.5f - 0.5f * fm_sin_turns(pv->breath_ph));

        float gl = (0.5f - 0.44f * pan) * sm_pad * 0.44f * breath;
        float gr = (0.5f + 0.44f * pan) * sm_pad * 0.44f * breath;

        /* Slow VCO drift + delayed orchestral/CS-80 aftertouch vibrato */
        pv->drift_ph += pv->drift_inc * (float)n;
        if (pv->drift_ph >= 1.0f) pv->drift_ph -= 1.0f;
        pv->vib_ph += (is_strings ? 4.8f : 3.9f) * ((float)n / EN_SR);
        if (pv->vib_ph >= 1.0f) pv->vib_ph -= 1.0f;
        float vib_amt = (is_strings ? 0.0032f : 0.0018f) * pv->fenv * pv->fenv * (0.35f + 0.65f * mod_amt);
        float drift_mul = ares ? 1.55f : 1.0f;
        float pitch_mod = 1.0f + fm_sin_turns(pv->drift_ph) * (0.0018f + 0.0024f * sm_detune) * drift_mul
                               + fm_sin_turns(pv->vib_ph) * vib_amt;

        pv->freq += (pv->freq_t - pv->freq) * (intro ? 0.022f : 0.048f);
        float dt0 = (pv->freq * pitch_mod) * (1.0f / EN_SR);
        float dt1 = dt0 * (1.0f - det_spread);
        float dt2 = dt0 * (1.0f + det_spread);
        float dto = dt0 * 2.0f;
        if (dto > 0.45f) dto = 0.45f;

        float cut_v = base_cut_hz * (0.52f + 2.65f * pv->fenv * (is_strings ? 0.85f : 1.18f));
        if (cut_v > 14200.0f) cut_v = 14200.0f;
        float g_lp = fm_tanf(FM_PI * cut_v * (1.0f / EN_SR));
        float g_f1 = is_strings ? fm_tanf(FM_PI * (ares ? 440.0f : 620.0f) * (1.0f / EN_SR)) : 0.0f;
        float g_f2 = is_strings ? fm_tanf(FM_PI * ((ares ? 1450.0f : 1950.0f) + 500.0f * sm_cutoff) * (1.0f / EN_SR)) : 0.0f;

        float ph0 = pv->ph[0], ph1 = pv->ph[1], ph2 = pv->ph[2], pho = pv->ph_oct;
        float env = pv->env, fenv = pv->fenv;
        int gate = pv->gate;

        for (j = 0; j < n; j++) {
            float s0, s1, s2, raw, flt, st_bias, sig;
            env += ((gate ? 1.0f : 0.0f) - env) * (gate ? att_c : rel_c);
            fenv += ((gate ? 1.0f : 0.0f) - fenv) * (gate ? fbloom_c : rel_c);

            s0 = (2.0f * ph0 - 1.0f) - poly_blep(ph0, dt0);
            s1 = (2.0f * ph1 - 1.0f) - poly_blep(ph1, dt1);
            s2 = (2.0f * ph2 - 1.0f) - poly_blep(ph2, dt2);
            ph0 += dt0; if (ph0 >= 1.0f) ph0 -= 1.0f;
            ph1 += dt1; if (ph1 >= 1.0f) ph1 -= 1.0f;
            ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;

            raw = (s0 * 0.44f + s1 * 0.32f + s2 * 0.32f);
            st_bias = (s1 - s2) * 0.16f * sm_detune; /* stereo supersaw width! */
            if (eng == ENG_CARLOS_ORGAN) {
                /* 1982 Wendy Carlos / Crumar GDS additive pipe-organ harmonics (zero supersaw!) */
                float o0 = fm_sin_turns(ph0) * 0.44f + fm_sin_turns(ph0 * 2.0f) * 0.26f
                         + fm_sin_turns(ph0 * 3.0f) * 0.18f + fm_sin_turns(ph0 * 4.0f) * 0.12f;
                float o1 = fm_sin_turns(ph1) * 0.55f + fm_sin_turns(ph1 * 2.0f) * 0.30f;
                float o2 = fm_sin_turns(ph2) * 0.55f + fm_sin_turns(ph2 * 2.0f) * 0.30f;
                raw = o0 * 0.58f + (o1 + o2) * 0.24f;
                st_bias = (o1 - o2) * 0.20f * sm_detune;
            } else if (eng == ENG_MCP_RINGMOD) {
                /* Menacing Master Control Program ring-modulated hollow drone */
                float sq0 = (ph0 < 0.5f ? 0.80f : -0.80f) + poly_blep(ph0, dt0)
                          - poly_blep(ph0 < 0.5f ? ph0 + 0.5f : ph0 - 0.5f, dt0);
                float rm = s0 * fm_sin_turns(ph1 * 1.498f);
                raw = rm * 0.58f + sq0 * 0.44f;
            } else if (eng == ENG_ARES_ELEGY) {
                /* Haunted Reznor/Ross lo-fi tape piano / warm organ (soft triangle + octave sine) */
                float tri0 = 4.0f * fm_fabsf(ph0 - 0.5f) - 1.0f;
                raw = tri0 * 0.56f + fm_sin_turns(ph0) * 0.30f + fm_sin_turns(ph0 * 2.0f) * 0.14f;
                st_bias = (s1 - s2) * 0.08f * sm_detune;
            } else if (eng == ENG_CHIP_ARCADE) {
                /* Crisp 1982 arcade 25% + 12.5% pulse voices */
                float p25 = (ph0 < 0.25f ? 0.85f : -0.85f) + poly_blep(ph0, dt0)
                          - poly_blep(ph0 < 0.25f ? ph0 + 0.75f : ph0 - 0.25f, dt0);
                float p12 = (ph1 < 0.125f ? 0.75f : -0.75f) + poly_blep(ph1, dt1)
                          - poly_blep(ph1 < 0.125f ? ph1 + 0.875f : ph1 - 0.125f, dt1);
                raw = p25 * 0.62f + p12 * 0.38f;
            } else if (is_strings) {
                float so = (2.0f * pho - 1.0f) - poly_blep(pho, dto);
                pho += dto; if (pho >= 1.0f) pho -= 1.0f;
                raw = raw * 0.80f + so * (0.24f * sm_detune);
            }
            flt = svf_lp(&pv->lp, raw, g_lp, pad_k);
            if (is_strings && eng == ENG_LEGACY_STRINGS) {
                float b1 = svf_bp(&pv->form1, flt, g_f1, 1.10f);
                float b2 = svf_bp(&pv->form2, flt, g_f2, 0.95f);
                flt = flt * 0.68f + b1 * 0.28f + b2 * 0.26f;
            }
            if (eng == ENG_ARES_INDUSTRIAL) {
                /* NIN wavefolder + DC-balanced asymmetric diode grit */
                float wf = fm_sinf(flt * (1.35f + 1.65f * pad_grit));
                float dg = (fm_tanhf((flt + 0.14f * pad_grit) * pad_grit_g) - pad_grit_dc);
                flt = (wf * 0.44f + dg * 0.56f) * 0.78f;
            } else if (ares) {
                /* Subtle warm tape saturation for TRON: Ares elegy/ambient scenes */
                flt = (fm_tanhf((flt + 0.10f * pad_grit) * pad_grit_g) - pad_grit_dc) * 0.84f;
            } else if (eng == ENG_CHIP_ARCADE) {
                /* 5-bit staircase quantization for authentic 1982 arcade character */
                float q = fm_floorf(flt * 12.0f + 0.5f) * (1.0f / 12.0f);
                flt = flt * (1.0f - pad_qmix) + q * pad_qmix;
            }
            sig = flt * env * pump_gain;
            padl[j] += (sig + st_bias * env * 0.35f) * gl;
            padr[j] += (sig - st_bias * env * 0.35f) * gr;
        }
        pv->ph[0] = ph0; pv->ph[1] = ph1; pv->ph[2] = ph2; pv->ph_oct = pho;
        pv->env = env; pv->fenv = fenv;
        en_pad_amp[v] = env * breath;
        if (env > pad_sum) pad_sum = env;
    }
    en_pad_level = pad_sum;

    /* ---- LAYER 2: GRID BASS (Moog Sub Sine + Saturated Saw) ---- */
    if (sm_bass > 0.002f && (bass.gate || bass.env > 0.0005f)) {
        float glide_s = 0.004f + 0.42f * ((float)par[P_GLIDE] * 0.01f) * ((float)par[P_GLIDE] * 0.01f);
        float glide_c = 1.0f - fm_expf(-(float)n / (glide_s * EN_SR));
        bass.freq += (bass.freq_t - bass.freq) * glide_c;
        float dt_saw = bass.freq * (1.0f / EN_SR);
        float dt_sub = dt_saw * 0.5f;
        float drv = (float)par[P_DRIVE] * 0.01f;
        float bcut = (eng == ENG_LEGACY_ELECTRO)
                   ? (95.0f + 620.0f * drv + 1600.0f * bass.fenv * bass.fenv * (0.4f + 0.6f * sm_cutoff))
                   : (105.0f + 720.0f * drv + 680.0f * bass.fenv * (0.4f + 0.6f * sm_cutoff));
        if (bcut > 4200.0f) bcut = 4200.0f;
        float g_b = fm_tanf(FM_PI * bcut * (1.0f / EN_SR));
        float k_b = (eng == ENG_LEGACY_ELECTRO) ? fm_clampf(1.20f - 0.82f * drv, 0.38f, 1.25f)
                                                : (1.45f - 0.65f * drv);
        float drv_g = (eng == ENG_ARES_INDUSTRIAL) ? (1.85f + 3.4f * drv)
                    : (ares ? (1.35f + 2.2f * drv) : (1.15f + 2.4f * drv));
        float bass_dc = ares ? fm_tanhf(0.12f * drv * drv_g) : 0.0f;
        float batt_c = intro ? 0.0018f : ((eng == ENG_LEGACY_ELECTRO || eng == ENG_CHIP_ARCADE) ? 0.018f : 0.006f);
        float brel_c = 0.00032f;
        float fdec = (eng == ENG_LEGACY_ELECTRO) ? 0.99942f : 0.99965f;
        float phs = bass.ph_sub, phw = bass.ph_saw, env = bass.env, fenv = bass.fenv;
        float bg = sm_bass * 0.58f;
        int bgate = bass.gate;
        for (j = 0; j < n; j++) {
            float sub, saw, mix, x;
            env += ((bgate ? 1.0f : 0.0f) - env) * (bgate ? batt_c : brel_c);
            fenv *= fdec;
            if (eng == ENG_CHIP_ARCADE) {
                /* Classic 4-bit stepped NES triangle sub + crunchy 25% pulse */
                float tri = 4.0f * fm_fabsf(phs - 0.5f) - 1.0f;
                sub = fm_floorf(tri * 7.5f + 0.5f) * (1.0f / 7.5f);
                saw = (phw < 0.25f ? 0.85f : -0.85f) + poly_blep(phw, dt_saw)
                    - poly_blep(phw < 0.25f ? phw + 0.75f : phw - 0.25f, dt_saw);
            } else if (eng == ENG_CARLOS_ORGAN) {
                /* Warm Moog triangle + hollow octave square */
                sub = 4.0f * fm_fabsf(phs - 0.5f) - 1.0f;
                saw = (phw < 0.50f ? 0.75f : -0.75f) + poly_blep(phw, dt_saw)
                    - poly_blep(phw < 0.50f ? phw + 0.50f : phw - 0.50f, dt_saw);
            } else if (eng == ENG_MCP_RINGMOD) {
                /* Deep MCP square sub + dark ring-mod growl */
                sub = (phs < 0.5f ? 0.78f : -0.78f);
                saw = ((2.0f * phw - 1.0f) - poly_blep(phw, dt_saw)) * (0.65f + 0.35f * fm_sin_turns(phs * 2.0f));
            } else if (eng == ENG_LEGACY_STRINGS || eng == ENG_ARES_ELEGY) {
                /* Clean deep contrabass / sine sub without harsh grit */
                sub = fm_sin_turns(phs);
                saw = (4.0f * fm_fabsf(phw - 0.5f) - 1.0f) * 0.55f;
            } else {
                sub = fm_sin_turns(phs);
                if (eng == ENG_ARES_INDUSTRIAL) sub = sub * 0.68f + (phs < 0.5f ? 0.32f : -0.32f);
                saw = (2.0f * phw - 1.0f) - poly_blep(phw, dt_saw);
            }
            phs += dt_sub; if (phs >= 1.0f) phs -= 1.0f;
            phw += dt_saw; if (phw >= 1.0f) phw -= 1.0f;
            saw = svf_lp(&bass.lp, saw, g_b, k_b);
            mix = sub * 0.68f + saw * (0.42f + 0.48f * drv);
            if (eng == ENG_ARES_INDUSTRIAL) {
                float wf = fm_sinf(mix * (1.25f + 1.45f * drv));
                float dg = fm_tanhf((mix + 0.12f * drv) * drv_g) - bass_dc;
                x = (wf * 0.32f + dg * 0.68f) * 0.90f * env * bg * (0.55f + 0.45f * pump_gain);
            } else {
                x = (ares ? (fm_tanhf((mix + 0.12f * drv) * drv_g) - bass_dc) * 0.92f
                          : fm_tanhf(mix * drv_g)) * env * bg * (0.55f + 0.45f * pump_gain);
            }
            dryl[j] += x;
            dryr[j] += x;
            revsend[j] += x * (intro ? 0.14f : 0.09f);
        }
        bass.ph_sub = phs; bass.ph_saw = phw; bass.env = env; bass.fenv = fenv;
        en_bass_level = env;
    } else {
        en_bass_level = 0.0f;
    }

    /* ---- LAYER 3: LIGHT PULSE (Berlin / Derezzed Arpeggiator) ---- */
    if (sm_pulse > 0.002f && (arp.gate || arp.env > 0.0005f)) {
        float atone = (float)par[P_ARPTONE] * 0.01f;
        float dt1 = arp.freq * (1.0f / EN_SR);
        float dt2 = dt1 * (1.0f + 0.0045f + 0.004f * sm_detune);
        float dtfm = dt1 * (ares ? 2.71f : 2.0f);
        if (dtfm > 0.45f) dtfm = 0.45f;
        float arp_drv = ares ? (1.55f + 0.85f * ((float)par[P_DRIVE] * 0.01f)) : 1.25f;
        float acut = (260.0f + 2200.0f * atone + 6800.0f * arp.fenv * (0.35f + 0.65f * atone));
        if (acut > 13500.0f) acut = 13500.0f;
        float g_a = fm_tanf(FM_PI * acut * (1.0f / EN_SR));
        float k_a = 1.25f - 0.55f * atone;
        float fdec = 1.0f - (0.00045f + 0.0014f * (1.0f - (float)par[P_GATE] * 0.008f));
        float rel_a = intro ? 0.00065f : 0.0016f;
        float ph1 = arp.ph1, ph2 = arp.ph2, phfm = arp.ph_fm;
        float env = arp.env, fenv = arp.fenv;
        float ag = sm_pulse * (arp.accent ? 0.46f : 0.34f);
        float al = (0.5f - 0.42f * arp.pan) * ag;
        float ar = (0.5f + 0.42f * arp.pan) * ag;
        float fm_amt = atone * 0.55f;

        float arp_pw = 0.25f - 0.125f * atone;
        for (j = 0; j < n; j++) {
            float s1, s2, sq, ping, x;
            if (arp.gate && arp.gate_rem > 0u) {
                if (--arp.gate_rem == 0u) {
                    arp.gate = 0;
                    arp_midi_off();
                }
            }
            env += ((arp.gate ? 1.0f : 0.0f) - env) * (arp.gate ? (intro ? 0.018f : 0.08f) : rel_a);
            fenv *= fdec;
            if (arp.trill_cnt > 0u) {
                if (--arp.trill_cnt == 0u) {
                    arp.trill_idx = (uint8_t)((arp.trill_idx + 1u) % 3u);
                    dt1 = arp.trill_f[arp.trill_idx] * (1.0f / EN_SR);
                    dt2 = dt1 * (1.0f + 0.0045f + 0.004f * sm_detune);
                    dtfm = dt1 * 2.0f;
                    if (dtfm > 0.45f) dtfm = 0.45f;
                    arp.trill_cnt = 960u;
                }
            }
            if (eng == ENG_CHIP_ARCADE) {
                /* Authentic 1982 arcade 12.5%..25% chiptune pulse + binary octave ping */
                float p1 = (ph1 < arp_pw ? 0.82f : -0.82f) + poly_blep(ph1, dt1)
                         - poly_blep(ph1 < arp_pw ? ph1 + (1.0f - arp_pw) : ph1 - arp_pw, dt1);
                float p2 = (ph2 < 0.50f ? 0.55f : -0.55f) + poly_blep(ph2, dt2)
                         - poly_blep(ph2 < 0.50f ? ph2 + 0.50f : ph2 - 0.50f, dt2);
                ping = (phfm < 0.5f ? 0.75f : -0.75f) * fenv * fenv * fm_amt;
                ph1 += dt1; if (ph1 >= 1.0f) ph1 -= 1.0f;
                ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;
                phfm += dtfm; if (phfm >= 1.0f) phfm -= 1.0f;
                x = svf_lp(&arp.lp, p1 * 0.62f + p2 * 0.34f, g_a, k_a) + ping * 0.34f;
                float q8 = fm_floorf(x * 8.0f + 0.5f) * 0.125f;
                x = x * 0.45f + q8 * 0.55f;
                x = fm_tanhf(x * 1.25f) * env;
            } else if (eng == ENG_CARLOS_ORGAN) {
                /* Clean Crumar GDS digital harmonic chime */
                float c1 = fm_sin_turns(ph1) + 0.45f * fm_sin_turns(ph1 * 2.0f);
                ping = fm_sin_turns(phfm + 0.25f * fenv * fm_sin_turns(phfm * 2.0f)) * fenv * fenv * fm_amt;
                ph1 += dt1; if (ph1 >= 1.0f) ph1 -= 1.0f;
                ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;
                phfm += dtfm; if (phfm >= 1.0f) phfm -= 1.0f;
                x = (c1 * 0.48f + ping * 0.42f) * env;
            } else if (eng == ENG_MCP_RINGMOD) {
                /* Hollow robotic ring-mod mainframe pulse */
                float sq0 = (ph1 < 0.5f ? 0.75f : -0.75f);
                float rm = sq0 * fm_sin_turns(ph2 * 1.498f);
                ph1 += dt1; if (ph1 >= 1.0f) ph1 -= 1.0f;
                ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;
                phfm += dtfm; if (phfm >= 1.0f) phfm -= 1.0f;
                x = fm_tanhf(svf_lp(&arp.lp, rm * 0.85f + sq0 * 0.25f, g_a, k_a) * 1.35f) * env;
            } else if (eng == ENG_ARES_ELEGY || eng == ENG_LEGACY_STRINGS) {
                /* Gentle crystalline harp / celesta arpeggio */
                float tri = 4.0f * fm_fabsf(ph1 - 0.5f) - 1.0f;
                float s0 = fm_sin_turns(ph1);
                ph1 += dt1; if (ph1 >= 1.0f) ph1 -= 1.0f;
                ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;
                phfm += dtfm; if (phfm >= 1.0f) phfm -= 1.0f;
                x = svf_lp(&arp.lp, s0 * 0.58f + tri * 0.42f, g_a, k_a) * env;
            } else {
                s1 = (2.0f * ph1 - 1.0f) - poly_blep(ph1, dt1);
                s2 = (2.0f * ph2 - 1.0f) - poly_blep(ph2, dt2);
                sq = (ph1 < 0.5f ? 0.7f : -0.7f) + poly_blep(ph1, dt1) - poly_blep(ph1 < 0.5f ? ph1 + 0.5f : ph1 - 0.5f, dt1);
                ping = fm_sin_turns(phfm + 0.35f * fenv * fm_sin_turns(phfm * 1.5f)) * fenv * fenv * fm_amt;
                ph1 += dt1; if (ph1 >= 1.0f) ph1 -= 1.0f;
                ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;
                phfm += dtfm; if (phfm >= 1.0f) phfm -= 1.0f;

                x = svf_lp(&arp.lp, (eng == ENG_ARES_INDUSTRIAL) ? (s1 * 0.30f + s2 * 0.25f + sq * 0.50f)
                                                               : (s1 * 0.42f + s2 * 0.35f + sq * 0.28f), g_a, k_a) + ping * 0.35f;
                x = fm_tanhf(x * arp_drv) * env;
            }
            dryl[j] += x * al;
            dryr[j] += x * ar;
            dlysend_l[j] += x * al * 0.88f;
            dlysend_r[j] += x * ar * 0.88f;
            revsend[j] += x * ag * (intro ? 0.65f : 0.42f);
        }
        arp.ph1 = ph1; arp.ph2 = ph2; arp.ph_fm = phfm;
        arp.env = env; arp.fenv = fenv;
    }

    /* ---- LAYER 4: DATA SPARKS (Crystalline FM harmonics for introspective beauty) ---- */
    float spk_lvl = (0.14f + 0.28f * sm_shim) * (intro ? 1.15f : 0.75f);
    for (v = 0; v < NSPK; v++) {
        spark_v_t *sv = &spk[v];
        if (!sv->on) continue;
        float phc = sv->ph_c, phm = sv->ph_m, env = sv->env, menv = sv->mod_env;
        float dtc = sv->dt_c, dtm = sv->dt_m;
        float sl = (0.5f - 0.45f * sv->pan) * spk_lvl;
        float sr = (0.5f + 0.45f * sv->pan) * spk_lvl;
        float fm_idx = ares ? 0.48f : (is_82 ? 0.36f : 0.28f);
        float spk_dec = is_82 ? 0.99978f : 0.99991f;
        for (j = 0; j < n; j++) {
            float m = fm_sin_turns(phm) * menv * fm_idx;
            float x = fm_sin_turns(phc + m) * env;
            if (eng == ENG_CHIP_ARCADE) {
                /* 1982 Space Paranoids / Bit laser downward pitch chirp + 4-bit crunch */
                dtc *= 0.99995f;
                dtm *= 0.99995f;
                x = fm_floorf(x * 5.0f + 0.5f) * 0.20f;
            } else if (is_82) {
                x = fm_floorf(x * 6.0f + 0.5f) * (1.0f / 6.0f);
            }
            phc += dtc; if (phc >= 1.0f) phc -= 1.0f;
            phm += dtm; if (phm >= 1.0f) phm -= 1.0f;
            env *= spk_dec;  /* ~2.5 s crystal glass decay (snappier on 1982 Bit blips) */
            menv *= 0.99955f;
            dryl[j] += x * sl * 0.55f;
            dryr[j] += x * sr * 0.55f;
            dlysend_l[j] += x * sl * 0.95f;
            dlysend_r[j] += x * sr * 0.95f;
            revsend[j] += x * spk_lvl * 1.15f; /* bathed in Digital Cathedral! */
        }
        sv->ph_c = phc; sv->ph_m = phm; sv->dt_c = dtc; sv->dt_m = dtm;
        sv->env = env; sv->mod_env = menv;
        if (env < 0.0005f) sv->on = 0;
    }

    /* ---- LAYER 4.5: OPTIONAL SYNTHESIZED MICRO-PERCUSSION (ZERO SAMPLES) ---- */
    if (perc.k_env > 0.0008f || perc.n_env > 0.0008f) {
        int pmode = SCENES[cur_scene].perc_mode;
        float k_dec = (pmode == PERC_8BIT) ? 0.9989f : (pmode == PERC_ELECTRO ? 0.99925f : 0.99905f);
        float n_dec = perc.is_snare ? (pmode == PERC_INDUSTRIAL ? 0.9988f : 0.9986f) : 0.9974f;
        for (j = 0; j < n; j++) {
            float pm = 0.0f;
            if (perc.k_env > 0.0008f) {
                float kf = perc.k_freq;
                if (kf > 40.0f) perc.k_freq -= (pmode == PERC_8BIT ? 0.058f : 0.042f);
                perc.k_ph += kf * (1.0f / EN_SR);
                if (perc.k_ph >= 1.0f) perc.k_ph -= 1.0f;
                float kw = fm_sin_turns(perc.k_ph);
                if (pmode == PERC_8BIT) {
                    float tri = 4.0f * fm_fabsf(perc.k_ph - 0.5f) - 1.0f;
                    kw = fm_floorf(tri * 6.0f + 0.5f) * (1.0f / 6.0f);
                } else if (pmode == PERC_INDUSTRIAL) {
                    kw = fm_tanhf(kw * 2.8f);
                } else {
                    kw = fm_tanhf(kw * 1.45f);
                }
                pm += kw * perc.k_env * perc.k_gain;
                perc.k_env *= k_dec;
            }
            if (perc.n_env > 0.0008f) {
                /* 15-bit LFSR noise (zero stdlib cost, pure 8-bit/industrial grit) */
                uint32_t bit = ((perc.lfsr >> 0) ^ (perc.lfsr >> 1)) & 1u;
                perc.lfsr = (perc.lfsr >> 1) | (bit << 14);
                float wn = (perc.lfsr & 1u) ? 1.0f : -1.0f;
                float hp = wn - perc.n_hp_x + 0.78f * perc.n_hp_y;
                perc.n_hp_x = wn;
                perc.n_hp_y = safe_f(hp);
                float ns = perc.n_hp_y * 0.65f;
                if (perc.is_snare && pmode == PERC_INDUSTRIAL) {
                    perc.n_ph += perc.n_tone * (1.0f / EN_SR);
                    if (perc.n_ph >= 1.0f) perc.n_ph -= 1.0f;
                    ns += fm_sin_turns(perc.n_ph) * 0.55f;
                }
                pm += ns * perc.n_env * perc.n_gain;
                perc.n_env *= n_dec;
            }
            dryl[j] += pm;
            dryr[j] += pm;
            if (pmode == PERC_INDUSTRIAL && perc.is_snare)
                revsend[j] += pm * 0.14f;
        }
    }

    /* ---- LAYER 5: DIGITAL CATHEDRAL (Chorus -> Ping-Pong Delay -> Shimmer Plate) ---- */
    float cho_depth = sm_cho * 185.0f;
    float cho_wet = sm_cho * 0.68f;
    float dly_fb = 0.28f + 0.50f * sm_dly;
    float dly_mix = sm_dly * 0.72f;
    float rev_mix = sm_rev * 1.30f;
    float peak = 0.0f;

    /* Smoothly crossfade built-in speaker protection (volume ceiling + 115 Hz HPF) */
    spk_mix += ((spk_mode ? 1.0f : 0.0f) - spk_mix) * 0.06f;
    float out_g = gain * (0.68f - 0.32f * spk_mix);

    for (j = 0; j < n; j++) {
        float cl_in = padl[j];
        float cr_in = padr[j];
        cho_l[cho_w] = cl_in;
        cho_r[cho_w] = cr_in;
        cho_lfo += 0.40f * (1.0f / EN_SR);
        if (cho_lfo >= 1.0f) cho_lfo -= 1.0f;
        float ls = fm_sin_turns(cho_lfo);
        float lc = fm_sin_turns(cho_lfo + 0.25f);
        float cl = cho_read(cho_l, 220.0f + ls * cho_depth);
        float cr = cho_read(cho_r, 260.0f - lc * cho_depth);
        cho_w = (cho_w + 1) & CHO_MASK;

        float pl = cl_in * (1.0f - cho_wet * 0.35f) + cr * cho_wet;
        float pr = cr_in * (1.0f - cho_wet * 0.35f) + cl * cho_wet;

        float sl = dryl[j] + pl;
        float sr = dryr[j] + pr;

        /* Ping-Pong Stereo Delay */
        float dl_in = dlysend_l[j] + pl * 0.24f;
        float dr_in = dlysend_r[j] + pr * 0.24f;
        float dl_out, dr_out;
        if (dly_half == 0) {
            dly_prev_l = dly_cur_l;
            dly_prev_r = dly_cur_r;
            float tl = dly_tap(dly_l, dly_len);
            float tr = dly_tap(dly_r, dly_len * 0.75f);
            dly_lp_l += 0.42f * (tl - dly_lp_l);
            dly_lp_r += 0.42f * (tr - dly_lp_r);
            float ddc_l = dly_lp_l - dly_dc_xl + 0.9974f * dly_dc_yl;
            dly_dc_xl = safe_f(dly_lp_l);
            dly_dc_yl = safe_f(ddc_l);
            float ddc_r = dly_lp_r - dly_dc_xr + 0.9974f * dly_dc_yr;
            dly_dc_xr = safe_f(dly_lp_r);
            dly_dc_yr = safe_f(ddc_r);
            dly_cur_l = dly_dc_yl;
            dly_cur_r = dly_dc_yr;
            float wl = fm_clampf(dl_in + dly_cur_r * dly_fb, -0.98f, 0.98f);
            float wr = fm_clampf(dr_in + dly_cur_l * dly_fb, -0.98f, 0.98f);
            dly_l[dly_w] = (int16_t)(wl * 32000.0f);
            dly_r[dly_w] = (int16_t)(wr * 32000.0f);
            if (++dly_w >= DLY_N) dly_w = 0;
            dl_out = dly_prev_l;
            dr_out = dly_prev_r;
            dly_half = 1;
        } else {
            dl_out = 0.5f * (dly_prev_l + dly_cur_l);
            dr_out = 0.5f * (dly_prev_r + dly_cur_r);
            dly_half = 0;
        }

        /* Digital Cathedral Reverb */
        float rin = (revsend[j] + (pl + pr) * 0.50f + (dl_out + dr_out) * 0.30f * dly_mix) * rev_in_gain;
        float rwl, rwr;
        reverb_step(rin, &rwl, &rwr);

        /* Subtle stereo M/S widening on reverb return for vast cinema stage */
        float rmid  = 0.5f * (rwl + rwr);
        float rside = 0.5f * (rwl - rwr) * 1.28f;
        rwl = rmid + rside;
        rwr = rmid - rside;

        /* Clean gain staging: mix + soft-clip BEFORE MASTER volume so MASTER stays distortion-free */
        float bfx = boot_fx_step();
        float ml = fm_tanhf((sl + dl_out * dly_mix + rwl * rev_mix) * 0.36f + bfx);
        float mr = fm_tanhf((sr + dr_out * dly_mix + rwr * rev_mix) * 0.36f + bfx);

        /* Gentle ~115 Hz high-pass crossfaded in ONLY on the built-in speaker (protects speaker cone) */
        float hpl = ml - spk_hp_xl + 0.9837f * spk_hp_yl;
        spk_hp_xl = ml; spk_hp_yl = fm_flush(hpl);
        float hpr = mr - spk_hp_xr + 0.9837f * spk_hp_yr;
        spk_hp_xr = mr; spk_hp_yr = fm_flush(hpr);
        ml = ml + (hpl - ml) * spk_mix;
        mr = mr + (hpr - mr) * spk_mix;

        float fl = fm_clampf(ml * out_g, -0.92f, 0.92f);
        float fr = fm_clampf(mr * out_g, -0.92f, 0.92f);
        float a = fm_maxf(fm_fabsf(fl), fm_fabsf(fr));
        if (a > peak) peak = a;

        out[2 * j]     = (int32_t)(fl * 8300000.0f);
        out[2 * j + 1] = (int32_t)(fr * 8300000.0f);
    }

    en_arp_glow *= 0.93f;
    en_spark_glow *= 0.96f;
    en_out_peak = en_out_peak * 0.78f + peak * 0.22f;

    /* Feed 12-band visual energy telemetry (zero FFT cost: derived from live engine layers!) */
    {
        float b_e = en_bass_level * sm_bass;
        float p_e = en_pad_level * sm_pad;
        float a_e = en_arp_glow * sm_pulse;
        float s_e = en_spark_glow * (0.4f + 0.6f * sm_shim);
        int i;
        for (i = 0; i < 12; i++) {
            float target;
            if (i < 3) target = b_e * (1.0f - (float)i * 0.15f) + p_e * 0.35f;
            else if (i < 8) target = p_e * (0.65f + 0.35f * fm_fabsf(fm_sinf((float)i * 0.9f + tide_ph * 18.0f))) + a_e * 0.55f;
            else target = a_e * (0.85f - (float)(i - 8) * 0.12f) + s_e * 1.1f + p_e * sm_cutoff * 0.45f;
            target = fm_clampf(target, 0.0f, 1.0f);
            en_spec[i] = en_spec[i] * 0.72f + target * 0.28f;
        }
    }
}

void en_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    const float gain = (float)gain_q12 * (1.0f / 4096.0f);
    drain();
    if (en_ext && ++ext_age > 120u)
        en_ext = 0;
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        int timed = en_playing && !en_ext;
        if (timed) {
            if (pulse_left <= 0.0f) {
                clock_pulse();
                pulse_left += step_len * (1.0f / 6.0f);
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
        }
        if (k > n) k = n;
        if (timed) pulse_left -= (float)k;
        render_chunk(out, k, gain);
        out += 2 * k;
        n -= k;
    }
}
