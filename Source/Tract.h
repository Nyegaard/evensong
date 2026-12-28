// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// From a mouth to a voice: where the resonances of THIS throat lie when it makes the shape in the table of sounds, and how wide they are.
// The table is a grown man's. A bass, an alto or a child isn't the same mouth on another scale: every resonance has a distance of its own.
// Where the numbers come from: overtones of VocalSet's singers (Wilkins et al. 2018, CC BY 4.0) with the source fitted out of them, tracts
// measured in Dresden (Birkholz et al. 2020, CC0), men, women and children speaking (Hillenbrand et al. 1995), and KTH's papers on choir voices.
// The upper resonances and the folds (Folds.h) were fitted together to one target: VocalSet's singers without vibrato and singing
// softly, and the same singers with vibrato less what KTH measured between solo and choir singing (Rossing, Sundberg and Ternstrom 1984 and 1985).
// The fifth resonance and the widths of the upper three are those of Ternstrom's choir voices (1991, Table I). An earlier version had been held
// against recordings of a choir that are only free for non-commercial use. Nothing of that is left: those numbers were thrown away and found again
#include "Simd.h"
#include "Tune.h"
#include <algorithm>
#include <cmath>

namespace ev
{
struct Tract
{
    // how many semitones each resonance lies above a tenor's: the first with the jaw closed and wide open, the second with the tongue back and in front,
    // the third, fourth and fifth. Women sing [i] and [u] with a first resonance hardly higher than a man's, and [a] with one much higher
    struct Section { float body, up[8]; };
    static constexpr int kSections = 5;
    static constexpr Section kSection[kSections] =
    {   //  size      F1: closed, open  F2: back, front   F3      F4      F5     all above
        { -1.8f, -0.5f, -0.5f, -0.5f, -0.5f, -0.7f, -1.1f, -0.8f, -0.8f },      // bass
        {  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f },      // tenor
        {  2.0f,  0.0f,  1.2f,  1.4f,  2.0f,  2.4f,  2.0f,  1.3f,  2.0f },      // alto
        {  3.0f,  0.2f,  1.8f,  1.7f,  2.6f,  2.6f,  2.4f,  1.9f,  2.6f },      // soprano
        {  6.0f,  2.0f,  4.0f,  3.6f,  4.4f,  4.2f,  4.0f,  3.7f,  4.4f },      // child
    };
    // singers keep these two lower than the table, which is speech. Choir basses have the fourth close to 3 kHz whatever they sing (Ternstrom and Sundberg
    // 1987), which would be 0.94, and VocalSet's soloists want 0.89: with the third close by, that is their ring
    EV_MEMBER (kFourth, 0.92f); EV_MEMBER (kFifth, 0.89f);
    static constexpr float kAbove = 4660, kStep = 1000;                  // the ones above the fifth, for a tenor
    EV_MEMBER (kDipAt, 4600); EV_MEMBER (kDipWide, 1450); EV_MEMBER (kHillAt, 7900); EV_MEMBER (kHillWide, 2200);      // beside()
    EV_MEMBER (kWide1, 0.5f); EV_MEMBER (kWideOpen, 0.6339f); EV_MEMBER (kWide2, 0.581f); EV_MEMBER (kWide3, 0.45f); EV_MEMBER (kWide4, 5.6438f); EV_MEMBER (kWide5, -27.3417f); EV_MEMBER (kOpen3, 2.9f); EV_MEMBER (kOpen4, 3.6f); EV_MEMBER (kOpen5, 3.6f);      // how much wider the upper three are in a vowel, and on high notes
    static constexpr float kWideA = 24, kWideB = 16, kWideC = 0.64f;     // widthAbove()

    EV_MEMBER (kOpenJaw, 0.5759f); EV_MEMBER (kJawBack, 0.3967f); EV_MEMBER (kTongue, 0);      // semitones on top of the table in a vowel: the first resonance with the jaw open, closed, and the second
    EV_MEMBER (kBelow, 1.5f); EV_MEMBER (kBelowMen, 0.7f); EV_MEMBER (kBelowAt, 170);      // the bottom of a voice: how much more there is of it (2.5 times at the very bottom), how much of that men get, and up to where (Hz, a tenor)

    float below;       // how much of it this one has
    float up[8];                                                         // the eight columns of kSection for one body, as factors
    // bottom: how much of what lies below, 1 as usual. body: the section. more: how much bigger or smaller this one is than the others in it, and that makes all of it bigger or smaller
    Tract (float body, float more, float bottom)
    {
        int i = 0; while (i < kSections - 2 && body > kSection[i + 1].body) ++i;
        const Section &a = kSection[i], &b = kSection[i + 1];
        const float at = std::clamp (body, kSection[0].body, kSection[kSections - 1].body), t = (at - a.body) / (b.body - a.body), rest = body - at + more;      // giants and chipmunks: from there on it is only size
        for (int k = 0; k < 8; ++k) up[k] = quickExp2 ((a.up[k] + (b.up[k] - a.up[k]) * t + rest) / 12);
        const float w = part (body, 0.3f, 1.7f); below = bottom * kBelow * (kBelowMen + (1 - kBelowMen) * w * w * (3 - 2 * w));
    }
    static float part (float v, float from, float to) { return std::clamp ((v - from) / (to - from), 0.f, 1.f); }

    // pose: five resonances, width: three widths, both as in the table of sounds. vowel: 0 in a consonant, 1 in a vowel. What singers do to their vowels
    // they don't do to their consonants: those have to stay narrow and closed, or r and w get lost
    void shape (const float* pose, const float* width, float vowel, float* f, float* b) const
    {
        const float jaw = part (pose[0], 300, 700), open = jaw * jaw, front = part (pose[1], 900, 2100);
        f[0] = pose[0] * (up[0] + (up[1] - up[0]) * open) * quickExp2 ((kJawBack + (kOpenJaw - kJawBack) * open) * vowel / 12); f[1] = pose[1] * (up[2] + (up[3] - up[2]) * front) * quickExp2 (kTongue * vowel / 12); f[2] = pose[2] * up[4]; f[3] = pose[3] * up[5] * kFourth; f[4] = pose[4] * up[6] * kFifth;
        b[0] = width[0] * (0.8f + 0.2f * up[1]) * (1 + (0.25f + kWideOpen * open) * vowel) * (1 + (kWide1 - 1) * vowel);
        b[1] = width[1] * (0.75f + 0.25f * up[3]) * (1 + 0.5f * (1 - front) * vowel) * (1 + (kWide2 - 1) * vowel); b[2] = width[2] * (0.9f + kWide3 * vowel); b[3] = (140 + kWide4 * vowel) * up[5]; b[4] = (200 + kWide5 * vowel) * up[6];
    }
    // Beside the lowest part of the throat lie two small pockets. They swallow what lies around 5 kHz (a little higher in a woman), and above them real voices
    // come back: Dresden's printed tracts and VocalSet's singers both have a dip there and a hill at 6 to 8 kHz. Two zeros and two poles.
    // Dresden's tracts by themselves, with no folds at all, want zeros at 4390 and 1600 wide, poles at 7400 and 1400 wide. Fitted together with the folds,
    // and pulled towards those, they end up very near: this is a piece of anatomy and doesn't repair anything
    void beside (float sr, float* c) const
    {
        const float per = 1 / sr, z = std::min (kDipAt * up[7], 0.40f * sr), p = std::min (kHillAt * up[7], 0.42f * sr), rz = quickExp (-3.14159265f * kDipWide * up[7] * per), rp = quickExp (-3.14159265f * kHillWide * up[7] * per);
        const float z1 = -2 * rz * quickCos (z * per), z2 = rz * rz, p1 = -2 * rp * quickCos (p * per), p2 = rp * rp, a = (1 + p1 + p2) / (1 + z1 + z2); c[0] = a; c[1] = a * z1; c[2] = a * z2; c[3] = p1; c[4] = p2;
    }
    // on high notes the folds hardly touch any more, and a throat that is open below swallows more
    static void open (float f0, float* b) { const float x = std::max (0.f, f0 - 420), y = std::min (x, 250.f); b[0] += 0.13f * x; b[1] += 0.25f * x; b[2] += kOpen3 * y; b[3] += kOpen4 * y; b[4] += kOpen5 * y; }
    // m, n, ng: the lowest resonance is now the nose's. The mouth's own first one goes up to where the nose has its dip and vanishes in it (Klatt 1980).
    // Left where it was, it would take everything above it down by another 6 dB, and the listener would hear b and d
    void murmur (float nasal, float* f) const { f[0] += 130 * up[0] * nasal * nasal; }
    // the ring: three resonances move together
    void ring (float amount, float* f, float* b) const
    {
        f[2] += (2550 * up[4] - f[2]) * amount * 0.75f; f[3] += (2900 * up[5] - f[3]) * amount * 0.85f; f[4] += (3300 * up[6] - f[4]) * amount * 0.8f; b[2] *= 1 - 0.55f * amount; b[3] *= 1 - 0.60f * amount; b[4] *= 1 - 0.55f * amount;
    }
    // High notes, as VocalSet's women sing them. The jaw opens before the note runs past the first resonance. That moves the second as well: down when
    // the tongue is in front (half as far as measured, or a high [i] is no longer one), up when it lies back. There it goes on climbing with the second overtone
    static float over (float v, float least, float soft) { const float x = (least + soft - v) / soft; return x <= 0 ? v : x > 2 ? least : v + soft * x * x * 0.25f; }
    static void high (float tongue, float f0, float vowel, float* f)
    {
        const float front = part (tongue, 900, 2100), back = 1 - front, was = f[0]; f[0] = over (was, f0 * (1.04f + 0.06f * back * vowel), 60 + (40 + 60 * back) * vowel);
        if (f[0] > was * 1.0001f) f[1] *= std::pow (f[0] / was, (0.4f * back - 0.10f * front) * vowel);
        const float to = std::min (over (f[1], 1.96f * f0, 120), 1.35f * f[1]); f[1] += (to - f[1]) * 0.8f * back * vowel;
    }
    float above (int k) const { return (kAbove + kStep * (float) (k - 5)) * up[7]; }        // k: 5 is the sixth resonance
    // narrow enough that single overtones stand out and the treble swells with a vibrato, as it does in singers. Any narrower and breath begins to whistle:
    // at these widths its peaks stand 10 dB above what surrounds them, and in VocalSet's breathy singing 10 to 11
    static float widthAbove (float hz) { const float khz = hz * 0.001f; return kWideA + kWideB * khz + kWideC * khz * khz; }
};
} // namespace ev
