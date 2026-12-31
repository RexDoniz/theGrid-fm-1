/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include "DistrhoUI.hpp"
#include "GridEngineBridge.hpp"
#include "LightCyclesViz.hpp"
#include <cstdint>

START_NAMESPACE_DISTRHO

class GridUI : public UI {
public:
    GridUI();
    ~GridUI() override;

protected:
    void parameterChanged(uint32_t index, float value) override;
    void programLoaded(uint32_t index) override;
    void stateChanged(const char* key, const char* value) override;
    void uiIdle() override;

    void onNanoDisplay() override;
    bool onMouse(const MouseEvent& ev) override;
    bool onMotion(const MotionEvent& ev) override;
    bool onScroll(const ScrollEvent& ev) override;

private:
    static constexpr uint32_t kParamCount = static_cast<uint32_t>(P_NPARAMS) + static_cast<uint32_t>(K_EXTRA_COUNT);
    static constexpr float    kLogW       = 960.0f;
    static constexpr float    kLogH       = 600.0f;

    struct Control {
        uint32_t    paramIndex;
        const char* label;
        float       x, y, w, h;
        bool        isSelector; /* false = rotary neon knob, true = discrete pill/toggle */
    };

    struct RectBtn {
        float x, y, w, h;
        bool contains(float px, float py) const noexcept {
            return px >= x && px <= x + w && py >= y && py <= y + h;
        }
    };

    struct UiPalette {
        Color skyTop, skyHor;
        Color panel, panelHi;
        Color grid, gridHi;
        Color pri, hot, halo, bloom;
        Color sec, secHot, secHalo, secBloom;
        Color dim, mcp;
    };

    UiPalette getPalette(int theme) const noexcept;
    void drawArenaKnobFx(int theme, bool frz, const UiPalette& pal);
    void initLayout();
    void ensureResources();
    void getViewportTransform(float& scale, float& ox, float& oy) const noexcept;
    void toLogical(double sx, double sy, float& lx, float& ly) const noexcept;
    void drawChamferBox(float x, float y, float w, float h, float c, Color fillCol, Color strokeCol, float sw = 1.25f);
    void drawTopBar();
    void drawArena();
    void drawControlDeck();
    void drawKnobControl(const Control& ctl, bool hot, Color accent, Color accentHot, int fm1Slot);
    void drawSelectorControl(const Control& ctl, bool hot, Color accent, Color accentHot, int fm1Slot);
    void drawKeyboard();
    void drawOwnershipBanner();
    void handleSceneClick(int scene);
    void setParamFromUI(uint32_t idx, int val);
    void getParamRange(uint32_t idx, int& lo, int& hi, int& def) const noexcept;
    void formatParamValue(uint32_t idx, int val, char* buf, size_t n) const noexcept;
    int  hitTestKey(float lx, float ly) const noexcept;

    float                 fValues[kParamCount];
    Control               fControls[32];
    int                   fControlCount = 0;
    GridBridge::Telemetry fTel{};
    LightCyclesViz        fViz;
    bool                  fResLoaded    = false;
    FontId                fFontReg      = -1;
    FontId                fFontBold     = -1;
    NanoImage             fRexSigImg;
    float                 fTime         = 0.0f;

    /* Interaction state */
    int    fDragCtrl      = -1;
    float  fDragStartY    = 0.0f;
    int    fDragStartVal  = 0;
    int    fHoverCtrl     = -1;
    int    fHeldKeyMidi   = -1;
    double   fLastClickTime = 0.0;
    int      fLastClickCtrl = -1;
    uint32_t fLastParamRev  = 0u;
    bool     fMidiRequested = false;
    int      fBank          = 0; /* 0 = TRON '82 (01-08), 1 = LEGACY (09-16), 2 = ARES (17-24) */
    int      fPrevPar[P_NPARAMS]{};

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridUI)
};

END_NAMESPACE_DISTRHO
