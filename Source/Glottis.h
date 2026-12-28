// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// What the vocal folds do to the air, once per note cycle: the Liljencrants-Fant pulse, from pressed (Rd 0.3) to breathy (Rd 2.7),
// worked out once and kept as band-limited tables. The folds snap shut at the same place in every table, so they can be mixed.
#include <algorithm>
#include <array>
#include <vector>

namespace ev
{
class Glottis
{
public:
    static constexpr int kShapes = 12, kLevels = 17, kLen = 4096, kAir = 256; static constexpr float kShut = 0.8f;       // where in the cycle they snap shut
    static const Glottis& get();
    static float rd (int shape);                                          // of each table
    const float* wave (int shape, int level) const { return &data[(size_t) ((shape * kLevels + level) * (kLen + 1))]; }

    // which tables a note needs, and how much of each
    struct Where { const float *a0, *a1, *b0, *b1; float shape, level; const float *air0, *air1; };       // a: the softer level, b: with more overtones
    Where find (float rdWanted, float cyclesPerSample) const;
    static constexpr int kOvertones = 64; float overtone (float rdWanted, int n) const { const float s = place (rdWanted); const int i = std::min (kShapes - 2, (int) s); const auto &a = strength[(size_t) i], &b = strength[(size_t) i + 1]; return a[(size_t) n] + (b[(size_t) n] - a[(size_t) n]) * (s - (float) i); }      // how strong overtone n is, 0 being the note itself

private:
    Glottis(); static float place (float rdWanted);
    std::array<std::array<float, kOvertones>, kShapes> strength {};
    std::vector<float> data; std::array<std::array<float, kAir + 1>, kShapes> air {};       // how the breath swells and sinks within a cycle: it follows the air that goes through (Gobl 2006)
};
} // namespace ev
