/* SPDX-License-Identifier: MPL-2.0 */
#include "GridPlugin.hpp"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

START_NAMESPACE_DISTRHO

static std::atomic<int> gLiveInstances{0};

static bool isEnumGridParam(int p) noexcept
{
    return p == P_PADCOLOR || p == P_ARPPAT || p == P_CHORDMODE ||
           p == P_ROOT || p == P_SCALE || p == P_DTIME || p == P_MIDI;
}

static const char* paramSymbolFor(int p) noexcept
{
    static char bufs[P_NPARAMS][24];
    const en_param_t* info = en_param_info(p);
    char* d = bufs[p];
    int k = 0;
    for (const char* s = info->name; *s && k < 22; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        else if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) c = '_';
        d[k++] = c;
    }
    d[k] = '\0';
    return d;
}

GridPlugin::GridPlugin()
    : Plugin(kParamCount, EN_NSCENES, 2),
      fPool(EN_SCALE_POOL[0]),
      fScene(0),
      fPlay(0),
      fFreeze(0),
      fNextTrigger(0),
      fHostSync(1),
      fMaster(85),
      fLastHostPlaying(false),
      fLastHostBpm(0)
{
    std::memset(fPar, 0, sizeof(fPar));
    std::memset(fActiveNoteMap, -1, sizeof(fActiveNoteMap));
    en_scene(0, fPar, &fPool);
    fResampler.reset(getSampleRate());

    gLiveInstances.fetch_add(1, std::memory_order_relaxed);
    if (!isDummyInstance() && GridBridge::tryAcquire(this)) {
        en_init();
        en_speaker_mode(0);
        pushAllParamsToEngine();
        en_play(fPlay);
        en_freeze(fFreeze);
        GridBridge::publishTelemetry(static_cast<uint8_t>(fScene),
                                     static_cast<uint8_t>(fPar[P_CHORDMODE]),
                                     static_cast<uint8_t>(fPar[P_ROOT]),
                                     static_cast<uint8_t>(fPar[P_SCALE]),
                                     static_cast<uint8_t>(fHostSync),
                                     fPar[P_TEMPO],
                                     gLiveInstances.load(std::memory_order_relaxed) > 1,
                                     fPar,
                                     static_cast<uint8_t>(fPlay),
                                     static_cast<uint8_t>(fFreeze),
                                     fParamRev,
                                     fActiveView,
                                     fViewLinked,
                                     fViewRev,
                                     fLiveNotes,
                                     fHwOctave);
    }
}

GridPlugin::~GridPlugin()
{
    gLiveInstances.fetch_sub(1, std::memory_order_relaxed);
    if (GridBridge::isOwner(this)) {
        en_panic();
        GridBridge::release(this);
    }
}

int GridPlugin::clampParam(int p, int v) const noexcept
{
    const en_param_t* info = en_param_info(p);
    if (v < info->lo) return info->lo;
    if (v > info->hi) return info->hi;
    return v;
}

void GridPlugin::initAudioPort(bool input, uint32_t index, AudioPort& port)
{
    port.groupId = kPortGroupStereo;
    Plugin::initAudioPort(input, index, port);
}

void GridPlugin::initParameter(uint32_t index, Parameter& parameter)
{
    parameter.hints = kParameterIsAutomatable | kParameterIsInteger;

    if (index < static_cast<uint32_t>(P_NPARAMS)) {
        const int p = static_cast<int>(index);
        const en_param_t* info = en_param_info(p);
        parameter.name       = info->name;
        parameter.shortName  = info->name;
        parameter.symbol     = paramSymbolFor(p);
        parameter.ranges.min = static_cast<float>(info->lo);
        parameter.ranges.max = static_cast<float>(info->hi);
        parameter.ranges.def = static_cast<float>(info->def);

        if (info->lo == 0 && info->hi == 1) {
            parameter.hints |= kParameterIsBoolean;
        }
        if (p == P_GATE) {
            parameter.unit = "%";
        } else if (p == P_TEMPO) {
            parameter.unit = "BPM";
        } else if (p == P_TUNE) {
            parameter.unit = "ct";
        }

        if (isEnumGridParam(p)) {
            const uint8_t count = static_cast<uint8_t>(info->hi - info->lo + 1);
            auto* vals = new ParameterEnumerationValue[count];
            char txt[16];
            for (uint8_t i = 0; i < count; ++i) {
                const int v = info->lo + static_cast<int>(i);
                en_param_text(p, v, txt);
                vals[i] = ParameterEnumerationValue(static_cast<float>(v), txt);
            }
            parameter.enumValues.count          = count;
            parameter.enumValues.restrictedMode = true;
            parameter.enumValues.values         = vals;
            parameter.enumValues.deleteLater    = true;
        }
        return;
    }

    const uint32_t extra = index - static_cast<uint32_t>(P_NPARAMS);
    switch (extra) {
    case K_EXTRA_SCENE: {
        parameter.name       = "Scene";
        parameter.shortName  = "Scene";
        parameter.symbol     = "scene";
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = static_cast<float>(EN_NSCENES - 1);
        parameter.ranges.def = 0.0f;
        auto* vals = new ParameterEnumerationValue[EN_NSCENES];
        for (int i = 0; i < EN_NSCENES; ++i)
            vals[i] = ParameterEnumerationValue(static_cast<float>(i), en_scene_name(i));
        parameter.enumValues.count          = EN_NSCENES;
        parameter.enumValues.restrictedMode = true;
        parameter.enumValues.values         = vals;
        parameter.enumValues.deleteLater    = true;
        break;
    }
    case K_EXTRA_PLAY:
        parameter.hints     |= kParameterIsBoolean;
        parameter.name       = "Play Pulse";
        parameter.shortName  = "Play";
        parameter.symbol     = "play_pulse";
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = 1.0f;
        parameter.ranges.def = 0.0f;
        break;
    case K_EXTRA_FREEZE:
        parameter.hints     |= kParameterIsBoolean;
        parameter.name       = "Freeze";
        parameter.shortName  = "Freeze";
        parameter.symbol     = "freeze";
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = 1.0f;
        parameter.ranges.def = 0.0f;
        break;
    case K_EXTRA_NEXT_CHORD:
        parameter.hints      = kParameterIsAutomatable | kParameterIsTrigger;
        parameter.name       = "Next Chord";
        parameter.shortName  = "Next";
        parameter.symbol     = "next_chord";
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = 1.0f;
        parameter.ranges.def = 0.0f;
        break;
    case K_EXTRA_HOST_SYNC:
        parameter.hints     |= kParameterIsBoolean;
        parameter.name       = "Host Sync";
        parameter.shortName  = "Sync";
        parameter.symbol     = "host_sync";
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = 1.0f;
        parameter.ranges.def = 1.0f;
        break;
    case K_EXTRA_MASTER:
        parameter.name       = "Master";
        parameter.shortName  = "Master";
        parameter.symbol     = "master";
        parameter.unit       = "%";
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = 100.0f;
        parameter.ranges.def = 85.0f;
        break;
    default:
        break;
    }
}

void GridPlugin::initProgramName(uint32_t index, String& programName)
{
    if (index < EN_NSCENES)
        programName = en_scene_name(static_cast<int>(index));
}

void GridPlugin::initState(uint32_t index, State& state)
{
    if (index == 0) {
        state.key          = "patch";
        state.label        = "THE GRID Patch";
        state.hints        = kStateIsHostWritable;
        state.defaultValue = "";
    } else {
        state.key          = "ui_action";
        state.label        = "UI Action";
        state.hints        = kStateIsOnlyForDSP;
        state.defaultValue = "";
    }
}

float GridPlugin::getParameterValue(uint32_t index) const
{
    if (index < static_cast<uint32_t>(P_NPARAMS))
        return static_cast<float>(fPar[index]);

    switch (index - static_cast<uint32_t>(P_NPARAMS)) {
    case K_EXTRA_SCENE:      return static_cast<float>(fScene);
    case K_EXTRA_PLAY:       return static_cast<float>(fPlay);
    case K_EXTRA_FREEZE:     return static_cast<float>(fFreeze);
    case K_EXTRA_NEXT_CHORD: return static_cast<float>(fNextTrigger);
    case K_EXTRA_HOST_SYNC:  return static_cast<float>(fHostSync);
    case K_EXTRA_MASTER:     return static_cast<float>(fMaster);
    default:                 return 0.0f;
    }
}

void GridPlugin::setParameterValue(uint32_t index, float value)
{
    const int iv = static_cast<int>(std::lround(value));

    if (index < static_cast<uint32_t>(P_NPARAMS)) {
        const int p = static_cast<int>(index);
        const int clamped = clampParam(p, iv);
        fPar[p] = static_cast<int16_t>(clamped);
        if (p == P_SCALE)
            fPool = EN_SCALE_POOL[clamped];
        if (GridBridge::isOwner(this)) {
            en_set(p, clamped);
            if (p == P_SCALE)
                en_pool(fPool);
        }
        return;
    }

    switch (index - static_cast<uint32_t>(P_NPARAMS)) {
    case K_EXTRA_SCENE: {
        int s = iv;
        if (s < 0) s = 0;
        if (s >= EN_NSCENES) s = EN_NSCENES - 1;
        applyScene(s, true, GridBridge::isOwner(this));
        break;
    }
    case K_EXTRA_PLAY:
        fPlay = iv ? 1 : 0;
        if (GridBridge::isOwner(this))
            en_play(fPlay);
        break;
    case K_EXTRA_FREEZE:
        fFreeze = iv ? 1 : 0;
        if (GridBridge::isOwner(this))
            en_freeze(fFreeze);
        break;
    case K_EXTRA_NEXT_CHORD:
        if (iv && !fNextTrigger && GridBridge::isOwner(this))
            en_next();
        fNextTrigger = iv ? 1 : 0;
        break;
    case K_EXTRA_HOST_SYNC:
        fHostSync = iv ? 1 : 0;
        break;
    case K_EXTRA_MASTER:
        fMaster = (iv < 0) ? 0 : ((iv > 100) ? 100 : iv);
        break;
    default:
        break;
    }
}

void GridPlugin::applyScene(int sceneIdx, bool preservePlay, bool pushToEngine)
{
    if (sceneIdx < 0) sceneIdx = 0;
    if (sceneIdx >= EN_NSCENES) sceneIdx = EN_NSCENES - 1;
    fScene  = sceneIdx;
    fFreeze = 0;
    en_scene(sceneIdx, fPar, &fPool);
    if (!preservePlay)
        fPlay = 0;
    if (pushToEngine) {
        for (int p = 0; p < P_NPARAMS; ++p)
            en_set(p, fPar[p]);
        en_pool(fPool);
        en_scene_load(sceneIdx);
        en_freeze(0);
        if (!preservePlay)
            en_play(0);
    }
}

void GridPlugin::pushAllParamsToEngine()
{
    for (int p = 0; p < P_NPARAMS; ++p)
        en_set(p, fPar[p]);
    en_pool(fPool);
    en_scene_load(fScene);
    en_freeze(fFreeze);
    en_play(fPlay);
}

void GridPlugin::loadProgram(uint32_t index)
{
    if (index >= EN_NSCENES)
        return;
    applyScene(static_cast<int>(index), true, GridBridge::isOwner(this));
    ++fParamRev;
}

String GridPlugin::serializePatch() const
{
    char buf[1024];
    int pos = std::snprintf(buf, sizeof(buf),
                            "v=1;scene=%d;play=%d;freeze=%d;sync=%d;master=%d;pool=%u",
                            fScene, fPlay, fFreeze, fHostSync, fMaster, static_cast<unsigned>(fPool));
    for (int p = 0; p < P_NPARAMS && pos > 0 && pos < static_cast<int>(sizeof(buf)) - 24; ++p) {
        pos += std::snprintf(buf + pos, sizeof(buf) - static_cast<size_t>(pos),
                             ";p%d=%d", p, static_cast<int>(fPar[p]));
    }
    return String(buf);
}

void GridPlugin::deserializePatch(const char* value)
{
    if (!value || !value[0])
        return;

    const char* s = value;
    while (*s) {
        const char* eq = std::strchr(s, '=');
        if (!eq) break;
        const char* end = std::strchr(eq + 1, ';');
        const size_t klen = static_cast<size_t>(eq - s);
        const int v = std::atoi(eq + 1);

        if (klen == 5 && std::strncmp(s, "scene", 5) == 0) {
            fScene = (v < 0) ? 0 : ((v >= EN_NSCENES) ? EN_NSCENES - 1 : v);
        } else if (klen == 4 && std::strncmp(s, "play", 4) == 0) {
            fPlay = v ? 1 : 0;
        } else if (klen == 6 && std::strncmp(s, "freeze", 6) == 0) {
            fFreeze = v ? 1 : 0;
        } else if (klen == 4 && std::strncmp(s, "sync", 4) == 0) {
            fHostSync = v ? 1 : 0;
        } else if (klen == 6 && std::strncmp(s, "master", 6) == 0) {
            fMaster = (v < 0) ? 0 : ((v > 100) ? 100 : v);
        } else if (klen == 4 && std::strncmp(s, "pool", 4) == 0) {
            fPool = static_cast<uint16_t>(v & 0x0FFFu);
        } else if (klen >= 2 && s[0] == 'p' && s[1] >= '0' && s[1] <= '9') {
            const int idx = std::atoi(s + 1);
            if (idx >= 0 && idx < P_NPARAMS)
                fPar[idx] = static_cast<int16_t>(clampParam(idx, v));
        }

        if (!end) break;
        s = end + 1;
    }

    if (GridBridge::isOwner(this))
        pushAllParamsToEngine();
}

String GridPlugin::getState(const char* key) const
{
    if (std::strcmp(key, "patch") == 0)
        return serializePatch();
    return String("");
}

void GridPlugin::setState(const char* key, const char* value)
{
    if (std::strcmp(key, "patch") == 0) {
        deserializePatch(value);
    } else if (std::strcmp(key, "ui_action") == 0 && value && value[0]) {
        handleUiAction(value);
    }
}

void GridPlugin::handleUiAction(const char* action)
{
    if (std::strcmp(action, "claim") == 0) {
        GridBridge::claim(this);
        en_speaker_mode(0);
        pushAllParamsToEngine();
    } else if (std::strcmp(action, "panic") == 0) {
        allNotesOffMapped();
        fPlay   = 0;
        fFreeze = 0;
        if (GridBridge::isOwner(this))
            en_panic();
    } else if (std::strcmp(action, "next_chord") == 0) {
        if (GridBridge::isOwner(this))
            en_next();
    } else if (std::strncmp(action, "scene:", 6) == 0) {
        const int s = std::atoi(action + 6);
        applyScene(s, true, GridBridge::isOwner(this));
    } else if (std::strncmp(action, "note_on:", 8) == 0) {
        const int note = std::atoi(action + 8);
        if (GridBridge::isOwner(this) && note >= 24 && note <= 108)
            en_note_on(note, 110);
    } else if (std::strncmp(action, "note_off:", 9) == 0) {
        const int note = std::atoi(action + 9);
        if (GridBridge::isOwner(this) && note >= 24 && note <= 108)
            en_note_off(note);
    } else if (std::strncmp(action, "view:", 5) == 0) {
        const int v = std::atoi(action + 5);
        if (v >= 0 && v < 7) {
            fActiveView = static_cast<uint8_t>(v);
            fViewLinked = 1u;
            ++fViewRev;
        }
    } else if (std::strcmp(action, "reset_scene") == 0) {
        applyScene(fScene, true, GridBridge::isOwner(this));
    }
}

void GridPlugin::allNotesOffMapped() noexcept
{
    for (int i = 0; i < 128; ++i) {
        if (fActiveNoteMap[i] >= 0) {
            if (GridBridge::isOwner(this))
                en_note_off(static_cast<int>(fActiveNoteMap[i]));
            fActiveNoteMap[i] = -1;
        }
    }
    std::memset(fLiveNotes, 0, sizeof(fLiveNotes));
}

void GridPlugin::handleMidiEvent(const MidiEvent& ev)
{
    if (ev.size == 0u || ev.size > MidiEvent::kDataSize)
        return;

    const uint8_t st = ev.data[0];
    const uint8_t d1 = (ev.size >= 2u) ? (ev.data[1] & 0x7Fu) : 0u;
    const uint8_t d2 = (ev.size >= 3u) ? (ev.data[2] & 0x7Fu) : 0u;

    if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu) {
        en_clock(st == 0xF8u ? EN_CLK_TICK :
                 st == 0xFAu ? EN_CLK_START :
                 st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        if (st == 0xFAu || st == 0xFBu) { fPlay = 1; ++fParamRev; }
        else if (st == 0xFCu)          { fPlay = 0; ++fParamRev; }
        return;
    }

    const uint8_t type = st & 0xF0u;
    const uint8_t ch   = st & 0x0Fu;
    if ((type == 0x90u || type == 0x80u) && ch == 15u)
        return; /* ignore Ch 16 arp out from hardware FM-1 */

    if (type == 0x90u && d2 > 0u) {
        int note = static_cast<int>(d1) + static_cast<int>(fPar[P_OCT]) * 12;
        if (note < 24)  note = 24;
        if (note > 108) note = 108;
        if (fActiveNoteMap[d1] >= 0 && fActiveNoteMap[d1] != note) {
            const int prev = static_cast<int>(fActiveNoteMap[d1]);
            if (prev >= 0 && prev < 128)
                fLiveNotes[prev >> 3] &= static_cast<uint8_t>(~(1u << (prev & 7)));
            en_note_off(prev);
        }
        fActiveNoteMap[d1] = static_cast<int8_t>(note);
        if (note >= 0 && note < 128)
            fLiveNotes[note >> 3] |= static_cast<uint8_t>(1u << (note & 7));
        en_note_on(note, static_cast<int>(d2));
    } else if (type == 0x80u || (type == 0x90u && d2 == 0u)) {
        const int mapped = static_cast<int>(fActiveNoteMap[d1]);
        fActiveNoteMap[d1] = -1;
        if (mapped >= 0) {
            if (mapped < 128)
                fLiveNotes[mapped >> 3] &= static_cast<uint8_t>(~(1u << (mapped & 7)));
            en_note_off(mapped);
        } else {
            int note = static_cast<int>(d1) + static_cast<int>(fPar[P_OCT]) * 12;
            if (note >= 24 && note <= 108) {
                fLiveNotes[note >> 3] &= static_cast<uint8_t>(~(1u << (note & 7)));
                en_note_off(note);
            }
        }
    } else if (type == 0xB0u) {
        if (d1 == 64u) {
            en_sustain(d2 >= 64u ? 1 : 0);
        } else if (d1 == 120u || d1 == 123u) {
            allNotesOffMapped();
            en_sustain(0);
        } else if (d1 == EN_CC_PLAY) {
            fPlay = (d2 >= 64u) ? 1 : 0;
            en_play(fPlay);
            ++fParamRev;
        } else if (d1 == EN_CC_FREEZE) {
            fFreeze = (d2 >= 64u) ? 1 : 0;
            en_freeze(fFreeze);
            ++fParamRev;
        } else if (d1 == EN_CC_NEXT) {
            if (d2 >= 64u)
                en_next();
        } else if (d1 == EN_CC_VIEW) {
            if (d2 < 7u) {
                fActiveView = d2;
                fViewLinked = 1u;
                ++fViewRev;
            }
        } else if (d1 == EN_CC_SCENE) {
            if (d2 < EN_NSCENES) {
                applyScene(static_cast<int>(d2), true, true);
                ++fParamRev;
            }
        } else {
            const int p = en_cc_to_param(static_cast<int>(d1));
            if (p == P_OCT) {
                fHwOctave = static_cast<int8_t>(en_param_from_cc(P_OCT, static_cast<int>(d2)));
                ++fViewRev;
            } else if (p >= 0 && p < P_NPARAMS) {
                const int v = en_param_from_cc(p, static_cast<int>(d2));
                fPar[p] = static_cast<int16_t>(v);
                if (p == P_SCALE) {
                    fPool = EN_SCALE_POOL[v];
                    en_pool(fPool);
                }
                en_set(p, v);
                ++fParamRev;
            }
        }
    } else if (type == 0xC0u) {
        applyScene(static_cast<int>(d1 % EN_NSCENES), true, true);
        ++fParamRev;
    }
}

void GridPlugin::activate()
{
    fResampler.reset(getSampleRate());
    if (!isDummyInstance() && GridBridge::tryAcquire(this)) {
        en_speaker_mode(0);
        pushAllParamsToEngine();
        GridBridge::clearMidiOut();
    }
}

void GridPlugin::deactivate()
{
    allNotesOffMapped();
}

void GridPlugin::sampleRateChanged(double newSampleRate)
{
    fResampler.reset(newSampleRate);
}

void GridPlugin::run(const float**, float** outputs, uint32_t frames,
                     const MidiEvent* midiEvents, uint32_t midiEventCount)
{
    float* outL = outputs[0];
    float* outR = outputs[1];
    if (frames == 0u)
        return;

    if (GridBridge::consumeClaimRequest() && !GridBridge::isOwner(this)) {
        /* Only a specific ui_action "claim" transfers ownership to this instance */
    }

    if (!GridBridge::isOwner(this)) {
        std::memset(outL, 0, sizeof(float) * frames);
        std::memset(outR, 0, sizeof(float) * frames);
        return;
    }

    /* Optional DAW Host BPM & Transport Sync */
    if (fHostSync) {
        const TimePosition& pos = getTimePosition();
        if (pos.bbt.valid && pos.bbt.beatsPerMinute > 1.0) {
            int bpm = static_cast<int>(std::lround(pos.bbt.beatsPerMinute));
            if (bpm < 55)  bpm = 55;
            if (bpm > 150) bpm = 150;
            if (bpm != fLastHostBpm) {
                fLastHostBpm  = bpm;
                fPar[P_TEMPO] = static_cast<int16_t>(bpm);
                en_set(P_TEMPO, bpm);
                ++fParamRev;
            }
        }
        if (pos.playing != fLastHostPlaying) {
            fLastHostPlaying = pos.playing;
            fPlay = pos.playing ? 1 : 0;
            en_play(fPlay);
            ++fParamRev;
        }
    } else {
        fLastHostPlaying = getTimePosition().playing;
    }

    const uint32_t gainQ12 = static_cast<uint32_t>(std::lround((static_cast<float>(fMaster) * 0.01f) * 4096.0f));

    uint32_t curFrame = 0u;
    uint32_t evIdx    = 0u;
    while (curFrame < frames) {
        while (evIdx < midiEventCount && midiEvents[evIdx].frame <= curFrame) {
            handleMidiEvent(midiEvents[evIdx]);
            ++evIdx;
        }
        const uint32_t nextFrame = (evIdx < midiEventCount && midiEvents[evIdx].frame < frames)
                                     ? midiEvents[evIdx].frame
                                     : frames;
        const uint32_t chunk = nextFrame - curFrame;
        if (chunk > 0u) {
            fResampler.process(outL + curFrame, outR + curFrame, chunk, gainQ12);
            curFrame = nextFrame;
        }
    }
    while (evIdx < midiEventCount) {
        handleMidiEvent(midiEvents[evIdx]);
        ++evIdx;
    }

    /* Drain outgoing MIDI packets from grid.c Light Pulse / clock */
    GridBridge::MidiPacket pkt;
    while (GridBridge::popMidiOut(pkt)) {
        MidiEvent me;
        me.frame   = 0u;
        me.size    = (pkt.status == 0xF8u) ? 1u : 3u;
        me.data[0] = pkt.status;
        me.data[1] = pkt.data1;
        me.data[2] = pkt.data2;
        me.data[3] = 0u;
        me.dataExt = nullptr;
        if (!writeMidiEvent(me))
            break;
    }

    GridBridge::publishTelemetry(static_cast<uint8_t>(fScene),
                                 static_cast<uint8_t>(fPar[P_CHORDMODE]),
                                 static_cast<uint8_t>(fPar[P_ROOT]),
                                 static_cast<uint8_t>(fPar[P_SCALE]),
                                 static_cast<uint8_t>(fHostSync),
                                 fPar[P_TEMPO],
                                 gLiveInstances.load(std::memory_order_relaxed) > 1,
                                 fPar,
                                 static_cast<uint8_t>(fPlay),
                                 static_cast<uint8_t>(fFreeze),
                                 fParamRev,
                                 fActiveView,
                                 fViewLinked,
                                 fViewRev,
                                 fLiveNotes,
                                 fHwOctave);
}

Plugin* createPlugin()
{
    return new GridPlugin();
}

END_NAMESPACE_DISTRHO
