/* SPDX-License-Identifier: MPL-2.0 */
#include "GridUI.hpp"
#include "DistrhoStandaloneUtils.hpp"
#include "FontData.hpp"
#include "RexSignatureTex.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

START_NAMESPACE_DISTRHO

namespace {
/* Official TRON: Legacy palette */
const Color kColBg       (0,   0,   0);
const Color kColSkyTop   (0,   5,   18);
const Color kColSkyMid   (0,   16,  38);
const Color kColSkyHor   (0,   38,  70);
const Color kColPanel    (4,   19,  32, 0.94f);
const Color kColPanelHi  (8,   34,  54, 0.96f);
const Color kColGridDim  (0,   28,  48);
const Color kColGrid     (0,   59,  92);
const Color kColGridHi   (0,   128, 178);
const Color kColCyan     (0,   240, 255);
const Color kColCyanHot  (215, 254, 255);
const Color kColCyanHalo (0,   110, 145, 0.55f);
const Color kColCyanBloom(0,   42,  62,  0.45f);
const Color kColClu      (255, 106, 0);
const Color kColCluHot   (255, 232, 185);
const Color kColCluHalo  (155, 56,  0,   0.60f);
const Color kColCluBloom (58,  20,  0,   0.45f);
const Color kColText     (228, 250, 255);
const Color kColDim      (92,  148, 178);

/* Official TRON: Ares / NIN Industrial Palette */
const Color kColAresSkyTop(14,  0,   4);
const Color kColAresSkyHor(78,  6,   18);
const Color kColAresPanel (24,  3,   8,   0.94f);
const Color kColAresPanelHi(48, 8,   16,  0.96f);
const Color kColAresGridDim(42, 3,   10);
const Color kColAresGrid  (96,  6,   18);
const Color kColAresGridHi(190, 20,  38);
const Color kColAresRed   (255, 24,  44);
const Color kColAresHot   (255, 204, 212);
const Color kColAresHalo  (155, 8,   24,  0.58f);
const Color kColAresBloom (62,  0,   12,  0.46f);
const Color kColSteel     (206, 218, 236);
const Color kColSteelHot  (248, 250, 255);
const Color kColSteelHalo (96,  108, 128, 0.58f);
const Color kColSteelBloom(34,  40,  52,  0.45f);
const Color kColAresDim   (166, 94,  108);

/* Official TRON (1982) CRT Electric Blue / Light Cycle Yellow Palette */
const Color kCol82SkyTop  (0,   2,   18);
const Color kCol82SkyHor  (10,  36,  92);
const Color kCol82Panel   (4,   13,  36,  0.94f);
const Color kCol82PanelHi (10,  30,  72,  0.96f);
const Color kCol82Grid    (20,  70,  165);
const Color kCol82GridHi  (52,  148, 255);
const Color kCol82Blue    (40,  152, 255);
const Color kCol82Hot     (212, 240, 255);
const Color kCol82Halo    (26,  102, 212, 0.58f);
const Color kCol82Bloom   (12,  46,  104, 0.46f);
const Color kCol82Yellow  (255, 216, 0);
const Color kCol82YelHot  (255, 248, 198);
const Color kCol82YelHalo (172, 136, 0,   0.60f);
const Color kCol82YelBloom(68,  52,  0,   0.46f);
const Color kCol82Mcp     (255, 61,  26);
const Color kCol82Dim     (112, 160, 232);

/* FM-1 page -> VST control mapping (matches VIEW_KNOB in app/ui.c) */
static constexpr int kFm1ViewCount = 7;
static const char* const kFm1ViewShort[kFm1ViewCount] = {
    "GRID", "PAD", "PULSE", "BASS", "DISC", "FX", "SYS"
};
static const int kFm1ViewPanel[kFm1ViewCount] = {
    -1, 0, 2, 1, 4, 3, 4
};
static const int kFm1ViewKnob[kFm1ViewCount][4] = {
    { P_CUTOFF, P_PULSE,   P_REVERB,   P_DETUNE    },
    { P_PAD,    P_ATTACK,  P_RELEASE,  P_PADCOLOR  },
    { P_PULSE,  P_ARPPAT,  P_GATE,     P_ARPTONE   },
    { P_BASS,   P_DRIVE,   P_GLIDE,    P_MOD       },
    { P_TEMPO,  P_ROOT,    P_SCALE,    P_CHORDMODE },
    { P_CHORUS, P_DELAY,   P_DTIME,    P_SHIMMER   },
    { P_TUNE,   P_MIDI,    -1,         -1          },
};

static constexpr float kArenaX = 12.0f;
static constexpr float kArenaY = 74.0f;
static constexpr float kArenaW = 936.0f;
static constexpr float kArenaH = 212.0f;

static constexpr float kKbdX   = 12.0f;
static constexpr float kKbdY   = 532.0f;
static constexpr float kKbdW   = 936.0f;
static constexpr float kKbdH   = 56.0f;
static constexpr int   kKbdBase = 36; /* C2 */
static constexpr int   kKbdKeys = 49; /* 4 full octaves C2..C6 (29 white, 20 black) */

static bool isBlackKey(int pc) noexcept {
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

static inline float clampf(float v, float lo, float hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}
static inline int clampi(int v, int lo, int hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}
} // namespace

GridUI::GridUI()
    : UI(static_cast<uint>(kLogW), static_cast<uint>(kLogH))
{
    setGeometryConstraints(640, 400, true);
    std::memset(fValues, 0, sizeof(fValues));
    int16_t par[P_NPARAMS];
    uint16_t pool = 0;
    en_scene(0, par, &pool);
    for (int i = 0; i < P_NPARAMS; ++i) {
        fValues[i] = static_cast<float>(par[i]);
        fPrevPar[i] = par[i];
    }
    fValues[P_NPARAMS + K_EXTRA_SCENE]      = 0.0f;
    fValues[P_NPARAMS + K_EXTRA_PLAY]       = 0.0f;
    fValues[P_NPARAMS + K_EXTRA_FREEZE]     = 0.0f;
    fValues[P_NPARAMS + K_EXTRA_NEXT_CHORD] = 0.0f;
    fValues[P_NPARAMS + K_EXTRA_HOST_SYNC]  = 1.0f;
    fValues[P_NPARAMS + K_EXTRA_MASTER]     = 85.0f;

    initLayout();
    GridBridge::readTelemetry(fTel);
    if (!fMidiRequested && isUsingNativeAudio() && supportsMIDI()) {
        fMidiRequested = true;
        if (!isMIDIEnabled())
            requestMIDI();
    }
}

GridUI::~GridUI()
{
    if (fHeldKeyMidi >= 0) {
        sendNote(0, static_cast<uint8_t>(fHeldKeyMidi), 0);
        fHeldKeyMidi = -1;
    }
}

void GridUI::initLayout()
{
    fControlCount = 0;
    auto addKnob = [&](uint32_t idx, const char* lbl, float x, float y, float w, float h) {
        fControls[fControlCount++] = { idx, lbl, x, y, w, h, false };
    };
    auto addSel = [&](uint32_t idx, const char* lbl, float x, float y, float w, float h) {
        fControls[fControlCount++] = { idx, lbl, x, y, w, h, true };
    };

    /* 5 chamfered sections across y = 296..522 (h = 226) */
    const float yTop = 324.0f;
    const float yBot = 422.0f;
    const float kh   = 88.0f;

    /* Panel 1: LEGACY PAD (x=12..216, w=204) */
    addKnob(P_PAD,      "PAD",     18,  yTop, 62, kh);
    addKnob(P_ATTACK,   "SWELL",   83,  yTop, 62, kh);
    addKnob(P_RELEASE,  "RELEASE", 148, yTop, 62, kh);
    addKnob(P_CUTOFF,   "CUTOFF",  18,  yBot, 62, kh);
    addKnob(P_DETUNE,   "DETUNE",  83,  yBot, 62, kh);
    addSel (P_PADCOLOR, "COLOR",   148, yBot + 16, 60, 52);

    /* Panel 2: GRID BASS (x=224..372, w=148) */
    addKnob(P_BASS,     "BASS",    230, yTop, 66, kh);
    addKnob(P_DRIVE,    "DRIVE",   300, yTop, 66, kh);
    addKnob(P_GLIDE,    "GLIDE",   230, yBot, 66, kh);
    addKnob(P_MOD,      "PUMP",    300, yBot, 66, kh);

    /* Panel 3: LIGHT PULSE (x=380..528, w=148) */
    addKnob(P_PULSE,    "PULSE",   386, yTop, 66, kh);
    addKnob(P_GATE,     "GATE",    456, yTop, 66, kh);
    addKnob(P_ARPTONE,  "TONE",    386, yBot, 66, kh);
    addSel (P_ARPPAT,   "PATTERN", 456, yBot + 16, 66, 52);

    /* Panel 4: DIGITAL CATHEDRAL (x=536..740, w=204) */
    addKnob(P_REVERB,   "SPACE",   542, yTop, 62, kh);
    addKnob(P_CHORUS,   "CHORUS",  607, yTop, 62, kh);
    addKnob(P_DELAY,    "DELAY",   672, yTop, 62, kh);
    addKnob(P_SHIMMER,  "SHIMMER", 542, yBot, 62, kh);
    addSel (P_DTIME,    "TIME",    607, yBot + 16, 62, 52);
    addKnob(P_NPARAMS + K_EXTRA_MASTER, "MASTER", 672, yBot, 62, kh);

    /* Panel 5: IDENTITY DISC / SYS (x=748..948, w=200) */
    addKnob(P_TEMPO,    "BPM",     754, yTop, 62, kh);
    addSel (P_ROOT,     "ROOT",    820, yTop + 14, 56, 52);
    addSel (P_SCALE,    "SCALE",   880, yTop + 14, 62, 52);
    addSel (P_OCT,      "OCTAVE",  754, yBot + 16, 60, 52);
    addKnob(P_TUNE,     "TUNE",    817, yBot, 62, kh);
    addSel (P_MIDI,     "MIDI",    882, yBot + 16, 60, 52);
}

void GridUI::ensureResources()
{
    if (fResLoaded)
        return;
    fResLoaded = true;

    fFontReg  = createFontFromMemory("barlow",      BARLOW_SEMI_600_TTF, sizeof(BARLOW_SEMI_600_TTF), false);
    fFontBold = createFontFromMemory("barlow-bold", BARLOW_SEMI_700_TTF, sizeof(BARLOW_SEMI_700_TTF), false);

    std::vector<uint8_t> rgba = RexSignature::buildAmberRGBA();
    fRexSigImg = createImageFromRGBA(RexSignature::kOutW, RexSignature::kOutH, rgba.data(), 0);
}

void GridUI::getViewportTransform(float& scale, float& ox, float& oy) const noexcept
{
    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());
    const float sx = w / kLogW;
    const float sy = h / kLogH;
    scale = (sx < sy) ? sx : sy;
    if (scale <= 0.01f) scale = 1.0f;
    ox = (w - kLogW * scale) * 0.5f;
    oy = (h - kLogH * scale) * 0.5f;
}

void GridUI::toLogical(double sx, double sy, float& lx, float& ly) const noexcept
{
    float scale, ox, oy;
    getViewportTransform(scale, ox, oy);
    lx = (static_cast<float>(sx) - ox) / scale;
    ly = (static_cast<float>(sy) - oy) / scale;
}

void GridUI::getParamRange(uint32_t idx, int& lo, int& hi, int& def) const noexcept
{
    if (idx < static_cast<uint32_t>(P_NPARAMS)) {
        const en_param_t* info = en_param_info(static_cast<int>(idx));
        lo = info->lo; hi = info->hi; def = info->def;
        return;
    }
    switch (idx - static_cast<uint32_t>(P_NPARAMS)) {
    case K_EXTRA_SCENE:      lo = 0; hi = EN_NSCENES - 1; def = 0; break;
    case K_EXTRA_PLAY:       lo = 0; hi = 1;   def = 0;  break;
    case K_EXTRA_FREEZE:     lo = 0; hi = 1;   def = 0;  break;
    case K_EXTRA_NEXT_CHORD: lo = 0; hi = 1;   def = 0;  break;
    case K_EXTRA_HOST_SYNC:  lo = 0; hi = 1;   def = 1;  break;
    case K_EXTRA_MASTER:     lo = 0; hi = 100; def = 85; break;
    default:                 lo = 0; hi = 1;   def = 0;  break;
    }
}

void GridUI::formatParamValue(uint32_t idx, int val, char* buf, size_t n) const noexcept
{
    if (idx < static_cast<uint32_t>(P_NPARAMS)) {
        char tmp[16];
        en_param_text(static_cast<int>(idx), val, tmp);
        std::snprintf(buf, n, "%s", tmp);
        return;
    }
    switch (idx - static_cast<uint32_t>(P_NPARAMS)) {
    case K_EXTRA_MASTER: std::snprintf(buf, n, "%d%%", val); break;
    default:             std::snprintf(buf, n, "%s", val ? "ON" : "OFF"); break;
    }
}

GridUI::UiPalette GridUI::getPalette(int theme) const noexcept
{
    if (theme == 1) {
        return { kColAresSkyTop, kColAresSkyHor, kColAresPanel, kColAresPanelHi,
                 kColAresGrid, kColAresGridHi, kColAresRed, kColAresHot, kColAresHalo, kColAresBloom,
                 kColSteel, kColSteelHot, kColSteelHalo, kColSteelBloom, kColAresDim, kColAresRed };
    }
    if (theme == 2) {
        return { kCol82SkyTop, kCol82SkyHor, kCol82Panel, kCol82PanelHi,
                 kCol82Grid, kCol82GridHi, kCol82Blue, kCol82Hot, kCol82Halo, kCol82Bloom,
                 kCol82Yellow, kCol82YelHot, kCol82YelHalo, kCol82YelBloom, kCol82Dim, kCol82Mcp };
    }
    return { kColSkyTop, kColSkyHor, kColPanel, kColPanelHi,
             kColGrid, kColGridHi, kColCyan, kColCyanHot, kColCyanHalo, kColCyanBloom,
             kColClu, kColCluHot, kColCluHalo, kColCluBloom, kColDim, kColClu };
}

void GridUI::setParamFromUI(uint32_t idx, int val)
{
    int lo, hi, def;
    getParamRange(idx, lo, hi, def);
    val = clampi(val, lo, hi);
    const int oldVal = static_cast<int>(std::lround(fValues[idx]));
    const int dir = (val >= oldVal) ? 1 : -1;
    fValues[idx] = static_cast<float>(val);
    if (idx < static_cast<uint32_t>(P_NPARAMS))
        fPrevPar[idx] = val;
    editParameter(idx, true);
    setParameterValue(idx, static_cast<float>(val));
    editParameter(idx, false);
    if (idx == P_NPARAMS + K_EXTRA_FREEZE)
        fViz.triggerButtonAction(true, val != 0);
    else if (idx == P_NPARAMS + K_EXTRA_PLAY)
        fViz.triggerButtonAction(false, val != 0);
    else if (idx == P_CUTOFF || idx == P_PULSE || idx == P_REVERB || idx == P_DETUNE) {
        const float norm = (hi > lo) ? static_cast<float>(val - lo) / static_cast<float>(hi - lo) : 0.0f;
        fViz.triggerKnobFx(static_cast<int>(idx), norm, dir, fValues[P_NPARAMS + K_EXTRA_FREEZE] > 0.5f);
    } else
        fViz.triggerKnobAction(dir, fValues[P_NPARAMS + K_EXTRA_FREEZE] > 0.5f);
    repaint();
}

void GridUI::handleSceneClick(int scene)
{
    scene = clampi(scene, 0, EN_NSCENES - 1);
    int16_t par[P_NPARAMS];
    uint16_t pool = 0;
    en_scene(scene, par, &pool);
    for (int i = 0; i < P_NPARAMS; ++i)
        fValues[i] = static_cast<float>(par[i]);
    fValues[P_NPARAMS + K_EXTRA_SCENE]  = static_cast<float>(scene);
    fValues[P_NPARAMS + K_EXTRA_FREEZE] = 0.0f;
    fBank = scene / 8;
    setParamFromUI(P_NPARAMS + K_EXTRA_SCENE, scene);
    fViz.triggerBurst(kArenaW * 0.5f, LightCyclesViz::kHorizY + 46.0f, en_scene_theme(scene) != 0);
}

void GridUI::parameterChanged(uint32_t index, float value)
{
    if (index < kParamCount) {
        fValues[index] = value;
        if (index == P_NPARAMS + K_EXTRA_SCENE) {
            const int s = clampi(static_cast<int>(std::lround(value)), 0, EN_NSCENES - 1);
            fBank = s / 8;
            int16_t par[P_NPARAMS];
            uint16_t pool = 0;
            en_scene(s, par, &pool);
            for (int i = 0; i < P_NPARAMS; ++i)
                fValues[i] = static_cast<float>(par[i]);
        }
        repaint();
    }
}

void GridUI::programLoaded(uint32_t index)
{
    if (index < EN_NSCENES) {
        int16_t par[P_NPARAMS];
        uint16_t pool = 0;
        en_scene(static_cast<int>(index), par, &pool);
        for (int i = 0; i < P_NPARAMS; ++i)
            fValues[i] = static_cast<float>(par[i]);
        fValues[P_NPARAMS + K_EXTRA_SCENE]  = static_cast<float>(index);
        fValues[P_NPARAMS + K_EXTRA_FREEZE] = 0.0f;
        fBank = static_cast<int>(index) / 8;
        repaint();
    }
}

void GridUI::stateChanged(const char* key, const char* value)
{
    if (std::strcmp(key, "patch") != 0 || !value || !value[0])
        return;
    const char* s = value;
    while (*s) {
        const char* eq = std::strchr(s, '=');
        if (!eq) break;
        const char* end = std::strchr(eq + 1, ';');
        const size_t klen = static_cast<size_t>(eq - s);
        const int v = std::atoi(eq + 1);
        if (klen == 5 && std::strncmp(s, "scene", 5) == 0) fValues[P_NPARAMS + K_EXTRA_SCENE] = static_cast<float>(v);
        else if (klen == 4 && std::strncmp(s, "play", 4) == 0) fValues[P_NPARAMS + K_EXTRA_PLAY] = static_cast<float>(v);
        else if (klen == 6 && std::strncmp(s, "freeze", 6) == 0) fValues[P_NPARAMS + K_EXTRA_FREEZE] = static_cast<float>(v);
        else if (klen == 4 && std::strncmp(s, "sync", 4) == 0) fValues[P_NPARAMS + K_EXTRA_HOST_SYNC] = static_cast<float>(v);
        else if (klen == 6 && std::strncmp(s, "master", 6) == 0) fValues[P_NPARAMS + K_EXTRA_MASTER] = static_cast<float>(v);
        else if (klen >= 2 && s[0] == 'p' && s[1] >= '0' && s[1] <= '9') {
            const int idx = std::atoi(s + 1);
            if (idx >= 0 && idx < P_NPARAMS) fValues[idx] = static_cast<float>(v);
        }
        if (!end) break;
        s = end + 1;
    }
    repaint();
}

void GridUI::uiIdle()
{
    fTime += 1.0f / 60.0f;
    if (!fMidiRequested && isUsingNativeAudio() && supportsMIDI()) {
        fMidiRequested = true;
        if (!isMIDIEnabled())
            requestMIDI();
    }
    GridBridge::readTelemetry(fTel);
    if (fTel.paramRev != fLastParamRev) {
        const uint32_t dragIdx = (fDragCtrl >= 0 && fDragCtrl < fControlCount)
                                   ? fControls[fDragCtrl].paramIndex
                                   : kParamCount;
        int dir = 0;
        int fxChangedIdx = -1;
        int fxChangedVal = 0;
        bool sceneOrStateChanged = (static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])) != fTel.activeScene) ||
                                   ((fValues[P_NPARAMS + K_EXTRA_PLAY] > 0.5f) != (fTel.playParam != 0)) ||
                                   ((fValues[P_NPARAMS + K_EXTRA_FREEZE] > 0.5f) != (fTel.freezeParam != 0));
        for (int i = 0; i < P_NPARAMS; ++i) {
            if (static_cast<uint32_t>(i) != dragIdx) {
                if (fTel.par[i] != fPrevPar[i]) {
                    dir = (fTel.par[i] > fPrevPar[i]) ? 1 : -1;
                    if (i == P_CUTOFF || i == P_PULSE || i == P_REVERB || i == P_DETUNE) {
                        fxChangedIdx = i;
                        fxChangedVal = fTel.par[i];
                    }
                    fPrevPar[i] = fTel.par[i];
                }
                fValues[i] = static_cast<float>(fTel.par[i]);
            }
        }
        fValues[P_NPARAMS + K_EXTRA_SCENE]  = static_cast<float>(fTel.activeScene);
        fValues[P_NPARAMS + K_EXTRA_PLAY]   = static_cast<float>(fTel.playParam);
        fValues[P_NPARAMS + K_EXTRA_FREEZE] = static_cast<float>(fTel.freezeParam);
        fBank = clampi(static_cast<int>(fTel.activeScene) / 8, 0, 2);
        if (sceneOrStateChanged)
            fViz.triggerButtonAction(fTel.freezeParam != 0 || en_scene_theme(fTel.activeScene) != 0, true);
        else if (fxChangedIdx >= 0) {
            int lo, hi, def;
            getParamRange(static_cast<uint32_t>(fxChangedIdx), lo, hi, def);
            const float norm = (hi > lo) ? static_cast<float>(fxChangedVal - lo) / static_cast<float>(hi - lo) : 0.0f;
            fViz.triggerKnobFx(fxChangedIdx, norm, dir == 0 ? 1 : dir, fTel.freezeParam != 0);
        } else
            fViz.triggerKnobAction(dir == 0 ? 1 : dir, fTel.freezeParam != 0);
        fLastParamRev = fTel.paramRev;
    }
    if (fTel.hostSync && fTel.tempo >= 55 && fTel.tempo <= 150) {
        fValues[P_TEMPO] = static_cast<float>(fTel.tempo);
    }
    fViz.step(fTel.pulseCnt, fTel.bassCnt, fTel.sparkCnt,
              fTel.keyCnt, fTel.lastKey,
              fTel.outPeak, fTel.bassLevel, fTel.arpGlow, fValues[P_DRIVE] * 0.01f,
              fTel.playing != 0, fTel.frozen != 0);
    repaint();
}

void GridUI::drawChamferBox(float x, float y, float w, float h, float c, Color fillCol, Color strokeCol, float sw)
{
    beginPath();
    moveTo(x + c, y);
    lineTo(x + w - c, y);
    lineTo(x + w, y + c);
    lineTo(x + w, y + h - c);
    lineTo(x + w - c, y + h);
    lineTo(x + c, y + h);
    lineTo(x, y + h - c);
    lineTo(x, y + c);
    closePath();
    fillColor(fillCol);
    fill();
    if (sw > 0.0f) {
        strokeColor(strokeCol);
        strokeWidth(sw);
        stroke();
    }
}

void GridUI::drawTopBar()
{
    const bool frz    = (fTel.frozen != 0) || (fValues[P_NPARAMS + K_EXTRA_FREEZE] > 0.5f);
    const bool play   = (fTel.playing != 0) || (fValues[P_NPARAMS + K_EXTRA_PLAY] > 0.5f);
    const bool sync   = (fValues[P_NPARAMS + K_EXTRA_HOST_SYNC] > 0.5f);
    const bool chord  = (fValues[P_CHORDMODE] > 0.5f);
    const int curScene = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);
    const int theme    = en_scene_theme(curScene);
    const int activeView = clampi(static_cast<int>(fTel.activeView), 0, kFm1ViewCount - 1);
    const bool chordK4   = (activeView == 4);
    const UiPalette pal = getPalette(theme);
    const Color pPanel    = pal.panel;
    const Color pGrid     = pal.grid;
    const Color pGridHi   = pal.gridHi;
    const Color pDim      = pal.dim;
    const Color pSec      = pal.sec;
    const Color accent    = frz ? kColClu    : pal.pri;
    const Color accentHot = frz ? kColCluHot : pal.hot;
    const Color halo      = frz ? kColCluHalo : pal.halo;

    /* Top bar container */
    drawChamferBox(12, 8, 936, 60, 8, pPanel, halo, 1.5f);

    /* Glowing bottom scanline */
    beginPath();
    rect(18, 66, 924, 2);
    fillColor(accent);
    fill();

    /* Brand wordmark */
    fontFaceId(fFontBold);
    fontSize(26.0f);
    textAlign(ALIGN_LEFT | ALIGN_TOP);
    fontBlur(8.0f);
    fillColor(accent);
    text(26, 13, "THE GRID");
    fontBlur(0.0f);
    fillColor(accentHot);
    text(26, 13, "THE GRID");

    fontFaceId(fFontReg);
    fontSize(9.0f);
    fillColor(theme == 1 ? kColAresRed : (theme == 2 ? kCol82Yellow : kColClu));
    text(27, 42, theme == 2 ? "TRON 1982 // 8-BIT GRID  //  v" GRID_PLUGIN_VER_STR
              : (theme == 1 ? "TRON: ARES INDUSTRIAL  //  v" GRID_PLUGIN_VER_STR
                            : "TRON: LEGACY SYNTH  //  v" GRID_PLUGIN_VER_STR));

    /* 3-Era Bank switch buttons: LEG (01-08) / ARES (09-16) / '82 (17-24) */
    auto drawBankBtn = [&](float bx, float by, float bh, const char* lbl, bool sel, Color bc, Color bhot) {
        drawChamferBox(bx, by, 52.0f, bh, 3.0f,
                       sel ? Color(bc, 0.30f) : Color(6, 10, 16, 0.92f),
                       sel ? bc : pGrid, sel ? 1.5f : 1.0f);
        fontFaceId(fFontBold);
        fontSize(8.2f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(sel ? bhot : pDim);
        text(bx + 26.0f, by + bh * 0.5f + 0.5f, lbl);
    };
    drawBankBtn(188.0f, 12.0f, 14.0f, "1982",   fBank == 0, kCol82Yellow, kCol82YelHot);
    drawBankBtn(188.0f, 29.0f, 14.0f, "LEGACY", fBank == 1, kColCyan,     kColCyanHot);
    drawBankBtn(188.0f, 46.0f, 14.0f, "ARES",   fBank == 2, kColAresRed,  kColAresHot);

    /* 8 Scene selector buttons for the active bank (x = 246..594) */
    const int bankTheme = en_scene_theme(fBank * 8);
    const UiPalette bankPal = getPalette(bankTheme);
    for (int i = 0; i < 8; ++i) {
        const int sc = fBank * 8 + i;
        const float bx = 246.0f + static_cast<float>(i % 4) * 88.0f;
        const float by = 14.0f  + static_cast<float>(i / 4) * 24.0f;
        const bool sel = (sc == curScene);
        const Color sCol = bankPal.pri;
        const Color sHot = bankPal.hot;
        const Color sFill = (bankTheme == 1) ? Color(102, 8, 22, 0.94f)
                          : (bankTheme == 2) ? Color(12, 54, 126, 0.94f)
                                             : Color(0, 68, 96, 0.92f);
        const Color uFill = (bankTheme == 1) ? Color(16, 4, 8, 0.9f)
                          : (bankTheme == 2) ? Color(5, 12, 30, 0.9f)
                                             : Color(2, 12, 22, 0.9f);
        drawChamferBox(bx, by, 84.0f, 20.0f, 4.0f,
                       sel ? (frz ? Color(90, 32, 0, 0.92f) : sFill) : uFill,
                       sel ? (frz ? kColClu : sCol) : pGrid, sel ? 1.5f : 1.0f);
        char label[24];
        std::snprintf(label, sizeof(label), "%02d %s", sc + 1, en_scene_name(sc));
        fontFaceId(sel ? fFontBold : fFontReg);
        fontSize(8.2f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(sel ? (frz ? kColCluHot : sHot) : pDim);
        text(bx + 42.0f, by + 10.5f, label);
    }

    /* Transport & Action buttons (x = 606..870) */
    auto drawBtn = [&](float x, float y, float w, float h, const char* txt, bool active, Color activeCol, bool k4Hi = false) {
        const Color uFill = (theme == 1) ? Color(16, 4, 8, 0.92f)
                          : (theme == 2) ? Color(6, 14, 34, 0.92f)
                                         : Color(2, 12, 22, 0.92f);
        drawChamferBox(x, y, w, h, 4.0f,
                       active ? Color(activeCol, 0.25f) : uFill,
                       k4Hi ? kColCluHot : (active ? activeCol : pGridHi),
                       k4Hi ? 1.9f : (active ? 1.6f : 1.0f));
        fontFaceId(fFontBold);
        fontSize(10.5f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor((active || k4Hi) ? kColText : pDim);
        text(x + w * 0.5f, y + h * 0.5f + 0.5f, txt);
        if (k4Hi) {
            beginPath();
            rect(x + 3.0f, y + 3.0f, 15.0f, 9.0f);
            fillColor(Color(activeCol, 0.85f));
            fill();
            fontSize(7.0f);
            fillColor(kColBg);
            text(x + 10.5f, y + 7.5f, "K4");
        }
    };

    drawBtn(606, 14, 72, 20, play ? "PLAYING" : "PLAY", play, accent);
    drawBtn(684, 14, 72, 20, "FREEZE", frz, kColClu);
    drawBtn(762, 14, 72, 20, "NEXT", false, accent);
    if (isUsingNativeAudio() && supportsMIDI()) {
        const bool midiOn = isMIDIEnabled();
        drawBtn(606, 38, 72, 20, midiOn ? "MIDI ON" : "MIDI OFF", midiOn, accent);
    } else {
        drawBtn(606, 38, 72, 20, sync ? "SYNC ON" : "SYNC OFF", sync, accent);
    }
    drawBtn(684, 38, 72, 20, chord ? "CHORD" : "POLY", chord, pSec, chordK4);
    drawBtn(762, 38, 72, 20, "PANIC", false, theme == 2 ? kCol82Mcp : kColClu);

    /* Glowing REX creator signature from app/rex_sig.h */
    if (fRexSigImg.isValid()) {
        const float imgH = 52.0f;
        const float imgW = imgH * (static_cast<float>(RexSignature::kOutW) / static_cast<float>(RexSignature::kOutH));
        const float sx = 936.0f - imgW;
        const float sy = 12.0f;
        const float pulse = 0.86f + 0.14f * std::sin(fTime * 2.2f);
        Paint ip = imagePattern(sx, sy, imgW, imgH, 0.0f, fRexSigImg, pulse);
        beginPath();
        rect(sx, sy, imgW, imgH);
        fillPaint(ip);
        fill();
    } else {
        fontFaceId(fFontBold);
        fontSize(18.0f);
        textAlign(ALIGN_RIGHT | ALIGN_MIDDLE);
        fillColor(kColCluHot);
        text(934, 38, "REX");
    }
}

void GridUI::drawArenaKnobFx(int theme, bool frz, const UiPalette& pal)
{
    if (fViz.fxTtl <= 0.01f || fViz.fxParam < 0)
        return;

    const float a = clampf(fViz.fxTtl / 16.0f, 0.0f, 1.0f);
    const float v = clampf(fViz.fxNorm, 0.0f, 1.0f);
    const float cx = kArenaW * 0.5f;
    const float hy = LightCyclesViz::kHorizY;
    const Color pri = Color(frz ? kColClu    : pal.pri, a);
    const Color hot = Color(frz ? kColCluHot : pal.hot, a);
    const Color hlo = Color(frz ? kColCluHalo : pal.halo, a * 0.72f);
    const Color sec = Color(pal.sec, a);
    const Color mcp = Color(pal.mcp, a);
    const float ph  = fViz.fxPhase;

    if (fViz.fxParam == P_CUTOFF) {
        if (theme == 1) {
            /* ARES: V-shaped laser scanner blades opening across the horizon */
            const float spread = 32.0f + v * 340.0f;
            strokeWidth(6.0f); strokeColor(hlo);
            beginPath(); moveTo(cx, 0); lineTo(cx - spread, hy); moveTo(cx, 0); lineTo(cx + spread, hy); stroke();
            strokeWidth(2.2f); strokeColor(pri);
            beginPath(); moveTo(cx, 0); lineTo(cx - spread, hy); moveTo(cx, 0); lineTo(cx + spread, hy); stroke();
            beginPath(); moveTo(cx - spread, hy); lineTo(cx + spread, hy); strokeWidth(2.0f); strokeColor(hot); stroke();
            beginPath();
            moveTo(cx, 0); lineTo(cx - spread, hy); lineTo(cx + spread, hy); closePath();
            fillColor(Color(pal.pri, a * 0.14f));
            fill();
        } else if (theme == 2) {
            /* 1982: Master Control Program segmented glowing cone */
            const float cw = 36.0f + v * 170.0f;
            for (int i = 0; i < 7; ++i) {
                const float y  = 12.0f + static_cast<float>(i) * 9.5f;
                const float rw = cw * (1.0f - static_cast<float>(i) * 0.085f);
                beginPath();
                rect(cx - rw, y, rw * 2.0f, 5.0f);
                fillColor((i & 1) ? Color(pri, a * 0.65f) : Color(mcp, a * 0.80f));
                fill();
            }
            beginPath();
            rect(cx - cw * 0.34f, 36.0f, cw * 0.68f, 6.0f);
            fillColor(hot);
            fill();
        } else {
            /* LEGACY: Grid portal gates opening symmetrically */
            const float gap = 24.0f + v * 320.0f;
            beginPath();
            rect(cx - gap, 6.0f, gap * 2.0f, hy - 6.0f);
            fillColor(Color(pal.pri, a * 0.10f));
            fill();
            beginPath();
            rect(cx - gap - 4.0f, 4.0f, 8.0f, hy - 4.0f);
            rect(cx + gap - 4.0f, 4.0f, 8.0f, hy - 4.0f);
            fillColor(pri);
            fill();
            beginPath();
            rect(cx - gap - 1.5f, 4.0f, 3.0f, hy - 4.0f);
            rect(cx + gap - 1.5f, 4.0f, 3.0f, hy - 4.0f);
            fillColor(hot);
            fill();
        }
    } else if (fViz.fxParam == P_PULSE) {
        const float cy = hy + 58.0f;
        if (theme == 1) {
            /* ARES: Rotating triangular laser Identity Disc */
            const float r = 24.0f + v * 46.0f;
            beginPath();
            for (int i = 0; i < 3; ++i) {
                const float ang = ph + static_cast<float>(i) * 2.0943951f;
                const float px = cx + std::sin(ang) * r;
                const float py = cy - std::cos(ang) * r * 0.78f;
                if (i == 0) moveTo(px, py); else lineTo(px, py);
            }
            closePath();
            strokeWidth(6.0f); strokeColor(hlo); stroke();
            strokeWidth(2.4f); strokeColor(pri); stroke();

            beginPath();
            for (int i = 0; i < 3; ++i) {
                const float ang = -ph * 1.4f + static_cast<float>(i) * 2.0943951f;
                const float px = cx + std::sin(ang) * r * 0.54f;
                const float py = cy - std::cos(ang) * r * 0.42f;
                if (i == 0) moveTo(px, py); else lineTo(px, py);
            }
            closePath();
            strokeWidth(1.8f); strokeColor(sec); stroke();
        } else if (theme == 2) {
            /* 1982: Classic blue disc ring + flashing Bit YES/NO octahedron */
            const float r = 22.0f + v * 40.0f;
            const bool yes = ((static_cast<int>(fTime * 10.0f)) & 1) != 0;
            for (int i = 0; i < 8; ++i) {
                const float a0 = ph + static_cast<float>(i) * 0.785398f;
                beginPath();
                arc(cx, cy, r, a0, a0 + 0.56f, CW);
                strokeWidth(3.2f);
                strokeColor(pri);
                stroke();
            }
            const float br = (yes ? 0.62f : 0.42f) * r;
            const Color bc = yes ? sec : mcp;
            beginPath();
            moveTo(cx, cy - br); lineTo(cx + br, cy);
            lineTo(cx, cy + br); lineTo(cx - br, cy); closePath();
            fillColor(Color(bc, a * 0.30f)); fill();
            strokeWidth(2.4f); strokeColor(bc); stroke();
            if (yes) {
                beginPath();
                moveTo(cx - br * 0.68f, cy - br * 0.68f); lineTo(cx + br * 0.68f, cy + br * 0.68f);
                moveTo(cx + br * 0.68f, cy - br * 0.68f); lineTo(cx - br * 0.68f, cy + br * 0.68f);
                strokeWidth(1.6f); strokeColor(hot); stroke();
            }
        } else {
            /* LEGACY: Dual-ring glowing Identity Disc */
            const float r = 22.0f + v * 46.0f;
            for (int i = 0; i < 8; ++i) {
                const float a0 = ph + static_cast<float>(i) * 0.785398f;
                beginPath();
                arc(cx, cy, r, a0, a0 + 0.60f, CW);
                strokeWidth(5.5f); strokeColor(hlo); stroke();
                strokeWidth(2.2f); strokeColor(pri); stroke();
                beginPath();
                arc(cx, cy, r - 9.0f, -ph + a0, -ph + a0 + 0.46f, CW);
                strokeWidth(1.8f); strokeColor(hot); stroke();
            }
        }
    } else if (fViz.fxParam == P_REVERB) {
        if (theme == 1) {
            /* ARES: Monolithic rectangular perspective tunnel */
            for (int i = 0; i < 5; ++i) {
                const float fi = static_cast<float>(i);
                const float hw = 48.0f + fi * (26.0f + v * 42.0f);
                const float hh = 18.0f + fi * (9.0f + v * 16.0f);
                beginPath();
                rect(cx - hw, hy - hh * 0.65f, hw * 2.0f, hh * 1.45f);
                strokeWidth(i == 0 ? 2.4f : 1.5f);
                strokeColor((i & 1) ? sec : pri);
                stroke();
            }
        } else if (theme == 2) {
            /* 1982: Classic Recognizer silhouette hovering over stepped echo ripples */
            const float ry = 26.0f - v * 14.0f;
            strokeWidth(2.4f); strokeColor(pri);
            beginPath(); rect(cx - 54.0f, ry, 108.0f, 16.0f); fillColor(Color(pal.panel, a * 0.7f)); fill(); stroke();
            beginPath(); rect(cx - 24.0f, ry + 5.0f, 48.0f, 6.0f); fillColor(mcp); fill();
            beginPath(); rect(cx - 48.0f, ry + 16.0f, 18.0f, 34.0f); fillColor(Color(pal.panel, a * 0.65f)); fill(); stroke();
            beginPath(); rect(cx + 30.0f, ry + 16.0f, 18.0f, 34.0f); fillColor(Color(pal.panel, a * 0.65f)); fill(); stroke();
            for (int i = 0; i < 4; ++i) {
                const float ew = 70.0f + static_cast<float>(i) * (45.0f + v * 65.0f);
                const float ey = hy + 18.0f + static_cast<float>(i) * 24.0f;
                beginPath();
                moveTo(cx - ew, ey); lineTo(cx + ew, ey);
                strokeWidth(i == 0 ? 2.4f : 1.4f);
                strokeColor(Color(i == 0 ? hot : pri, a * (1.0f - static_cast<float>(i) * 0.18f)));
                stroke();
            }
        } else {
            /* LEGACY: Concentric Digital Cathedral arches rising from horizon */
            for (int i = 0; i < 5; ++i) {
                const float fi = static_cast<float>(i);
                const float r  = 38.0f + fi * (36.0f + v * 58.0f);
                beginPath();
                arc(cx, hy + 4.0f, r, 3.14159265f, 6.2831853f, CW);
                strokeWidth(i == 0 ? 3.2f : 1.8f);
                strokeColor(Color(i == 0 ? hot : pri, a * (1.0f - fi * 0.15f)));
                stroke();
            }
        }
    } else if (fViz.fxParam == P_DETUNE) {
        const float dx = 28.0f + v * 350.0f;
        if (theme == 1) {
            /* ARES: Horizontal glitch / data fracture bands */
            for (int i = 0; i < 8; ++i) {
                const float y  = 32.0f + static_cast<float>(i) * 18.0f;
                const float sh = ((i & 1) ? dx : -dx) * 0.45f;
                beginPath();
                rect(cx + sh - 90.0f, y, 180.0f, 3.0f);
                fillColor((i & 1) ? sec : pri);
                fill();
                beginPath();
                rect(cx - sh - 55.0f, y + 4.0f, 110.0f, 1.5f);
                fillColor(hot);
                fill();
            }
        } else if (theme == 2) {
            /* 1982: Twin stepped CRT rails spreading left & right */
            beginPath();
            moveTo(cx - dx, hy + 8.0f); lineTo(cx - dx, kArenaH - 28.0f);
            moveTo(cx - dx, hy + 48.0f); lineTo(cx - dx + 26.0f, hy + 48.0f);
            strokeWidth(3.0f); strokeColor(pri); stroke();
            beginPath();
            moveTo(cx + dx, hy + 8.0f); lineTo(cx + dx, kArenaH - 28.0f);
            moveTo(cx + dx, hy + 68.0f); lineTo(cx + dx - 26.0f, hy + 68.0f);
            strokeWidth(3.0f); strokeColor(sec); stroke();
            beginPath(); rect(cx - dx - 5.0f, hy + 43.0f, 10.0f, 10.0f); fillColor(hot); fill();
            beginPath(); rect(cx + dx - 5.0f, hy + 63.0f, 10.0f, 10.0f); fillColor(sec); fill();
        } else {
            /* LEGACY: Symmetric cyan & amber holographic stereo chevrons */
            strokeWidth(5.5f); strokeColor(hlo);
            beginPath(); moveTo(cx - dx, hy + 10.0f); lineTo(cx - dx - 26.0f, hy + 56.0f); lineTo(cx - dx, hy + 102.0f); stroke();
            strokeWidth(2.4f); strokeColor(pri); stroke();
            strokeWidth(5.5f); strokeColor(Color(pal.secHalo, a * 0.72f));
            beginPath(); moveTo(cx + dx, hy + 10.0f); lineTo(cx + dx + 26.0f, hy + 56.0f); lineTo(cx + dx, hy + 102.0f); stroke();
            strokeWidth(2.4f); strokeColor(sec); stroke();
        }
    }

    /* Compact top-center knob readout badge */
    const char* name = (fViz.fxParam == P_CUTOFF) ? "CUTOFF"
                     : (fViz.fxParam == P_PULSE)  ? "PULSE"
                     : (fViz.fxParam == P_REVERB) ? "SPACE" : "DETUNE";
    char lbl[24];
    std::snprintf(lbl, sizeof(lbl), "%s  %d%%", name, static_cast<int>(std::lround(v * 100.0f)));
    drawChamferBox(cx - 58.0f, 10.0f, 116.0f, 24.0f, 4.0f, Color(pal.panel, a * 0.92f), pri, 1.4f);
    fontFaceId(fFontBold);
    fontSize(10.5f);
    textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
    fillColor(hot);
    text(cx, 22.5f, lbl);
}

void GridUI::drawArena()
{
    const bool frz  = (fTel.frozen != 0);
    const int curScene = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);
    const int theme = en_scene_theme(curScene);
    const UiPalette pal = getPalette(theme);
    const Color accent    = frz ? kColClu      : pal.pri;
    const Color accentHot = frz ? kColCluHot   : pal.hot;
    const Color bloom     = frz ? kColCluBloom : pal.bloom;
    const Color halo      = frz ? kColCluHalo  : pal.halo;
    const Color pPanel    = pal.panel;
    const Color pGrid     = pal.grid;
    const Color pGridHi   = pal.gridHi;
    const Color pDim      = pal.dim;
    const Color pSec      = pal.sec;
    const Color pSecHot   = pal.secHot;
    const Color pSecHalo  = pal.secHalo;
    const Color pSecBloom = pal.secBloom;

    save();
    translate(kArenaX, kArenaY);
    drawChamferBox(0, 0, kArenaW, kArenaH, 8.0f, kColBg, halo, 1.5f);
    intersectScissor(2, 2, kArenaW - 4, kArenaH - 4);

    /* 1. Atmospheric Sky Gradient */
    {
        Paint sky = linearGradient(0, 0, 0, LightCyclesViz::kHorizY,
                                   frz ? Color(28, 10, 0) : pal.skyTop,
                                   frz ? Color(68, 24, 0) : pal.skyHor);
        beginPath();
        rect(0, 0, kArenaW, LightCyclesViz::kHorizY);
        fillPaint(sky);
        fill();
    }

    /* Distant neon skyline silhouettes */
    {
        const Color bldg = frz ? Color(32, 12, 0) : (theme == 1 ? Color(30, 3, 9) : (theme == 2 ? Color(6, 16, 48) : Color(0, 22, 44)));
        const Color win  = frz ? kColCluHalo : pGridHi;
        const float towers[][4] = {
            {44, 46, 38, 36}, {92, 28, 32, 54}, {132, 52, 44, 30}, {188, 36, 26, 46},
            {722, 40, 34, 42}, {766, 22, 42, 60}, {818, 44, 38, 38}, {866, 32, 32, 50}
        };
        for (const auto& t : towers) {
            beginPath();
            rect(t[0], t[1], t[2], t[3]);
            fillColor(bldg);
            fill();
            beginPath();
            rect(t[0] + t[2] * 0.42f, t[1] + 6, 3, t[3] - 10);
            fillColor(win);
            fill();
        }
    }

    /* Iconic Center Portal Beam driven by Pad + Data Sparks */
    {
        const float beamAmt = clampf(fTel.padLevel * 0.7f + fTel.sparkGlow * 0.8f, 0.08f, 1.0f);
        const float cx = kArenaW * 0.5f;
        Paint bp = linearGradient(cx - 32, 0, cx + 32, 0, Color(0, 0, 0, 0.0f), Color(0, 0, 0, 0.0f));
        (void)bp;
        beginPath();
        rect(cx - 18.0f * beamAmt, 0, 36.0f * beamAmt, LightCyclesViz::kHorizY);
        fillColor(Color(accent, beamAmt * 0.22f));
        fill();
        beginPath();
        rect(cx - 3.0f, 0, 6.0f, LightCyclesViz::kHorizY);
        fillColor(Color(accent, beamAmt * 0.75f));
        fill();
        beginPath();
        rect(cx - 1.0f, 0, 2.0f, LightCyclesViz::kHorizY);
        fillColor(Color(accentHot, beamAmt));
        fill();
    }

    /* Twinkling Data Spark stars */
    for (int i = 0; i < LightCyclesViz::kNStars; ++i) {
        const auto& st = fViz.star[i];
        if (st.ttl <= 0.0f) continue;
        const float a = clampf(st.ttl / 34.0f, 0.0f, 1.0f);
        beginPath();
        circle(st.x, st.y, 1.8f + a * 1.4f);
        fillColor(Color(accentHot, a));
        fill();
        strokeColor(Color(accent, a * 0.6f));
        strokeWidth(1.0f);
        beginPath();
        moveTo(st.x - 6, st.y); lineTo(st.x + 6, st.y);
        moveTo(st.x, st.y - 6); lineTo(st.x, st.y + 6);
        stroke();
    }

    /* 2. Glossy Floor Horizon Fade */
    {
        Paint fg = linearGradient(0, LightCyclesViz::kHorizY, 0, LightCyclesViz::kHorizY + 48.0f,
                                  Color(accent, 0.24f), Color(0, 0, 0, 0.0f));
        beginPath();
        rect(0, LightCyclesViz::kHorizY, kArenaW, 48.0f);
        fillPaint(fg);
        fill();
    }

    /* 3. Mirror-reflected 24-bar symmetric Horizon Spectrum */
    {
        const float cx = kArenaW * 0.5f;
        for (int i = 0; i < 12; ++i) {
            const float e  = clampf(fTel.spec[i] * 1.15f, 0.0f, 1.0f);
            const float bh = e * 54.0f;
            const float xl = cx - 22.0f - static_cast<float>(i) * 24.0f;
            const float xr = cx + 8.0f  + static_cast<float>(i) * 24.0f;
            if (bh > 1.0f) {
                Paint sg = linearGradient(0, LightCyclesViz::kHorizY - bh, 0, LightCyclesViz::kHorizY,
                                          accentHot, Color(accent, 0.35f));
                beginPath();
                rect(xl, LightCyclesViz::kHorizY - bh, 14.0f, bh);
                rect(xr, LightCyclesViz::kHorizY - bh, 14.0f, bh);
                fillPaint(sg);
                fill();

                beginPath();
                rect(xl, LightCyclesViz::kHorizY - bh, 14.0f, 2.0f);
                rect(xr, LightCyclesViz::kHorizY - bh, 14.0f, 2.0f);
                fillColor(accentHot);
                fill();

                /* Reflection */
                beginPath();
                rect(xl, LightCyclesViz::kHorizY + 2.0f, 14.0f, bh * 0.36f);
                rect(xr, LightCyclesViz::kHorizY + 2.0f, 14.0f, bh * 0.36f);
                fillColor(Color(accent, 0.14f));
                fill();
            }
        }
    }

    /* 4. 3D Perspective Grid Floor */
    {
        const float gGlow = clampf(fTel.bassLevel * 0.7f + fTel.arpGlow * 0.8f + fViz.knobRipple * 0.6f + fViz.shockWave * 0.5f, 0.0f, 1.0f);
        const Color gCol  = frz ? Color(140, 60, 0, 0.55f + 0.35f * gGlow)
                                : (theme == 1 ? Color(static_cast<int>(110 + 135 * gGlow), static_cast<int>(8 + 18 * gGlow), static_cast<int>(20 + 24 * gGlow), 0.76f)
                                : (theme == 2 ? Color(static_cast<int>(22 + 34 * gGlow), static_cast<int>(78 + 76 * gGlow), static_cast<int>(175 + 80 * gGlow), 0.82f)
                                              : Color(0, static_cast<int>(76 + 96 * gGlow), static_cast<int>(115 + 120 * gGlow), 0.74f)));

        strokeWidth(1.2f);
        for (int i = -8; i <= 8; ++i) {
            const float xTop = kArenaW * 0.5f + static_cast<float>(i) * 32.0f;
            const float xBot = kArenaW * 0.5f + static_cast<float>(i) * 142.0f;
            beginPath();
            moveTo(xTop, LightCyclesViz::kHorizY);
            lineTo(xBot, kArenaH);
            strokeColor(i == 0 ? Color(accent, 0.78f) : gCol);
            stroke();
        }
        const float phase = frz ? 0.35f : fTel.beatPhase;
        for (int i = 0; i < 9; ++i) {
            const float t = (static_cast<float>(i) + phase) / 9.0f;
            const float y = LightCyclesViz::kHorizY + 2.0f + t * t * (kArenaH - LightCyclesViz::kHorizY - 2.0f);
            beginPath();
            moveTo(0, y);
            lineTo(kArenaW, y);
            strokeColor(Color(gCol, 0.25f + 0.75f * t));
            stroke();
        }

        /* Subtle CRT scanlines on TRON (1982) sky */
        if (theme == 2) {
            beginPath();
            for (float sy = 2.0f; sy < LightCyclesViz::kHorizY; sy += 3.0f) {
                rect(0.0f, sy, kArenaW, 1.0f);
            }
            fillColor(Color(0, 0, 0, 0.14f));
            fill();
        }

        /* Expanding horizontal shockwave scanline on knobs / buttons / keys */
        if (fViz.shockWave > 0.01f) {
            const float prog = 1.0f - fViz.shockWave;
            const float sy   = LightCyclesViz::kHorizY + 2.0f + prog * (kArenaH - LightCyclesViz::kHorizY - 4.0f);
            const Color swCol = (frz || (theme == 0 && fViz.shockAmber)) ? kColClu : (fViz.shockAmber ? pSec : accent);
            const Color swHot = (frz || (theme == 0 && fViz.shockAmber)) ? kColCluHot : (fViz.shockAmber ? pSecHot : accentHot);
            beginPath();
            rect(0, sy - 4.0f, kArenaW, 8.0f);
            fillColor(Color(swCol, fViz.shockWave * 0.32f));
            fill();
            beginPath();
            rect(0, sy - 1.0f, kArenaW, 2.0f);
            fillColor(Color(swHot, fViz.shockWave * 0.92f));
            fill();
        }
    }

    /* Blazing Neon Horizon Beam */
    beginPath();
    rect(0, LightCyclesViz::kHorizY - 4.0f, kArenaW, 8.0f);
    fillColor(bloom);
    fill();
    beginPath();
    rect(0, LightCyclesViz::kHorizY - 1.5f, kArenaW, 3.0f);
    fillColor(accent);
    fill();
    beginPath();
    rect(0, LightCyclesViz::kHorizY - 0.5f, kArenaW, 1.0f);
    fillColor(accentHot);
    fill();

    /* 5. Dual Reactive Light Cycles */
    auto drawBike = [&](const LightCyclesViz::Bike& b, Color cBloom, Color cHalo, Color cCore, Color cHot) {
        const float boostW = 1.0f + fViz.turbo * 0.45f + b.glow * 0.25f;
        if (b.tn >= 2) {
            for (int i = 0; i < b.tn - 1; ++i) {
                const float age = static_cast<float>(i + 1) / static_cast<float>(b.tn);
                beginPath();
                moveTo(b.tx[i], b.ty[i]);
                lineTo(b.tx[i + 1], b.ty[i + 1]);
                strokeWidth(7.0f * boostW); strokeColor(Color(cBloom, age * 0.70f)); stroke();
                strokeWidth(3.5f * boostW); strokeColor(Color(cHalo,  age * 0.90f)); stroke();
                strokeWidth(1.6f * boostW); strokeColor(Color(cCore,  age));         stroke();
            }
        }
        /* Headlight flare */
        const float hr = 18.0f + b.glow * 12.0f + fViz.turbo * 8.0f;
        Paint hp = radialGradient(b.x, b.y, 1.0f, hr, Color(cHot, 0.98f), Color(cCore, 0.0f));
        beginPath();
        circle(b.x, b.y, hr + 4.0f);
        fillPaint(hp);
        fill();
        beginPath();
        circle(b.x, b.y, 3.8f + fViz.turbo * 1.4f);
        fillColor(cHot);
        fill();
    };

    drawBike(fViz.bike[1], pSecBloom, pSecHalo, pSec, pSecHot);
    drawBike(fViz.bike[0], bloom, halo, accent, accentHot);

    /* Per-knob exclusive TRON era animation (CUTOFF / PULSE / SPACE / DETUNE) */
    drawArenaKnobFx(theme, frz, pal);

    /* Derezzed Impact Diamond + Shards */
    if (fViz.sparkTtl > 0.0f) {
        const float r = (18.0f - fViz.sparkTtl) * 3.0f;
        const float a = clampf(fViz.sparkTtl / 18.0f, 0.0f, 1.0f);
        beginPath();
        moveTo(fViz.sparkX,     fViz.sparkY - r);
        lineTo(fViz.sparkX + r, fViz.sparkY);
        lineTo(fViz.sparkX,     fViz.sparkY + r);
        lineTo(fViz.sparkX - r, fViz.sparkY);
        closePath();
        strokeWidth(2.0f);
        strokeColor(Color((static_cast<int>(fViz.sparkTtl) & 1) ? pSec : accentHot, a));
        stroke();
    }
    for (int i = 0; i < LightCyclesViz::kNShards; ++i) {
        const auto& sh = fViz.shard[i];
        if (sh.ttl <= 0.0f) continue;
        const float a = clampf(sh.ttl / 20.0f, 0.0f, 1.0f);
        beginPath();
        rect(sh.x - 1.5f, sh.y - 1.5f, 3.0f, 3.0f);
        fillColor(Color(sh.isClu ? pSecHot : accentHot, a));
        fill();
    }

    /* 6. Corner HUD Badges (Chord, Scale, Status) */
    {
        const char* cname = fTel.chordName[0] ? fTel.chordName : "Dm";
        drawChamferBox(12, 10, 96, 30, 5, pPanel, accent, 1.4f);
        fontFaceId(fFontBold);
        fontSize(17.0f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(accentHot);
        text(60, 25, cname);

        const int rootPc = clampi(static_cast<int>(std::lround(fValues[P_ROOT])), 0, 11);
        const int scIdx  = clampi(static_cast<int>(std::lround(fValues[P_SCALE])), 0, EN_NSCALES - 1);
        char sbuf[32];
        std::snprintf(sbuf, sizeof(sbuf), "%s %s  ·  %d BPM",
                      EN_NOTE_NAME[rootPc], EN_SCALE_NAME[scIdx],
                      static_cast<int>(std::lround(fValues[P_TEMPO])));
        fontFaceId(fFontReg);
        fontSize(11.0f);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fillColor(kColText);
        text(118, 25, sbuf);

        const char* badge = frz ? "CATHEDRAL FROZEN"
                          : (fTel.playing ? (theme == 1 ? "ARES PULSE ACTIVE" : (theme == 2 ? "1982 8-BIT ACTIVE" : "LIGHT PULSE ACTIVE"))
                                          : (theme == 1 ? "ARES STANDBY" : (theme == 2 ? "1982 STANDBY" : "STANDBY")));
        drawChamferBox(kArenaW - 156, 10, 144, 24, 4, pPanel, frz ? kColClu : pGridHi, 1.2f);
        fontFaceId(fFontBold);
        fontSize(10.0f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(frz ? kColCluHot : (fTel.playing ? accentHot : pDim));
        text(kArenaW - 84, 22, badge);

        /* Active FM-1 controller section pill */
        const int activeView = clampi(static_cast<int>(fTel.activeView), 0, kFm1ViewCount - 1);
        char vbuf[28];
        std::snprintf(vbuf, sizeof(vbuf), "FM-1: %s (K1-K4)", kFm1ViewShort[activeView]);
        drawChamferBox(kArenaW - 294, 10, 132, 24, 4, Color(accent, 0.14f), accent, 1.3f);
        fontFaceId(fFontBold);
        fontSize(9.2f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(accentHot);
        text(kArenaW - 228, 22, vbuf);
    }

    /* 7. Bottom 16-step Light Pulse Strip + Live Peak Meter inside Arena */
    {
        for (int s = 0; s < 16; ++s) {
            const float sx = 12.0f + static_cast<float>(s) * 26.0f;
            const float sy = kArenaH - 19.0f;
            const bool active = ((fTel.arpMask >> s) & 1u) != 0u;
            const bool now    = (fTel.playing != 0) && (fTel.arpStep == static_cast<uint8_t>(s));
            beginPath();
            rect(sx, sy, 22.0f, 10.0f);
            fillColor(now ? pSec : (active ? Color(accent, 0.42f) : Color(theme == 1 ? 26 : 10, theme == 1 ? 8 : (theme == 2 ? 18 : 22), theme == 1 ? 12 : (theme == 2 ? 48 : 32), 0.85f)));
            fill();
            strokeWidth(1.0f);
            strokeColor(now ? pSecHot : (active ? accent : pGrid));
            stroke();
        }
        /* Output Peak Bar */
        const float px = kArenaW - 178.0f;
        const float py = kArenaH - 19.0f;
        drawChamferBox(px, py, 166.0f, 10.0f, 2.0f, kColBg, pGridHi, 1.0f);
        const float pk = clampf(fTel.outPeak, 0.0f, 1.0f);
        if (pk > 0.01f) {
            beginPath();
            rect(px + 2.0f, py + 2.0f, pk * 162.0f, 6.0f);
            fillColor(pk > 0.82f ? kColClu : accent);
            fill();
        }
    }

    resetScissor();
    restore();
}

void GridUI::drawKnobControl(const Control& ctl, bool hot, Color accent, Color accentHot, int fm1Slot)
{
    int lo, hi, def;
    getParamRange(ctl.paramIndex, lo, hi, def);
    const int val   = clampi(static_cast<int>(std::lround(fValues[ctl.paramIndex])), lo, hi);
    const float norm = (hi > lo) ? static_cast<float>(val - lo) / static_cast<float>(hi - lo) : 0.0f;
    const float cx   = ctl.x + ctl.w * 0.5f;
    const float cy   = ctl.y + 40.0f;
    const float r    = 20.0f;

    const float a0    = 0.75f * 3.14159265f;
    const float sweep = 1.50f * 3.14159265f;
    const float av    = a0 + sweep * norm;
    const bool bipolar = (lo < 0);

    const int curScene = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);
    const UiPalette pal = getPalette(en_scene_theme(curScene));
    const Color pGrid    = pal.grid;
    const Color pGridHi  = pal.gridHi;
    const Color pPanelHi = pal.panelHi;
    const Color pDim     = pal.dim;
    const Color pHotCol  = pal.sec;
    const Color pHotTxt  = pal.secHot;

    if (hot) {
        drawChamferBox(ctl.x, ctl.y, ctl.w, ctl.h, 4.0f, Color(pHotCol, 0.16f), pHotCol, 1.2f);
    } else if (fm1Slot > 0) {
        drawChamferBox(ctl.x, ctl.y, ctl.w, ctl.h, 4.0f, Color(accent, 0.07f), Color(accent, 0.55f), 1.0f);
    }

    if (fm1Slot > 0) {
        char kb[4];
        std::snprintf(kb, sizeof(kb), "K%d", fm1Slot);
        beginPath();
        rect(ctl.x + 2.0f, ctl.y + 2.0f, 16.0f, 10.0f);
        fillColor(Color(accent, 0.85f));
        fill();
        fontFaceId(fFontBold);
        fontSize(7.5f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(kColBg);
        text(ctl.x + 10.0f, ctl.y + 7.2f, kb);
    }

    /* Label */
    fontFaceId(fFontBold);
    fontSize(9.5f);
    textAlign(ALIGN_CENTER | ALIGN_TOP);
    fillColor(hot ? pHotTxt : (fm1Slot > 0 ? accentHot : pDim));
    text(cx + (fm1Slot > 0 ? 5.0f : 0.0f), ctl.y + 3.0f, ctl.label);

    /* Track arc */
    beginPath();
    arc(cx, cy, r, a0, a0 + sweep, CW);
    strokeWidth(4.5f);
    lineCap(ROUND);
    strokeColor(pGrid);
    stroke();

    /* Active arc */
    const float alo = bipolar ? (norm < 0.5f ? av : a0 + sweep * 0.5f) : a0;
    const float ahi = bipolar ? (norm < 0.5f ? a0 + sweep * 0.5f : av) : av;
    if (ahi - alo > 0.01f) {
        beginPath();
        arc(cx, cy, r, alo, ahi, CW);
        strokeWidth(6.5f);
        strokeColor(Color(hot ? pHotCol : accent, 0.30f));
        stroke();
        strokeWidth(3.8f);
        strokeColor(hot ? pHotCol : accent);
        stroke();
    }

    /* Center dark dial + indicator dot */
    beginPath();
    circle(cx, cy, r - 6.0f);
    fillColor(pPanelHi);
    fill();
    strokeWidth(1.0f);
    strokeColor(hot ? pHotCol : pGridHi);
    stroke();

    const float ix = cx + std::cos(av) * (r - 1.0f);
    const float iy = cy + std::sin(av) * (r - 1.0f);
    beginPath();
    circle(ix, iy, 3.2f);
    fillColor(accentHot);
    fill();

    /* Value readout */
    char buf[20];
    formatParamValue(ctl.paramIndex, val, buf, sizeof(buf));
    fontFaceId(fFontBold);
    fontSize(11.0f);
    textAlign(ALIGN_CENTER | ALIGN_BOTTOM);
    fillColor(hot ? pHotTxt : kColText);
    text(cx, ctl.y + ctl.h - 4.0f, buf);
}

void GridUI::drawSelectorControl(const Control& ctl, bool hot, Color accent, Color accentHot, int fm1Slot)
{
    int lo, hi, def;
    getParamRange(ctl.paramIndex, lo, hi, def);
    const int val = clampi(static_cast<int>(std::lround(fValues[ctl.paramIndex])), lo, hi);
    const int curScene = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);
    const UiPalette pal = getPalette(en_scene_theme(curScene));
    const Color pDim    = pal.dim;
    const Color pHotCol = pal.sec;
    const Color pHotTxt = pal.secHot;
    char buf[20];
    formatParamValue(ctl.paramIndex, val, buf, sizeof(buf));

    if (fm1Slot > 0) {
        char kb[4];
        std::snprintf(kb, sizeof(kb), "K%d", fm1Slot);
        beginPath();
        rect(ctl.x, ctl.y + 1.0f, 16.0f, 10.0f);
        fillColor(Color(accent, 0.85f));
        fill();
        fontFaceId(fFontBold);
        fontSize(7.5f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(kColBg);
        text(ctl.x + 8.0f, ctl.y + 6.2f, kb);
    }

    fontFaceId(fFontBold);
    fontSize(9.5f);
    textAlign(ALIGN_CENTER | ALIGN_TOP);
    fillColor(hot ? pHotTxt : (fm1Slot > 0 ? accentHot : pDim));
    text(ctl.x + ctl.w * 0.5f + (fm1Slot > 0 ? 5.0f : 0.0f), ctl.y + 2.0f, ctl.label);

    drawChamferBox(ctl.x, ctl.y + 16.0f, ctl.w, 30.0f, 4.0f,
                   hot ? Color(pHotCol, 0.28f) : Color(pal.panelHi, 0.92f),
                   hot ? pHotCol : accent, (hot || fm1Slot > 0) ? 1.7f : 1.1f);
    fontFaceId(fFontBold);
    fontSize(10.5f);
    textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
    fillColor(hot ? pHotTxt : accentHot);
    text(ctl.x + ctl.w * 0.5f, ctl.y + 31.5f, buf);
}

void GridUI::drawControlDeck()
{
    const bool frz = (fTel.frozen != 0);
    const int curScene = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);
    const int theme = en_scene_theme(curScene);
    const UiPalette pal = getPalette(theme);
    const Color pPanel    = pal.panel;
    const Color pGrid     = pal.grid;
    const Color pGridHi   = pal.gridHi;
    const Color accent    = frz ? kColClu    : pal.pri;
    const Color accentHot = frz ? kColCluHot : pal.hot;
    const int activeView  = clampi(static_cast<int>(fTel.activeView), 0, kFm1ViewCount - 1);
    const int activePanel = kFm1ViewPanel[activeView];

    struct Section { float x, w; const char* title; };
    const Section sections[5] = {
        { 12,  204, theme == 2 ? "1982 PAD" : (theme == 1 ? "ARES PAD" : "LEGACY PAD") },
        { 224, 148, "GRID BASS" },
        { 380, 148, "LIGHT PULSE" },
        { 536, 204, theme == 2 ? "82 DIGITAL ROOM" : "DIGITAL CATHEDRAL" },
        { 748, 200, "IDENTITY DISC / SYS" },
    };

    for (int si = 0; si < 5; ++si) {
        const auto& s = sections[si];
        const bool isActive = (si == activePanel);
        if (isActive) {
            drawChamferBox(s.x - 1.5f, 294.5f, s.w + 3.0f, 229.0f, 8, Color(accent, 0.08f), Color(accent, 0.45f), 2.8f);
        }
        drawChamferBox(s.x, 296, s.w, 226, 7, isActive ? Color(pal.panelHi, 0.96f) : pPanel,
                       isActive ? accent : (frz ? kColCluHalo : pGridHi), isActive ? 2.1f : 1.3f);
        fontFaceId(fFontBold);
        fontSize(10.0f);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fillColor(isActive ? accentHot : accent);
        text(s.x + 11, 309, s.title);
        if (isActive) {
            char pill[16];
            std::snprintf(pill, sizeof(pill), "FM-1: %s", kFm1ViewShort[activeView]);
            const float pw = 62.0f;
            drawChamferBox(s.x + s.w - pw - 8.0f, 300.0f, pw, 16.0f, 3.0f, Color(accent, 0.25f), accent, 1.1f);
            fontSize(7.8f);
            textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
            fillColor(accentHot);
            text(s.x + s.w - pw * 0.5f - 8.0f, 308.5f, pill);
        }
        beginPath();
        moveTo(s.x + 8, 320);
        lineTo(s.x + s.w - 8, 320);
        strokeWidth(isActive ? 1.5f : 1.0f);
        strokeColor(isActive ? accent : pGrid);
        stroke();
    }

    for (int i = 0; i < fControlCount; ++i) {
        const bool hot = (i == fDragCtrl || i == fHoverCtrl);
        int fm1Slot = 0;
        for (int s = 0; s < 4; ++s) {
            if (kFm1ViewKnob[activeView][s] == static_cast<int>(fControls[i].paramIndex)) {
                fm1Slot = s + 1;
                break;
            }
        }
        if (fControls[i].isSelector)
            drawSelectorControl(fControls[i], hot, accent, accentHot, fm1Slot);
        else
            drawKnobControl(fControls[i], hot, accent, accentHot, fm1Slot);
    }
}

void GridUI::drawKeyboard()
{
    int whiteCount = 0;
    for (int i = 0; i < kKbdKeys; ++i)
        if (!isBlackKey((kKbdBase + i) % 12)) ++whiteCount;
    const float ww = kKbdW / static_cast<float>(whiteCount);
    const float bw = ww * 0.64f;
    const float bh = kKbdH * 0.58f;

    uint32_t chordMask = 0u;
    uint32_t exactChordLow = 0u, exactChordHigh = 0u;
    for (int i = 0; i < EN_NPAD; ++i) {
        const int cm = static_cast<int>(fTel.chord[i]);
        chordMask |= 1u << (cm % 12);
        const int rel = cm - kKbdBase;
        if (rel >= 0 && rel < 32) exactChordLow |= (1u << rel);
        else if (rel >= 32 && rel < 64) exactChordHigh |= (1u << (rel - 32));
    }
    const int arpMidi = static_cast<int>(fTel.arpNote);
    const int arpPc   = (arpMidi > 0) ? (arpMidi % 12) : -1;
    const int curScene = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);
    const int theme = en_scene_theme(curScene);
    const UiPalette pal = getPalette(theme);
    const Color pPri   = pal.pri;
    const Color pHot   = pal.hot;
    const Color pGrid  = pal.grid;
    const Color pGHi   = pal.gridHi;
    const Color pSec   = pal.sec;
    const Color pSHot  = pal.secHot;
    const Color wIdleTop = (theme == 1) ? Color(28, 7, 13) : (theme == 2 ? Color(9, 20, 48) : Color(8, 22, 34));
    const Color wIdleBot = (theme == 1) ? Color(16, 4, 8)  : (theme == 2 ? Color(5, 11, 28) : Color(4, 12, 20));
    const Color wCh      = (theme == 1) ? Color(68, 10, 20) : (theme == 2 ? Color(14, 48, 104) : Color(4, 46, 68));
    const Color wChEx    = (theme == 1) ? Color(110, 14, 28) : (theme == 2 ? Color(20, 74, 152) : Color(0, 78, 110));
    const Color wArp     = (theme == 1) ? Color(220, 22, 42) : (theme == 2 ? Color(40, 152, 255) : Color(0, 182, 210));
    const Color bCh      = (theme == 1) ? Color(110, 14, 28) : (theme == 2 ? Color(20, 76, 160) : Color(0, 84, 112));

    auto isExactChord = [&](int midi) {
        const int rel = midi - kKbdBase;
        if (rel >= 0 && rel < 32) return ((exactChordLow >> rel) & 1u) != 0u;
        if (rel >= 32 && rel < 64) return ((exactChordHigh >> (rel - 32)) & 1u) != 0u;
        return false;
    };
    auto isMidiHeld = [&](int midi) {
        return midi >= 0 && midi < 128 && ((fTel.liveNotes[midi >> 3] >> (midi & 7)) & 1u) != 0u;
    };

    /* Subtle keyboard frame */
    drawChamferBox(kKbdX - 2.0f, kKbdY - 2.0f, kKbdW + 4.0f, kKbdH + 4.0f, 4.0f, kColBg, pal.halo, 1.0f);

    /* FM-1 27-key physical range indicator bar along top edge */
    const int hwOct = clampi(static_cast<int>(fTel.hwOctave) + static_cast<int>(std::lround(fValues[P_OCT])), -2, 2);
    const int fmLo  = 53 + hwOct * 12;
    const int fmHi  = fmLo + 26;

    /* White keys */
    int wi = 0;
    float fmBarX0 = -1.0f, fmBarX1 = -1.0f;
    for (int i = 0; i < kKbdKeys; ++i) {
        const int midi = kKbdBase + i;
        const int pc   = midi % 12;
        if (isBlackKey(pc)) continue;
        const float kx   = kKbdX + static_cast<float>(wi) * ww;
        if (midi >= fmLo && fmBarX0 < 0.0f) fmBarX0 = kx;
        if (midi <= fmHi) fmBarX1 = kx + ww;

        const bool held   = (midi == fHeldKeyMidi) || isMidiHeld(midi);
        const bool inChEx = isExactChord(midi);
        const bool inCh   = ((chordMask >> pc) & 1u) != 0u;
        const bool isArp  = (fTel.playing != 0 && fTel.arpGlow > 0.35f) &&
                            ((arpMidi >= kKbdBase && arpMidi < kKbdBase + kKbdKeys) ? (midi == arpMidi) : (pc == arpPc));

        beginPath();
        roundedRect(kx + 0.8f, kKbdY + 1.0f, ww - 1.6f, kKbdH - 2.0f, 2.0f);
        if (held) {
            fillColor(pSec);
        } else if (isArp) {
            fillColor(wArp);
        } else if (inChEx) {
            fillColor(wChEx);
        } else if (inCh) {
            fillColor(wCh);
        } else {
            Paint wg = linearGradient(0, kKbdY, 0, kKbdY + kKbdH, wIdleTop, wIdleBot);
            fillPaint(wg);
        }
        fill();
        strokeWidth(held ? 1.4f : 0.9f);
        strokeColor(held ? pSHot : (isArp ? pHot : (inChEx ? pPri : (inCh ? pGHi : pGrid))));
        stroke();

        /* Bottom key glow lip */
        if (held || isArp || inChEx) {
            beginPath();
            rect(kx + 2.0f, kKbdY + kKbdH - 5.0f, ww - 4.0f, 2.5f);
            fillColor(held ? pSHot : (isArp ? pHot : pPri));
            fill();
        }

        /* Octave markers C2..C6 */
        if (pc == 0) {
            char ob[6];
            std::snprintf(ob, sizeof(ob), "C%d", (midi / 12) - 1);
            fontFaceId(fFontBold);
            fontSize(8.2f);
            textAlign(ALIGN_CENTER | ALIGN_BOTTOM);
            fillColor(held ? kColBg : (inCh ? pHot : pal.dim));
            text(kx + ww * 0.5f, kKbdY + kKbdH - 6.0f, ob);
        }
        ++wi;
    }

    /* Black keys */
    wi = 0;
    for (int i = 0; i < kKbdKeys; ++i) {
        const int midi = kKbdBase + i;
        const int pc   = midi % 12;
        if (!isBlackKey(pc)) { ++wi; continue; }
        const float kx   = kKbdX + static_cast<float>(wi) * ww - bw * 0.5f;
        const bool held   = (midi == fHeldKeyMidi) || isMidiHeld(midi);
        const bool inChEx = isExactChord(midi);
        const bool inCh   = ((chordMask >> pc) & 1u) != 0u;
        const bool isArp  = (fTel.playing != 0 && fTel.arpGlow > 0.35f) &&
                            ((arpMidi >= kKbdBase && arpMidi < kKbdBase + kKbdKeys) ? (midi == arpMidi) : (pc == arpPc));

        beginPath();
        roundedRect(kx, kKbdY + 1.0f, bw, bh, 2.0f);
        fillColor(held ? pSec : (isArp ? pPri : (inChEx ? pPri : (inCh ? bCh : Color(3, 5, 9)))));
        fill();
        strokeWidth(held ? 1.4f : 1.0f);
        strokeColor(held ? pSHot : (isArp ? pHot : (inCh ? pPri : pGHi)));
        stroke();
    }

    /* Subtle FM-1 27-key active range indicator line */
    if (fmBarX0 >= 0.0f && fmBarX1 > fmBarX0) {
        beginPath();
        rect(fmBarX0 + 1.0f, kKbdY - 1.5f, fmBarX1 - fmBarX0 - 2.0f, 2.2f);
        fillColor(Color(pPri, 0.72f));
        fill();
    }
}

void GridUI::drawOwnershipBanner()
{
    if (!fTel.multipleInstances || fTel.hasOwner)
        return;
    drawChamferBox(290, 148, 380, 68, 8, Color(18, 8, 0, 0.94f), kColClu, 2.0f);
    fontFaceId(fFontBold);
    fontSize(13.0f);
    textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
    fillColor(kColCluHot);
    text(480, 170, "ANOTHER INSTANCE OWNS THE DSP ENGINE");
    drawChamferBox(405, 184, 150, 24, 4, Color(255, 106, 0, 0.25f), kColClu, 1.4f);
    fontSize(11.0f);
    fillColor(kColText);
    text(480, 196, "CLAIM ENGINE");
}

void GridUI::onNanoDisplay()
{
    ensureResources();

    const uint w = getWidth();
    const uint h = getHeight();
    beginPath();
    rect(0, 0, static_cast<float>(w), static_cast<float>(h));
    fillColor(kColBg);
    fill();

    float sc, ox, oy;
    getViewportTransform(sc, ox, oy);
    save();
    translate(ox, oy);
    scale(sc, sc);

    drawTopBar();
    drawArena();
    drawControlDeck();
    drawKeyboard();
    drawOwnershipBanner();

    restore();
}

int GridUI::hitTestKey(float lx, float ly) const noexcept
{
    if (lx < kKbdX || lx > kKbdX + kKbdW || ly < kKbdY || ly > kKbdY + kKbdH)
        return -1;

    int whiteCount = 0;
    for (int i = 0; i < kKbdKeys; ++i)
        if (!isBlackKey((kKbdBase + i) % 12)) ++whiteCount;
    const float ww = kKbdW / static_cast<float>(whiteCount);
    const float bw = ww * 0.62f;
    const float bh = kKbdH * 0.60f;

    /* Check black keys first */
    int wi = 0;
    for (int i = 0; i < kKbdKeys; ++i) {
        const int midi = kKbdBase + i;
        if (!isBlackKey(midi % 12)) { ++wi; continue; }
        const float kx = kKbdX + static_cast<float>(wi) * ww - bw * 0.5f;
        if (lx >= kx && lx <= kx + bw && ly <= kKbdY + bh)
            return midi;
    }

    wi = 0;
    for (int i = 0; i < kKbdKeys; ++i) {
        const int midi = kKbdBase + i;
        if (isBlackKey(midi % 12)) continue;
        const float kx = kKbdX + static_cast<float>(wi) * ww;
        if (lx >= kx && lx <= kx + ww)
            return midi;
        ++wi;
    }
    return -1;
}

bool GridUI::onMouse(const MouseEvent& ev)
{
    float lx, ly;
    toLogical(ev.pos.getX(), ev.pos.getY(), lx, ly);

    if (!ev.press) {
        fDragCtrl = -1;
        if (fHeldKeyMidi >= 0) {
            sendNote(0, static_cast<uint8_t>(fHeldKeyMidi), 0);
            fHeldKeyMidi = -1;
            repaint();
        }
        return true;
    }

    if (ev.button != 1)
        return false;

    /* 3-Era chronological bank switch buttons: 1982 / LEGACY / ARES */
    if (lx >= 188.0f && lx <= 240.0f) {
        int pickBank = -1;
        if (ly >= 12.0f && ly <= 26.0f) pickBank = 0;
        else if (ly >= 29.0f && ly <= 43.0f) pickBank = 1;
        else if (ly >= 46.0f && ly <= 60.0f) pickBank = 2;
        if (pickBank >= 0) {
            fBank = pickBank;
            const int cur = static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE]));
            if (cur / 8 != pickBank)
                handleSceneClick(pickBank * 8);
            else
                repaint();
            return true;
        }
    }

    /* 8 Scene buttons for the active bank */
    for (int i = 0; i < 8; ++i) {
        const float bx = 246.0f + static_cast<float>(i % 4) * 88.0f;
        const float by = 14.0f  + static_cast<float>(i / 4) * 24.0f;
        if (lx >= bx && lx <= bx + 84.0f && ly >= by && ly <= by + 20.0f) {
            handleSceneClick(fBank * 8 + i);
            return true;
        }
    }

    /* Top action buttons */
    auto hitBtn = [&](float x, float y, float w, float h) {
        return lx >= x && lx <= x + w && ly >= y && ly <= y + h;
    };
    if (hitBtn(606, 14, 72, 20)) {
        const int nv = (fValues[P_NPARAMS + K_EXTRA_PLAY] > 0.5f) ? 0 : 1;
        setParamFromUI(P_NPARAMS + K_EXTRA_PLAY, nv);
        return true;
    }
    if (hitBtn(684, 14, 72, 20)) {
        const int nv = (fValues[P_NPARAMS + K_EXTRA_FREEZE] > 0.5f) ? 0 : 1;
        setParamFromUI(P_NPARAMS + K_EXTRA_FREEZE, nv);
        fViz.triggerBurst(kArenaW * 0.5f, LightCyclesViz::kHorizY + 46.0f, true);
        return true;
    }
    if (hitBtn(762, 14, 72, 20)) {
        setState("ui_action", "next_chord");
        fViz.triggerButtonAction(false, true);
        return true;
    }
    if (hitBtn(606, 38, 72, 20)) {
        if (isUsingNativeAudio() && supportsMIDI()) {
            requestMIDI();
            fViz.triggerButtonAction(false, false);
            repaint();
        } else {
            const int nv = (fValues[P_NPARAMS + K_EXTRA_HOST_SYNC] > 0.5f) ? 0 : 1;
            setParamFromUI(P_NPARAMS + K_EXTRA_HOST_SYNC, nv);
        }
        return true;
    }
    if (hitBtn(684, 38, 72, 20)) {
        const int nv = (fValues[P_CHORDMODE] > 0.5f) ? 0 : 1;
        setParamFromUI(P_CHORDMODE, nv);
        fViz.triggerButtonAction(nv != 0, false);
        return true;
    }
    if (hitBtn(762, 38, 72, 20)) {
        setState("ui_action", "panic");
        fValues[P_NPARAMS + K_EXTRA_PLAY]   = 0.0f;
        fValues[P_NPARAMS + K_EXTRA_FREEZE] = 0.0f;
        fViz.triggerButtonAction(true, false);
        repaint();
        return true;
    }

    /* Ownership banner claim button */
    if (fTel.multipleInstances && !fTel.hasOwner && hitBtn(405, 184, 150, 24)) {
        setState("ui_action", "claim");
        return true;
    }

    /* Mini-keyboard */
    const int midi = hitTestKey(lx, ly);
    if (midi >= 0) {
        fHeldKeyMidi = midi;
        sendNote(0, static_cast<uint8_t>(midi), 110);
        repaint();
        return true;
    }

    /* Clicking a panel header switches highlighted FM-1 view */
    if (ly >= 296.0f && ly <= 320.0f) {
        const float px[5] = { 12, 224, 380, 536, 748 };
        const float pw[5] = { 204, 148, 148, 204, 200 };
        const int pView[5] = { 1, 3, 2, 5, 4 };
        for (int si = 0; si < 5; ++si) {
            if (lx >= px[si] && lx <= px[si] + pw[si]) {
                int nv = pView[si];
                if (si == 4 && fTel.activeView == 4) nv = 6; /* toggle DISC / SYS */
                char cmd[16];
                std::snprintf(cmd, sizeof(cmd), "view:%d", nv);
                setState("ui_action", cmd);
                repaint();
                return true;
            }
        }
    }

    /* Control deck knobs & selectors */
    for (int i = 0; i < fControlCount; ++i) {
        const auto& ctl = fControls[i];
        if (!hitBtn(ctl.x, ctl.y, ctl.w, ctl.h))
            continue;
        int lo, hi, def;
        getParamRange(ctl.paramIndex, lo, hi, def);
        const int cur = static_cast<int>(std::lround(fValues[ctl.paramIndex]));

        if (ctl.isSelector) {
            int next = cur + 1;
            if (next > hi) next = lo;
            setParamFromUI(ctl.paramIndex, next);
            return true;
        }

        /* Double-click resets knob to default */
        if (fLastClickCtrl == i && (static_cast<double>(fTime) - fLastClickTime) < 0.32) {
            setParamFromUI(ctl.paramIndex, def);
            fLastClickCtrl = -1;
            return true;
        }
        fLastClickCtrl = i;
        fLastClickTime = static_cast<double>(fTime);

        fDragCtrl     = i;
        fDragStartY   = ly;
        fDragStartVal = cur;
        return true;
    }

    return false;
}

bool GridUI::onMotion(const MotionEvent& ev)
{
    float lx, ly;
    toLogical(ev.pos.getX(), ev.pos.getY(), lx, ly);

    if (fHeldKeyMidi >= 0) {
        const int midi = hitTestKey(lx, ly);
        if (midi >= 0 && midi != fHeldKeyMidi) {
            sendNote(0, static_cast<uint8_t>(fHeldKeyMidi), 0);
            fHeldKeyMidi = midi;
            sendNote(0, static_cast<uint8_t>(midi), 110);
            repaint();
        }
        return true;
    }

    if (fDragCtrl >= 0) {
        const auto& ctl = fControls[fDragCtrl];
        int lo, hi, def;
        getParamRange(ctl.paramIndex, lo, hi, def);
        const bool fine = (ev.mod & kModifierShift) != 0;
        const float sens = fine ? 420.0f : 140.0f;
        const float dy   = fDragStartY - ly;
        const int nv = clampi(fDragStartVal + static_cast<int>(std::lround((dy / sens) * static_cast<float>(hi - lo))), lo, hi);
        if (nv != static_cast<int>(std::lround(fValues[ctl.paramIndex])))
            setParamFromUI(ctl.paramIndex, nv);
        return true;
    }

    int hovered = -1;
    for (int i = 0; i < fControlCount; ++i) {
        const auto& ctl = fControls[i];
        if (lx >= ctl.x && lx <= ctl.x + ctl.w && ly >= ctl.y && ly <= ctl.y + ctl.h) {
            hovered = i;
            break;
        }
    }
    if (hovered != fHoverCtrl) {
        fHoverCtrl = hovered;
        repaint();
    }
    return hovered >= 0;
}

bool GridUI::onScroll(const ScrollEvent& ev)
{
    float lx, ly;
    toLogical(ev.pos.getX(), ev.pos.getY(), lx, ly);
    for (int i = 0; i < fControlCount; ++i) {
        const auto& ctl = fControls[i];
        if (lx >= ctl.x && lx <= ctl.x + ctl.w && ly >= ctl.y && ly <= ctl.y + ctl.h) {
            int lo, hi, def;
            getParamRange(ctl.paramIndex, lo, hi, def);
            const int cur  = static_cast<int>(std::lround(fValues[ctl.paramIndex]));
            const int step = (ev.delta.getY() > 0.0) ? 1 : -1;
            const int mult = ((ev.mod & kModifierShift) || (hi - lo) <= 12) ? 1 : 2;
            setParamFromUI(ctl.paramIndex, clampi(cur + step * mult, lo, hi));
            return true;
        }
    }
    return false;
}

UI* createUI()
{
    return new GridUI();
}

END_NAMESPACE_DISTRHO
