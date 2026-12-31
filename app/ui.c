/* SPDX-License-Identifier: MPL-2.0 */
/* THE GRID UI: TRON: Legacy cybernetic neon cockpit, animated boot logo, & reactive Light Cycles.
 *
 *   27 Keys         Live synth keyboard (POLY or Smart TRON CHORD mode via SEL)
 *   OCT- / OCT+     Keyboard octave (-2..+2)
 *   PLAY            Start / stop Light Pulse & generative chord engine
 *   REC             FREEZE: lock Digital Cathedral reverb & sustain pad infinitely
 *   SEL             Toggle POLY / Smart TRON CHORD mode
 *   EDIT            Advance to next cinematic chord immediately
 *   HOME ENV ARP LFO SEQ FX GLO   Pages: THE GRID, LEGACY PAD, LIGHT PULSE, GRID BASS, IDENTITY DISC, CATHEDRAL, SYSTEM
 *   KNOB 1..4       Direct control of the 4 active page parameters
 *   PRESETS         Select among 8 TRON: Legacy scenes (01 THE GRID .. 08 FLYNN LIVES)
 *   ALGORITHM       Cycle Arp pattern (or Scale when on SEQ page)
 *   SELECT          Step through pages (hold HOME + turn SELECT for BPM)
 *   SAVE            Save all 8 scenes to flash (hold 1.5 s to reset current scene)
 */
#include "fastmath.h"
#include "rex_sig.h"

/* ----------------------------------------------------------- pages --- */
enum { V_GRID, V_PAD, V_ARP, V_BASS, V_SEQ, V_FX, V_SYS, NVIEWS };
static const char *const VIEW_NAME[NVIEWS] = {
    "THE GRID", "LEGACY PAD", "LIGHT PULSE", "GRID BASS", "IDENTITY DISC", "CATHEDRAL", "SYSTEM"
};
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_ENV, B_ARP, B_LFO, B_SEQ, B_FX, B_GLO};

enum { K_LEDS = 100, K_CPU, K_NONE };
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_CUTOFF, P_PULSE,   P_REVERB,   P_DETUNE},
    {P_PAD,    P_ATTACK,  P_RELEASE,  P_PADCOLOR},
    {P_PULSE,  P_ARPPAT,  P_GATE,     P_ARPTONE},
    {P_BASS,   P_DRIVE,   P_GLIDE,    P_MOD},
    {P_TEMPO,  P_ROOT,    P_SCALE,    P_CHORDMODE},
    {P_CHORUS, P_DELAY,   P_DTIME,    P_SHIMMER},
    {P_TUNE,   P_MIDI,    K_LEDS,     K_CPU},
};
static const char *const KNOB_LABEL[NVIEWS][4] = {
    {"CUTOFF", "PULSE",   "SPACE",   "DETUNE"},
    {"PAD",    "SWELL",   "RELEASE", "COLOR"},
    {"LEVEL",  "PATTERN", "GATE",    "TONE"},
    {"BASS",   "DRIVE",   "GLIDE",   "PUMP"},
    {"BPM",    "ROOT",    "SCALE",   "MODE"},
    {"CHORUS", "DELAY",   "TIME",    "SHIMMER"},
    {"TUNE",   "MIDI",    "LEDS",    "CPU"},
};

/* ------------------------------------------------ TRON: Legacy Palette --- */
#define K_BG         RGB(0, 0, 0)         /* #000000 pure void black */
#define K_SKY_TOP    RGB(0, 4, 14)        /* deep abyssal sky */
#define K_SKY_MID    RGB(0, 14, 34)       /* mid cyber sky */
#define K_SKY_HOR    RGB(0, 34, 62)       /* horizon atmospheric glow */
#define K_PANEL      RGB(3, 16, 28)       /* cockpit dark container */
#define K_PANEL_HI   RGB(8, 34, 54)       /* highlighted panel */
#define K_GRID_DIM   RGB(0, 22, 40)       /* distant grid */
#define K_GRID       RGB(0, 59, 92)       /* #003B5C deep Tron blue */
#define K_GRID_HI    RGB(0, 128, 178)     /* beat-lit neon grid */
#define K_CYAN_BLOOM RGB(0, 38, 56)       /* wide soft outer cyan bloom */
#define K_CYAN_HALO  RGB(0, 102, 136)     /* mid neon halo for Cyan bike */
#define K_CYAN       RGB(0, 240, 255)     /* #00F0FF electric neon cyan */
#define K_CYAN_HOT   RGB(215, 254, 255)   /* white-hot cyan tip */
#define K_CLU_BLOOM  RGB(48, 16, 0)       /* wide soft outer amber bloom */
#define K_CLU_HALO   RGB(132, 46, 0)      /* mid neon halo for Clu bike */
#define K_CLU        RGB(255, 106, 0)     /* #FF6A00 Clu amber-orange */
#define K_CLU_HOT    RGB(255, 232, 185)   /* white-hot amber tip */
#define K_TEXT       RGB(228, 250, 255)   /* crisp cyber white-cyan */
#define K_DIM        RGB(72, 126, 156)    /* muted labels */

/* ------------------------------------------- TRON: Ares / NIN Palette --- */
#define K_ARES_SKY_TOP  RGB(14, 0, 4)      /* obsidian crimson sky */
#define K_ARES_SKY_MID  RGB(38, 2, 10)     /* deep industrial red sky */
#define K_ARES_SKY_HOR  RGB(76, 6, 18)     /* blood-red horizon glow */
#define K_ARES_PANEL    RGB(24, 3, 7)      /* brutalist dark crimson panel */
#define K_ARES_PANEL_HI RGB(48, 8, 16)     /* highlighted Ares panel */
#define K_ARES_GRID_DIM RGB(38, 2, 8)      /* distant crimson grid */
#define K_ARES_GRID     RGB(92, 6, 18)     /* deep Ares laser grid */
#define K_ARES_GRID_HI  RGB(184, 18, 36)   /* beat-lit laser red grid */
#define K_ARES_BLOOM    RGB(58, 0, 10)     /* wide outer red bloom */
#define K_ARES_HALO     RGB(146, 6, 22)    /* mid halo for Ares bike */
#define K_ARES_RED      RGB(255, 24, 44)   /* #FF182C Ares laser red */
#define K_ARES_HOT      RGB(255, 198, 206) /* white-hot crimson core */
#define K_STEEL_BLOOM   RGB(30, 34, 44)    /* cold steel outer bloom */
#define K_STEEL_HALO    RGB(96, 108, 128)  /* cold steel mid halo */
#define K_STEEL         RGB(206, 218, 236) /* cold industrial steel */
#define K_STEEL_HOT     RGB(248, 250, 255) /* white-hot steel tip */
#define K_ARES_DIM      RGB(156, 86, 98)   /* muted Ares label */

/* ------------------------------------------- TRON (1982) CRT Palette --- */
#define K_82_SKY_TOP    RGB(0, 2, 16)      /* deep CRT blue-black */
#define K_82_SKY_MID    RGB(2, 12, 42)     /* classic vector sky */
#define K_82_SKY_HOR    RGB(10, 34, 88)    /* electric blue horizon */
#define K_82_PANEL      RGB(4, 12, 34)     /* retro dark navy panel */
#define K_82_PANEL_HI   RGB(10, 28, 66)    /* highlighted 1982 panel */
#define K_82_GRID_DIM   RGB(6, 20, 56)     /* distant CRT grid */
#define K_82_GRID       RGB(18, 64, 152)   /* electric circuit grid */
#define K_82_GRID_HI    RGB(46, 138, 255)  /* beat-lit 1982 grid */
#define K_82_BLOOM      RGB(10, 42, 92)    /* wide outer electric blue bloom */
#define K_82_HALO       RGB(26, 98, 205)   /* mid halo for Blue Light Cycle */
#define K_82_BLUE       RGB(40, 152, 255)  /* #2898FF TRON 1982 electric blue */
#define K_82_HOT        RGB(210, 240, 255) /* white-hot blue core */
#define K_82_YEL_BLOOM  RGB(62, 48, 0)     /* yellow cycle outer bloom */
#define K_82_YEL_HALO   RGB(164, 128, 0)   /* yellow cycle mid halo */
#define K_82_YELLOW     RGB(255, 216, 0)   /* #FFD800 TRON 1982 yellow cycle */
#define K_82_YEL_HOT    RGB(255, 248, 196) /* white-hot yellow tip */
#define K_82_MCP        RGB(255, 61, 26)   /* #FF3D1A MCP orange-red accent */
#define K_82_DIM        RGB(104, 152, 224) /* muted 1982 label */

typedef struct {
    uint16_t sky_t, sky_m, sky_h;
    uint16_t pnl, pnl_hi;
    uint16_t gdim, grid, ghi;
    uint16_t bloom, halo, pri, hot;
    uint16_t sblm, shlo, sec, shot;
    uint16_t dim, mcp;
} theme_pal_t;

static theme_pal_t get_pal(int th)
{
    theme_pal_t p;
    if (th == 1) {
        p.sky_t = K_ARES_SKY_TOP;  p.sky_m = K_ARES_SKY_MID;  p.sky_h = K_ARES_SKY_HOR;
        p.pnl   = K_ARES_PANEL;    p.pnl_hi = K_ARES_PANEL_HI;
        p.gdim  = K_ARES_GRID_DIM; p.grid  = K_ARES_GRID;     p.ghi   = K_ARES_GRID_HI;
        p.bloom = K_ARES_BLOOM;    p.halo  = K_ARES_HALO;     p.pri   = K_ARES_RED;    p.hot  = K_ARES_HOT;
        p.sblm  = K_STEEL_BLOOM;   p.shlo  = K_STEEL_HALO;    p.sec   = K_STEEL;       p.shot = K_STEEL_HOT;
        p.dim   = K_ARES_DIM;      p.mcp   = K_ARES_RED;
    } else if (th == 2) {
        p.sky_t = K_82_SKY_TOP;    p.sky_m = K_82_SKY_MID;    p.sky_h = K_82_SKY_HOR;
        p.pnl   = K_82_PANEL;      p.pnl_hi = K_82_PANEL_HI;
        p.gdim  = K_82_GRID_DIM;   p.grid  = K_82_GRID;       p.ghi   = K_82_GRID_HI;
        p.bloom = K_82_BLOOM;      p.halo  = K_82_HALO;       p.pri   = K_82_BLUE;     p.hot  = K_82_HOT;
        p.sblm  = K_82_YEL_BLOOM;  p.shlo  = K_82_YEL_HALO;   p.sec   = K_82_YELLOW;   p.shot = K_82_YEL_HOT;
        p.dim   = K_82_DIM;        p.mcp   = K_82_MCP;
    } else {
        p.sky_t = K_SKY_TOP;       p.sky_m = K_SKY_MID;       p.sky_h = K_SKY_HOR;
        p.pnl   = K_PANEL;         p.pnl_hi = K_PANEL_HI;
        p.gdim  = K_GRID_DIM;      p.grid  = K_GRID;          p.ghi   = K_GRID_HI;
        p.bloom = K_CYAN_BLOOM;    p.halo  = K_CYAN_HALO;     p.pri   = K_CYAN;        p.hot  = K_CYAN_HOT;
        p.sblm  = K_CLU_BLOOM;     p.shlo  = K_CLU_HALO;      p.sec   = K_CLU;         p.shot = K_CLU_HOT;
        p.dim   = K_DIM;           p.mcp   = K_CLU;
    }
    return p;
}

/* Screen band geometry (240 x 240 total; max canvas 240 x 144) */
#define HDR_H  28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y  172
#define KNB_H  68

#define CRT_FRAMES    54u   /* ~0.90 s 80s CRT TV power-on warm-up + static */
#define SPLASH_FRAMES 265u  /* ~4.40 s total animated CRT + TRON: Legacy boot splash */

/* ----------------------------------------------------- Light Cycles --- */
#define TRAIL_MAX 28
#define ARENA_X0  8
#define ARENA_X1  232
#define ARENA_Y0  48
#define ARENA_Y1  136
#define GRID_STEP 4
#define NSHARDS   8

typedef struct {
    int16_t x, y;
    int8_t dx, dy;
    int16_t tx[TRAIL_MAX];
    int16_t ty[TRAIL_MAX];
    uint8_t tn;
    uint8_t glow;
    uint8_t cooldown;
} bike_t;

typedef struct {
    float x, y, vx, vy;
    uint8_t ttl;
    uint8_t is_clu;
} shard_t;

static struct {
    uint8_t view;
    uint8_t splash_done;
    uint8_t midi_rx;
    int8_t key_note[NKEYS];
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];
    uint32_t down_t[NB];
    uint32_t turn_t;
    uint8_t reset_done;
    uint8_t dirty;
    uint32_t act_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;
    uint32_t touch_until;
    int8_t last_hp;
    uint32_t frame;
    uint32_t sig[3];
    /* Light Cycle arena & particle state */
    bike_t bike[2];         /* 0 = Cyan (Player/Arp), 1 = Clu Orange (Bass/Mod) */
    shard_t shard[NSHARDS];
    uint32_t last_pulse_cnt;
    uint32_t last_bass_cnt;
    uint32_t last_spark_cnt;
    uint32_t last_key_cnt;
    uint32_t anim_rng;
    int16_t spark_x, spark_y;
    uint8_t spark_ttl;
    uint8_t knob_ripple;
    uint8_t shock_ttl;
    int8_t shock_dir;
    uint8_t turbo_ttl;
    uint8_t oct_pulse;
    int8_t  fx_param;
    uint8_t fx_val;
    uint8_t fx_ttl;
    int8_t  fx_dir;
    uint8_t sky_star_x[6];
    uint8_t sky_star_y[6];
    uint8_t sky_star_ttl[6];
} ui;

/* --------------------------------------------------------- helpers --- */
static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static uint32_t ui_rand(void)
{
    ui.anim_rng ^= ui.anim_rng << 13;
    ui.anim_rng ^= ui.anim_rng >> 17;
    ui.anim_rng ^= ui.anim_rng << 5;
    return ui.anim_rng;
}

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n) *b++ = t[--n];
    *b = 0;
}

static void caps(char *d, const char *s, int n)
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix16(uint16_t a, uint16_t b, int t)
{
    int r, g, bl;
    if (t <= 0) return a;
    if (t >= 16) return b;
    r  = ((a >> 11) * (16 - t) + (b >> 11) * t) >> 4;
    g  = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) >> 4;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) >> 4;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

static void say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1200u;
    if (ann_on()) {
        char t[48];
        uint32_t k = 0;
        for (i = 0; ui.msg[0][i] && k < 46u; i++) t[k++] = ui.msg[0][i];
        if (ui.msg[1][0] && k < 45u) {
            t[k++] = ' ';
            for (i = 0; ui.msg[1][i] && k < 47u; i++) t[k++] = ui.msg[1][i];
        }
        t[k] = 0;
        ann_say(t, 0, ANN_NOW);
    }
}
void ui_say(const char *a, const char *b) { say(a, b); }

static void mark_dirty(void) { ui.dirty = 1; }
int ui_dirty(void) { return ui.dirty != 0; }

static uint32_t pool_abs(void)
{
    uint32_t p = proj.pool, r = (uint32_t)proj.par[P_ROOT];
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}

static const char *chord_now(char *nm)
{
    int pcs[EN_NPAD + 1], k;
    pcs[0] = en_chord_root;
    for (k = 0; k < EN_NPAD; k++) pcs[k + 1] = en_chord[k] % 12;
    return en_chord_name(pcs, EN_NPAD + 1, nm);
}

/* ----------------------------------------------------- vector gfx --- */
static void cv_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}

/* Authentic TRON: Legacy 45-degree chamfered cockpit panel (filled + neon border) */
static void cv_chamfer(int32_t x, int32_t y, int32_t w, int32_t h, int32_t csz, uint16_t fill, uint16_t border)
{
    int32_t j;
    if (csz > h / 2) csz = h / 2;
    if (csz > w / 2) csz = w / 2;
    /* Interior fill */
    cv_rect(x, y + csz, w, h - 2 * csz, fill);
    for (j = 0; j < csz; j++) {
        int32_t cut = csz - j;
        cv_rect(x + cut, y + j, w - 2 * cut, 1, fill);
        cv_rect(x + cut, y + h - 1 - j, w - 2 * cut, 1, fill);
    }
    /* Crisp neon outline */
    cv_rect(x + csz, y, w - 2 * csz, 1, border);
    cv_rect(x + csz, y + h - 1, w - 2 * csz, 1, border);
    cv_rect(x, y + csz, 1, h - 2 * csz, border);
    cv_rect(x + w - 1, y + csz, 1, h - 2 * csz, border);
    for (j = 0; j < csz; j++) {
        int32_t cut = csz - j;
        cv_pset(x + cut, y + j, border);
        cv_pset(x + w - 1 - cut, y + j, border);
        cv_pset(x + cut, y + h - 1 - j, border);
        cv_pset(x + w - 1 - cut, y + h - 1 - j, border);
    }
}

static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {
        {0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0}, {6, 6, 5, 5, 4, 3, 0}
    };
    int32_t j;
    if (r <= 0) { cv_pset(cx, cy, c); return; }
    if (r > 6) r = 6;
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a) return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) { *q = swap16(c); return; }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void aa_disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            px_blend(x, y, c, (uint32_t)(fm_clampf(r - d + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f));
        }
}

static float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 1.57079637f - r;
    if (x < 0.0f) r = FM_PI - r;
    if (y < 0.0f) r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

static void neon_arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, uint16_t halo, uint16_t bg, int bipolar)
{
    const float th = 3.4f, a0 = 0.375f, sweep = 0.75f;
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f;
    float fx = (float)cx + 0.5f, fy = (float)cy + 0.5f, lo, hi;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f;
    hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    for (y = -r - 2; y <= r + 2; y++)
        for (x = -r - 2; x <= r + 2; x++) {
            float dx = (float)x, dy = (float)y, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            if (d > ro + 2.0f || d < ri - 2.0f) continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f) t += 1.0f;
            t /= sweep;
            if (t > 1.0f) continue;
            int lit = (t >= lo && t <= hi);
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a > 0.0f) {
                px_blend(cx + x, cy + y, lit ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
            } else if (lit) {
                float gh = fm_clampf(1.6f - fm_fabsf(d - rm) + th * 0.5f, 0.0f, 1.0f);
                if (gh > 0.0f)
                    px_blend(cx + x, cy + y, halo, (uint32_t)(gh * 6.0f));
            }
        }
    {
        float ev = (a0 + sweep * v) * FM_TWO_PI;
        aa_disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, bg);
        aa_disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 0.6f, K_TEXT);
    }
}

/* ------------------------------------------- TRON: Legacy Boot Logo --- */
/* Neon tube line: 3-pass glow (wide bloom + mid halo + blazing core) clipped to reveal x_max */
static void neon_seg(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x_max,
                     uint16_t bloom, uint16_t halo, uint16_t core)
{
    if (x0 > x_max && x1 > x_max) return;
    if (x0 == x1) {
        if (x0 > x_max) return;
        int32_t ya = y0 < y1 ? y0 : y1;
        int32_t h = (y0 < y1 ? y1 - y0 : y0 - y1) + 1;
        cv_rect(x0 - 2, ya, 5, h, bloom);
        cv_rect(x0 - 1, ya, 3, h, halo);
        cv_rect(x0, ya, 1, h, core);
    } else if (y0 == y1) {
        int32_t xa = x0 < x1 ? x0 : x1;
        int32_t xb = x0 < x1 ? x1 : x0;
        if (xb > x_max) xb = x_max;
        if (xa > xb) return;
        int32_t w = xb - xa + 1;
        cv_rect(xa, y0 - 2, w, 5, bloom);
        cv_rect(xa, y0 - 1, w, 3, halo);
        cv_rect(xa, y0, w, 1, core);
    } else {
        /* Diagonal neon stroke (chamfers & R leg) */
        if (x1 > x_max) return;
        cv_line(x0 - 1, y0, x1 - 1, y1, halo);
        cv_line(x0 + 1, y0, x1 + 1, y1, halo);
        cv_line(x0, y0 - 1, x1, y1 - 1, halo);
        cv_line(x0, y0 + 1, x1, y1 + 1, halo);
        cv_line(x0, y0, x1, y1, core);
    }
}

/* Draw authentic TRON: Legacy (TR2N) hollow double-line neon typography for "THE GRID"
 * Coordinates live in top band 0..139 (fits inside 240 x 144 canvas!) */
static void draw_tron_wordmark(int32_t x_max, int glow_step)
{
    uint16_t bloom = mix16(K_BG, K_CYAN_BLOOM, glow_step);
    uint16_t halo  = mix16(K_CYAN_BLOOM, K_CYAN_HALO, glow_step);
    uint16_t core  = mix16(K_CYAN_HALO, K_CYAN, glow_step);
    uint16_t hot   = mix16(K_CYAN, K_CYAN_HOT, glow_step);

    /* ---- Small spaced geometric "T  H  E" centered above (y = 32..48) ---- */
    /* Twin laser flanking bars */
    neon_seg(20, 40, 74, 40, x_max, bloom, halo, K_GRID_HI);
    neon_seg(166, 40, 220, 40, x_max, bloom, halo, K_GRID_HI);
    /* T (x=84..100) */
    neon_seg(84, 32, 100, 32, x_max, bloom, halo, core);
    neon_seg(92, 32, 92, 48, x_max, bloom, halo, core);
    /* H (x=112..128) */
    neon_seg(112, 32, 112, 48, x_max, bloom, halo, core);
    neon_seg(128, 32, 128, 48, x_max, bloom, halo, core);
    neon_seg(115, 40, 125, 40, x_max, bloom, halo, hot); /* signature floating inner bar */
    /* E (x=140..156) */
    neon_seg(140, 32, 156, 32, x_max, bloom, halo, core);
    neon_seg(140, 32, 140, 48, x_max, bloom, halo, core);
    neon_seg(144, 40, 153, 40, x_max, bloom, halo, hot);
    neon_seg(140, 48, 156, 48, x_max, bloom, halo, core);

    /* ---- HUGE iconic double-line hollow TRON: Legacy "G R I D" (y = 58..108) ---- */
    /* Each letter uses parallel double-walled neon tubes (gap = 5 px) + 45-degree chamfers! */

    /* === G (x = 16..64, y = 58..108) === */
    /* Outer shell */
    neon_seg(22, 58, 62, 58, x_max, bloom, halo, hot);  /* top */
    neon_seg(16, 64, 22, 58, x_max, bloom, halo, core); /* top-left chamfer */
    neon_seg(16, 64, 16, 102, x_max, bloom, halo, core);/* left */
    neon_seg(16, 102, 22, 108, x_max, bloom, halo, core);/* bot-left chamfer */
    neon_seg(22, 108, 58, 108, x_max, bloom, halo, hot);/* bottom */
    neon_seg(58, 108, 64, 102, x_max, bloom, halo, core);/* bot-right chamfer */
    neon_seg(64, 82, 64, 102, x_max, bloom, halo, core);/* right lower */
    neon_seg(42, 82, 64, 82, x_max, bloom, halo, hot);  /* crossbar top */
    /* Inner parallel TRON neon wall */
    neon_seg(25, 64, 62, 64, x_max, bloom, halo, core);
    neon_seg(22, 67, 25, 64, x_max, bloom, halo, core);
    neon_seg(22, 67, 22, 99, x_max, bloom, halo, core);
    neon_seg(22, 99, 25, 102, x_max, bloom, halo, core);
    neon_seg(25, 102, 55, 102, x_max, bloom, halo, core);
    neon_seg(55, 102, 58, 99, x_max, bloom, halo, core);
    neon_seg(58, 88, 58, 99, x_max, bloom, halo, core);
    neon_seg(42, 88, 58, 88, x_max, bloom, halo, core);
    neon_seg(42, 82, 42, 88, x_max, bloom, halo, hot);  /* end cap */

    /* === R (x = 76..124, y = 58..108) === */
    /* Left double-walled pillar */
    neon_seg(76, 58, 76, 108, x_max, bloom, halo, core);
    neon_seg(82, 64, 82, 108, x_max, bloom, halo, core);
    neon_seg(76, 108, 82, 108, x_max, bloom, halo, core);
    /* Top bowl (outer + inner parallel) */
    neon_seg(76, 58, 116, 58, x_max, bloom, halo, hot);
    neon_seg(116, 58, 122, 64, x_max, bloom, halo, core);
    neon_seg(122, 64, 122, 78, x_max, bloom, halo, core);
    neon_seg(116, 84, 122, 78, x_max, bloom, halo, core);
    neon_seg(88, 84, 116, 84, x_max, bloom, halo, hot); /* signature open TRON gap */
    neon_seg(82, 64, 113, 64, x_max, bloom, halo, core);
    neon_seg(113, 64, 116, 67, x_max, bloom, halo, core);
    neon_seg(116, 67, 116, 75, x_max, bloom, halo, core);
    neon_seg(113, 78, 116, 75, x_max, bloom, halo, core);
    neon_seg(88, 78, 113, 78, x_max, bloom, halo, core);
    /* Sweeping diagonal double-line R leg */
    neon_seg(96, 84, 118, 108, x_max, bloom, halo, core);
    neon_seg(104, 84, 124, 108, x_max, bloom, halo, hot);
    neon_seg(118, 108, 124, 108, x_max, bloom, halo, hot);

    /* === I (x = 138..154, y = 58..108) === */
    /* Signature TRON split vertical double-tube with Clu accent core! */
    neon_seg(140, 58, 152, 58, x_max, bloom, halo, hot);
    neon_seg(140, 58, 140, 108, x_max, bloom, halo, core);
    neon_seg(146, 64, 146, 102, x_max, bloom, halo, hot); /* inner neon spine */
    neon_seg(152, 58, 152, 108, x_max, bloom, halo, core);
    neon_seg(140, 108, 152, 108, x_max, bloom, halo, hot);

    /* === D (x = 166..222, y = 58..108) === */
    /* Outer chamfered shield */
    neon_seg(166, 58, 210, 58, x_max, bloom, halo, hot);
    neon_seg(210, 58, 222, 70, x_max, bloom, halo, core);
    neon_seg(222, 70, 222, 96, x_max, bloom, halo, core);
    neon_seg(210, 108, 222, 96, x_max, bloom, halo, core);
    neon_seg(166, 108, 210, 108, x_max, bloom, halo, hot);
    neon_seg(166, 58, 166, 108, x_max, bloom, halo, core);
    /* Inner parallel TRON wall */
    neon_seg(172, 64, 207, 64, x_max, bloom, halo, core);
    neon_seg(207, 64, 216, 73, x_max, bloom, halo, core);
    neon_seg(216, 73, 216, 93, x_max, bloom, halo, core);
    neon_seg(207, 102, 216, 93, x_max, bloom, halo, core);
    neon_seg(172, 102, 207, 102, x_max, bloom, halo, core);
    neon_seg(172, 64, 172, 102, x_max, bloom, halo, core);
}

/* Render 2-bit anti-aliased REX creator signature in glowing TRON Clu-Amber / Gold neon */
static void draw_rex_sig(int32_t x0, int32_t y0, int alpha)
{
    int32_t x, y;
    if (alpha <= 0) return;
    /* Pass 1: subtle wide bloom around bright core pixels for laser-etched glow */
    uint32_t ba = (uint32_t)((alpha * 7) >> 4);
    for (y = 0; y < REX_SIG_H; y++) {
        for (x = 0; x < REX_SIG_W; x++) {
            uint32_t idx = (uint32_t)(y * REX_SIG_W + x);
            uint32_t lvl = (REX_SIG_DATA[idx >> 2] >> ((idx & 3u) * 2u)) & 3u;
            if (lvl == 3u) {
                px_blend(x0 + x - 1, y0 + y, K_CLU_HALO, ba);
                px_blend(x0 + x + 1, y0 + y, K_CLU_HALO, ba);
                px_blend(x0 + x, y0 + y - 1, K_CLU_HALO, ba);
                px_blend(x0 + x, y0 + y + 1, K_CLU_HALO, ba);
            }
        }
    }
    /* Pass 2: crisp anti-aliased neon signature strokes */
    for (y = 0; y < REX_SIG_H; y++) {
        for (x = 0; x < REX_SIG_W; x++) {
            uint32_t idx = (uint32_t)(y * REX_SIG_W + x);
            uint32_t lvl = (REX_SIG_DATA[idx >> 2] >> ((idx & 3u) * 2u)) & 3u;
            if (!lvl) continue;
            uint16_t c = (lvl == 3u) ? K_CLU_HOT : (lvl == 2u) ? K_CLU : K_CLU_HALO;
            uint32_t a = (uint32_t)((alpha * (lvl == 3u ? 16 : lvl == 2u ? 13 : 8)) >> 4);
            px_blend(x0 + x, y0 + y, c, a);
        }
    }
}

static void draw_crt_band(int32_t y0, int32_t h, uint32_t f)
{
    int32_t y, y1 = y0 + h - 1;
    cv_begin(240, (uint32_t)h, K_BG);

    if (f < 10u) {
        /* Stage 1: Phosphor center dot igniting at (120, 120) */
        if (120 >= y0 && 120 <= y1) {
            int32_t ly = 120 - y0;
            int32_t r = 1 + (int32_t)(f / 3u);
            cv_disc(120, ly, r + 2, K_CYAN_BLOOM);
            cv_disc(120, ly, r + 1, K_CYAN_HALO);
            cv_disc(120, ly, r, K_CYAN_HOT);
        }
    } else if (f < 22u) {
        /* Stage 2: Classic 80s CRT horizontal beam snapping across center */
        if (120 >= y0 && 120 <= y1) {
            int32_t ly = 120 - y0;
            int32_t span = 8 + (int32_t)((f - 10u) * 10u);
            if (span > 120) span = 120;
            cv_rect(120 - span, ly - 2, span * 2, 5, K_CYAN_BLOOM);
            cv_rect(120 - span, ly - 1, span * 2, 3, K_CYAN);
            cv_rect(120 - span, ly, span * 2, 1, K_CYAN_HOT);
            if (span < 118) {
                cv_disc(120 - span, ly, 3, K_CYAN_HOT);
                cv_disc(120 + span, ly, 3, K_CYAN_HOT);
            }
        }
    } else {
        /* Stage 3: Vertical CRT screen opening with static snow & scanlines */
        float p = (float)(f - 22u) * (1.0f / (float)(CRT_FRAMES - 22u));
        float e = 1.0f - (1.0f - p) * (1.0f - p);
        int32_t half_h = 3 + (int32_t)(e * 119.0f);
        int32_t ay0 = 120 - half_h;
        int32_t ay1 = 120 + half_h;
        if (ay0 < 0) ay0 = 0;
        if (ay1 > 239) ay1 = 239;

        int32_t cy0 = ay0 > y0 ? ay0 : y0;
        int32_t cy1 = ay1 < y1 ? ay1 : y1;
        if (cy0 <= cy1) {
            int snow_lvl = f < 40u ? 14 : (int)((CRT_FRAMES - f) * 14u / (CRT_FRAMES - 40u));
            uint16_t bg_c = mix16(K_BG, K_PANEL, snow_lvl > 8 ? 10 : snow_lvl);
            cv_rect(0, cy0 - y0, 240, cy1 - cy0 + 1, bg_c);

            /* Static snow streaks on even scanlines (odd rows stay dark CRT scanlines) */
            for (y = cy0; y <= cy1; y++) {
                int32_t ly = y - y0;
                if ((y & 1) != 0) {
                    cv_rect(0, ly, 240, 1, K_BG);
                    continue;
                }
                int dots = 4 + snow_lvl;
                int k;
                for (k = 0; k < dots; k++) {
                    uint32_t r = ui_rand();
                    int32_t sx = (int32_t)(r % 232u);
                    int32_t sw = 2 + (int32_t)((r >> 8) % 10u);
                    uint32_t br = (r >> 12) & 7u;
                    uint16_t sc = br == 0u ? K_CYAN_HOT : (br < 3u ? K_CYAN : (br < 5u ? K_GRID_HI : K_GRID));
                    cv_rect(sx, ly, sw, 1, mix16(K_BG, sc, snow_lvl + 2));
                }
            }

            /* Bright CRT top/bottom raster opening edge beams */
            if (ay0 >= y0 && ay0 <= y1) {
                cv_rect(0, ay0 - y0, 240, 2, K_CYAN);
                cv_rect(0, ay0 - y0, 240, 1, K_CYAN_HOT);
            }
            if (ay1 >= y0 && ay1 <= y1) {
                int32_t ly = ay1 - y0;
                if (ly > 0) cv_rect(0, ly - 1, 240, 2, K_CYAN);
                cv_rect(0, ly, 240, 1, K_CYAN_HOT);
            }
        }
    }
    cv_blit(0, y0);
}

static void draw_splash(void)
{
    uint32_t f = ui.frame;
    int i;
    if (f < CRT_FRAMES) {
        draw_crt_band(0, 136, f);
        draw_crt_band(136, 104, f);
        return;
    }
    uint32_t tf = f - CRT_FRAMES;
    /* --- TOP HALF (y = 0..135): Deep Sky + Identity Disc + "THE GRID" Logo + Horizon Beam --- */
    cv_begin(240, 136, K_BG);
    /* Atmospheric indigo-to-cyan sky gradient */
    for (i = 0; i < 128; i += 2) {
        int t = (i * 16) / 128;
        uint16_t sc = t < 8 ? mix16(K_BG, K_SKY_MID, t * 2) : mix16(K_SKY_MID, K_SKY_HOR, (t - 8) * 2);
        cv_rect(0, i, 240, 2, sc);
    }
    /* Subtle background rotating TRON Identity Disc behind logo */
    if (tf > 18u) {
        int dglow = (int)fm_minf((float)(tf - 18u) * 0.4f, 12.0f);
        uint16_t dc = mix16(K_SKY_MID, K_GRID_HI, dglow);
        float rot = (float)tf * 0.045f;
        for (i = 0; i < 24; i++) {
            float a0 = rot + (float)i * (FM_TWO_PI / 24.0f);
            float a1 = a0 + (FM_TWO_PI / 24.0f) * 0.72f;
            if ((i & 3) == 0) continue; /* signature Identity Disc arc gaps */
            cv_line(120 + (int32_t)(fm_sinf(a0) * 52.0f), 82 - (int32_t)(fm_cosf(a0) * 52.0f),
                    120 + (int32_t)(fm_sinf(a1) * 52.0f), 82 - (int32_t)(fm_cosf(a1) * 52.0f), dc);
            cv_line(120 + (int32_t)(fm_sinf(a0) * 44.0f), 82 - (int32_t)(fm_cosf(a0) * 44.0f),
                    120 + (int32_t)(fm_sinf(a1) * 44.0f), 82 - (int32_t)(fm_cosf(a1) * 44.0f), K_GRID_DIM);
        }
    }
    /* Reveal & pulse THE GRID vector logo */
    if (tf >= 22u) {
        int32_t x_max = (int32_t)((tf - 22u) * 6u);
        if (x_max > 240) x_max = 240;
        int pulse = 13 + (int)(3.0f * fm_sinf((float)tf * 0.14f));
        if (tf < 48u) pulse = (int)((tf - 22u) * 16u / 26u);
        draw_tron_wordmark(x_max, pulse);
    }
    /* Blazing electric cyan horizon laser beam (y = 128) */
    {
        int32_t span = (int32_t)(tf * 6u);
        if (span > 120) span = 120;
        cv_rect(120 - span, 125, span * 2, 7, K_CYAN_BLOOM);
        cv_rect(120 - span, 127, span * 2, 3, K_CYAN);
        cv_rect(120 - span, 128, span * 2, 1, K_CYAN_HOT);
        if (span < 118) {
            cv_disc(120 - span, 128, 3, K_CYAN_HOT);
            cv_disc(120 + span, 128, 3, K_CYAN_HOT);
        }
    }
    /* Subtle fading CRT scanlines during transition into THE GRID */
    if (tf < 24u) {
        for (i = 1; i < 136; i += (tf < 12u ? 2 : 4))
            cv_rect(0, i, 240, 1, K_BG);
    }
    cv_blit(0, 0);

    /* --- BOTTOM HALF (y = 136..239): Unfolding 3D Grid + Twin Racing Light Cycles + Tagline --- */
    cv_begin(240, 104, K_BG);
    /* Horizon glow fade on floor */
    for (i = 0; i < 24; i += 2)
        cv_rect(0, i, 240, 2, mix16(K_SKY_HOR, K_BG, (i * 16) / 24));

    if (tf > 16u) {
        int32_t max_y = (int32_t)((tf - 16u) * 3u);
        if (max_y > 103) max_y = 103;
        /* Converging 3D floor grid */
        for (i = -6; i <= 6; i++) {
            int32_t xt = 120 + i * 10;
            int32_t xb = 120 + i * 48;
            cv_line(xt, 0, xt + ((xb - xt) * max_y) / 104, max_y, (i == 0) ? K_GRID_HI : K_GRID);
        }
        /* Scrolling speed lines */
        float ph = (float)(tf % 24u) * (1.0f / 24.0f);
        for (i = 0; i < 6; i++) {
            float t = ((float)i + ph) * (1.0f / 6.0f);
            int32_t y = (int32_t)(t * t * 98.0f);
            if (y <= max_y)
                cv_rect(0, y, 240, 1, mix16(K_GRID_DIM, K_GRID_HI, 4 + (int)(t * 12.0f)));
        }
    }
    /* Twin Light Cycles streaking across just beneath the horizon from frame 45! */
    if (tf > 45u) {
        int32_t t = (int32_t)(tf - 45u);
        int32_t cx = -10 + (t * 4) % 340;
        int32_t ct = cx - 90;
        if (ct < 0) ct = 0;
        if (cx > 0 && ct < 240) {
            int32_t cw = (cx < 240 ? cx : 240) - ct;
            if (cw > 0) {
                cv_rect(ct, 9, cw, 5, K_CYAN_BLOOM);
                cv_rect(ct, 10, cw, 3, K_CYAN_HALO);
                cv_rect(ct, 11, cw, 1, K_CYAN);
            }
            if (cx >= 2 && cx < 238) {
                cv_rect(cx - 2, 9, 5, 5, K_CYAN);
                cv_rect(cx - 1, 10, 3, 3, K_CYAN_HOT);
            }
        }
        int32_t ox = 250 - (t * 4) % 340;
        int32_t ot = ox + 90;
        if (ot > 240) ot = 240;
        if (ox < 240 && ot > 0) {
            int32_t ox0 = ox > 0 ? ox : 0;
            int32_t ow = ot - ox0;
            if (ow > 0) {
                cv_rect(ox0, 19, ow, 5, K_CLU_BLOOM);
                cv_rect(ox0, 20, ow, 3, K_CLU_HALO);
                cv_rect(ox0, 21, ow, 1, K_CLU);
            }
            if (ox > 2 && ox < 238) {
                cv_rect(ox - 2, 19, 5, 5, K_CLU);
                cv_rect(ox - 1, 20, 3, 3, K_CLU_HOT);
            }
        }
    }
    /* Glowing creator signature REX centered on the Grid floor (y = 28..86) */
    if (tf > 48u) {
        int a = (int)fm_minf((float)(tf - 48u) * 0.65f, 16.0f);
        if (tf > 80u) {
            int p = 14 + (int)(2.0f * fm_sinf((float)tf * 0.12f));
            if (p < a) a = p;
        }
        draw_rex_sig((240 - REX_SIG_W) / 2, 28, a);
    }
    /* Crisp neon subtitle at bottom edge */
    if (tf > 40u) {
        int a = (int)fm_minf((float)(tf - 40u) * 0.6f, 16.0f);
        text_c(120, 89, &FONT_XS, "LEGACY SYNTHESIS  //  FM-1", mix16(K_BG, K_CYAN, a));
    }
    if (tf < 24u) {
        for (i = 1; i < 104; i += (tf < 12u ? 2 : 4))
            cv_rect(0, i, 240, 1, K_BG);
    }
    cv_blit(0, 136);
}

/* ----------------------------------------------------- knob helpers --- */
static int knob_get(int k)
{
    if (k < P_NPARAMS) return proj.par[k];
    if (k == K_LEDS) return proj.leds;
    if (k == K_CPU) return (int)plat_cpu_pct();
    return 0;
}

static void knob_range(int k, int *lo, int *hi)
{
    if (k < P_NPARAMS) {
        *lo = en_param_info(k)->lo;
        *hi = en_param_info(k)->hi;
    } else {
        *lo = 0;
        *hi = k == K_LEDS ? 2 : k == K_CPU ? 100 : 0;
    }
}

static void knob_text(int k, char *b)
{
    int v = knob_get(k);
    if (k < P_NPARAMS) {
        en_param_text(k, v, b);
    } else if (k == K_LEDS) {
        const char *n = v == 2 ? "KEYS" : v ? "TRON" : "OFF";
        while ((*b++ = *n++))
            ;
    } else if (k == K_CPU) {
        itoa_u((uint32_t)v, b);
        while (*b) b++;
        *b++ = '%';
        *b = 0;
    } else {
        b[0] = 0;
    }
}

/* -------------------------------------------------- MIDI TX helpers --- */
static void midi_tx_cc(uint32_t cc, uint32_t val)
{
    if (!proj.par[P_MIDI] || ui.midi_rx) return;
    en_midi_out(0xB0u, cc & 0x7Fu, val & 0x7Fu);
}

static void midi_tx_pc(uint32_t sc)
{
    if (!proj.par[P_MIDI] || ui.midi_rx) return;
    en_midi_out(0xC0u, sc & 0x7Fu, 0u);
    en_midi_out(0xB0u, (uint32_t)EN_CC_SCENE, sc & 0x7Fu);
}

static void midi_tx_note(int note, int on)
{
    if (!proj.par[P_MIDI] || ui.midi_rx) return;
    if (note < 0 || note > 127) return;
    en_midi_out(on ? 0x90u : 0x80u, (uint32_t)note, on ? 110u : 0u);
}

static void bike_push(bike_t *b, int16_t x, int16_t y);
static void bike_steer_y(bike_t *b, int16_t target_y)
{
    b->dx = 0;
    b->dy = (target_y < b->y) ? -GRID_STEP : GRID_STEP;
    bike_push(b, b->x, b->y);
    b->cooldown = 2;
    b->glow = 16;
}

static void bike_turn_dir(bike_t *b, int dir)
{
    int8_t ndx = dir > 0 ? (int8_t)(-b->dy) : b->dy;
    int8_t ndy = dir > 0 ? b->dx : (int8_t)(-b->dx);
    if (ndx == 0 && ndy == 0) { ndx = GRID_STEP; ndy = 0; }
    if ((b->x + ndx <= ARENA_X0) || (b->x + ndx >= ARENA_X1)) ndx = (int8_t)(-ndx);
    if ((b->y + ndy <= ARENA_Y0) || (b->y + ndy >= ARENA_Y1)) ndy = (int8_t)(-ndy);
    b->dx = ndx;
    b->dy = ndy;
    bike_push(b, b->x, b->y);
    b->cooldown = 2;
    b->glow = 16;
}

static void knob_set(int k, int v)
{
    int lo, hi, old_v, dir;
    if (k == K_CPU || k == K_NONE) return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    old_v = knob_get(k);
    if (v == old_v) return;
    dir = (v > old_v) ? 1 : -1;
    if (k < P_NPARAMS) {
        int cc;
        proj.par[k] = (int16_t)v;
        if (k == P_SCALE)
            proj.pool = EN_SCALE_POOL[(unsigned)v < EN_NSCALES ? v : 0];
        en_set(k, v);
        cc = en_param_cc(k);
        if (cc >= 0) midi_tx_cc((uint32_t)cc, (uint32_t)en_param_to_cc(k, v));
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    }
    ui.knob_ripple = 16;
    ui.shock_ttl = 14;
    ui.shock_dir = (int8_t)dir;
    ui.turbo_ttl = 12;
    if (k == P_CUTOFF || k == P_PULSE || k == P_REVERB || k == P_DETUNE) {
        ui.fx_param = (int8_t)k;
        ui.fx_val = (uint8_t)v;
        ui.fx_ttl = 30;
        ui.fx_dir = (int8_t)dir;
    }
    bike_turn_dir(&ui.bike[1], dir);
    mark_dirty();
}

static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role];
    uint32_t a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a) return s;
    if (a > 1) dt /= a;
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 16 || ui.enc_run[role] < 4u) return s;
    m = dt < 12u ? 6u : dt < 25u ? 4u : dt < 45u ? 2u : 1u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE || k == K_CPU) return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* ----------------------------------------------------- Light Cycles AI --- */
static void spawn_burst(int16_t x, int16_t y, uint8_t clu_bias)
{
    static const float VX[8] = {2.4f, 1.7f, 0.0f, -1.7f, -2.4f, -1.7f, 0.0f, 1.7f};
    static const float VY[8] = {0.0f, 1.7f, 2.2f, 1.7f, 0.0f, -1.7f, -2.2f, -1.7f};
    int i;
    ui.spark_x = x;
    ui.spark_y = y;
    ui.spark_ttl = 14;
    for (i = 0; i < NSHARDS; i++) {
        ui.shard[i].x = (float)x;
        ui.shard[i].y = (float)y;
        ui.shard[i].vx = VX[i] * (0.8f + (float)(ui_rand() & 7u) * 0.08f);
        ui.shard[i].vy = VY[i] * (0.8f + (float)(ui_rand() & 7u) * 0.08f);
        ui.shard[i].ttl = (uint8_t)(10 + (ui_rand() & 7u));
        ui.shard[i].is_clu = (uint8_t)(clu_bias ? ((i & 1) == 0) : ((i & 1) != 0));
    }
}

static void bike_push(bike_t *b, int16_t x, int16_t y)
{
    int i;
    if (b->tn < TRAIL_MAX) {
        b->tx[b->tn] = x;
        b->ty[b->tn] = y;
        b->tn++;
    } else {
        for (i = 0; i < TRAIL_MAX - 1; i++) {
            b->tx[i] = b->tx[i + 1];
            b->ty[i] = b->ty[i + 1];
        }
        b->tx[TRAIL_MAX - 1] = x;
        b->ty[TRAIL_MAX - 1] = y;
    }
}

static void bike_init(bike_t *b, int16_t x, int16_t y, int8_t dx, int8_t dy)
{
    b->x = x; b->y = y;
    b->dx = dx; b->dy = dy;
    b->tn = 0; b->glow = 14; b->cooldown = 0;
    bike_push(b, x, y);
}

static void bike_turn90(bike_t *b)
{
    if (b->dx != 0) {
        int room_up = b->y - ARENA_Y0;
        int room_dn = ARENA_Y1 - b->y;
        int pick_up = (room_up > room_dn + 14) ? 1 : (room_dn > room_up + 14) ? 0 : (int)(ui_rand() & 1u);
        b->dx = 0;
        b->dy = pick_up ? -GRID_STEP : GRID_STEP;
    } else {
        int room_l = b->x - ARENA_X0;
        int room_r = ARENA_X1 - b->x;
        int pick_l = (room_l > room_r + 24) ? 1 : (room_r > room_l + 24) ? 0 : (int)(ui_rand() & 1u);
        b->dx = pick_l ? -GRID_STEP : GRID_STEP;
        b->dy = 0;
    }
    bike_push(b, b->x, b->y);
    b->cooldown = 3;
}

static void bikes_step(void)
{
    uint32_t pc = en_pulse_cnt, bc = en_bass_cnt, sc = en_spark_cnt, kc = en_key_cnt;
    int pulse_evt = (pc != ui.last_pulse_cnt);
    int bass_evt  = (bc != ui.last_bass_cnt);
    int spark_evt = (sc != ui.last_spark_cnt);
    int key_evt   = (kc != ui.last_key_cnt);
    ui.last_pulse_cnt = pc;
    ui.last_bass_cnt = bc;
    ui.last_spark_cnt = sc;
    ui.last_key_cnt = kc;

    if (key_evt) {
        int kn = (int)en_last_key;
        if (kn < 36) kn = 36;
        if (kn > 84) kn = 84;
        int16_t target_y = (int16_t)(ARENA_Y1 - 6 - ((kn - 36) * (ARENA_Y1 - ARENA_Y0 - 12)) / 48);
        bike_steer_y(&ui.bike[0], target_y);
        ui.turbo_ttl = 16;
        if (ui.spark_ttl == 0) spawn_burst(ui.bike[0].x, ui.bike[0].y, 0);
    } else if (pulse_evt) {
        ui.bike[0].glow = 16;
        if (ui.bike[0].cooldown == 0) bike_turn90(&ui.bike[0]);
    }
    if (bass_evt || ui.knob_ripple == 16) {
        ui.bike[1].glow = 16;
        if (ui.bike[1].cooldown == 0) bike_turn90(&ui.bike[1]);
    }
    /* Twinkling Data Spark stars in the upper cyber sky */
    if (spark_evt) {
        int idx = (int)(ui_rand() % 6u);
        ui.sky_star_x[idx] = (uint8_t)(16 + (ui_rand() % 208u));
        ui.sky_star_y[idx] = (uint8_t)(12 + (ui_rand() % 26u));
        ui.sky_star_ttl[idx] = 24;
    }

    int steps = 0;
    if (en_frozen) {
        steps = ((ui.frame & 3u) == 0u) ? 1 : 0;
    } else if (en_out_peak > 0.32f || en_bass_level > 0.50f || ui.turbo_ttl > 6u ||
               (en_playing && proj.par[P_DRIVE] > 65)) {
        steps = 2;
    } else if (en_playing || en_out_peak > 0.08f || ui.turbo_ttl > 0u) {
        steps = 1;
    } else {
        steps = ((ui.frame & 1u) == 0u) ? 1 : 0;
    }

    int bi, st;
    for (bi = 0; bi < 2; bi++) {
        bike_t *b = &ui.bike[bi];
        if (b->cooldown > 0) b->cooldown--;
        if (b->glow > 6) b->glow--;
        for (st = 0; st < steps; st++) {
            int16_t nx = (int16_t)(b->x + b->dx);
            int16_t ny = (int16_t)(b->y + b->dy);
            if (nx <= ARENA_X0 || nx >= ARENA_X1 || ny <= ARENA_Y0 || ny >= ARENA_Y1) {
                bike_turn90(b);
                nx = (int16_t)(b->x + b->dx);
                ny = (int16_t)(b->y + b->dy);
                if (nx < ARENA_X0) nx = ARENA_X0;
                if (nx > ARENA_X1) nx = ARENA_X1;
                if (ny < ARENA_Y0) ny = ARENA_Y0;
                if (ny > ARENA_Y1) ny = ARENA_Y1;
            }
            b->x = nx; b->y = ny;
            if (b->tn > 0) {
                b->tx[b->tn - 1] = nx;
                b->ty[b->tn - 1] = ny;
            }
            if (b->cooldown == 0 && (ui_rand() & 27u) == 0u)
                bike_turn90(b);
        }
    }

    /* Near-crossing Derezzed Impact burst */
    int dx = ui.bike[0].x - ui.bike[1].x;
    int dy = ui.bike[0].y - ui.bike[1].y;
    if (dx * dx + dy * dy < 380 && ui.spark_ttl == 0)
        spawn_burst((int16_t)((ui.bike[0].x + ui.bike[1].x) / 2), (int16_t)((ui.bike[0].y + ui.bike[1].y) / 2), 1);

    if (ui.spark_ttl > 0) ui.spark_ttl--;
    if (ui.knob_ripple > 0) ui.knob_ripple--;
    if (ui.turbo_ttl > 0) ui.turbo_ttl--;
    if (ui.fx_ttl > 0) ui.fx_ttl--;
    if (ui.shock_ttl > 0) {
        ui.shock_ttl--;
        if (ui.shock_ttl == 0) ui.oct_pulse = 0;
    }
    for (bi = 0; bi < NSHARDS; bi++) {
        if (ui.shard[bi].ttl > 0) {
            ui.shard[bi].x += ui.shard[bi].vx;
            ui.shard[bi].y += ui.shard[bi].vy;
            ui.shard[bi].ttl--;
        }
    }
    for (bi = 0; bi < 6; bi++)
        if (ui.sky_star_ttl[bi] > 0) ui.sky_star_ttl[bi]--;
}

/* ----------------------------------------------------- input handling --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    midi_tx_cc(EN_CC_VIEW, (uint32_t)v);
    ui.touched = -1;
}

static void set_scene(int i)
{
    project_scene(i);
    project_apply();
    en_seed(plat_ms());
    midi_tx_pc((uint32_t)proj.scene);
    spawn_burst(120, 88, 0);
    ui.bike[0].glow = 16;
    ui.bike[1].glow = 16;
    ui.turbo_ttl = 20;
    ui.shock_ttl = 16;
    ui.shock_dir = 1;
    say("SCENE", scene_name(proj.scene));
    mark_dirty();
}

static void button(int b)
{
    int v;
    for (v = 0; v < NVIEWS; v++)
        if (VIEW_BTN[v] == b) { set_view(v); return; }
    switch (b) {
    case B_PLAY: {
        int next = !en_playing;
        if (next) {
            en_seed(plat_ms());
            ui.turbo_ttl = 24;
            ui.shock_ttl = 14;
            ui.shock_dir = 1;
            spawn_burst(120, 92, 0);
            say("LIGHT PULSE", "ACTIVE");
        } else {
            say("GRID", "STANDBY");
        }
        en_play(next);
        midi_tx_cc(EN_CC_PLAY, next ? 127u : 0u);
        break;
    }
    case B_REC: {
        int next = !en_frozen;
        say("FREEZE", next ? "ENGAGED" : "OFF");
        en_freeze(next);
        midi_tx_cc(EN_CC_FREEZE, next ? 127u : 0u);
        ui.shock_ttl = 18;
        ui.shock_dir = -1;
        spawn_burst(120, 84, 1);
        ui.bike[1].glow = 16;
        break;
    }
    case B_SEL:
        knob_set(P_CHORDMODE, !proj.par[P_CHORDMODE]);
        ui.bike[0].glow = 16;
        ui.bike[1].glow = 16;
        ui.shock_ttl = 10;
        say("KEYS", proj.par[P_CHORDMODE] ? "SMART CHORD" : "POLY");
        break;
    case B_EDIT:
        en_next();
        midi_tx_cc(EN_CC_NEXT, 127u);
        bike_turn90(&ui.bike[0]);
        bike_turn90(&ui.bike[1]);
        ui.turbo_ttl = 18;
        ui.shock_ttl = 12;
        ui.shock_dir = 1;
        spawn_burst(ui.bike[0].x, ui.bike[0].y, 0);
        ui.bike[0].glow = 16;
        ui.bike[1].glow = 16;
        say("NEXT CHORD", scene_name(proj.scene));
        break;
    case B_OCTDN:
    case B_OCTUP:
        knob_set(P_OCT, proj.par[P_OCT] + (b == B_OCTUP ? 1 : -1));
        ui.oct_pulse = (uint8_t)(b == B_OCTUP ? 1 : 2);
        ui.shock_ttl = 12;
        ui.shock_dir = (int8_t)(b == B_OCTUP ? 1 : -1);
        bike_steer_y(&ui.bike[0], (int16_t)(b == B_OCTUP ? ARENA_Y0 + 8 : ARENA_Y1 - 8));
        {
            char t[10];
            en_param_text(P_OCT, proj.par[P_OCT], t);
            say("OCTAVE", t);
        }
        break;
    case B_SAVE:
        if (project_save() == 0) {
            ui.dirty = 0;
            say("SAVED", scene_name(proj.scene));
        } else {
            say("NOT SAVED", "FLASH ERROR");
        }
        break;
    default:
        break;
    }
}

static void skip_splash(void)
{
    if (!ui.splash_done) {
        ui.splash_done = 1;
        ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;
        lcd_fill(0, 0, 240, 240, K_BG);
        en_boot_fx(0);
    }
}

static void midi_in(void)
{
    uint32_t pkt;
    ui.midi_rx = 1;
    while (plat_midi_in(&pkt, 0)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu;
        uint32_t d2 = (pkt >> 24) & 0x7Fu;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu) {
            if (st == 0xFAu || st == 0xFBu) skip_splash();
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        } else if ((st & 0xF0u) == 0x90u) {
            if ((st & 0x0Fu) == 15u) continue; /* ignore Ch 16 arp out */
            if (d2 > 0u) {
                skip_splash();
                en_note_on((int)d1, (int)d2);
            } else {
                en_note_off((int)d1);
            }
        } else if ((st & 0xF0u) == 0x80u) {
            if ((st & 0x0Fu) == 15u) continue; /* ignore Ch 16 arp out */
            en_note_off((int)d1);
        } else if ((st & 0xF0u) == 0xB0u) {
            if (d1 == 64u) {
                en_sustain(d2 >= 64u);
            } else if (d1 == 120u || d1 == 123u) {
                en_sustain(0);
                en_play(0);
                en_panic();
            } else if (d1 == EN_CC_PLAY) {
                int on = d2 >= 64u;
                skip_splash();
                if (on) en_seed(plat_ms());
                en_play(on);
                say(on ? "LIGHT PULSE" : "GRID", on ? "ACTIVE" : "STANDBY");
            } else if (d1 == EN_CC_FREEZE) {
                int on = d2 >= 64u;
                skip_splash();
                en_freeze(on);
                say("FREEZE", on ? "ENGAGED" : "OFF");
            } else if (d1 == EN_CC_NEXT) {
                if (d2 >= 64u) {
                    skip_splash();
                    en_next();
                    spawn_burst(ui.bike[0].x, ui.bike[0].y, 0);
                    say("NEXT CHORD", scene_name(proj.scene));
                }
            } else if (d1 == EN_CC_VIEW) {
                if (d2 < NVIEWS) {
                    skip_splash();
                    set_view((int)d2);
                }
            } else if (d1 == EN_CC_SCENE) {
                if (d2 < NSCENES) {
                    skip_splash();
                    set_scene((int)d2);
                }
            } else {
                int p = en_cc_to_param((int)d1);
                if (p >= 0 && p < P_NPARAMS) {
                    int ki;
                    skip_splash();
                    knob_set(p, en_param_from_cc(p, (int)d2));
                    ui.act_t = ui.turn_t = plat_ms();
                    for (ki = 0; ki < 4; ki++) {
                        if (VIEW_KNOB[ui.view][ki] == p) {
                            ui.touched = (int8_t)ki;
                            ui.touch_until = plat_ms() + 1200u;
                        }
                    }
                }
            }
        } else if ((st & 0xF0u) == 0xC0u) {
            skip_splash();
            set_scene((int)(d1 % NSCENES));
        }
    }
    ui.midi_rx = 0;
}

#define RESET_HOLD 1500u
static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    ch = btn ^ ui.btn;
    ui.btn = btn;
    /* Any physical button or key skips the boot splash immediately */
    if (!ui.splash_done && (btn || keys))
        skip_splash();
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m)) continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SAVE) ui.reset_done = 0;
            if (i == B_PLAY || i == B_REC || i == B_EDIT)
                button((int)i);
        } else if (!(ui.btn_used & m) && i != B_PLAY && i != B_REC && i != B_EDIT) {
            button((int)i);
        }
    }

    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++) {
        if (!(ch >> i & 1u)) continue;
        if (keys >> i & 1u) {
            int note = 53 + (int)i + proj.par[P_OCT] * 12;
            if (note < 0) note = 0;
            if (note > 127) note = 127;
            if (ui.key_note[i] >= 0) {
                en_note_off((int)ui.key_note[i]);
                midi_tx_note((int)ui.key_note[i], 0);
            }
            ui.key_note[i] = (int8_t)note;
            en_note_on(note, 110);
            midi_tx_note(note, 1);
        } else {
            int note = ui.key_note[i] >= 0 ? (int)ui.key_note[i] : (53 + (int)i + proj.par[P_OCT] * 12);
            ui.key_note[i] = -1;
            en_note_off(note);
            midi_tx_note(note, 0);
        }
    }

    if (btn || keys || ch) ui.act_t = plat_ms();
    midi_in();

    if ((e = plat_enc(EN_SELECT)) != 0) {
        skip_splash();
        if (btn >> B_HOME & 1u) {
            turn(EN_SELECT, P_TEMPO, e);
            ui.btn_used |= 1u << B_HOME;
            char t[8];
            itoa_u((uint32_t)proj.par[P_TEMPO], t);
            say("TEMPO", t);
        } else {
            int v = (int)ui.view + (e > 0 ? 1 : -1);
            if (v >= 0 && v < NVIEWS) set_view(v);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        skip_splash();
        if (ui.view == V_SEQ) {
            int sc = (proj.par[P_SCALE] + (e > 0 ? 1 : -1) + EN_NSCALES) % EN_NSCALES;
            knob_set(P_SCALE, sc);
            say("SCALE", EN_SCALE_NAME[sc]);
        } else {
            int pt = (proj.par[P_ARPPAT] + (e > 0 ? 1 : -1) + EN_NARPPAT) % EN_NARPPAT;
            knob_set(P_ARPPAT, pt);
            say("PULSE", EN_ARPPAT_NAME[pt]);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        skip_splash();
        set_scene(proj.scene + (e > 0 ? 1 : -1));
        ui.turn_t = plat_ms();
    }
    if ((btn >> B_SAVE & 1u) && !ui.reset_done && plat_ms() - ui.down_t[B_SAVE] > RESET_HOLD) {
        ui.reset_done = 1;
        ui.btn_used |= 1u << B_SAVE;
        project_scene_reset();
        project_apply();
        midi_tx_pc((uint32_t)proj.scene);
        say("RESET", scene_name(proj.scene));
        mark_dirty();
    }
    for (i = 0; i < 4; i++) {
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            skip_splash();
            turn(EN_K1 + (int)i, VIEW_KNOB[ui.view][i], e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    }
}

/* ------------------------------------------------------ screen: header --- */
static void draw_batt(int32_t x, int b)
{
    uint16_t c = b <= 1 ? K_CLU : K_CYAN;
    int i;
    cv_box(x, 9, 17, 10, c);
    cv_rect(x + 17, 12, 2, 4, c);
    if (b == 4) {
        cv_rect(x + 7, 11, 3, 2, K_CYAN_HOT);
        cv_rect(x + 6, 13, 5, 2, K_CYAN);
        cv_rect(x + 7, 15, 3, 2, K_CYAN_HOT);
        return;
    }
    for (i = 0; i < b && i < 3; i++)
        cv_rect(x + 2 + i * 5, 11, 4, 6, b <= 1 ? K_CLU : K_CYAN);
}

static void draw_header(void)
{
    char t[28];
    int msg = plat_ms() < ui.msg_until;
    int b = plat_battery();
    int frz = en_frozen;
    int th = en_scene_theme(proj.scene);
    uint32_t beat = (en_bars / 4u) & 1u;
    uint32_t h = hash(hash(2166136261u, proj.scene | ((uint32_t)en_playing << 5) | ((uint32_t)frz << 6) |
                                        ((uint32_t)ui.dirty << 7) | ((uint32_t)msg << 8) | ((uint32_t)en_ext << 9) |
                                        ((uint32_t)th << 10)),
                      (uint32_t)proj.par[P_TEMPO] | (beat << 10) | ((uint32_t)(b + 1) << 12));
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    if (h == ui.sig[0]) return;
    ui.sig[0] = h;

    theme_pal_t pal = get_pal(th);
    uint16_t p_bg    = pal.pnl;
    uint16_t p_acc   = frz ? K_CLU : pal.pri;
    uint16_t p_hot   = frz ? K_CLU_HOT : pal.hot;
    uint16_t p_halo  = frz ? K_CLU_BLOOM : pal.bloom;
    uint16_t p_grid  = pal.grid;
    uint16_t p_ghi   = pal.ghi;
    uint16_t p_dim   = pal.dim;
    uint16_t p_sec   = pal.sec;

    cv_begin(240, HDR_H, K_BG);
    /* Glowing twin-row neon bottom scanline */
    cv_rect(0, HDR_H - 2, 240, 1, p_halo);
    cv_rect(0, HDR_H - 1, 240, 1, p_acc);

    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], p_acc);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], p_sec);
    } else {
        int sc1 = (int)proj.scene + 1;
        t[0] = (char)('0' + sc1 / 10);
        t[1] = (char)('0' + sc1 % 10);
        t[2] = ' ';
        {
            const char *sn = scene_name(proj.scene);
            int k = 0;
            while (sn[k] && k < 14) { t[3 + k] = sn[k]; k++; }
            t[3 + k] = 0;
        }
        int32_t pw = text_w(&FONT_B, t) + 14;
        if (pw > 148) pw = 148;
        cv_chamfer(4, 3, pw, 20, 4, p_bg, p_acc);
        cv_text(11, 5, &FONT_B, t, p_hot);

        int32_t x = 234;
        if (b >= 0) { x -= 19; draw_batt(x, b); x -= 5; }
        if (ui.dirty) { cv_rect(x - 4, 12, 4, 4, p_sec); x -= 8; }
        if (en_ext) { t[0] = 'E'; t[1] = 'X'; t[2] = 'T'; t[3] = 0; }
        else itoa_u((uint32_t)proj.par[P_TEMPO], t);
        x -= text_w(&FONT_S, t);
        cv_text(x, 6, &FONT_S, t, en_playing ? K_TEXT : p_dim);
        x -= 13;
        uint16_t dc = frz ? K_CLU : (en_playing ? (beat ? p_acc : p_ghi) : p_grid);
        cv_rect(x + 3, 9, 2, 10, dc);
        cv_rect(x + 1, 11, 6, 6, dc);
        if (en_playing && beat)
            cv_rect(x + 3, 13, 2, 2, p_hot);
    }
    cv_blit(0, 0);
}

/* ------------------------------------------- screen: HOME (THE GRID) --- */
static void draw_bike_trail(const bike_t *b, uint16_t bloom, uint16_t halo, uint16_t core, uint16_t tip)
{
    int i;
    if (b->tn < 1) return;
    for (i = 0; i < (int)b->tn - 1; i++) {
        int age = (i * 16) / (b->tn > 1 ? b->tn - 1 : 1);
        uint16_t bc = mix16(K_BG, bloom, 3 + (age * 13) / 16);
        uint16_t hc = mix16(bloom, halo, 4 + (age * 12) / 16);
        uint16_t cc = mix16(halo, core, 5 + (age * 11) / 16);
        int32_t x0 = b->tx[i], y0 = b->ty[i];
        int32_t x1 = b->tx[i + 1], y1 = b->ty[i + 1];
        if (x0 == x1) {
            int32_t ya = y0 < y1 ? y0 : y1;
            int32_t h = (y0 < y1 ? y1 - y0 : y0 - y1) + 1;
            cv_rect(x0 - 2, ya, 5, h, bc);
            cv_rect(x0 - 1, ya, 3, h, hc);
            cv_rect(x0, ya, 1, h, cc);
        } else if (y0 == y1) {
            int32_t xa = x0 < x1 ? x0 : x1;
            int32_t w = (x0 < x1 ? x1 - x0 : x0 - x1) + 1;
            cv_rect(xa, y0 - 2, w, 5, bc);
            cv_rect(xa, y0 - 1, w, 3, hc);
            cv_rect(xa, y0, w, 1, cc);
        } else {
            cv_line(x0, y0, x1, y1, cc);
        }
        /* Glowing 90-degree corner node spark */
        if (i > 0 && age > 6) {
            cv_rect(x0 - 1, y0 - 1, 3, 3, cc);
            cv_pset(x0, y0, tip);
        }
    }
    /* Blazing Light Cycle head + directional headlight flare cross */
    int32_t hx = b->x, hy = b->y;
    cv_rect(hx - 3, hy - 3, 7, 7, bloom);
    cv_rect(hx - 2, hy - 2, 5, 5, halo);
    cv_rect(hx - 1, hy - 1, 3, 3, b->glow > 10 ? tip : core);
    cv_pset(hx, hy, K_TEXT);
    cv_rect(hx - 4, hy, 9, 1, halo);
    cv_rect(hx, hy - 4, 1, 9, halo);
    cv_pset(hx + (b->dx > 0 ? 3 : b->dx < 0 ? -3 : 0), hy + (b->dy > 0 ? 3 : b->dy < 0 ? -3 : 0), tip);
}

static void draw_knob_fx_arena(int th, int frz, const theme_pal_t *p)
{
    int i;
    int ttl = (int)ui.fx_ttl;
    if (ttl <= 0 || ui.fx_param < 0) return;
    int a = ttl > 10 ? 16 : (ttl * 16) / 10;
    int v = (int)ui.fx_val;
    int kp = (int)ui.fx_param;
    uint16_t pri = mix16(K_BG, frz ? K_CLU : p->pri, a);
    uint16_t hot = mix16(K_BG, frz ? K_CLU_HOT : p->hot, a);
    uint16_t hlo = mix16(K_BG, frz ? K_CLU_HALO : p->halo, a);
    uint16_t sec = mix16(K_BG, p->sec, a);
    uint16_t mcp = mix16(K_BG, p->mcp, a);
    float ph = (float)ui.frame * (0.09f + (float)v * 0.0022f);

    if (kp == P_CUTOFF) {
        if (th == 1) {
            /* ARES: V-shaped laser scanner blades opening with cutoff */
            int32_t spread = 8 + (v * 94) / 100;
            cv_line(120, 0, 120 - spread, 46, hlo);
            cv_line(120, 0, 120 + spread, 46, hlo);
            cv_line(120, 1, 120 - spread, 46, pri);
            cv_line(120, 1, 120 + spread, 46, pri);
            cv_line(120 - spread, 46, 120 + spread, 46, hot);
        } else if (th == 2) {
            /* 1982: Segmented MCP cone opening on the horizon */
            int32_t cw = 12 + (v * 48) / 100;
            for (i = 0; i < 6; i++) {
                int32_t y = 8 + i * 6;
                int32_t rw = cw - (i * cw) / 10;
                cv_rect(120 - rw, y, rw * 2, 3, (i & 1) ? pri : mcp);
            }
            cv_rect(120 - cw / 3, 20, (cw * 2) / 3, 4, hot);
        } else {
            /* LEGACY: Grid portal gates opening symmetrically */
            int32_t gap = 6 + (v * 82) / 100;
            cv_rect(120 - gap, 6, 4, 40, hlo);
            cv_rect(120 + gap - 4, 6, 4, 40, hlo);
            cv_rect(120 - gap + 1, 6, 2, 40, pri);
            cv_rect(120 + gap - 3, 6, 2, 40, pri);
            cv_rect(120 - gap / 2, 44, gap, 2, hot);
        }
    } else if (kp == P_PULSE) {
        int32_t cx = 120, cy = 88;
        if (th == 1) {
            /* ARES: Rotating triangular laser disc */
            int32_t r = 12 + (v * 22) / 100;
            int32_t px[3], py[3], ix[3], iy[3];
            for (i = 0; i < 3; i++) {
                float ang = ph + (float)i * (FM_TWO_PI / 3.0f);
                px[i] = cx + (int32_t)(fm_sinf(ang) * (float)r);
                py[i] = cy - (int32_t)(fm_cosf(ang) * (float)r);
                ix[i] = cx + (int32_t)(fm_sinf(ang + 0.5f) * (float)(r / 2));
                iy[i] = cy - (int32_t)(fm_cosf(ang + 0.5f) * (float)(r / 2));
            }
            for (i = 0; i < 3; i++) {
                cv_line(px[i], py[i], px[(i + 1) % 3], py[(i + 1) % 3], pri);
                cv_line(ix[i], iy[i], ix[(i + 1) % 3], iy[(i + 1) % 3], sec);
            }
        } else if (th == 2) {
            /* 1982: Blue ring + Bit YES/NO flashing octahedron */
            int32_t r = 10 + (v * 18) / 100;
            int yes = ((ui.frame / 6u) & 1u) != 0u;
            uint16_t bc = yes ? sec : mcp;
            for (i = 0; i < 8; i++) {
                float a0 = ph + (float)i * (FM_TWO_PI / 8.0f);
                float a1 = a0 + (FM_TWO_PI / 8.0f) * 0.72f;
                cv_line(cx + (int32_t)(fm_sinf(a0) * (float)r), cy - (int32_t)(fm_cosf(a0) * (float)r),
                        cx + (int32_t)(fm_sinf(a1) * (float)r), cy - (int32_t)(fm_cosf(a1) * (float)r), pri);
            }
            int32_t br = yes ? (r / 2 + 3) : (r / 2 - 1);
            cv_line(cx, cy - br, cx + br, cy, bc);
            cv_line(cx + br, cy, cx, cy + br, bc);
            cv_line(cx, cy + br, cx - br, cy, bc);
            cv_line(cx - br, cy, cx, cy - br, bc);
            cv_disc(cx, cy, 2, hot);
        } else {
            /* LEGACY: Dual-ring Identity Disc */
            int32_t r = 12 + (v * 22) / 100;
            for (i = 0; i < 16; i++) {
                if ((i & 3) == 0) continue;
                float a0 = ph + (float)i * (FM_TWO_PI / 16.0f);
                float a1 = a0 + (FM_TWO_PI / 16.0f) * 0.85f;
                cv_line(cx + (int32_t)(fm_sinf(a0) * (float)r), cy - (int32_t)(fm_cosf(a0) * (float)r),
                        cx + (int32_t)(fm_sinf(a1) * (float)r), cy - (int32_t)(fm_cosf(a1) * (float)r), pri);
                cv_line(cx + (int32_t)(fm_sinf(a0) * (float)(r - 4)), cy - (int32_t)(fm_cosf(a0) * (float)(r - 4)),
                        cx + (int32_t)(fm_sinf(a1) * (float)(r - 4)), cy - (int32_t)(fm_cosf(a1) * (float)(r - 4)), hot);
            }
        }
    } else if (kp == P_REVERB) {
        if (th == 1) {
            /* ARES: Expanding monolithic rectangular tunnel */
            for (i = 0; i < 4; i++) {
                int32_t hw = 14 + i * (6 + v / 7);
                int32_t hh = 8 + i * (4 + v / 14);
                cv_box(120 - hw, 62 - hh, hw * 2, hh * 2, (i & 1) ? sec : pri);
            }
        } else if (th == 2) {
            /* 1982: Classic Recognizer hovering above horizon + stepped echo ripples */
            int32_t ry = 18 - (v * 8) / 100;
            cv_box(100, ry, 40, 8, pri);
            cv_rect(112, ry + 3, 16, 2, mcp);
            cv_box(102, ry + 8, 8, 16, pri);
            cv_box(130, ry + 8, 8, 16, pri);
            for (i = 0; i < 3; i++) {
                int32_t ew = 26 + i * (14 + v / 5);
                int32_t ey = 56 + i * 16;
                cv_rect(120 - ew, ey, ew * 2, 1, (i == 0) ? hot : pri);
            }
        } else {
            /* LEGACY: Concentric Cathedral arches rising above horizon */
            for (i = 0; i < 4; i++) {
                int32_t hw = 18 + i * (8 + v / 5);
                int32_t ah = 12 + i * (5 + v / 12);
                int32_t top = 46 - ah;
                if (top < 2) top = 2;
                cv_line(120 - hw, 46, 120 - hw + 6, top, (i == 0) ? hot : pri);
                cv_line(120 - hw + 6, top, 120 + hw - 6, top, (i == 0) ? hot : pri);
                cv_line(120 + hw - 6, top, 120 + hw, 46, (i == 0) ? hot : pri);
            }
        }
    } else if (kp == P_DETUNE) {
        int32_t dx = 8 + (v * 88) / 100;
        if (th == 1) {
            /* ARES: Digital horizontal fracture / glitch bands */
            for (i = 0; i < 6; i++) {
                int32_t y = 38 + i * 14;
                int32_t sh = ((i & 1) ? dx : -dx) / 2;
                cv_rect(120 + sh - 36, y, 72, 2, (i & 1) ? sec : pri);
                cv_rect(120 - sh - 24, y + 3, 48, 1, hot);
            }
        } else if (th == 2) {
            /* 1982: Twin stepped CRT rails opening left/right */
            cv_line(120 - dx, 54, 120 - dx, 128, pri);
            cv_line(120 - dx, 84, 120 - dx + 10, 84, hot);
            cv_line(120 + dx, 54, 120 + dx, 128, sec);
            cv_line(120 + dx, 96, 120 + dx - 10, 96, hot);
            cv_rect(120 - dx - 2, 82, 5, 5, pri);
            cv_rect(120 + dx - 2, 94, 5, 5, sec);
        } else {
            /* LEGACY: Symmetric cyan & amber holographic stereo chevrons */
            cv_line(120 - dx, 56, 120 - dx - 10, 90, pri);
            cv_line(120 - dx - 10, 90, 120 - dx, 124, pri);
            cv_line(120 + dx, 56, 120 + dx + 10, 90, sec);
            cv_line(120 + dx + 10, 90, 120 + dx, 124, sec);
        }
    }

    /* Compact active knob badge at top-center */
    {
        const char *kn = kp == P_CUTOFF ? "CUTOFF" : kp == P_PULSE ? "PULSE" : kp == P_REVERB ? "SPACE" : "DETUNE";
        char lbl[20];
        int k = 0;
        while (kn[k]) { lbl[k] = kn[k]; k++; }
        lbl[k++] = ' ';
        itoa_u((uint32_t)v, lbl + k);
        int32_t lw = text_w(&FONT_XS, lbl) + 10;
        cv_chamfer(120 - lw / 2, 3, lw, 15, 3, p->pnl, frz ? K_CLU : p->pri);
        text_c(120, 5, &FONT_XS, lbl, hot);
    }
}

static void draw_grid_arena(void)
{
    int i;
    int frz = en_frozen;
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_sky_t = pal.sky_t;
    uint16_t c_sky_m = pal.sky_m;
    uint16_t c_sky_h = pal.sky_h;
    uint16_t c_pnl   = pal.pnl;
    uint16_t c_gdim  = pal.gdim;
    uint16_t c_grid  = pal.grid;
    uint16_t c_ghi   = pal.ghi;
    uint16_t c_bloom = pal.bloom;
    uint16_t c_halo  = pal.halo;
    uint16_t c_pri   = pal.pri;
    uint16_t c_hot   = pal.hot;
    uint16_t c_sblm  = pal.sblm;
    uint16_t c_shlo  = pal.shlo;
    uint16_t c_sec   = pal.sec;
    uint16_t c_shot  = pal.shot;
    uint16_t c_dim   = pal.dim;

    int gboost = (int)(en_bass_level * 10.0f + en_arp_glow * 10.0f + (float)ui.knob_ripple * 0.6f);
    if (gboost > 16) gboost = 16;
    uint16_t grid_c = frz ? mix16(c_grid, K_CLU_HALO, 9) :
                      mix16(c_grid, c_ghi, gboost);

    /* 1. Atmospheric Midnight-to-Horizon Sky Gradient (y = 0..45) */
    for (i = 0; i < 46; i += 2) {
        int t = (i * 16) / 46;
        uint16_t sc = frz ? mix16(K_BG, K_CLU_BLOOM, t) :
                            (t < 8 ? mix16(c_sky_t, c_sky_m, t * 2) : mix16(c_sky_m, c_sky_h, (t - 8) * 2));
        cv_rect(0, i, 240, 2, sc);
    }

    /* Distant TRON Portal Arch & Neon City Skyline silhouettes */
    {
        uint16_t bldg = frz ? RGB(30, 12, 0) : (th == 1 ? RGB(28, 3, 8) : (th == 2 ? RGB(6, 16, 48) : RGB(0, 22, 42)));
        uint16_t win  = frz ? K_CLU_HALO : c_ghi;
        /* Left skyline cluster */
        cv_rect(12, 26, 12, 20, bldg); cv_rect(15, 29, 2, 14, win);
        cv_rect(26, 18, 10, 28, bldg); cv_rect(30, 21, 1, 22, win);
        cv_rect(38, 30, 14, 16, bldg);
        /* Right skyline cluster */
        cv_rect(188, 28, 12, 18, bldg);
        cv_rect(202, 16, 12, 30, bldg); cv_rect(207, 19, 2, 24, win);
        cv_rect(216, 24, 14, 22, bldg); cv_rect(222, 27, 2, 16, win);
        /* Iconic Portal Beam shooting upward from vanishing center on chords/sparks/turbo */
        int beam_i = (int)(en_pad_level * 8.0f + en_spark_glow * 8.0f + (ui.turbo_ttl > 0 ? 5.0f : 0.0f) + (ui.oct_pulse > 0 ? 6.0f : 0.0f));
        if (beam_i > 16) beam_i = 16;
        if (beam_i > 2) {
            uint16_t bc1 = mix16(c_sky_m, frz ? K_CLU_HALO : c_bloom, beam_i);
            uint16_t bc2 = mix16(c_sky_h, frz ? K_CLU : c_pri, beam_i);
            cv_rect(116, 0, 9, 46, bc1);
            cv_rect(119, 0, 3, 46, bc2);
            cv_rect(120, 0, 1, 46, frz ? K_CLU_HOT : c_hot);
        }
    }

    /* Twinkling Data Spark stars in sky */
    for (i = 0; i < 6; i++) {
        if (ui.sky_star_ttl[i] > 0) {
            int sx = ui.sky_star_x[i], sy = ui.sky_star_y[i];
            uint16_t sc = mix16(c_sky_m, c_hot, (ui.sky_star_ttl[i] * 16) / 24);
            cv_pset(sx, sy, sc);
            if (ui.sky_star_ttl[i] > 12) {
                cv_pset(sx - 1, sy, c_halo); cv_pset(sx + 1, sy, c_halo);
                cv_pset(sx, sy - 1, c_halo); cv_pset(sx, sy + 1, c_halo);
            }
        }
    }

    /* 2. Glossy Floor Atmospheric Horizon Fade (y = 46..68) */
    for (i = 0; i < 22; i += 2) {
        uint16_t fc = mix16(frz ? K_CLU_BLOOM : c_bloom, K_BG, (i * 16) / 22);
        cv_rect(0, 46 + i, 240, 2, fc);
    }

    /* 3. Mirror-Reflected 12-Band Neon Horizon Spectrum (center-symmetric 24 bars!) */
    {
        uint16_t wc = frz ? K_CLU : c_pri;
        uint16_t wh = frz ? K_CLU_HOT : c_hot;
        for (i = 0; i < 12; i++) {
            float e = fm_clampf(en_spec[i] * 1.18f, 0.0f, 1.0f);
            int32_t bh = (int32_t)(e * 22.0f);
            if (bh > 22) bh = 22;
            int32_t xl = 114 - i * 9;
            int32_t xr = 122 + i * 9;
            if (bh > 0) {
                uint16_t body = mix16(c_ghi, wc, 4 + (bh * 12) / 22);
                /* Rising bars above horizon */
                cv_rect(xl, 45 - bh, 5, bh, body);
                cv_rect(xr, 45 - bh, 5, bh, body);
                /* Blazing peak cap */
                cv_rect(xl, 45 - bh, 5, 1, wh);
                cv_rect(xr, 45 - bh, 5, 1, wh);
                /* Subtle mirror reflection into Grid floor below! */
                int32_t rh = bh / 3;
                if (rh > 0) {
                    uint16_t refl = frz ? K_CLU_BLOOM : c_bloom;
                    cv_rect(xl, 47, 5, rh, refl);
                    cv_rect(xr, 47, 5, rh, refl);
                }
            }
        }
    }

    /* Blazing 3-row Neon Horizon Line (y = 45..47) */
    cv_rect(0, 45, 240, 1, frz ? K_CLU_HALO : c_halo);
    cv_rect(0, 46, 240, 1, frz ? K_CLU : c_pri);
    cv_rect(0, 47, 240, 1, frz ? K_CLU_BLOOM : c_bloom);

    /* 4. 3D Perspective Grid Floor (y = 48..143) */
    for (i = -6; i <= 6; i++) {
        int32_t x_top = 120 + i * 10;
        int32_t x_bot = 120 + i * 48;
        uint16_t lc = (i == 0) ? (frz ? K_CLU : mix16(grid_c, c_pri, 7)) : grid_c;
        cv_line(x_top, 48, x_bot, MAIN_H - 1, lc);
    }
    /* Smooth perspective horizontal lines racing forward at exact BPM */
    {
        float phase = frz ? 0.35f : en_beat_phase;
        for (i = 0; i < 8; i++) {
            float t = ((float)i + phase) * (1.0f / 8.0f);
            float z = t * t;
            int32_t y = 49 + (int32_t)(z * 94.0f);
            if (y >= 49 && y < MAIN_H) {
                uint16_t lc = mix16(c_gdim, grid_c, 4 + (int)(z * 12.0f));
                cv_rect(0, y, 240, 1, lc);
            }
        }
    }

    /* Expanding horizontal neon shockwave scanline on knobs/buttons/octaves */
    if (ui.shock_ttl > 0) {
        int32_t prog = 16 - (int32_t)ui.shock_ttl;
        int32_t sy = (ui.oct_pulse == 1) ? (MAIN_H - 1 - (prog * 92) / 16) : (48 + (prog * 92) / 16);
        if (sy >= 48 && sy < MAIN_H - 1) {
            uint16_t sw_c = (frz || (th == 0 && ui.shock_dir < 0)) ? K_CLU : (ui.shock_dir < 0 ? c_sec : c_pri);
            uint16_t sw_h = (frz || (th == 0 && ui.shock_dir < 0)) ? K_CLU_HOT : (ui.shock_dir < 0 ? c_shot : c_hot);
            cv_rect(0, sy - 1, 240, 3, sw_c);
            cv_rect(0, sy, 240, 1, sw_h);
        }
    }

    /* Subtle CRT scanlines on TRON (1982) sky */
    if (th == 2) {
        for (i = 2; i < 45; i += 3)
            cv_rect(0, i, 240, 1, K_BG);
    }

    /* 5. Dual Hyper-Luminous Reactive Light Cycles */
    draw_bike_trail(&ui.bike[1], c_sblm, c_shlo, c_sec, c_shot);
    draw_bike_trail(&ui.bike[0], c_bloom, c_halo, c_pri, c_hot);

    /* Per-knob exclusive TRON era animation (CUTOFF / PULSE / SPACE / DETUNE) */
    if (ui.fx_ttl > 0)
        draw_knob_fx_arena(th, frz, &pal);

    /* Expanding Derezzed Impact Diamond + Flying Shards */
    if (ui.spark_ttl > 0) {
        int32_t r = 16 - (int32_t)ui.spark_ttl;
        int32_t sx = ui.spark_x, sy = ui.spark_y;
        uint16_t sc = (ui.spark_ttl & 1u) ? c_sec : c_hot;
        cv_line(sx, sy - r, sx + r, sy, sc);
        cv_line(sx + r, sy, sx, sy + r, sc);
        cv_line(sx, sy + r, sx - r, sy, sc);
        cv_line(sx - r, sy, sx, sy - r, sc);
    }
    for (i = 0; i < NSHARDS; i++) {
        if (ui.shard[i].ttl > 0) {
            int32_t px = (int32_t)ui.shard[i].x, py = (int32_t)ui.shard[i].y;
            uint16_t c = ui.shard[i].is_clu ? c_shot : c_hot;
            cv_rect(px, py, 2, 2, c);
        }
    }

    /* 6. Sleek Chamfered Corner HUD Badges (Chord + Scale + FREEZE/MODE) */
    {
        char nm[16];
        chord_now(nm);
        int32_t cw = text_w(&FONT_B, nm) + 12;
        cv_chamfer(5, 3, cw, 17, 3, c_pnl, frz ? K_CLU : c_pri);
        cv_text(11, 4, &FONT_B, nm, frz ? K_CLU_HOT : K_TEXT);

        char sc[18];
        const char *rn = EN_NOTE_NAME[proj.par[P_ROOT]];
        const char *sn = EN_SCALE_NAME[proj.par[P_SCALE]];
        int k = 0, j = 0;
        while (rn[j]) sc[k++] = rn[j++];
        sc[k++] = ' ';
        j = 0;
        while (sn[j] && k < 16) sc[k++] = sn[j++];
        sc[k] = 0;
        cv_text(cw + 11, 6, &FONT_XS, sc, c_dim);

        const char *tag = frz ? "FREEZE" : (th == 1 ? "ARES" : (th == 2 ? "1982" : (proj.par[P_CHORDMODE] ? "CHORD" : "POLY")));
        int32_t tw = text_w(&FONT_XS, tag) + 12;
        cv_chamfer(235 - tw, 3, tw, 16, 3, frz ? K_CLU_HALO : c_pnl, frz ? K_CLU : c_ghi);
        cv_text(241 - tw, 5, &FONT_XS, tag, frz ? K_CLU_HOT : c_pri);
    }
}

/* ------------------------------------------- screen: sub-pages --- */
static void draw_pad_page(void)
{
    int i;
    int frz = en_frozen;
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_pnl = pal.pnl;
    uint16_t c_grd = pal.grid;
    uint16_t c_ghi = pal.ghi;
    uint16_t c_pri = pal.pri;
    uint16_t c_hot = pal.hot;
    uint16_t c_hlo = pal.halo;
    uint16_t c_sec = pal.sec;
    uint16_t c_sht = pal.shot;
    uint16_t c_dim = pal.dim;
    cv_chamfer(8, 8, 224, 78, 5, c_pnl, c_ghi);
    int32_t ax = 16 + (proj.par[P_ATTACK] * 78) / 100;
    int32_t rx = 148 + (proj.par[P_RELEASE] * 74) / 100;
    int32_t top_y = 22, bot_y = 80;
    /* Neon envelope glow */
    cv_line(16, bot_y, ax, top_y, c_pri);
    cv_line(16, bot_y - 1, ax, top_y + 1, c_hlo);
    cv_line(ax, top_y, 148, top_y + 8, c_pri);
    cv_line(148, top_y + 8, rx, bot_y, c_pri);
    int32_t fx = 16 + (proj.par[P_ATTACK] * 92) / 100;
    int32_t fy = 76 - (proj.par[P_CUTOFF] * 50) / 100;
    cv_line(16, bot_y, fx, fy, c_sec);
    cv_line(fx, fy, 148, fy + 6, c_sec);
    cv_disc(ax, top_y, 3, c_hot);
    cv_disc(fx, fy, 2, c_sht);

    cv_text(16, 12, &FONT_XS, proj.par[P_PADCOLOR] ? "ADAGIO STRINGS" : (th == 2 ? "1982 MOOG/GDS" : (th == 1 ? "ARES BRASS" : "CS-80 BRASS")), c_hot);
    cv_text(154, 12, &FONT_XS, "BLOOM", c_sec);

    for (i = 0; i < EN_NPAD; i++) {
        int32_t x = 12 + i * 55;
        int32_t w = (int32_t)(fm_clampf(en_pad_amp[i], 0.0f, 1.0f) * 44.0f);
        cv_chamfer(x, 94, 50, 40, 4, c_pnl, en_pad_amp[i] > 0.05f ? (frz ? K_CLU : c_pri) : c_grd);
        char nt[8];
        int m = en_pad_note[i];
        const char *nn = EN_NOTE_NAME[m % 12];
        int k = 0;
        while (nn[k]) { nt[k] = nn[k]; k++; }
        nt[k++] = (char)('0' + (m / 12) - 1);
        nt[k] = 0;
        text_c(x + 25, 100, &FONT_S, nt, en_pad_amp[i] > 0.05f ? K_TEXT : c_dim);
        cv_rect(x + 3, 124, 44, 5, pal.gdim);
        if (w > 0) cv_rect(x + 3, 124, w, 5, frz ? K_CLU : c_pri);
    }
}

static void draw_arp_page(void)
{
    int s;
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_pnl = pal.pnl;
    uint16_t c_phi = pal.pnl_hi;
    uint16_t c_grd = pal.grid;
    uint16_t c_ghi = pal.ghi;
    uint16_t c_pri = pal.pri;
    uint16_t c_hot = pal.hot;
    uint16_t c_sec = pal.sec;
    uint16_t c_shl = pal.shlo;
    uint16_t c_sht = pal.shot;
    uint16_t c_dim = pal.dim;
    cv_chamfer(10, 6, 118, 22, 4, c_pnl, c_pri);
    cv_text(18, 9, &FONT_B, EN_ARPPAT_NAME[proj.par[P_ARPPAT]], c_hot);
    if (en_arp_note > 0) {
        char nt[8];
        const char *nn = EN_NOTE_NAME[en_arp_note % 12];
        int k = 0;
        while (nn[k]) { nt[k] = nn[k]; k++; }
        nt[k++] = (char)('0' + (en_arp_note / 12) - 1);
        nt[k] = 0;
        cv_chamfer(180, 6, 50, 22, 4, c_pnl, c_sec);
        text_c(205, 9, &FONT_B, nt, c_sht);
    }

    uint16_t mask = en_arp_mask;
    for (s = 0; s < 16; s++) {
        int32_t x = 11 + (s % 8) * 28;
        int32_t y = 38 + (s / 8) * 34;
        int active = (mask >> s) & 1u;
        int now = en_playing && (en_arp_step == (uint8_t)s);
        cv_chamfer(x, y, 24, 26, 3, now ? c_shl : (active ? c_phi : K_BG),
                   now ? c_sht : (active ? c_pri : c_grd));
        if (now) {
            cv_rect(x + 4, y + 4, 16, 18, c_sec);
            cv_rect(x + 7, y + 8, 10, 10, c_sht);
        } else if (active) {
            int32_t gw = (proj.par[P_GATE] * 16) / 100;
            if (gw < 2) gw = 2;
            cv_rect(x + 4, y + 18, gw, 4, c_pri);
        }
    }

    cv_text(12, 115, &FONT_XS, "GATE", c_dim);
    cv_chamfer(48, 114, 180, 14, 3, c_pnl, c_ghi);
    cv_rect(51, 117, (proj.par[P_GATE] * 174) / 100, 8, c_pri);
}

static void draw_bass_page(void)
{
    int i;
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_pnl = pal.pnl;
    uint16_t c_ghi = pal.ghi;
    uint16_t c_pri = pal.pri;
    uint16_t c_hot = pal.hot;
    uint16_t c_sec = (th == 1) ? pal.pri : pal.sec;
    uint16_t c_shl = (th == 1) ? pal.halo : pal.shlo;
    uint16_t c_sht = (th == 1) ? pal.hot : pal.shot;
    uint16_t c_dim = pal.dim;
    cv_chamfer(8, 8, 224, 76, 5, c_pnl, c_sec);
    float drv = (float)proj.par[P_DRIVE] * 0.01f;
    float lvl = fm_maxf(en_bass_level, 0.25f);
    int32_t py = 48;
    for (i = 0; i < 212; i += 2) {
        float t = (float)i * (FM_TWO_PI / 72.0f) + (float)ui.frame * 0.16f;
        float w = fm_tanhf((fm_sinf(t) * 0.7f + (t - fm_floorf(t / FM_TWO_PI) * FM_TWO_PI - FM_PI) * 0.18f) * (1.0f + 3.0f * drv));
        if (th == 2) w = fm_floorf(w * 4.5f + 0.5f) * (1.0f / 4.5f);
        int32_t y = 48 - (int32_t)(w * 26.0f * lvl);
        if (i > 0) {
            cv_line(14 + i - 2, py + 1, 14 + i, y + 1, c_shl);
            cv_line(14 + i - 2, py, 14 + i, y, c_sht);
        }
        py = y;
    }
    cv_text(16, 13, &FONT_XS, th == 2 ? "8-BIT TRI + PULSE" : (th == 1 ? "ARES SUB + DIODE DRIVE" : "GRID SUB + DRIVE"), c_sec);
    if (en_bass_note > 0) {
        char nt[8];
        const char *nn = EN_NOTE_NAME[en_bass_note % 12];
        int k = 0;
        while (nn[k]) { nt[k] = nn[k]; k++; }
        nt[k++] = (char)('0' + (en_bass_note / 12) - 1);
        nt[k] = 0;
        cv_text(192, 13, &FONT_S, nt, c_hot);
    }

    cv_text(12, 94, &FONT_XS, "SIDECHAIN PUMP", c_dim);
    cv_chamfer(12, 106, 102, 16, 3, c_pnl, c_ghi);
    cv_rect(15, 109, (int32_t)(en_pump_val * 96.0f), 10, c_pri);

    cv_text(126, 94, &FONT_XS, "LFO SWEEP", c_dim);
    cv_chamfer(126, 106, 104, 16, 3, c_pnl, c_ghi);
    int32_t lx = 178 + (int32_t)(en_lfo_val * 44.0f);
    cv_rect(lx - 4, 109, 8, 10, pal.sec);
}

static void draw_disc_page(void)
{
    int i;
    int frz = en_frozen;
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_pri = pal.pri;
    uint16_t c_hot = pal.hot;
    uint16_t c_hlo = pal.halo;
    uint16_t c_grd = pal.grid;
    uint16_t c_ghi = pal.ghi;
    uint16_t c_pnl = pal.pnl_hi;
    uint16_t c_dim = pal.dim;
    uint16_t c_sec = pal.sec;
    uint16_t c_sht = pal.shot;
    int32_t cx = 68, cy = 72;
    uint32_t ap = pool_abs();
    uint32_t ch = 0;
    for (i = 0; i < EN_NPAD; i++) ch |= 1u << (en_chord[i] % 12u);

    /* Animated outer TRON Identity Disc rotating neon ring */
    float rot = (float)ui.frame * 0.03f;
    for (i = 0; i < 24; i++) {
        if ((i % 6) == 0) continue;
        float a0 = rot + (float)i * (FM_TWO_PI / 24.0f);
        float a1 = a0 + (FM_TWO_PI / 24.0f) * 0.78f;
        cv_line(cx + (int32_t)(fm_sinf(a0) * 56.0f), cy - (int32_t)(fm_cosf(a0) * 56.0f),
                cx + (int32_t)(fm_sinf(a1) * 56.0f), cy - (int32_t)(fm_cosf(a1) * 56.0f),
                frz ? K_CLU : c_pri);
        cv_line(cx + (int32_t)(fm_sinf(a0) * 53.0f), cy - (int32_t)(fm_cosf(a0) * 53.0f),
                cx + (int32_t)(fm_sinf(a1) * 53.0f), cy - (int32_t)(fm_cosf(a1) * 53.0f),
                frz ? K_CLU_HALO : c_hlo);
    }

    int32_t px[12], py[12];
    for (i = 0; i < 12; i++) {
        float a = (float)i * (FM_TWO_PI / 12.0f);
        px[i] = cx + (int32_t)(fm_sinf(a) * 42.0f);
        py[i] = cy - (int32_t)(fm_cosf(a) * 42.0f);
    }
    for (i = 0; i < 12; i++)
        cv_line(px[i], py[i], px[(i + 1) % 12], py[(i + 1) % 12], c_grd);

    for (i = 0; i < EN_NPAD; i++) {
        int a = en_chord[i] % 12;
        int b = en_chord[(i + 1) % EN_NPAD] % 12;
        cv_line(px[a], py[a], px[b], py[b], frz ? K_CLU : c_hlo);
    }
    for (i = 0; i < 12; i++) {
        int is_root = (i == proj.par[P_ROOT]);
        int is_ch   = (int)((ch >> i) & 1u);
        int is_in   = (int)((ap >> i) & 1u);
        if (is_root) { cv_disc(px[i], py[i], 5, c_sec); cv_disc(px[i], py[i], 2, c_sht); }
        else if (is_ch) { cv_disc(px[i], py[i], 4, c_pri); cv_pset(px[i], py[i], c_hot); }
        else if (is_in) cv_disc(px[i], py[i], 2, c_ghi);
        else cv_pset(px[i], py[i], c_dim);
    }
    {
        char nm[16];
        chord_now(nm);
        text_c(cx, cy - 7, &FONT_B, nm, frz ? K_CLU_HOT : K_TEXT);
    }

    int bank = ((int)proj.scene / 8) * 8;
    for (i = 0; i < 8; i++) {
        int sc = bank + i;
        int32_t y = 8 + i * 16;
        int sel = (sc == proj.scene);
        if (sel) cv_chamfer(132, y - 1, 102, 15, 3, c_pnl, c_pri);
        cv_text(137, y + 1, &FONT_XS, en_scene_name(sc), sel ? c_hot : c_dim);
    }
}

static void draw_fx_page(void)
{
    int32_t cx = 120, cy = 72;
    int frz = en_frozen;
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_grd = pal.grid;
    uint16_t c_ghi = pal.ghi;
    uint16_t c_pri = pal.pri;
    uint16_t c_hot = pal.hot;
    uint16_t c_hlo = pal.halo;
    uint16_t c_sec = pal.sec;
    uint16_t c_sht = pal.shot;
    uint16_t c_dim = pal.dim;
    int32_t r_rev = 20 + (proj.par[P_REVERB] * 36) / 100;
    int32_t r_shm = 12 + (proj.par[P_SHIMMER] * 26) / 100 + (int32_t)(en_spark_glow * 8.0f);
    int i;
    float rot = (float)ui.frame * 0.025f;
    for (i = 0; i < 16; i++) {
        float a0 = rot + (float)i * (FM_TWO_PI / 16.0f);
        float a1 = rot + (float)(i + 1) * (FM_TWO_PI / 16.0f);
        cv_line(cx + (int32_t)(fm_sinf(a0) * (float)r_rev), cy - (int32_t)(fm_cosf(a0) * (float)r_rev),
                cx + (int32_t)(fm_sinf(a1) * (float)r_rev), cy - (int32_t)(fm_cosf(a1) * (float)r_rev),
                frz ? K_CLU : c_pri);
        cv_line(cx + (int32_t)(fm_sinf(a0) * (float)r_shm), cy - (int32_t)(fm_cosf(a0) * (float)r_shm),
                cx + (int32_t)(fm_sinf(a1) * (float)r_shm), cy - (int32_t)(fm_cosf(a1) * (float)r_shm),
                en_spark_glow > 0.25f ? c_hot : c_ghi);
    }
    int32_t dspan = 30 + (proj.par[P_DELAY] * 70) / 100;
    int ping = (en_arp_step & 1u) != 0u;
    cv_line(cx - dspan, cy, cx + dspan, cy, c_grd);
    cv_disc(cx - dspan, cy, ping ? 3 : 6, ping ? c_hlo : c_sec);
    cv_disc(cx + dspan, cy, ping ? 6 : 3, ping ? c_sec : c_hlo);
    if (!ping) cv_disc(cx - dspan, cy, 2, c_sht);
    else cv_disc(cx + dspan, cy, 2, c_sht);

    text_c(cx, 8, &FONT_XS, frz ? "CATHEDRAL FROZEN" : (th == 2 ? "82 DIGITAL ROOM" : (th == 1 ? "ARES CHAMBER" : "DIGITAL CATHEDRAL")), frz ? K_CLU : c_hot);
    text_c(cx, 124, &FONT_XS, EN_DTIME_NAME[proj.par[P_DTIME]], c_dim);
}

static void draw_sys_page(void)
{
    uint32_t cpu = plat_cpu_pct();
    int hp = plat_headphones();
    int th = en_scene_theme(proj.scene);
    theme_pal_t pal = get_pal(th);
    uint16_t c_pnl = pal.pnl;
    uint16_t c_pri = pal.pri;
    uint16_t c_hot = pal.hot;
    uint16_t c_ghi = pal.ghi;
    uint16_t c_dim = pal.dim;
    cv_chamfer(8, 8, 224, 126, 6, c_pnl, c_pri);
    cv_text(18, 16, &FONT_B, "THE GRID  v" EN_VERSION, c_hot);
    cv_text(18, 35, &FONT_XS, th == 2 ? "TRON 1982 8-BIT SYNTH" : (th == 1 ? "TRON: ARES INDUSTRIAL SYNTH" : "TRON: LEGACY CINEMATIC SYNTH"), c_dim);

    char ct[16] = "CPU LOAD ";
    itoa_u(cpu, ct + 9);
    {
        int k = 9;
        while (ct[k]) k++;
        ct[k++] = '%';
        ct[k] = 0;
    }
    cv_text(18, 55, &FONT_XS, ct, cpu > 80u ? K_CLU : K_TEXT);
    cv_chamfer(18, 69, 204, 14, 3, K_BG, c_ghi);
    {
        int32_t cw = (int32_t)(cpu > 100u ? 100u : cpu) * 198 / 100;
        cv_rect(21, 72, cw, 8, cpu > 80u ? K_CLU : c_pri);
    }

    cv_text(18, 92, &FONT_XS, hp == 1 ? "OUT: HEADPHONES" : "OUT: SPEAKER / LINE", c_pri);
    cv_text(18, 110, &FONT_XS, "SEL:CHORD  REC:FREEZE  EDIT:NEXT", c_dim);
}

static void draw_main(void)
{
    bikes_step();
    if ((ui.frame & 1u) != 0u && ui.sig[1] != 0u)
        return;
    ui.sig[1] = ui.frame + 1u;

    cv_begin(240, MAIN_H, K_BG);
    switch (ui.view) {
    case V_GRID: draw_grid_arena(); break;
    case V_PAD:  draw_pad_page();   break;
    case V_ARP:  draw_arp_page();   break;
    case V_BASS: draw_bass_page();  break;
    case V_SEQ:  draw_disc_page();  break;
    case V_FX:   draw_fx_page();    break;
    default:     draw_sys_page();   break;
    }
    cv_blit(0, MAIN_Y);
}

/* ----------------------------------------------------- screen: knobs --- */
static void draw_knobs(void)
{
    int i, now_touch = ui.touched >= 0 && plat_ms() < ui.touch_until;
    int frz = en_frozen;
    int th = en_scene_theme(proj.scene);
    uint32_t h = hash(2166136261u, ui.view | ((uint32_t)(now_touch ? ui.touched + 1 : 0) << 8) | ((uint32_t)frz << 16) | ((uint32_t)th << 17));
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)(knob_get(VIEW_KNOB[ui.view][i]) + 1000));
    if (h == ui.sig[2]) return;
    ui.sig[2] = h;

    theme_pal_t pal = get_pal(th);
    uint16_t c_pnl  = pal.pnl;
    uint16_t c_gdim = pal.gdim;
    uint16_t c_grd  = pal.grid;
    uint16_t c_ghi  = pal.ghi;
    uint16_t c_pri  = pal.pri;
    uint16_t c_hot  = pal.hot;
    uint16_t c_hlo  = pal.halo;
    uint16_t c_sec  = pal.sec;
    uint16_t c_shlo = pal.shlo;
    uint16_t c_shot = pal.shot;
    uint16_t c_dim  = pal.dim;

    cv_begin(240, KNB_H, K_BG);
    /* Page title strip + 7 neon pips */
    {
        char t[18];
        int k;
        int32_t xd = 236 - NVIEWS * 6, xt;
        caps(t, VIEW_NAME[ui.view], sizeof t);
        xt = xd - 6 - text_w(&FONT_XS, t);
        cv_rect(4, 5, xt - 10, 1, frz ? K_CLU_HALO : c_ghi);
        cv_text(xt, -1, &FONT_XS, t, frz ? K_CLU : c_pri);
        for (k = 0; k < NVIEWS; k++)
            cv_rect(xd + k * 6, 3, 4, 4, k == ui.view ? (frz ? K_CLU : c_hot) : c_grd);
    }

    for (i = 0; i < 4; i++) {
        int k = VIEW_KNOB[ui.view][i], lo, hi, v;
        int hot = now_touch && ui.touched == i;
        int32_t x = i * 60, cx = x + 30;
        char t[16];
        uint16_t bg   = hot ? c_pnl : K_BG;
        uint16_t fill = hot ? c_sec : (frz ? K_CLU : c_pri);
        uint16_t halo = hot ? c_shlo : (frz ? K_CLU_HALO : c_hlo);
        if (k == K_NONE) continue;
        if (i) cv_rect(x, 14, 1, 50, c_gdim);
        if (hot)
            cv_chamfer(x + 2, 11, 56, 56, 4, c_pnl, c_sec);
        knob_range(k, &lo, &hi);
        v = knob_get(k);
        caps(t, KNOB_LABEL[ui.view][i], sizeof t);
        text_c(cx, 12, &FONT_XS, t, hot ? c_shot : c_dim);

        if (k != K_CPU && hi - lo < 6) {
            int n = hi - lo + 1, j, pw = n > 4 ? 6 : 9, gap = 3;
            int w0 = n * (pw + gap) - gap;
            for (j = 0; j < n; j++)
                cv_rect(cx - w0 / 2 + j * (pw + gap), 32, pw, 8, j == v - lo ? fill : c_grd);
        } else if (k != K_CPU) {
            float frac = hi > lo ? (float)(v - lo) / (float)(hi - lo) : 0.0f;
            neon_arc(cx, 36, 12, frac, c_grd, fill, halo, bg, lo < 0);
        } else {
            neon_arc(cx, 36, 12, (float)v * 0.01f, c_grd, v > 80 ? K_CLU : c_pri, halo, bg, 0);
        }
        knob_text(k, t);
        text_c(cx, 50, &FONT_B, t, hot ? c_shot : K_TEXT);
    }
    cv_blit(0, KNB_Y);
}

/* ----------------------------------------------------- LED choreography --- */
static void leds(void)
{
    uint32_t btn_hi = 0, btn_dim = 0, key_hi = 0, key_mid = 0, key_dim = 0;
    uint32_t i, ap = pool_abs();

    if (!ui.splash_done) {
        if (ui.frame < 22u) {
            /* CRT horizontal beam expanding outward from center key (13) */
            int span = (int)((ui.frame * 13u) / 22u);
            int lo = 13 - span, hi = 13 + span;
            if (lo < 0) lo = 0;
            if (hi >= (int)NKEYS) hi = (int)NKEYS - 1;
            key_hi = (1u << lo) | (1u << hi);
            for (i = (uint32_t)lo; i <= (uint32_t)hi; i++)
                key_mid |= 1u << i;
        } else if (ui.frame < CRT_FRAMES) {
            /* Brief CRT static sparkle across the 27 keys */
            key_mid = ui_rand() & ((1u << NKEYS) - 1u);
            key_hi = ui_rand() & key_mid;
        } else {
            /* Boot laser sweep across the 27 physical keyboard LEDs */
            uint32_t pos = ((ui.frame - CRT_FRAMES) / 2u) % NKEYS;
            key_hi = (1u << pos);
            if (pos > 0u) key_mid |= (1u << (pos - 1u));
            if (pos + 1u < NKEYS) key_mid |= (1u << (pos + 1u));
        }
        plat_lights(0, key_hi, 0, key_dim, 2);
        plat_lights_mid(0, key_mid);
        return;
    }

    btn_hi |= 1u << VIEW_BTN[ui.view];
    if (en_frozen) btn_hi |= 1u << B_REC;
    if (proj.par[P_CHORDMODE]) btn_hi |= 1u << B_SEL;
    if (en_playing) {
        if (((en_bars / 4u) & 1u) == 0u)
            btn_hi |= (en_frozen ? (1u << B_PLAY) : LED_PLAY_GREEN);
        else
            btn_dim |= LED_PLAY_GREEN;
    }

    if (proj.leds) {
        int arp_pc = en_arp_note > 0 ? (int)(en_arp_note % 12u) : -1;
        uint32_t ch = 0;
        for (i = 0; i < EN_NPAD; i++) ch |= 1u << (en_chord[i] % 12u);
        for (i = 0; i < NKEYS; i++) {
            int pc = (int)((5u + i) % 12u);
            if (ui.keys >> i & 1u) key_hi |= 1u << i;
            else if (en_playing && en_arp_glow > 0.35f && pc == arp_pc) key_hi |= 1u << i;
            else if (ch >> pc & 1u) key_mid |= 1u << i;
            else if (ap >> pc & 1u) key_dim |= 1u << i;
        }
        if (proj.leds == 1)
            btn_dim |= (((1u << NB) - 1u) & ~btn_hi) & ~(1u << B_PLAY);
    }
    plat_lights(btn_hi, key_hi, btn_dim, key_dim, proj.leds ? 2 : 0);
    plat_lights_mid(0, key_mid);
}

#define AUTOSAVE_QUIET 5000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || en_playing || ui.btn || ui.keys || now - ui.act_t < AUTOSAVE_QUIET || en_pad_level > 0.02f)
        return;
    if (project_save() == 0)
        ui.dirty = 0;
}

void ui_init(void)
{
    uint32_t i;
    memset(&ui, 0, sizeof ui);
    for (i = 0; i < NKEYS; i++) ui.key_note[i] = -1;
    ui.touched = -1;
    ui.fx_param = -1;
    ui.last_hp = -2;
    ui.anim_rng = 0x54524F4Eu;
    bike_init(&ui.bike[0], 56, 96, GRID_STEP, 0);
    bike_init(&ui.bike[1], 184, 72, -GRID_STEP, 0);
    lcd_fill(0, 0, 240, 240, K_BG);
    en_speaker_mode(plat_headphones() == 0);
    en_boot_fx(1);
}

void ui_frame(void)
{
    int hp = plat_headphones();
    if (hp != ui.last_hp) {
        ui.last_hp = (int8_t)hp;
        en_speaker_mode(hp == 0);
    }
    input();
    if (!ui.splash_done) {
        if (ui.frame >= SPLASH_FRAMES) {
            ui.splash_done = 1;
            ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;
            lcd_fill(0, 0, 240, 240, K_BG);
        } else {
            if ((ui.frame & 1u) == 0u)
                draw_splash();
            leds();
            ui.frame++;
            return;
        }
    }
    autosave();
    draw_header();
    draw_main();
    draw_knobs();
    leds();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void) { input(); }
