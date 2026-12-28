// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Where the tongue and the jaw are, and which resonances that gives. The window draws its map of vowels with the same sums.
#include <algorithm>
#include <cmath>

namespace ev
{
struct MouthMap
{
    static float jawToF1 (float y) { return 270.f * std::pow (780.f / 270.f, y); }
    static float backF2 (float y) { return 720.f + 400.f * y; }
    static float frontF2 (float y) { return 2350.f - 560.f * y; }
    // x: tongue back to front, y: jaw closed to open. f: five resonances of a grown man
    static void at (float x, float y, float* f)
    {
        x = std::clamp (x, 0.f, 1.f); y = std::clamp (y, 0.f, 1.f); const float b = backF2 (y), e = frontF2 (y);
        f[0] = jawToF1 (y); f[1] = b * std::pow (e / b, x); f[2] = (2400.f + 220.f * std::min (1.f, 1.6f * y)) * (1 - x) + (2650.f - 190.f * y) * x - 160.f * x * (1 - x); f[3] = 3380.f + 40.f * x; f[4] = 4300.f;
    }
    static void find (float f1, float f2, float& x, float& y)
    {
        y = std::clamp (std::log (std::max (200.f, f1) / 270.f) / std::log (780.f / 270.f), 0.f, 1.f); const float b = backF2 (y), e = frontF2 (y); x = std::clamp (std::log (std::max (400.f, f2) / b) / std::log (e / b), 0.f, 1.f);
    }
};
} // namespace ev
