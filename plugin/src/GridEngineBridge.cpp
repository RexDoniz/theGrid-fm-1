/* SPDX-License-Identifier: MPL-2.0 */
#include "GridEngineBridge.hpp"
#include <cstring>

namespace GridBridge {

static std::atomic<const void*> gOwner{nullptr};
static std::atomic<bool>        gClaimRequest{false};

/* SPSC MIDI out ring buffer */
static constexpr uint32_t kMidiQueueCap = 128u;
static MidiPacket            gMidiQueue[kMidiQueueCap];
static std::atomic<uint32_t> gMidiWrite{0u};
static std::atomic<uint32_t> gMidiRead{0u};

/* Seqlock-protected telemetry snapshot */
static std::atomic<uint32_t> gSeq{0u};
static Telemetry             gSnap{};

bool tryAcquire(const void* owner)
{
    const void* expected = nullptr;
    if (gOwner.compare_exchange_strong(expected, owner, std::memory_order_acq_rel)) {
        return true;
    }
    return expected == owner;
}

void claim(const void* owner)
{
    gOwner.store(owner, std::memory_order_release);
}

void release(const void* owner)
{
    const void* expected = owner;
    gOwner.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
}

bool isOwner(const void* owner)
{
    return gOwner.load(std::memory_order_acquire) == owner;
}

bool hasAnyOwner()
{
    return gOwner.load(std::memory_order_acquire) != nullptr;
}

void requestClaimFromUI()
{
    gClaimRequest.store(true, std::memory_order_release);
}

bool consumeClaimRequest()
{
    return gClaimRequest.exchange(false, std::memory_order_acq_rel);
}

void clearMidiOut()
{
    gMidiRead.store(gMidiWrite.load(std::memory_order_acquire), std::memory_order_release);
}

bool popMidiOut(MidiPacket& out)
{
    const uint32_t r = gMidiRead.load(std::memory_order_relaxed);
    const uint32_t w = gMidiWrite.load(std::memory_order_acquire);
    if (r == w)
        return false;
    out = gMidiQueue[r & (kMidiQueueCap - 1u)];
    gMidiRead.store(r + 1u, std::memory_order_release);
    return true;
}

void publishTelemetry(uint8_t activeScene, uint8_t chordMode, uint8_t rootPc, uint8_t scaleIdx,
                      uint8_t hostSync, int16_t tempo, bool hasMulti,
                      const int16_t* par, uint8_t playParam, uint8_t freezeParam, uint32_t paramRev,
                      uint8_t activeView, uint8_t viewLinked, uint32_t viewRev,
                      const uint8_t* liveNotes, int8_t hwOctave)
{
    const uint32_t s = gSeq.load(std::memory_order_relaxed);
    gSeq.store(s + 1u, std::memory_order_release);

    gSnap.playing   = en_playing;
    gSnap.frozen    = en_frozen;
    gSnap.extClock  = en_ext;
    gSnap.chordRoot = en_chord_root;
    int pcs[EN_NPAD + 1];
    pcs[0] = en_chord_root;
    for (int i = 0; i < EN_NPAD; ++i) {
        gSnap.chord[i]   = en_chord[i];
        gSnap.padNote[i] = en_pad_note[i];
        gSnap.padAmp[i]  = en_pad_amp[i];
        pcs[i + 1]       = en_chord[i] % 12;
    }
    en_chord_name(pcs, EN_NPAD + 1, gSnap.chordName);
    gSnap.arpStep   = en_arp_step;
    gSnap.arpNote   = en_arp_note;
    gSnap.bassNote  = en_bass_note;
    gSnap.arpMask   = en_arp_mask;
    gSnap.pulseCnt  = en_pulse_cnt;
    gSnap.bassCnt   = en_bass_cnt;
    gSnap.sparkCnt  = en_spark_cnt;
    gSnap.padLevel  = en_pad_level;
    gSnap.bassLevel = en_bass_level;
    gSnap.arpGlow   = en_arp_glow;
    gSnap.sparkGlow = en_spark_glow;
    gSnap.lfoVal    = en_lfo_val;
    gSnap.pumpVal   = en_pump_val;
    gSnap.beatPhase = en_beat_phase;
    gSnap.outPeak   = en_out_peak;
    for (int i = 0; i < 12; ++i)
        gSnap.spec[i] = en_spec[i];

    gSnap.activeScene       = activeScene;
    gSnap.chordMode         = chordMode;
    gSnap.rootPc            = rootPc;
    gSnap.scaleIdx          = scaleIdx;
    gSnap.hostSync          = hostSync;
    gSnap.tempo             = tempo;
    gSnap.hasOwner          = (gOwner.load(std::memory_order_relaxed) != nullptr) ? 1u : 0u;
    gSnap.multipleInstances = hasMulti ? 1u : 0u;
    gSnap.uiClaimPending    = gClaimRequest.load(std::memory_order_relaxed) ? 1u : 0u;
    if (par) {
        std::memcpy(gSnap.par, par, sizeof(gSnap.par));
        gSnap.driveParam = static_cast<uint8_t>(par[P_DRIVE] < 0 ? 0 : (par[P_DRIVE] > 100 ? 100 : par[P_DRIVE]));
    }
    gSnap.playParam   = playParam;
    gSnap.freezeParam = freezeParam;
    gSnap.paramRev    = paramRev;
    gSnap.keyCnt      = en_key_cnt;
    gSnap.lastKey     = en_last_key;
    gSnap.activeView  = activeView;
    gSnap.viewLinked  = viewLinked;
    gSnap.viewRev     = viewRev;
    if (liveNotes)
        std::memcpy(gSnap.liveNotes, liveNotes, sizeof(gSnap.liveNotes));
    gSnap.hwOctave    = hwOctave;

    gSeq.store(s + 2u, std::memory_order_release);
}

void readTelemetry(Telemetry& out)
{
    for (int attempt = 0; attempt < 8; ++attempt) {
        const uint32_t s1 = gSeq.load(std::memory_order_acquire);
        if (s1 & 1u)
            continue;
        std::memcpy(&out, &gSnap, sizeof(Telemetry));
        const uint32_t s2 = gSeq.load(std::memory_order_acquire);
        if (s1 == s2)
            return;
    }
}

} // namespace GridBridge

/* Called by app/dsp/grid.c */
extern "C" void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    const uint32_t w = GridBridge::gMidiWrite.load(std::memory_order_relaxed);
    const uint32_t r = GridBridge::gMidiRead.load(std::memory_order_acquire);
    if ((w - r) >= GridBridge::kMidiQueueCap)
        return;
    GridBridge::gMidiQueue[w & (GridBridge::kMidiQueueCap - 1u)] = {
        static_cast<uint8_t>(st & 0xFFu),
        static_cast<uint8_t>(d1 & 0x7Fu),
        static_cast<uint8_t>(d2 & 0x7Fu)
    };
    GridBridge::gMidiWrite.store(w + 1u, std::memory_order_release);
}
