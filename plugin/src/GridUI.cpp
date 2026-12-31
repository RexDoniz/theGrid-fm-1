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

static constexpr float kArenaX = 12.0f;
static constexpr float kArenaY = 74.0f;
static constexpr float kArenaW = 936.0f;
static constexpr float kArenaH = 212.0f;

static constexpr float kKbdX   = 12.0f;
static constexpr float kKbdY   = 532.0f;
static constexpr float kKbdW   = 936.0f;
static constexpr float kKbdH   = 56.0f;
static constexpr int   kKbdBase = 48; /* C3 */
static constexpr int   kKbdKeys = 24; /* 2 octaves C3..B4 */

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
    else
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
    setParamFromUI(P_NPARAMS + K_EXTRA_SCENE, scene);
    fViz.triggerBurst(kArenaW * 0.5f, LightCyclesViz::kHorizY + 46.0f, false);
}

void GridUI::parameterChanged(uint32_t index, float value)
{
    if (index < kParamCount) {
        fValues[index] = value;
        if (index == P_NPARAMS + K_EXTRA_SCENE) {
            const int s = clampi(static_cast<int>(std::lround(value)), 0, EN_NSCENES - 1);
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
        bool sceneOrStateChanged = (static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])) != fTel.activeScene) ||
                                   ((fValues[P_NPARAMS + K_EXTRA_PLAY] > 0.5f) != (fTel.playParam != 0)) ||
                                   ((fValues[P_NPARAMS + K_EXTRA_FREEZE] > 0.5f) != (fTel.freezeParam != 0));
        for (int i = 0; i < P_NPARAMS; ++i) {
            if (static_cast<uint32_t>(i) != dragIdx) {
                if (fTel.par[i] != fPrevPar[i]) {
                    dir = (fTel.par[i] > fPrevPar[i]) ? 1 : -1;
                    fPrevPar[i] = fTel.par[i];
                }
                fValues[i] = static_cast<float>(fTel.par[i]);
            }
        }
        fValues[P_NPARAMS + K_EXTRA_SCENE]  = static_cast<float>(fTel.activeScene);
        fValues[P_NPARAMS + K_EXTRA_PLAY]   = static_cast<float>(fTel.playParam);
        fValues[P_NPARAMS + K_EXTRA_FREEZE] = static_cast<float>(fTel.freezeParam);
        if (sceneOrStateChanged)
            fViz.triggerButtonAction(fTel.freezeParam != 0, true);
        else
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
    const Color accent    = frz ? kColClu    : kColCyan;
    const Color accentHot = frz ? kColCluHot : kColCyanHot;
    const Color halo      = frz ? kColCluHalo : kColCyanHalo;
    const int curScene    = clampi(static_cast<int>(std::lround(fValues[P_NPARAMS + K_EXTRA_SCENE])), 0, EN_NSCENES - 1);

    /* Top bar container */
    drawChamferBox(12, 8, 936, 60, 8, kColPanel, halo, 1.5f);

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
    fontSize(10.0f);
    fillColor(kColClu);
    text(27, 42, "TRON: LEGACY SYNTH  //  v" GRID_PLUGIN_VER_STR);

    /* 8 Scene selector buttons (x = 186..610, row 1: 4, row 2: 4) */
    for (int i = 0; i < EN_NSCENES; ++i) {
        const float bx = 188.0f + static_cast<float>(i % 4) * 102.0f;
        const float by = 14.0f  + static_cast<float>(i / 4) * 24.0f;
        const bool sel = (i == curScene);
        drawChamferBox(bx, by, 97.0f, 20.0f, 4.0f,
                       sel ? (frz ? Color(90, 32, 0, 0.92f) : Color(0, 68, 96, 0.92f)) : Color(2, 12, 22, 0.9f),
                       sel ? accent : kColGrid, sel ? 1.5f : 1.0f);
        char label[24];
        std::snprintf(label, sizeof(label), "%02d %s", i + 1, en_scene_name(i));
        fontFaceId(sel ? fFontBold : fFontReg);
        fontSize(10.0f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(sel ? accentHot : kColDim);
        text(bx + 48.5f, by + 10.5f, label);
    }

    /* Transport & Action buttons (x = 606..870) */
    auto drawBtn = [&](float x, float y, float w, float h, const char* txt, bool active, Color activeCol) {
        drawChamferBox(x, y, w, h, 4.0f,
                       active ? Color(activeCol, 0.25f) : Color(2, 12, 22, 0.92f),
                       active ? activeCol : kColGridHi, active ? 1.6f : 1.0f);
        fontFaceId(fFontBold);
        fontSize(11.0f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(active ? kColText : kColDim);
        text(x + w * 0.5f, y + h * 0.5f + 0.5f, txt);
    };

    drawBtn(606, 14, 72, 20, play ? "PLAYING" : "PLAY", play, kColCyan);
    drawBtn(684, 14, 72, 20, "FREEZE", frz, kColClu);
    drawBtn(762, 14, 72, 20, "NEXT", false, kColCyan);
    if (isUsingNativeAudio() && supportsMIDI()) {
        const bool midiOn = isMIDIEnabled();
        drawBtn(606, 38, 72, 20, midiOn ? "MIDI ON" : "MIDI OFF", midiOn, kColCyan);
    } else {
        drawBtn(606, 38, 72, 20, sync ? "SYNC ON" : "SYNC OFF", sync, kColCyan);
    }
    drawBtn(684, 38, 72, 20, chord ? "CHORD" : "POLY", chord, kColClu);
    drawBtn(762, 38, 72, 20, "PANIC", false, kColClu);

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

void GridUI::drawArena()
{
    const bool frz = (fTel.frozen != 0);
    const Color accent    = frz ? kColClu     : kColCyan;
    const Color accentHot = frz ? kColCluHot  : kColCyanHot;
    const Color bloom     = frz ? kColCluBloom : kColCyanBloom;
    const Color halo      = frz ? kColCluHalo : kColCyanHalo;

    save();
    translate(kArenaX, kArenaY);
    drawChamferBox(0, 0, kArenaW, kArenaH, 8.0f, kColBg, halo, 1.5f);
    intersectScissor(2, 2, kArenaW - 4, kArenaH - 4);

    /* 1. Atmospheric Sky Gradient */
    {
        Paint sky = linearGradient(0, 0, 0, LightCyclesViz::kHorizY,
                                   frz ? Color(28, 10, 0) : kColSkyTop,
                                   frz ? Color(68, 24, 0) : kColSkyHor);
        beginPath();
        rect(0, 0, kArenaW, LightCyclesViz::kHorizY);
        fillPaint(sky);
        fill();
    }

    /* Distant neon skyline silhouettes */
    {
        const Color bldg = frz ? Color(32, 12, 0) : Color(0, 22, 44);
        const Color win  = frz ? kColCluHalo : kColGridHi;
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
                                : Color(0, static_cast<int>(76 + 96 * gGlow), static_cast<int>(115 + 120 * gGlow), 0.74f);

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

        /* Expanding horizontal shockwave scanline on knobs / buttons / keys */
        if (fViz.shockWave > 0.01f) {
            const float prog = 1.0f - fViz.shockWave;
            const float sy   = LightCyclesViz::kHorizY + 2.0f + prog * (kArenaH - LightCyclesViz::kHorizY - 4.0f);
            const Color swCol = (frz || fViz.shockAmber) ? kColClu : kColCyan;
            const Color swHot = (frz || fViz.shockAmber) ? kColCluHot : kColCyanHot;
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

    drawBike(fViz.bike[1], kColCluBloom,  kColCluHalo,  kColClu,  kColCluHot);
    drawBike(fViz.bike[0], kColCyanBloom, kColCyanHalo, kColCyan, kColCyanHot);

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
        strokeColor(Color((static_cast<int>(fViz.sparkTtl) & 1) ? kColClu : kColCyanHot, a));
        stroke();
    }
    for (int i = 0; i < LightCyclesViz::kNShards; ++i) {
        const auto& sh = fViz.shard[i];
        if (sh.ttl <= 0.0f) continue;
        const float a = clampf(sh.ttl / 20.0f, 0.0f, 1.0f);
        beginPath();
        rect(sh.x - 1.5f, sh.y - 1.5f, 3.0f, 3.0f);
        fillColor(Color(sh.isClu ? kColCluHot : kColCyanHot, a));
        fill();
    }

    /* 6. Corner HUD Badges (Chord, Scale, Status) */
    {
        const char* cname = fTel.chordName[0] ? fTel.chordName : "Dm";
        drawChamferBox(12, 10, 96, 30, 5, kColPanel, accent, 1.4f);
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

        const char* badge = frz ? "CATHEDRAL FROZEN" : (fTel.playing ? "LIGHT PULSE ACTIVE" : "STANDBY");
        drawChamferBox(kArenaW - 156, 10, 144, 24, 4, kColPanel, frz ? kColClu : kColGridHi, 1.2f);
        fontFaceId(fFontBold);
        fontSize(10.0f);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fillColor(frz ? kColCluHot : (fTel.playing ? kColCyanHot : kColDim));
        text(kArenaW - 84, 22, badge);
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
            fillColor(now ? kColClu : (active ? Color(accent, 0.42f) : Color(10, 22, 32, 0.85f)));
            fill();
            strokeWidth(1.0f);
            strokeColor(now ? kColCluHot : (active ? accent : kColGrid));
            stroke();
        }
        /* Output Peak Bar */
        const float px = kArenaW - 178.0f;
        const float py = kArenaH - 19.0f;
        drawChamferBox(px, py, 166.0f, 10.0f, 2.0f, kColBg, kColGridHi, 1.0f);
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

void GridUI::drawKnobControl(const Control& ctl, bool hot, Color accent, Color accentHot)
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

    if (hot) {
        drawChamferBox(ctl.x, ctl.y, ctl.w, ctl.h, 4.0f, Color(10, 32, 48, 0.65f), kColClu, 1.0f);
    }

    /* Label */
    fontFaceId(fFontBold);
    fontSize(9.5f);
    textAlign(ALIGN_CENTER | ALIGN_TOP);
    fillColor(hot ? kColCluHot : kColDim);
    text(cx, ctl.y + 3.0f, ctl.label);

    /* Track arc */
    beginPath();
    arc(cx, cy, r, a0, a0 + sweep, CW);
    strokeWidth(4.5f);
    lineCap(ROUND);
    strokeColor(kColGrid);
    stroke();

    /* Active arc */
    const float alo = bipolar ? (norm < 0.5f ? av : a0 + sweep * 0.5f) : a0;
    const float ahi = bipolar ? (norm < 0.5f ? a0 + sweep * 0.5f : av) : av;
    if (ahi - alo > 0.01f) {
        beginPath();
        arc(cx, cy, r, alo, ahi, CW);
        strokeWidth(6.5f);
        strokeColor(Color(hot ? kColClu : accent, 0.30f));
        stroke();
        strokeWidth(3.8f);
        strokeColor(hot ? kColClu : accent);
        stroke();
    }

    /* Center dark dial + indicator dot */
    beginPath();
    circle(cx, cy, r - 6.0f);
    fillColor(kColPanelHi);
    fill();
    strokeWidth(1.0f);
    strokeColor(hot ? kColClu : kColGridHi);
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
    fillColor(hot ? kColCluHot : kColText);
    text(cx, ctl.y + ctl.h - 4.0f, buf);
}

void GridUI::drawSelectorControl(const Control& ctl, bool hot, Color accent, Color accentHot)
{
    int lo, hi, def;
    getParamRange(ctl.paramIndex, lo, hi, def);
    const int val = clampi(static_cast<int>(std::lround(fValues[ctl.paramIndex])), lo, hi);
    char buf[20];
    formatParamValue(ctl.paramIndex, val, buf, sizeof(buf));

    fontFaceId(fFontBold);
    fontSize(9.5f);
    textAlign(ALIGN_CENTER | ALIGN_TOP);
    fillColor(hot ? kColCluHot : kColDim);
    text(ctl.x + ctl.w * 0.5f, ctl.y + 2.0f, ctl.label);

    drawChamferBox(ctl.x, ctl.y + 16.0f, ctl.w, 30.0f, 4.0f,
                   hot ? Color(65, 26, 0, 0.9f) : Color(4, 24, 38, 0.92f),
                   hot ? kColClu : accent, hot ? 1.5f : 1.1f);
    fontFaceId(fFontBold);
    fontSize(10.5f);
    textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
    fillColor(hot ? kColCluHot : accentHot);
    text(ctl.x + ctl.w * 0.5f, ctl.y + 31.5f, buf);
}

void GridUI::drawControlDeck()
{
    const bool frz = (fTel.frozen != 0);
    const Color accent    = frz ? kColClu    : kColCyan;
    const Color accentHot = frz ? kColCluHot : kColCyanHot;

    struct Section { float x, w; const char* title; };
    const Section sections[5] = {
        { 12,  204, "LEGACY PAD" },
        { 224, 148, "GRID BASS" },
        { 380, 148, "LIGHT PULSE" },
        { 536, 204, "DIGITAL CATHEDRAL" },
        { 748, 200, "IDENTITY DISC / SYS" },
    };

    for (const auto& s : sections) {
        drawChamferBox(s.x, 296, s.w, 226, 7, kColPanel, frz ? kColCluHalo : kColGridHi, 1.3f);
        fontFaceId(fFontBold);
        fontSize(10.5f);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fillColor(accent);
        text(s.x + 12, 309, s.title);
        beginPath();
        moveTo(s.x + 8, 320);
        lineTo(s.x + s.w - 8, 320);
        strokeWidth(1.0f);
        strokeColor(kColGrid);
        stroke();
    }

    for (int i = 0; i < fControlCount; ++i) {
        const bool hot = (i == fDragCtrl || i == fHoverCtrl);
        if (fControls[i].isSelector)
            drawSelectorControl(fControls[i], hot, accent, accentHot);
        else
            drawKnobControl(fControls[i], hot, accent, accentHot);
    }
}

void GridUI::drawKeyboard()
{
    int whiteCount = 0;
    for (int i = 0; i < kKbdKeys; ++i)
        if (!isBlackKey((kKbdBase + i) % 12)) ++whiteCount;
    const float ww = kKbdW / static_cast<float>(whiteCount);
    const float bw = ww * 0.62f;
    const float bh = kKbdH * 0.60f;

    uint32_t chordMask = 0u;
    for (int i = 0; i < EN_NPAD; ++i)
        chordMask |= 1u << (fTel.chord[i] % 12u);
    const int arpPc = (fTel.arpNote > 0) ? (fTel.arpNote % 12) : -1;

    /* White keys */
    int wi = 0;
    for (int i = 0; i < kKbdKeys; ++i) {
        const int midi = kKbdBase + i;
        const int pc   = midi % 12;
        if (isBlackKey(pc)) continue;
        const float kx   = kKbdX + static_cast<float>(wi) * ww;
        const bool held  = (midi == fHeldKeyMidi);
        const bool inCh  = ((chordMask >> pc) & 1u) != 0u;
        const bool isArp = (fTel.playing != 0 && fTel.arpGlow > 0.35f && pc == arpPc);
        beginPath();
        rect(kx + 1.0f, kKbdY, ww - 2.0f, kKbdH);
        fillColor(held ? kColClu : (isArp ? Color(0, 175, 200) : (inCh ? Color(4, 52, 74) : Color(6, 18, 28))));
        fill();
        strokeWidth(1.0f);
        strokeColor(held ? kColCluHot : (inCh ? kColCyan : kColGrid));
        stroke();
        ++wi;
    }

    /* Black keys */
    wi = 0;
    for (int i = 0; i < kKbdKeys; ++i) {
        const int midi = kKbdBase + i;
        const int pc   = midi % 12;
        if (!isBlackKey(pc)) { ++wi; continue; }
        const float kx   = kKbdX + static_cast<float>(wi) * ww - bw * 0.5f;
        const bool held  = (midi == fHeldKeyMidi);
        const bool inCh  = ((chordMask >> pc) & 1u) != 0u;
        const bool isArp = (fTel.playing != 0 && fTel.arpGlow > 0.35f && pc == arpPc);
        beginPath();
        rect(kx, kKbdY, bw, bh);
        fillColor(held ? kColClu : (isArp ? kColCyan : (inCh ? Color(0, 84, 112) : kColBg)));
        fill();
        strokeWidth(1.0f);
        strokeColor(held ? kColCluHot : (inCh ? kColCyan : kColGridHi));
        stroke();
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

    /* Scene buttons */
    for (int i = 0; i < EN_NSCENES; ++i) {
        const float bx = 188.0f + static_cast<float>(i % 4) * 102.0f;
        const float by = 14.0f  + static_cast<float>(i / 4) * 24.0f;
        if (lx >= bx && lx <= bx + 97.0f && ly >= by && ly <= by + 20.0f) {
            handleSceneClick(i);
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
