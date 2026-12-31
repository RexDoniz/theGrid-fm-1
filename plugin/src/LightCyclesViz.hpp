/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

/* HD Light Cycles Arena Simulation (mirroring app/ui.c behavior in floating-point HD coords). */
class LightCyclesViz {
public:
    static constexpr int   kTrailMax = 36;
    static constexpr int   kNShards  = 12;
    static constexpr int   kNStars   = 10;
    static constexpr float kArenaW   = 936.0f;
    static constexpr float kArenaH   = 212.0f;
    static constexpr float kHorizY   = 82.0f;
    static constexpr float kX0       = 18.0f;
    static constexpr float kX1       = kArenaW - 18.0f;
    static constexpr float kY0       = kHorizY + 8.0f;
    static constexpr float kY1       = kArenaH - 12.0f;
    static constexpr float kStep     = 6.0f;

    struct Bike {
        float x, y;
        float dx, dy;
        float tx[kTrailMax];
        float ty[kTrailMax];
        int   tn;
        float glow;
        int   cooldown;
    };

    struct Shard {
        float x, y, vx, vy;
        float ttl;
        bool  isClu;
    };

    struct Star {
        float x, y;
        float ttl;
    };

    Bike  bike[2]; /* 0 = Cyan (Light Pulse/Notes), 1 = Clu Orange (Bass/Chords) */
    Shard shard[kNShards];
    Star  star[kNStars];
    float sparkX = 0.0f, sparkY = 0.0f, sparkTtl = 0.0f;
    float knobRipple = 0.0f;
    float shockWave  = 0.0f;
    bool  shockAmber = false;
    float turbo      = 0.0f;
    int   fxParam    = -1;
    float fxNorm     = 0.5f;
    float fxTtl      = 0.0f;
    float fxPhase    = 0.0f;
    int   fxDir      = 1;

    LightCyclesViz() noexcept { reset(); }

    void reset() noexcept
    {
        std::memset(this, 0, sizeof(*this));
        fRng = 0x54524F4Eu;
        initBike(bike[0], 210.0f, 152.0f,  kStep, 0.0f);
        initBike(bike[1], 726.0f, 124.0f, -kStep, 0.0f);
    }

    void triggerBurst(float x, float y, bool cluBias) noexcept
    {
        sparkX   = x;
        sparkY   = y;
        sparkTtl = 18.0f;
        for (int i = 0; i < kNShards; ++i) {
            const float ang = static_cast<float>(i) * (6.2831853f / static_cast<float>(kNShards));
            const float spd = 3.2f + static_cast<float>(nextRand() & 7u) * 0.45f;
            shard[i].x     = x;
            shard[i].y     = y;
            shard[i].vx    = std::cos(ang) * spd;
            shard[i].vy    = std::sin(ang) * spd * 0.72f;
            shard[i].ttl   = 14.0f + static_cast<float>(nextRand() & 7u);
            shard[i].isClu = cluBias ? ((i & 1) == 0) : ((i & 1) != 0);
        }
        bike[0].glow = 1.0f;
        bike[1].glow = 1.0f;
    }

    void triggerKnobRipple() noexcept { knobRipple = 1.0f; }

    void triggerKnobAction(int dir, bool amber = false) noexcept
    {
        knobRipple = 1.0f;
        shockWave  = 1.0f;
        shockAmber = amber;
        turbo      = 0.85f;
        turnDir(bike[1], dir >= 0 ? 1 : -1);
    }

    void triggerKnobFx(int paramIdx, float normVal, int dir, bool amber = false) noexcept
    {
        triggerKnobAction(dir, amber);
        if (paramIdx >= 0 && paramIdx <= 3) {
            fxParam = paramIdx;
            fxNorm  = clampf(normVal, 0.0f, 1.0f);
            fxTtl   = 48.0f;
            fxDir   = (dir >= 0) ? 1 : -1;
        }
    }

    void triggerButtonAction(bool amber, bool bothTurn) noexcept
    {
        shockWave  = 1.0f;
        shockAmber = amber;
        turbo      = 1.0f;
        bike[0].glow = 1.0f;
        bike[1].glow = 1.0f;
        if (bothTurn) {
            turn90(bike[0]);
            turn90(bike[1]);
            triggerBurst(bike[0].x, bike[0].y, amber);
        }
    }

    void step(uint32_t pulseCnt, uint32_t bassCnt, uint32_t sparkCnt,
              uint32_t keyCnt, uint8_t lastKey,
              float outPeak, float bassLevel, float arpGlow, float driveNorm,
              bool playing, bool frozen) noexcept
    {
        const bool pulseEvt = (pulseCnt != fLastPulse);
        const bool bassEvt  = (bassCnt  != fLastBass);
        const bool sparkEvt = (sparkCnt != fLastSpark);
        const bool keyEvt   = (keyCnt   != fLastKey);
        fLastPulse = pulseCnt;
        fLastBass  = bassCnt;
        fLastSpark = sparkCnt;
        fLastKey   = keyCnt;
        ++fFrame;

        if (keyEvt) {
            const float kn = clampf(static_cast<float>(lastKey), 36.0f, 84.0f);
            const float targetY = (kY1 - 8.0f) - ((kn - 36.0f) / 48.0f) * (kY1 - kY0 - 16.0f);
            steerY(bike[0], targetY);
            turbo = 1.0f;
            if (sparkTtl <= 2.0f)
                triggerBurst(bike[0].x, bike[0].y, false);
        } else if (pulseEvt) {
            bike[0].glow = 1.0f;
            if (bike[0].cooldown <= 0) turn90(bike[0]);
        }
        if (bassEvt) {
            bike[1].glow = 1.0f;
            if (bike[1].cooldown <= 0) turn90(bike[1]);
        }
        if (sparkEvt) {
            const int idx = static_cast<int>(nextRand() % kNStars);
            star[idx].x   = 36.0f + static_cast<float>(nextRand() % static_cast<uint32_t>(kArenaW - 72.0f));
            star[idx].y   = 14.0f + static_cast<float>(nextRand() % static_cast<uint32_t>(kHorizY - 26.0f));
            star[idx].ttl = 34.0f;
        }

        const float speedScale = frozen
            ? 0.22f
            : clampf((playing ? 0.85f : 0.36f) + outPeak * 0.95f + bassLevel * 0.55f +
                     arpGlow * 0.45f + driveNorm * 0.35f + turbo * 0.75f, 0.32f, 2.25f);
        for (int bi = 0; bi < 2; ++bi) {
            Bike& b = bike[bi];
            if (b.cooldown > 0) --b.cooldown;
            b.glow = b.glow * 0.90f + clampf(0.32f + outPeak * 0.65f, 0.32f, 1.0f) * 0.10f;

            float nx = b.x + b.dx * speedScale;
            float ny = b.y + b.dy * speedScale;
            if (nx <= kX0 || nx >= kX1 || ny <= kY0 || ny >= kY1) {
                turn90(b);
                nx = clampf(b.x + b.dx * speedScale, kX0, kX1);
                ny = clampf(b.y + b.dy * speedScale, kY0, kY1);
            }
            b.x = nx;
            b.y = ny;
            if (b.tn > 0) {
                b.tx[b.tn - 1] = nx;
                b.ty[b.tn - 1] = ny;
            }
            if (b.cooldown <= 0 && (nextRand() & 47u) == 0u)
                turn90(b);
        }

        const float dx = bike[0].x - bike[1].x;
        const float dy = bike[0].y - bike[1].y;
        if (dx * dx + dy * dy < 1600.0f && sparkTtl <= 0.1f) {
            triggerBurst((bike[0].x + bike[1].x) * 0.5f, (bike[0].y + bike[1].y) * 0.5f, true);
        }

        if (sparkTtl > 0.0f) sparkTtl = (sparkTtl > 1.0f) ? (sparkTtl - 1.0f) : 0.0f;
        if (knobRipple > 0.0f) knobRipple = (knobRipple > 0.055f) ? (knobRipple - 0.055f) : 0.0f;
        if (shockWave > 0.0f) shockWave = (shockWave > 0.048f) ? (shockWave - 0.048f) : 0.0f;
        if (turbo > 0.0f) turbo = (turbo > 0.042f) ? (turbo - 0.042f) : 0.0f;
        if (fxTtl > 0.0f) fxTtl = (fxTtl > 1.0f) ? (fxTtl - 1.0f) : 0.0f;
        fxPhase += 0.055f + fxNorm * 0.09f;

        for (int i = 0; i < kNShards; ++i) {
            if (shard[i].ttl > 0.0f) {
                shard[i].x += shard[i].vx;
                shard[i].y += shard[i].vy;
                shard[i].ttl -= 1.0f;
            }
        }
        for (int i = 0; i < kNStars; ++i) {
            if (star[i].ttl > 0.0f) star[i].ttl -= 1.0f;
        }
    }

private:
    static inline float clampf(float v, float lo, float hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

    uint32_t nextRand() noexcept
    {
        fRng ^= fRng << 13;
        fRng ^= fRng >> 17;
        fRng ^= fRng << 5;
        return fRng;
    }

    static void pushTrail(Bike& b, float x, float y) noexcept
    {
        if (b.tn < kTrailMax) {
            b.tx[b.tn] = x;
            b.ty[b.tn] = y;
            ++b.tn;
        } else {
            for (int i = 0; i < kTrailMax - 1; ++i) {
                b.tx[i] = b.tx[i + 1];
                b.ty[i] = b.ty[i + 1];
            }
            b.tx[kTrailMax - 1] = x;
            b.ty[kTrailMax - 1] = y;
        }
    }

    static void initBike(Bike& b, float x, float y, float dx, float dy) noexcept
    {
        b.x = x; b.y = y; b.dx = dx; b.dy = dy;
        b.tn = 0; b.glow = 0.85f; b.cooldown = 0;
        pushTrail(b, x, y);
    }

    void turn90(Bike& b) noexcept
    {
        if (std::fabs(b.dx) > 0.1f) {
            const float up = b.y - kY0;
            const float dn = kY1 - b.y;
            const bool goUp = (up > dn + 24.0f) ? true : ((dn > up + 24.0f) ? false : ((nextRand() & 1u) != 0u));
            b.dx = 0.0f;
            b.dy = goUp ? -kStep : kStep;
        } else {
            const float left  = b.x - kX0;
            const float right = kX1 - b.x;
            const bool goLeft = (left > right + 60.0f) ? true : ((right > left + 60.0f) ? false : ((nextRand() & 1u) != 0u));
            b.dx = goLeft ? -kStep : kStep;
            b.dy = 0.0f;
        }
        pushTrail(b, b.x, b.y);
        b.cooldown = 6;
    }

    void steerY(Bike& b, float targetY) noexcept
    {
        b.dx = 0.0f;
        b.dy = (targetY < b.y) ? -kStep : kStep;
        pushTrail(b, b.x, b.y);
        b.cooldown = 4;
        b.glow = 1.0f;
    }

    void turnDir(Bike& b, int dir) noexcept
    {
        float ndx = dir > 0 ? -b.dy : b.dy;
        float ndy = dir > 0 ? b.dx : -b.dx;
        if (std::fabs(ndx) < 0.1f && std::fabs(ndy) < 0.1f) { ndx = kStep; ndy = 0.0f; }
        if (b.x + ndx <= kX0 || b.x + ndx >= kX1) ndx = -ndx;
        if (b.y + ndy <= kY0 || b.y + ndy >= kY1) ndy = -ndy;
        b.dx = ndx;
        b.dy = ndy;
        pushTrail(b, b.x, b.y);
        b.cooldown = 4;
        b.glow = 1.0f;
    }

    uint32_t fRng       = 0x54524F4Eu;
    uint32_t fLastPulse = 0u;
    uint32_t fLastBass  = 0u;
    uint32_t fLastSpark = 0u;
    uint32_t fLastKey   = 0u;
    uint32_t fFrame     = 0u;
};
