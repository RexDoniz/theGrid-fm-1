/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <cstdint>
#include <vector>
#include "rex_sig.h"

/* Decodes app/rex_sig.h 2-bit anti-aliased signature bitmap directly into an RGBA buffer
 * with warm amber/gold TRON: Legacy bloom halo. Single source of truth — zero duplicated assets. */
namespace RexSignature {

static constexpr uint32_t kPad  = 3u;
static constexpr uint32_t kOutW = REX_SIG_W + kPad * 2u;
static constexpr uint32_t kOutH = REX_SIG_H + kPad * 2u;

inline std::vector<uint8_t> buildAmberRGBA()
{
    std::vector<uint8_t> out(kOutW * kOutH * 4u, 0u);
    auto sample = [](int x, int y) -> uint32_t {
        if (x < 0 || y < 0 || x >= REX_SIG_W || y >= REX_SIG_H)
            return 0u;
        const uint32_t idx = static_cast<uint32_t>(y * REX_SIG_W + x);
        return (REX_SIG_DATA[idx >> 2] >> ((idx & 3u) * 2u)) & 3u;
    };

    for (uint32_t oy = 0u; oy < kOutH; ++oy) {
        for (uint32_t ox = 0u; ox < kOutW; ++ox) {
            const int x = static_cast<int>(ox) - static_cast<int>(kPad);
            const int y = static_cast<int>(oy) - static_cast<int>(kPad);
            const uint32_t lvl = sample(x, y);

            uint8_t r = 0, g = 0, b = 0, a = 0;
            if (lvl == 3u) {
                r = 255; g = 232; b = 185; a = 255; /* hot gold-amber core */
            } else if (lvl == 2u) {
                r = 255; g = 148; b = 28;  a = 235; /* bright amber stroke */
            } else if (lvl == 1u) {
                r = 210; g = 92;  b = 0;   a = 155; /* anti-aliased edge */
            } else {
                /* Soft radial amber bloom from nearby core pixels */
                int glow = 0;
                for (int dy = -2; dy <= 2; ++dy) {
                    for (int dx = -2; dx <= 2; ++dx) {
                        const uint32_t n = sample(x + dx, y + dy);
                        if (n >= 2u) {
                            const int d2 = dx * dx + dy * dy;
                            if (d2 <= 1)      glow += (n == 3u) ? 46 : 24;
                            else if (d2 <= 4) glow += (n == 3u) ? 18 : 9;
                        }
                    }
                }
                if (glow > 0) {
                    r = 255; g = 106; b = 0;
                    a = static_cast<uint8_t>(glow > 140 ? 140 : glow);
                }
            }

            const size_t p = (static_cast<size_t>(oy) * kOutW + ox) * 4u;
            out[p + 0] = r;
            out[p + 1] = g;
            out[p + 2] = b;
            out[p + 3] = a;
        }
    }
    return out;
}

} // namespace RexSignature
