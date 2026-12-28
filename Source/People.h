// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Who the singers are. Eight masks with up to four people behind each, always the same person in the same place: a throat, a way of singing,
// habits. And how they listen: nobody starts exactly together, everybody misses the note a little and finds it, and they swell with each other.
#include "Movement.h"
#include "Phones.h"
#include "Diction.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ev
{
struct Person
{
    float size;                              // of the whole throat, in semitones, against the one in front
    float upper, f1, f2, f3, f4, f5;         // where the resonances are: the upper three together, then each on its own. Parts of one: 0.02 is two per cent higher
    float damp;                              // times as wide
    float turn;                              // Hz. Overtones above it come half a wave later than below, everywhere a little: nobody hears that in one voice, but two voices with the same phases
                                             // are one voice and its echo, and beat like a phaser. 0: not at all
    float press, air;                        // the folds: added to Rd (below zero: more pressed), and times as much breath
    float rate, shake;                       // vibrato: Hz faster, and times as wide
    float late, pace;                        // habits: one step is how far apart starts usually are, and times as slow from one mouth to the next (squared: from note to note)
    float tune;                              // always a little high or low. One step is four cents
    float obey, slow;                        // how far they go along when the choir swells, and after how many seconds
    float aside, back;                       // where they stand behind the mask
    float flutterHz, flutter;                // the tremble of a held note: how fast, and times as big
};

// One line per person, in the order above. Rolled once: the widths of the columns are what sets VocalSet's twenty singers apart
// (resonances 4 and 5 %, vibrato 0.5 Hz and a quarter in width, glides a fifth), and somewhat less of it in the folds (H1-H2 3 dB, breath 3 dB). That is within
// the 2 to 6 % KTH's listeners liked in a choir's upper resonances. The first of all is the plain one: a soloist is nobody's deviation
inline constexpr Person kPeople[8][4] =
{
    {
        {  0.00f,  0.000f,  0.000f,  0.000f,  0.000f,  0.000f,  0.000f, 1.00f,     0,  0.00f, 1.00f,  0.00f, 1.00f,  0.00f, 1.00f,  0.00f, 1.00f, 0.12f,  0.00f, 0.00f, 5.30f, 1.00f },
        {  0.68f, -0.044f, -0.024f,  0.022f, -0.015f, -0.006f, -0.026f, 1.39f,   720,  0.37f, 0.81f,  0.11f, 0.56f, -0.24f, 1.04f, -0.24f, 0.86f, 0.07f, -0.20f, 0.03f, 4.40f, 0.49f },
        { -0.47f, -0.058f,  0.054f,  0.083f,  0.013f,  0.004f,  0.018f, 0.65f,  1261, -0.08f, 0.83f,  0.15f, 0.90f,  1.70f, 1.05f,  0.64f, 0.76f, 0.18f,  0.18f, 0.06f, 4.67f, 0.49f },
        {  0.27f,  0.044f,  0.024f, -0.064f,  0.035f,  0.064f, -0.065f, 0.71f,  1973, -0.37f, 1.21f,  0.25f, 0.58f, -0.34f, 1.09f, -0.50f, 0.50f, 0.15f, -0.15f, 0.06f, 5.34f, 0.99f },
    },
    {
        {  0.00f,  0.041f, -0.034f, -0.017f, -0.013f,  0.043f, -0.053f, 0.90f,   852,  0.07f, 0.79f,  0.17f, 1.24f,  0.21f, 1.14f, -0.62f, 1.30f, 0.20f,  0.00f, 0.00f, 5.38f, 1.80f },
        {  0.77f,  0.011f,  0.013f,  0.047f,  0.053f, -0.059f, -0.076f, 1.04f,  1066, -0.11f, 1.17f,  0.09f, 0.97f,  1.09f, 0.98f, -0.20f, 0.73f, 0.12f, -0.22f, 0.03f, 4.75f, 1.29f },
        { -0.50f, -0.016f,  0.022f, -0.021f,  0.024f,  0.039f,  0.005f, 1.00f,  1577, -0.21f, 1.06f, -0.10f, 1.23f, -0.39f, 0.95f,  0.76f, 0.87f, 0.17f,  0.18f, 0.08f, 6.04f, 0.94f },
        {  0.32f, -0.004f, -0.013f, -0.033f, -0.016f, -0.022f, -0.034f, 1.08f,   435,  0.05f, 1.26f, -0.83f, 1.02f,  1.70f, 1.16f, -0.98f, 1.50f, 0.19f, -0.04f, 0.04f, 5.79f, 1.16f },
    },
    {
        {  0.00f, -0.019f,  0.027f,  0.012f,  0.013f,  0.041f,  0.002f, 1.08f,  1410, -0.15f, 0.97f,  0.31f, 1.37f,  0.58f, 0.96f,  1.70f, 0.98f, 0.10f,  0.00f, 0.00f, 4.85f, 1.07f },
        {  0.49f,  0.003f, -0.094f, -0.022f, -0.047f,  0.013f, -0.031f, 0.79f,  1865,  0.09f, 0.78f,  0.15f, 0.88f, -1.50f, 1.02f, -0.05f, 1.22f, 0.08f, -0.18f, 0.07f, 5.64f, 1.46f },
        { -0.73f, -0.010f,  0.051f, -0.007f, -0.036f,  0.023f,  0.055f, 1.02f,   609,  0.27f, 1.25f, -0.01f, 1.05f,  1.05f, 1.16f,  0.04f, 0.72f, 0.16f,  0.25f, 0.03f, 4.54f, 1.32f },
        {  0.32f, -0.039f, -0.043f,  0.053f, -0.002f,  0.019f,  0.007f, 0.76f,   805,  0.56f, 1.51f,  0.17f, 1.57f, -0.65f, 1.01f,  0.91f, 1.41f, 0.12f, -0.08f, 0.04f, 5.45f, 0.67f },
    },
    {
        {  0.00f,  0.020f,  0.037f,  0.021f, -0.039f,  0.001f,  0.013f, 0.68f,  2086, -0.22f, 1.09f, -0.47f, 1.18f,  0.71f, 1.13f, -0.43f, 0.74f, 0.07f,  0.00f, 0.00f, 6.14f, 0.63f },
        {  0.56f, -0.014f,  0.077f,  0.070f, -0.020f, -0.043f, -0.002f, 1.05f,   460,  0.00f, 1.05f, -0.64f, 1.23f, -0.24f, 1.17f,  1.70f, 1.00f, 0.20f, -0.20f, 0.03f, 5.50f, 1.51f },
        { -0.73f, -0.044f,  0.094f, -0.015f,  0.030f,  0.023f,  0.042f, 1.12f,   762, -0.54f, 0.73f,  0.11f, 1.14f, -1.05f, 1.06f,  0.78f, 1.50f, 0.16f,  0.17f, 0.06f, 5.99f, 1.10f },
        { -0.29f,  0.031f, -0.024f, -0.071f, -0.032f,  0.053f,  0.001f, 0.92f,  1127,  0.21f, 0.70f, -0.07f, 1.58f,  0.76f, 0.94f, -0.16f, 0.69f, 0.14f,  0.11f, 0.07f, 5.48f, 0.90f },
    },
    {
        {  0.00f, -0.025f,  0.008f,  0.073f, -0.023f,  0.035f, -0.054f, 1.23f,   487,  0.11f, 1.14f,  0.49f, 0.93f,  1.48f, 0.98f, -0.28f, 1.50f, 0.15f,  0.00f, 0.00f, 5.91f, 0.85f },
        {  0.64f, -0.015f, -0.033f, -0.066f, -0.034f, -0.039f, -0.026f, 0.95f,   901, -0.52f, 1.10f,  0.79f, 0.74f, -0.42f, 0.85f,  0.92f, 0.68f, 0.10f, -0.24f, 0.05f, 5.32f, 0.59f },
        { -0.65f,  0.016f,  0.017f, -0.080f,  0.003f, -0.059f, -0.059f, 0.83f,  1491,  0.17f, 0.87f,  0.79f, 0.62f, -1.38f, 1.07f, -1.70f, 0.95f, 0.07f,  0.18f, 0.06f, 4.85f, 0.81f },
        {  0.31f,  0.065f,  0.038f,  0.078f,  0.046f,  0.022f, -0.009f, 0.94f,  1764,  0.06f, 1.03f, -0.37f, 1.06f, -0.83f, 0.97f, -1.32f, 1.31f, 0.14f, -0.10f, 0.05f, 6.20f, 1.02f },
    },
    {
        {  0.00f, -0.035f,  0.013f, -0.069f,  0.012f, -0.022f,  0.033f, 1.11f,   644,  0.10f, 1.04f,  0.02f, 0.65f, -1.70f, 0.88f, -0.82f, 0.74f, 0.13f,  0.00f, 0.00f, 5.16f, 0.62f },
        {  0.71f, -0.027f, -0.023f, -0.018f, -0.007f, -0.049f,  0.041f, 1.55f,  1192, -0.11f, 0.70f,  0.77f, 1.30f,  1.55f, 1.05f,  0.42f, 1.05f, 0.12f, -0.24f, 0.04f, 4.67f, 0.74f },
        { -0.86f,  0.050f, -0.025f,  0.005f,  0.060f, -0.003f,  0.015f, 1.50f,  2334, -0.43f, 1.02f, -0.01f, 0.96f,  0.83f, 0.92f,  0.18f, 0.94f, 0.11f,  0.17f, 0.06f, 5.70f, 1.52f },
        { -0.23f,  0.037f, -0.048f, -0.013f, -0.037f,  0.011f, -0.017f, 1.15f,   576,  0.44f, 1.11f, -0.21f, 0.69f, -0.45f, 0.92f,  0.67f, 1.26f, 0.15f,  0.09f, 0.07f, 5.31f, 1.22f },
    },
    {
        {  0.00f, -0.023f, -0.080f,  0.012f, -0.015f, -0.053f,  0.072f, 0.78f,  1008,  0.33f, 1.18f, -0.85f, 0.98f, -0.75f, 1.02f,  1.32f, 0.69f, 0.13f,  0.00f, 0.00f, 4.85f, 0.91f },
        {  0.51f,  0.022f, -0.083f, -0.002f, -0.027f, -0.025f,  0.040f, 0.99f,  2207, -0.10f, 1.13f, -0.63f, 1.17f, -0.12f, 0.87f, -0.91f, 0.97f, 0.11f, -0.20f, 0.02f, 4.93f, 0.87f },
        { -0.59f, -0.058f, -0.060f,  0.086f, -0.006f,  0.005f,  0.002f, 0.97f,   515, -0.39f, 0.95f, -0.57f, 0.95f, -0.01f, 1.02f, -1.08f, 1.00f, 0.09f,  0.24f, 0.08f, 5.51f, 1.05f },
        {  0.43f, -0.001f,  0.081f, -0.057f,  0.012f,  0.048f, -0.015f, 0.99f,   953,  0.38f, 0.99f,  0.45f, 0.68f, -1.09f, 1.00f, -0.66f, 0.64f, 0.09f, -0.11f, 0.06f, 5.32f, 1.31f },
    },
    {
        {  0.00f,  0.041f,  0.038f, -0.031f,  0.060f, -0.045f, -0.014f, 1.43f,  1668, -0.23f, 0.86f,  0.33f, 0.65f, -0.45f, 0.92f, -0.92f, 0.99f, 0.10f,  0.00f, 0.00f, 4.81f, 1.05f },
        {  0.61f, -0.016f,  0.023f,  0.000f,  0.012f,  0.064f,  0.056f, 1.52f,   411,  0.22f, 1.20f, -0.56f, 0.89f, -0.18f, 0.98f, -0.52f, 1.17f, 0.10f, -0.18f, 0.04f, 4.73f, 1.23f },
        { -0.78f,  0.065f, -0.016f, -0.003f, -0.046f, -0.030f,  0.076f, 0.75f,   681,  0.13f, 1.15f,  0.47f, 1.03f, -1.28f, 0.85f,  1.70f, 1.21f, 0.10f,  0.15f, 0.08f, 5.33f, 0.73f },
        {  0.34f, -0.005f, -0.006f,  0.028f,  0.026f, -0.054f,  0.022f, 1.08f,  1333, -0.29f, 0.70f, -0.31f, 1.17f,  1.30f, 0.98f, -0.95f, 0.97f, 0.12f, -0.06f, 0.06f, 5.69f, 0.52f },
    },
};

// all that Movement.h wants to know about somebody: half of it stands in the table, the rest is rolled there
inline Habits habitsOf (int singer, int seat)
{
    const auto& p = kPeople[singer][seat]; Habits h = habitsOf (singer * 4 + seat);
    h.trembleHz *= p.flutterHz / 5.30f; h.tremble = p.flutter; h.vibRate = 1 + p.rate / 5.4f; h.vibWide = p.shake; h.glide = p.pace * p.pace; return h;
}

namespace people
{
// ---- the sizes of things, at Loose 35 %
// Starts: as far apart as still plays like one key, half habit and half luck. Chamber players are 24 to 49 thousandths apart (Wing and others 2014, Rasch 1979).
// Pitch: together 12.5 cents, KTH measured 10 to 15 between the basses of a choir (Ternstrom and Sundberg 1988), and what is always there stays below
// the 5 that listeners still like (Ternstrom 1991). The common swell is as big as everybody's own
EV_NUMBER (kStarts, 0.018f); EV_NUMBER (kHabit, 0.50f); EV_NUMBER (kLatest, 0.050f);       // seconds between starts (SD), how much of it is habit, and nobody comes later than this
EV_NUMBER (kFirstMiss, 25); EV_NUMBER (kMiss, 11.8f); EV_NUMBER (kAlways, 4); EV_NUMBER (kFind, 0.11f);    // cents: at the start of a note, on this note, on every note. Seconds until most of the first miss is gone
EV_NUMBER (kListen, 0.5f); EV_NUMBER (kListenAfter, 1.2f);                        // how far they come towards the others in the end, and after how long
EV_NUMBER (kSwellAll, 0.080f); EV_NUMBER (kSharper, 0.8f);                           // in Effort: all together (each for himself is in Movement.h). And semitones higher for all of the Effort knob: louder is a little sharper

// Sung ahead nobody has to be there the moment a finger comes down. So they start around the beat instead of behind it, as far apart as people do (24 to 49 thousandths, see above),
// each word as early as the first of them needs. 0: as it was, everybody close behind the key
EV_NUMBER (kWide, 0.026f); EV_NUMBER (kWideHabit, 0.45f); EV_NUMBER (kWideLatest, 0.1f); EV_NUMBER (kWideBehind, 0.8f);      // seconds between starts (SD) on a vowel, how much of it is habit, the longest anybody waits, and how far the ones behind a mask are behind it, in SDs
EV_NUMBER (kWideNose, 0.6f); EV_NUMBER (kWideH, 0.6f); EV_NUMBER (kWideStop, 0.14f); EV_NUMBER (kWideS, 0.16f); EV_NUMBER (kWideHiss, 0.25f);      // against a vowel
inline constexpr float kWideFrom = 1.3f, kWideMost = 2.2f;      // in SDs: how long before the beat the first of them come in, and nobody is further off than this
inline constexpr double kTurnQ = 1.6;

// how loose, against the usual: at 0 % nothing, at 35 % once, at 100 % about twice
inline float timing (float loose) { return loose <= 0 ? 0.f : std::pow (loose / 0.35f, 0.55f); }
inline float tuning (float loose) { return loose <= 0 ? 0.f : std::pow (loose / 0.35f, 0.80f); }
// the first voice on a note comes no later than any voice did before there were people: 11 ms, and 67 when they are as loose as can be
inline float promptly (float loose) { return loose * (0.055f * loose + 0.012f); }
// fast notes leave no room for it
inline float room (double sinceLast) { return (float) std::clamp ((sinceLast - 0.09) / 0.45, 0.0, 1.0); }
// Choirs are drilled on consonants: eight s in eight places are a snake. A vowel may bloom
EV_NUMBER (kGripNose, 0.75f); EV_NUMBER (kGripH, 0.35f); EV_NUMBER (kGripStop, 0.12f); EV_NUMBER (kGripS, 0.15f); EV_NUMBER (kGripHiss, 0.25f);      // how far apart they begin these, against a vowel
inline float grip (int phoneId)
{
    if (phoneId < 0) return 1; switch (phone (phoneId).manner) { case Vowel: return 1; case Gliding: case Nasal: return kGripNose; case Breathing: return kGripH; case Stop: case Affricate: return kGripStop; default: break; }
    return phoneId == S || phoneId == Z || phoneId == SH || phoneId == ZH ? kGripS : kGripHiss;
}
inline float wideGrip (int phoneId)
{
    if (phoneId < 0) return 1; switch (phone (phoneId).manner) { case Vowel: return 1; case Gliding: case Nasal: return kWideNose; case Breathing: return kWideH; case Stop: case Affricate: return kWideStop; default: break; }
    return phoneId == S || phoneId == Z || phoneId == SH || phoneId == ZH ? kWideS : kWideHiss;
}
inline float grip (const Syllable& w) { return w.onsets > 0 ? grip (w.onset[0]) : 1.f; }
// The ends of words are said together as well (kEndGrip); it is their softness that keeps eight t from being one hard tick
inline float gripAfter (const Syllable& w) { float g = 1; for (int i = 0; i < w.codas; ++i) g = std::min (g, std::max ((float) diction::kEndGrip, grip (w.coda[i]))); return g; }
// close to the limit it gets harder and harder to be later still
inline float within (float x, float most) { const float knee = most * 0.7f, over = most - knee; return x < knee ? std::max (0.f, x) : knee + over * (1 - std::exp (-(x - knee) / over)); }
} // namespace people

// what one throat remembers about being somebody
struct Self
{
    const Person* who = &kPeople[0][0];
    float late = 0, latest = people::kLatest, linger = 0; bool fresh = false;      // seconds behind the first of them, at most, and longer than the key
    float miss = 0, goal = 0, held = 0;                                    // cents beside the note: now, where it settles, and for how long that has been going on
    float led = 0, swell = 0;                                              // loudness: following the others, and that in Effort
    float lag = 0, lagTo = 0; std::uint32_t heard = 0;                     // the ones behind: how far behind, in blocks

    // slides and the ways between two mouths, not the consonants: eight lengths of one n and nobody hears an n any more
    float pace (float loose) const { return 1 + (who->pace - 1) * std::min (1.f, 4 * loose); }
    template <class D> float startsLate (D& r, float scale, float grip) { scale *= grip; latest = people::kLatest * (0.25f + 0.75f * grip); return people::kStarts * scale * (people::kHabit * who->late + std::sqrt (1 - people::kHabit * people::kHabit) * r.bell()); }
    // around the beat instead of behind it. sd: seconds. The beat is kWideFrom of them after 0
    template <class D> float startsAround (D& r, float sd) { const float b = people::kWideHabit * who->late + std::sqrt (1 - people::kWideHabit * people::kWideHabit) * r.bell(); return sd * std::max (0.f, people::kWideFrom + std::clamp (b, -people::kWideMost, people::kWideMost)); }
    // the same for the beginning of a note under somebody's fingers: just as far apart, but most of them are there at once and only a few drag, so that a key still feels like a key
    template <class D> float starts (D& r, float scale, float grip) { const float x = startsLate (r, 1, 1) / people::kStarts; latest = people::kLatest * (0.25f + 0.75f * grip); return people::kStarts * scale * grip * 1.27f * std::exp (0.6f * x); }
    // another note: a new miss, on top of what is always there
    template <class D> void aim (D& r, float scale, bool company) { const float s = company ? scale : 0.4f * scale; goal = s * (people::kMiss * r.bell() + (company ? people::kAlways * who->tune : 0.f)); miss = goal + s * people::kFirstMiss * r.bell(); held = 0; }
    // a filter that lets everything through equally loud and only shifts it
    void turning (double rate, float& one, float& two) const { one = two = 0; if (who->turn <= 0) return; const double w = 6.283185307179586 * who->turn / rate, al = std::sin (w) / (2 * people::kTurnQ); one = (float) (-2 * std::cos (w) / (1 + al)); two = (float) ((1 - al) / (1 + al)); }
    // they find it, and then each other. others: how far off everybody on this note is on average. together: where the whole choir is heading
    void listen (float dt, float others, float together, float amount)
    {
        held += dt; const float l = people::kListen * held / (held + people::kListenAfter); miss += (goal + (others - goal) * l - miss) * std::min (1.f, dt / people::kFind);
        led += (together * who->obey - led) * std::min (1.f, dt / who->slow); swell = amount * people::kSwellAll * led;
    }
    float beside() const { return miss * 0.01f + swell * people::kSharper; }      // the note, in semitones
    void mouth (float* f, float* b) const { const float u = 1 + who->upper; f[0] *= 1 + who->f1; f[1] *= 1 + who->f2; f[2] *= u + who->f3; f[3] *= u + who->f4; f[4] *= u + who->f5; for (int i = 0; i < 5; ++i) b[i] *= who->damp; }
};

// what they hear of each other
struct Crowd
{
    float timing = 1, tuning = 1, rush = 1, together = 0, slow = 0, light = 1, crowded = 0, wide = 0; bool company = true; std::array<float, 128> miss {}, many {};      // together: a slow swell, never the same twice. light: how loud everybody's t is. crowded: 0 one singer, 1 eight and more
    static size_t at (double note) { return (size_t) std::clamp ((int) std::lround (note), 0, 127); }
    template <class D> void begin (D& r, float dt, float loose, bool others) { company = others; timing = people::timing (loose); tuning = people::tuning (loose); slow += r.bell() * std::sqrt (2 * dt / 0.7f) - slow * dt / 0.7f; together += (slow - together) * std::min (1.f, dt / 0.12f); miss.fill (0); many.fill (0); }
    void hear (double note, float m) { const auto n = at (note); miss[n] += m; many[n] += 1; }
    float others (double note) const { const auto n = at (note); return many[n] > 0 ? miss[n] / many[n] : 0.f; }
};
} // namespace ev
