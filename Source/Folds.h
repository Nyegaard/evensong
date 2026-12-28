// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// How a pair of vocal folds changes with how hard, how high and by whom it is sung.
// The pulse in Glottis.cpp snaps shut at once. How softly real folds close is a low-pass behind it, "shut": between 1 and 5 kHz for people who sing.
// The harder they sing, the shorter the folds are open (rd) and the faster they close, and the more overtones there are. That is what makes loud
// singing bright.
// The noise of a voice belongs to the voice: it grows and fades with it ("hiss"). Only a whisper ("air") and the Breath knob have air of their own.
// The numbers were fitted to VocalSet (Wilkins and others 2018, CC BY 4.0) with the pitches of Annotated-VocalSet (Faghih and Timoney 2022, CC BY 4.0),
// less what KTH measured between solo and choir singing, together with the mouth in Tract.h (fitted by scripts that are not in this repo).
// Another fit then found the closing and the hiss again, with a roof at what VocalSet's soloists have themselves: nobody in a choir has more than they do at
// 3 to 5 kHz on soft and medium notes, or at 5 to 8 kHz on any. That is why men close a little more slowly at 0.75 than at 0.5: their soloists have no more
// up there either when they get loud. Above 0.75, where nobody was recorded, it goes on rising by hand.
// Women sing in a chest voice too: below about E5 (chestAt), a little higher the louder and the more pressed they are (chestCarry, chestPress, in semitones), and with a soft change
// between. Only a strong voice gets it here (chestLoud), because soft and medium low notes of women were already closing firmly enough in both sets of recordings
#include "Simd.h"
#include "Tune.h"
#include <algorithm>
#include <cmath>
#ifdef EV_TUNE
 #include <cstdio>
 #include <cstdlib>
 #include <cstring>
#endif

namespace ev
{
EV_NUMBER (kRdMore, 0.0932f);  EV_NUMBER (kShutMore, -0.6099f);  EV_NUMBER (kNoiseTimes, 1.6f);       // for everybody at any strength: added to rd (less is firmer), octaves added to shut (more is brighter), times the noise that belongs to the voice
struct Way { float rd = 1, voiceDb = 0, askedDb = 0, air = 0, hiss = 0, jaw = 1, growl = 0, shut = 4000, top = 20000, bottom = 1; };        // shut, top: Hz

struct FoldTable
{
    static constexpr int n = 8;
    float at[n]    { 0.00f, 0.12f, 0.20f, 0.30f, 0.50f, 0.75f, 0.90f, 1.00f };          // the Effort knob
    float rd[n]    { 2.70f, 2.40f, 1.85f, 1.10f, 0.60f, 0.48f, 0.40f, 0.33f };          // men in their chest voice
    float women[n] { 0.00f, 0.00f, 0.10f, 0.41f, 0.74f, 0.48f, 0.44f, 0.32f };          // what women have on top of that
    float voice[n] { -90.f, -24.f, -14.f,  -8.f, -3.5f,  -1.f,   0.f,  0.5f };
    float air[n]   { 0.460f, 0.370f, 0.272f, 0.150f, 0.048f, 0.026f, 0.034f, 0.065f };
    float hiss[n]  { 0.004f, 0.004f, 0.004f, 0.004f, 0.040f, 0.034f, 0.034f, 0.034f };
    float jaw[n]   { 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.05f, 1.11f, 1.17f };
    float growl[n] { 0.00f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f, 0.12f, 0.46f };
    float shut[n]  { -2.32f, -1.32f, -0.80f, -0.18f, 1.42f, 0.87f, 1.45f, 2.15f };       // octaves above 1 kHz: 200 Hz to 5 kHz
    float top[n]   { 1.58f, 1.58f, 1.96f, 4.32f, 4.32f, 4.32f, 4.32f, 4.32f };          // the same: 3 to 20 kHz
    float shutWomen[n] { 0.59f, 0.59f, 0.59f, 0.29f, 0.73f, 0.78f, 0.78f, 0.78f };      // and for women on top, octaves
    float shutPitch = 0.24f, womenPitch = -0.7f, hissPitch = -0.25f;                     // octaves per octave above A3: everybody's closing, and what women have on top, and the hiss
    float big = 0.35f, bigTop = 0.85f;                                                  // folds bigger than any bass's snap shut more slowly: octaves per semitone of body, for shut and top
    float womenLow = 0.55f;                                                               // women close less tightly on low notes. Added Rd
    float chestAt = 66, chestWide = 7, chestCarry = 14, chestPress = 6, chestLoud = 1, chestJaw = 0.06f;      // women's chest voice when they sing out, and the jaw with it
    float chestRd = 0.55f, chestLow = 1, chestShut = -0.2f, chestMore = 0.6f, headMen = 0.85f, headWomen = 0.95f, headShut = -0.35f, headBottom = 0.3f;      // the Chest knob. All the way up: a firm voice at any strength, and more at the bottom. All the way down: softer closing (added Rd, and shut in octaves), and this much of the bottom taken away
    float jitter = 0.0022f, shimmer = 0.012f, rumble = -2.4f;                              // from one cycle to the next; how much of the noise below 4 kHz is taken away: less than nothing, there is more of it
    float wander = 0.28f, wanderSoft = 0.06f;                                             // how far the closing strays by itself, in effort. A real voice's colour is never still
    float ends = 0.45f, apart = 0.4f, apartShut = 0, meet = 0.13f;                       // softer closing as a note fades; at the start, folds not yet together: more Rd, and seconds until they are. Less shut as well would hold some singers back for 50 ms
#ifdef EV_TUNE
    FoldTable()
    {
        const char* name = std::getenv ("FOLDS"); FILE* f = name ? std::fopen (name, "r") : nullptr; if (! f) return; char w[64]; float x;
        const struct { const char* s; float* a; int k; bool hz; } all[] = { { "at", at, n }, { "rd", rd, n }, { "voice", voice, n }, { "air", air, n }, { "hiss", hiss, n }, { "jaw", jaw, n }, { "growl", growl, n }, { "shut", shut, n, true }, { "top", top, n, true }, { "women", women, n }, { "shutPitch", &shutPitch, 1 }, { "shutWomen", shutWomen, n }, { "womenPitch", &womenPitch, 1 }, { "hissPitch", &hissPitch, 1 }, { "womenLow", &womenLow, 1 }, { "big", &big, 1 }, { "bigTop", &bigTop, 1 }, { "chestAt", &chestAt, 1 }, { "chestWide", &chestWide, 1 }, { "chestCarry", &chestCarry, 1 }, { "chestPress", &chestPress, 1 }, { "chestRd", &chestRd, 1 }, { "chestLow", &chestLow, 1 }, { "chestShut", &chestShut, 1 }, { "chestLoud", &chestLoud, 1 }, { "chestJaw", &chestJaw, 1 }, { "jitter", &jitter, 1 }, { "shimmer", &shimmer, 1 }, { "rumble", &rumble, 1 }, { "wander", &wander, 1 }, { "wanderSoft", &wanderSoft, 1 }, { "ends", &ends, 1 }, { "apart", &apart, 1 }, { "apartShut", &apartShut, 1 }, { "meet", &meet, 1 } };
        while (std::fscanf (f, "%63s", w) == 1) for (const auto& q : all) if (! std::strcmp (w, q.s)) for (int i = 0; i < q.k; ++i) if (std::fscanf (f, "%f", &x) == 1) q.a[i] = q.hz ? std::log2 (x / 1000) : x;
        std::fclose (f);
    }
    static const FoldTable& get() { static const FoldTable t; return t; }
#endif
};
#ifdef EV_TUNE
 inline const FoldTable& kFolds = FoldTable::get();
#else
 inline constexpr FoldTable kFolds {};
#endif

// how far to move the knob to sing this many dB louder or softer, and what is left of them: nobody gets much louder than a shout. "voice" has to rise all the way for this
inline float harder (float e, float& db)
{
    const auto& k = kFolds; constexpr int n = FoldTable::n; const auto find = [] (const float* x, float v) { int i = 0; while (i < n - 2 && v > x[i + 1]) ++i; return i; }; const auto along = [] (const float* x, const float* y, int i, float v) { return y[i] + (y[i + 1] - y[i]) * (v - x[i]) / (x[i + 1] - x[i]); };
    e = std::clamp (e, 0.f, 1.f); const float is = along (k.at, k.voice, find (k.at, e), e), to = std::clamp (is + db, k.voice[0], k.voice[n - 1]), x = std::clamp (along (k.voice, k.at, find (k.voice, to), to), e - 0.28f, e + 0.22f); db -= along (k.at, k.voice, find (k.at, x), x) - is; return x - e;
}
#ifndef EV_TUNE
static_assert ([] { for (int i = 1; i < FoldTable::n; ++i) if (kFolds.voice[i] <= kFolds.voice[i - 1]) return false; return true; }(), "louder has to be louder");
#endif

inline float smooth (float x) { x = std::clamp (x, 0.f, 1.f); return x * x * (3 - 2 * x); }
// asked: how hard they were asked to sing, 0 to 1. push: how hard they do at this moment. closing: the same for the folds alone, which are softer while a note begins and ends. octave: above A3.
// body: how big the singer is, in semitones of size. A tenor is 0, an alto 2. apart: 1 when the folds have not met yet. chesty: the Chest knob, -1 to 1
inline Way wayAt (float asked, float push, float closing, float octave, float body, float breath, float apart, float press, float chesty)
{
    const auto& k = kFolds; struct Spot { int i; float t; }; const auto spot = [&k] (float e) { e = std::clamp (e, 0.f, 1.f); int i = 0; while (i < FoldTable::n - 2 && e > k.at[i + 1]) ++i; return Spot { i, (e - k.at[i]) / (k.at[i + 1] - k.at[i]) }; };
    const auto m = [] (const float* x, Spot s) { return x[s.i] + (x[s.i + 1] - x[s.i]) * s.t; }; const Spot a = spot (asked), p = spot (push), c = spot (closing); const float woman = smooth ((body - 0.3f) / 1.4f), low = 1 - smooth ((12 * octave - 1) / 8);
    // soft isn't breathy, unless they whisper or Breath asks for it
    const float whisper = 1 - smooth ((asked - 0.10f) / 0.12f), wanted = smooth ((breath - 0.15f) / 0.35f);
    const float chest = woman * (1 - whisper) * (1 - smooth ((57 + 12 * octave - k.chestAt - k.chestCarry * (asked - 0.5f) + k.chestPress * press) / k.chestWide + 0.5f)), loud = smooth ((asked - 0.6f) / 0.32f), up = std::max (0.f, chesty), head = std::max (0.f, -chesty), firm = chest * std::min (1.f, k.chestRd * up + k.chestLoud * (1 - 0.5f * up) * (1 - head) * loud);
    Way w; w.rd = (m (k.rd, c) + woman * (m (k.women, c) * (1 - firm) + k.womenLow * low * (1 - whisper) * (1 - k.chestLow * up * chest)) + head * (1 - whisper) * (k.headMen + (k.headWomen - k.headMen) * woman) + breath * 0.55f) * (1 + k.apart * apart) + kRdMore; w.voiceDb = m (k.voice, p); w.askedDb = m (k.voice, a); w.jaw = m (k.jaw, p) * (1 + k.chestJaw * chest * loud * (1 - head)); w.bottom = (1 + k.chestMore * up) * (1 - k.headBottom * head); w.growl = m (k.growl, a);
    w.air = m (k.air, a) * std::max (whisper, wanted) + breath * breath * 0.34f; w.hiss = kNoiseTimes * m (k.hiss, p) * quickExp2 (k.hissPitch * std::max (octave, -1.2f));
    w.shut = 1000 * quickExp2 (kShutMore + m (k.shut, c) + k.shutPitch * octave + (m (k.shutWomen, c) + k.womenPitch * octave) * woman + k.chestShut * up * chest + k.headShut * head * (1 - whisper) - 2.2f * (breath - 0.22f) - k.apartShut * apart - k.big * std::max (0.f, -2.4f - body)); w.top = 1000 * quickExp2 (m (k.top, c) - k.bigTop * std::max (0.f, -2.4f - body)); return w;
}
} // namespace ev
