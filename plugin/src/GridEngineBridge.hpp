/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <cstdint>
#include <atomic>

extern "C" {
#include "grid.h"
}

namespace GridBridge {

struct MidiPacket {
    uint8_t status;
    uint8_t data1;
    uint8_t data2;
};

struct Telemetry {
    uint8_t  playing;
    uint8_t  frozen;
    uint8_t  extClock;
    uint8_t  chord[EN_NPAD];
    uint8_t  chordRoot;
    char     chordName[16];
    uint8_t  arpStep;
    uint8_t  arpNote;
    uint8_t  bassNote;
    uint16_t arpMask;
    uint32_t pulseCnt;
    uint32_t bassCnt;
    uint32_t sparkCnt;
    float    padLevel;
    float    bassLevel;
    float    arpGlow;
    float    sparkGlow;
    float    lfoVal;
    float    pumpVal;
    float    beatPhase;
    float    outPeak;
    float    spec[12];
    uint8_t  padNote[EN_NPAD];
    float    padAmp[EN_NPAD];
    uint8_t  activeScene;
    uint8_t  chordMode;
    uint8_t  rootPc;
    uint8_t  scaleIdx;
    uint8_t  hostSync;
    int16_t  tempo;
    uint8_t  hasOwner;
    uint8_t  multipleInstances;
    uint8_t  uiClaimPending;
    uint8_t  ownerIdTag;
    int16_t  par[P_NPARAMS];
    uint8_t  playParam;
    uint8_t  freezeParam;
    uint32_t paramRev;
    uint32_t keyCnt;
    uint8_t  lastKey;
    uint8_t  driveParam;
    uint8_t  activeView;
    uint8_t  viewLinked;
    uint32_t viewRev;
    uint8_t  liveNotes[16];
    int8_t   hwOctave;
};

/* Single-engine atomic ownership (app/dsp/grid.c uses static globals for FM-1 RAM parity). */
bool tryAcquire(const void* owner);
void claim(const void* owner);
void release(const void* owner);
bool isOwner(const void* owner);
bool hasAnyOwner();
void requestClaimFromUI();
bool consumeClaimRequest();

/* Lock-free MIDI out queue (fed by en_midi_out() inside grid.c, drained by GridPlugin::run()). */
void clearMidiOut();
bool popMidiOut(MidiPacket& out);

/* Lock-free telemetry snapshot (written by audio thread, read by UI thread). */
void publishTelemetry(uint8_t activeScene, uint8_t chordMode, uint8_t rootPc, uint8_t scaleIdx,
                      uint8_t hostSync, int16_t tempo, bool hasMulti,
                      const int16_t* par, uint8_t playParam, uint8_t freezeParam, uint32_t paramRev,
                      uint8_t activeView = 0, uint8_t viewLinked = 0, uint32_t viewRev = 0,
                      const uint8_t* liveNotes = nullptr, int8_t hwOctave = 0);
void readTelemetry(Telemetry& out);

} // namespace GridBridge
