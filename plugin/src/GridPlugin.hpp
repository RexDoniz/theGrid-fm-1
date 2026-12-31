/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include "DistrhoPlugin.hpp"
#include "GridEngineBridge.hpp"
#include "Resampler.hpp"
#include <cstdint>

START_NAMESPACE_DISTRHO

class GridPlugin : public Plugin {
public:
    GridPlugin();
    ~GridPlugin() override;

protected:
    /* Information */
    const char* getLabel() const override    { return "THE_GRID"; }
    const char* getDescription() const override {
        return "THE GRID: TRON: Legacy / Daft Punk inspired cinematic synthesizer (shared DSP with M-VAVE FM-1 firmware).";
    }
    const char* getMaker() const override    { return "REX"; }
    const char* getHomePage() const override { return "https://rexdoniz.github.io/theGrid-fm-1/"; }
    const char* getLicense() const override  { return "MPL-2.0"; }
    uint32_t    getVersion() const override  { return d_version(GRID_PLUGIN_VER_MAJOR, GRID_PLUGIN_VER_MINOR, GRID_PLUGIN_VER_PATCH); }

    /* Init */
    void initAudioPort(bool input, uint32_t index, AudioPort& port) override;
    void initParameter(uint32_t index, Parameter& parameter) override;
    void initProgramName(uint32_t index, String& programName) override;
    void initState(uint32_t index, State& state) override;

    /* Internal data */
    float getParameterValue(uint32_t index) const override;
    void  setParameterValue(uint32_t index, float value) override;
    void  loadProgram(uint32_t index) override;
    String getState(const char* key) const override;
    void  setState(const char* key, const char* value) override;

    /* Audio lifecycle */
    void activate() override;
    void deactivate() override;
    void sampleRateChanged(double newSampleRate) override;
    void run(const float** inputs, float** outputs, uint32_t frames,
             const MidiEvent* midiEvents, uint32_t midiEventCount) override;

private:
    static constexpr uint32_t kParamCount = static_cast<uint32_t>(P_NPARAMS) + static_cast<uint32_t>(K_EXTRA_COUNT);

    void applyScene(int sceneIdx, bool preservePlay, bool pushToEngine);
    void pushAllParamsToEngine();
    void handleMidiEvent(const MidiEvent& ev);
    void handleUiAction(const char* action);
    int  clampParam(int p, int v) const noexcept;
    void allNotesOffMapped() noexcept;
    String serializePatch() const;
    void deserializePatch(const char* value);

    int16_t       fPar[P_NPARAMS];
    uint16_t      fPool;
    int           fScene;
    int           fPlay;
    int           fFreeze;
    int           fNextTrigger;
    int           fHostSync;
    int           fMaster;
    int8_t        fActiveNoteMap[128];
    bool          fLastHostPlaying;
    int           fLastHostBpm;
    uint32_t      fParamRev{0};
    uint8_t       fActiveView{0};
    uint8_t       fViewLinked{0};
    uint32_t      fViewRev{0};
    uint8_t       fLiveNotes[16]{};
    int8_t        fHwOctave{0};
    GridResampler fResampler;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridPlugin)
};

END_NAMESPACE_DISTRHO
