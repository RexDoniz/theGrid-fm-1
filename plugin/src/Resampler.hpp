/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

extern "C" {
#include "grid.h"
}

/* Lightweight stereo 44.1 kHz -> host sample rate resampler.
 * Preserves exact FM-1 DSP timbre, ZDF filter cutoff scaling, Chorus, Delay & Dattorro Reverb timing.
 * Zero latency passthrough at 44100 Hz; 4-point Catmull-Rom / Hermite cubic interpolation otherwise.
 * No heap allocations on the audio thread. */
class GridResampler {
public:
    static constexpr double   kNativeSR  = static_cast<double>(EN_SR);
    static constexpr uint32_t kPullChunk = 256u;

    GridResampler() noexcept { reset(kNativeSR); }

    void reset(double hostSampleRate) noexcept
    {
        if (hostSampleRate < 8000.0)
            hostSampleRate = kNativeSR;
        fHostSR      = hostSampleRate;
        fRatio       = kNativeSR / hostSampleRate;
        fPassthrough = (std::fabs(hostSampleRate - kNativeSR) < 1.0);
        fPhase       = 0.0;
        fBufPos      = 0u;
        fBufCount    = 0u;
        std::memset(fHistL, 0, sizeof(fHistL));
        std::memset(fHistR, 0, sizeof(fHistR));
        std::memset(fRaw,   0, sizeof(fRaw));
    }

    double getHostSampleRate() const noexcept { return fHostSR; }
    bool   isPassthrough()     const noexcept { return fPassthrough; }

    void process(float* outL, float* outR, uint32_t numFrames, uint32_t gainQ12) noexcept
    {
        if (numFrames == 0u)
            return;

        static constexpr float kScale = 1.0f / 8388608.0f;

        if (fPassthrough) {
            uint32_t done = 0u;
            while (done < numFrames) {
                uint32_t chunk = numFrames - done;
                if (chunk > kPullChunk)
                    chunk = kPullChunk;
                en_render(fRaw, chunk, gainQ12);
                for (uint32_t i = 0u; i < chunk; ++i) {
                    outL[done + i] = static_cast<float>(fRaw[2u * i])      * kScale;
                    outR[done + i] = static_cast<float>(fRaw[2u * i + 1u]) * kScale;
                }
                done += chunk;
            }
            return;
        }

        /* 4-point Hermite cubic interpolation from native 44.1 kHz stream */
        for (uint32_t i = 0u; i < numFrames; ++i) {
            while (fPhase >= 1.0) {
                pullOne(gainQ12, kScale);
                fPhase -= 1.0;
            }
            const float t = static_cast<float>(fPhase);
            outL[i] = hermite(fHistL[0], fHistL[1], fHistL[2], fHistL[3], t);
            outR[i] = hermite(fHistR[0], fHistR[1], fHistR[2], fHistR[3], t);
            fPhase += fRatio;
        }
    }

private:
    static inline float hermite(float y0, float y1, float y2, float y3, float t) noexcept
    {
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    inline void pullOne(uint32_t gainQ12, float scale) noexcept
    {
        if (fBufPos >= fBufCount) {
            en_render(fRaw, kPullChunk, gainQ12);
            fBufPos   = 0u;
            fBufCount = kPullChunk;
        }
        const float sl = static_cast<float>(fRaw[2u * fBufPos])      * scale;
        const float sr = static_cast<float>(fRaw[2u * fBufPos + 1u]) * scale;
        ++fBufPos;

        fHistL[0] = fHistL[1]; fHistL[1] = fHistL[2]; fHistL[2] = fHistL[3]; fHistL[3] = sl;
        fHistR[0] = fHistR[1]; fHistR[1] = fHistR[2]; fHistR[2] = fHistR[3]; fHistR[3] = sr;
    }

    double   fHostSR      = kNativeSR;
    double   fRatio       = 1.0;
    double   fPhase       = 0.0;
    bool     fPassthrough = true;
    uint32_t fBufPos      = 0u;
    uint32_t fBufCount    = 0u;
    float    fHistL[4]    = {};
    float    fHistR[4]    = {};
    int32_t  fRaw[kPullChunk * 2u] = {};
};
