/* SPDX-License-Identifier: MPL-2.0 */
/* THE GRID: TRON: Legacy / Daft Punk inspired cinematic synth engine for M-VAVE FM-1.
 *
 * Five-element sonic architecture, pure single-precision float + fastmath.h (no double, no libm):
 *   1. LEGACY PAD       4-voice Stereo PolyBLEP Supersaw / CS-80 Brass & Adagio Cyber Strings with
 *                       ZDF resonant LP filter, delayed vibrato, organic breathing tide & brass bloom.
 *   2. GRID BASS        Monophonic -1 oct Sine Sub + PolyBLEP Saw with ZDF LP filter, asymmetric
 *                       tanh analog drive, portamento glide, pedal-point support & sidechain pump.
 *   3. LIGHT PULSE      Dedicated crisp 16th-note arpeggiator / sequencer (UP, DOWN, UP/DN, OCTAVE,
 *                       BERLIN "Son of Flynn", DEREZZED) with PolyBLEP dual-osc + FM ping & gate.
 *   4. DATA SPARKS      2-voice ethereal crystalline glass/celesta FM harmonics that drift gently
 *                       through introspective scenes (Solar Sailer, Sea of Sim, Outlands, Encom).
 *   5. DIGITAL CATHEDRAL Juno Stereo Ensemble Chorus -> Tempo-Synced Ping-Pong Stereo Delay ->
 *                       Dattorro Plate Reverb with +1 Octave Crystal Shimmer & Infinite FREEZE.
 */
#pragma once
#include <stdint.h>

#define EN_SR 44100.0f
#define EN_NPAD 4
#define EN_NSCENES 24
#define EN_NSCALES 6
#define EN_NARPPAT 6
#define EN_NDTIMES 5

extern const char *const EN_NOTE_NAME[12];
extern const char *const EN_SCALE_NAME[EN_NSCALES];
extern const uint16_t EN_SCALE_POOL[EN_NSCALES];
extern const char *const EN_ARPPAT_NAME[EN_NARPPAT];
extern const char *const EN_DTIME_NAME[EN_NDTIMES];

/* Parameters */
enum {
    /* HOME: THE GRID */
    P_CUTOFF,       /* 0..100  master pad filter cutoff */
    P_PULSE,        /* 0..100  Light Pulse arpeggiator level */
    P_REVERB,       /* 0..100  Digital Cathedral reverb wet mix */
    P_DETUNE,       /* 0..100  Supersaw detune & stereo width */
    /* ENV: LEGACY PAD */
    P_PAD,          /* 0..100  Legacy Pad level */
    P_ATTACK,       /* 0..100  Pad swell / attack + brass bloom */
    P_RELEASE,      /* 0..100  Pad release */
    P_PADCOLOR,     /* 0..1    0=BRASS (CS-80), 1=STRINGS (Adagio) */
    /* ARP: LIGHT PULSE */
    P_ARPPAT,       /* 0..5    UP, DOWN, UP/DN, OCTAVE, BERLIN, DEREZZ */
    P_GATE,         /* 10..100 Arp gate length % */
    P_ARPTONE,      /* 0..100  Arp filter brightness + FM ping */
    /* LFO: GRID BASS & MOD */
    P_BASS,         /* 0..100  Grid Bass level */
    P_DRIVE,        /* 0..100  Bass analog drive & resonance */
    P_GLIDE,        /* 0..100  Bass portamento glide */
    P_MOD,          /* 0..100  LFO filter sweep & sidechain pump */
    /* SEQ: SCENE & SCALE */
    P_TEMPO,        /* 55..150 BPM */
    P_ROOT,         /* 0..11   Root pitch class (C..B) */
    P_SCALE,        /* 0..5    Scale mode */
    P_CHORDMODE,    /* 0..1    0=POLY, 1=CHORD (Smart TRON Chords) */
    /* FX: CATHEDRAL FX */
    P_CHORUS,       /* 0..100  Juno Ensemble Chorus depth */
    P_DELAY,        /* 0..100  Tempo-synced Ping-Pong Delay mix */
    P_DTIME,        /* 0..4    1/8, 1/8., 1/4, 1/4., 1/2 */
    P_SHIMMER,      /* 0..100  Cathedral decay size + octave shimmer + crystal sparks */
    /* GLO / UTILITY */
    P_TUNE,         /* -50..50 Fine tune (cents) */
    P_MIDI,         /* 0..1    MIDI out */
    P_OCT,          /* -2..2   Keyboard octave shift */
    P_NPARAMS
};

typedef struct {
    const char *name;
    int16_t lo, hi, def;
} en_param_t;

const en_param_t *en_param_info(int i);
void en_param_text(int i, int v, char *buf);

/* Engine commands (main loop -> audio ISR queue) */
void en_init(void);
void en_set(int param, int value);
void en_pool(uint32_t pool);
void en_play(int on);
void en_next(void);
void en_freeze(int on);
void en_seed(uint32_t s);
void en_panic(void);
void en_scene_load(int scene);
void en_note_on(int midi_note, int vel);
void en_note_off(int midi_note);
void en_sustain(int on);
void en_speaker_mode(int on);
void en_boot_fx(int on);

/* MIDI clock in */
enum { EN_CLK_TICK, EN_CLK_START, EN_CLK_CONTINUE, EN_CLK_STOP };
void en_clock(int msg);

/* Audio ISR render: n stereo frames, 24-bit in int32; gain Q12 */
void en_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* Shared MIDI CC map (FM-1 hardware <-> Web Emulator <-> VST3/CLAP/Standalone) */
enum {
    EN_CC_PLAY   = 102, /* >=64 play, <64 standby */
    EN_CC_FREEZE = 103, /* >=64 freeze on, <64 off */
    EN_CC_NEXT   = 104, /* >=64 trigger next chord */
    EN_CC_VIEW   = 105, /* 0..6 UI page mirror (FM-1 <-> Web Emulator) */
    EN_CC_SCENE  = 106  /* 0..23 scene change fallback for VST3 hosts */
};
int en_param_cc(int param);
int en_cc_to_param(int cc);
int en_param_to_cc(int param, int value);
int en_param_from_cc(int param, int cc_val);

/* Scene recipes */
const char *en_scene_name(int i);
int en_scene_theme(int i); /* 0 = TRON: Legacy (Cyan/Amber), 1 = TRON: Ares (Laser Red/Steel), 2 = TRON 1982 (8-Bit Blue/Yellow) */
void en_scene(int i, int16_t *par, uint16_t *pool);

/* Pure helpers */
const char *en_chord_name(const int *pcs, int n, char *buf);
int en_scale_notes(uint32_t pool, int *steps);

/* Live telemetry for UI & Light Cycles (written by audio ISR, read by UI) */
extern volatile uint8_t en_playing;
extern volatile uint8_t en_frozen;
extern volatile uint8_t en_ext;
extern volatile uint8_t en_chord[EN_NPAD];       /* current 4 chord/pad MIDI notes */
extern volatile uint8_t en_chord_root;           /* chord root pitch class 0..11 */
extern volatile uint8_t en_arp_step;             /* 0..15 current 16th step */
extern volatile uint8_t en_arp_note;             /* last triggered arp MIDI note (0 if none) */
extern volatile uint8_t en_bass_note;            /* current bass MIDI note */
extern volatile uint32_t en_bars;                /* total 16th steps since start */
extern volatile uint32_t en_pulse_cnt;           /* increments on every arp/note hit (triggers Cyan turn) */
extern volatile uint32_t en_bass_cnt;            /* increments on every bass/chord hit (triggers Clu turn) */
extern volatile uint32_t en_spark_cnt;           /* increments on crystalline Data Spark chimes */
extern volatile uint32_t en_key_cnt;             /* increments on every live/MIDI note-on */
extern volatile uint8_t  en_last_key;            /* MIDI note number of last live/MIDI note-on */
extern volatile float en_pad_level;              /* 0..1 live pad RMS/env */
extern volatile float en_bass_level;             /* 0..1 live bass env */
extern volatile float en_arp_glow;               /* 0..1 live arp flash */
extern volatile float en_spark_glow;             /* 0..1 live crystal chime flash */
extern volatile float en_lfo_val;                /* -1..+1 live LFO value */
extern volatile float en_pump_val;               /* 0..1 sidechain pump gain */
extern volatile float en_beat_phase;             /* 0..1 phase within current quarter-note beat */
extern volatile float en_out_peak;               /* 0..1 master stereo peak */
extern volatile float en_spec[12];               /* 12-band smooth visual energy for skyline visualizer */
extern volatile uint8_t en_pad_note[EN_NPAD];
extern volatile float en_pad_amp[EN_NPAD];
extern volatile uint16_t en_arp_mask;            /* 16-bit pattern preview mask */
