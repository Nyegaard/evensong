// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// How a consonant is made, and how the mouth gets from one sound to the next. Phones.cpp says what each sound is; this says what happens around it:
// where the resonances come from and go to, how long the lips stay shut, how the air bursts out and when the voice is back.
// Lengths, levels and spectra are medians of English sung by real people: the Larynx Microphone Singer-Songwriter Dataset (Schwär and others 2024) and
// VocalSet (Wilkins and others 2018), both CC BY 4.0. Where resonances come from: locus equations (Sussman 1991, Jongman 1998).
#include "Phones.h"
#include <algorithm>
#include <cmath>
#include "Tune.h"

namespace ev
{
namespace diction
{

// All consonants against the vowels: one number for every hiss, burst and breath (not for the voice in m, n, l, b, z: that follows the vowels by itself).
// Turn it when the vowels get brighter or darker, and hold it against singers with these: s -12, sh -6, t -21, k -22 dB from 2.5 to 11 kHz against the whole vowel
EV_NUMBER (kLoud, 1.1f); EV_NUMBER (kLoudOne, 1.307f); EV_NUMBER (kLoudKOne, 0.72f); EV_NUMBER (kLoudPOne, 0.9f);      // One: a single person on a line of English words, picked by ear. The k and the p give back some of it

// ------------------------------------------------------------------ one consonant
struct Made
{
    short phone;
    float at2, lean2, at3, lean3;       // the second and third resonance: the place they come from, and how much it gives in to the vowel (0: not at all, 1: there is no place)
    float bar;                          // seconds of voice behind closed lips when nothing was sung before it
    float shut, shutLast;               // seconds closed, between vowels and at the end of a syllable
    float bang, fade;                   // seconds the burst has for itself, and how fast its hiss falls
    float wait, waitLast;               // seconds of breath until the voice is back
    float after;                        // how much of its hiss goes on into that breath
    float go;                           // seconds: how fast the mouth leaves it
};
// the numbers. at / (1 - lean) lines: where a line with that slope meets the vowel's own value
inline const Made& made (int p)
{
    static const Made kMade[] =
    {
        //         F2: at, lean   F3: at, lean   bar     shut   last    bang    fade    wait   last    after  go
        { P,   900, 0.72f, 2150, 0.45f, 0,      0.070f, 0.1f, 0.007f, 0.005f, 0.028f, 0.028f, 0.00f, 0.013f },
        { B,   750, 0.72f, 2000, 0.45f, 0.052f, 0.056f, 0.0813f, 0.007f, 0.004f, 0,      0,      0.00f, 0.013f },
        { T,  1840, 0.40f, 2750, 0.40f, 0,      0.062f, 0.12f, 0.012f, 0.008f, 0.032f, 0.040f, 0.9f, 0.015f },
        { D,  1840, 0.40f, 2750, 0.40f, 0.048f, 0.050f, 0.066f, 0.010f, 0.006f, 0,      0,      0.00f, 0.0205f },
        { K,  2575, 0.60f, 1875, 0.35f, 0,      0.066f, 0.1f, 0.018f, 0.010f, 0.032f, 0.036f, 0.7f, 0.018f },
        { G,  2575, 0.60f, 1850, 0.35f, 0.046f, 0.052f, 0.0568f, 0.014f, 0.009f, 0,      0,      0.00f, 0.0255f },
        { CH, 1950, 0.45f, 2650, 0.40f, 0,      0.062f, 0.0605f, 0.00575f, 0.005f, 0,      0,      0.00f, 0.016f },
        { JH, 1950, 0.45f, 2650, 0.40f, 0.044f, 0.050f, 0.052f, 0.008f, 0.005f, 0,      0,      0.00f, 0.016f },
        { F,  1200, 0.7875f, 2250, 0.45f, 0, 0, 0, 0, 0, 0, 0, 0, 0.014f },
        { V,  825, 0.70f, 2250, 0.45f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0225f },
        { TH, 1742, 0.35f, 2600, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.015f },
        { DH, 1550, 0.575f, 2600, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0235f },
        { S,  1800, 0.45f, 2650, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.015f },
        { Z,  1800, 0.45f, 2650, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.015f },
        { SH, 2050, 0.45f, 2650, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.016f },
        { ZH, 2050, 0.45f, 2650, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.016f },
        { M,   850, 0.47f, 2150, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.009f },
        { N,  1700, 0.28f, 2400, 0.40f, 0, 0, 0, 0, 0, 0, 0, 0, 0.008f },
        { NG, 2150, 0.60f, 1900, 0.35f, 0, 0, 0, 0, 0, 0, 0, 0, 0.01f },
        { W,   570, 0.05f, 2150, 0.05f, 0, 0, 0, 0, 0, 0, 0, 0, 0.022f },
        { Y,  2175, 0.05f, 3162, 0.05f, 0, 0, 0, 0, 0, 0, 0, 0, 0.022f },
        { R,  1120, 0.12f, 1400, 0.12f, 0, 0, 0, 0, 0, 0, 0, 0, 0.020f },
        { L,  1120, 0.18f, 2800, 0.15f, 0, 0, 0, 0, 0, 0, 0, 0, 0.012f },
        { TAP, 1600, 0.50f, 2500, 0.50f, 0, 0, 0, 0, 0, 0, 0, 0, 0.006f },
        { HH,    0, 1.00f,    0, 1.00f, 0, 0, 0, 0, 0, 0, 0, 0, 0.012f },
    };
    static const std::array<Made, kPhones> all = []
    {
        std::array<Made, kPhones> a {}; for (auto& m : a) m = { NoPhone, 0, 1, 0, 1, 0, 0.05f, 0.06f, 0.01f, 0.008f, 0, 0, 0, 0.015f }; for (const auto& m : kMade) a[(size_t) m.phone] = m;
       #if defined (EV_TUNE)
        for (int i = 0; i < kPhones; ++i) { auto& m = a[(size_t) i]; const std::string n = std::string (phone (i).name) + "."; const char* what[] = { "at2", "lean2", "at3", "lean3", "bar", "shut", "shutLast", "bang", "fade", "wait", "waitLast", "after", "go" }; float* v[] = { &m.at2, &m.lean2, &m.at3, &m.lean3, &m.bar, &m.shut, &m.shutLast, &m.bang, &m.fade, &m.wait, &m.waitLast, &m.after, &m.go }; for (int k = 0; k < 13; ++k) *v[k] = tuned (n + what[k], *v[k]); }
       #endif
        return a;
    }();
    return all[(size_t) std::clamp (p, 0, (int) kPhones - 1)];
}

// ------------------------------------------------------------------ where the mouth is while it makes one
EV_NUMBER (kTap, 1.0f);      // 1: words read by their letters (Latin and the like) have a tapped r. 0: the English one
EV_NUMBER (kVelarBack, 1.12f);  EV_NUMBER (kVelarUp, 490.0f);  EV_NUMBER (kPinch, 332.0f);         // k, g and ng take their place from the vowel: behind back vowels they follow it all the way
EV_NUMBER (kDark1, 420.f);  EV_NUMBER (kDark2, 1150.0f);              // an l at the end of a syllable is a dark one: the back of the tongue goes up
EV_NUMBER (kTurnR, 1.0f); EV_NUMBER (kOpenR, 0.0f);      // an r at the end of a syllable ("are", "stars") stays this much with its vowel. At 0 the jaw closes all the way for it: a dark ah on its way there goes through an o. Opening the jaw alone leaves the tongue behind ("fleshy"): kTurnR takes the mouth to the vowel of "her" instead
inline void place (int p, const float* vowel, float* f, bool last)          // f: five resonances
{
    const auto& q = phone (p); const auto& m = made (p); f[0] = q.f[0] + (vowel[0] - q.f[0]) * q.follow * 0.25f; f[1] = m.at2 + (vowel[1] - m.at2) * m.lean2; f[2] = m.at3 + (vowel[2] - m.at3) * m.lean3;
    if (p == K || p == G || p == NG) { const float back = kVelarBack * vowel[1] + kVelarUp; if (back < f[1]) f[1] = back; f[2] = std::max (f[1] + kPinch, std::min (f[2], f[1] + 850.f)); }      // the two lie close together: a pinch
    if (p == R && last) for (int i = 0; i < 3; ++i) { f[i] += (phone (ER).f[i] - f[i]) * kTurnR; f[i] += (vowel[i] - f[i]) * kOpenR; }
    if (p == L && last) { f[0] = kDark1; f[1] = kDark2 + (vowel[1] - kDark2) * m.lean2; }
    for (int i = 3; i < 5; ++i) f[i] = q.f[i] + (vowel[i] - q.f[i]) * 0.4f;
}
// what the burst of k and g sounds like in front of this vowel
EV_NUMBER (kPeak, 620.0f);  EV_NUMBER (kPeakLean, 0.72f);  EV_NUMBER (kPeakLow, 1100.0f);
inline void velar (const float* vowel, float& hz, float& width) { hz = std::clamp (kPeak + kPeakLean * vowel[1], kPeakLow, 2700.f); width = std::clamp (0.64f * vowel[1] - 330.f, 260.f, 1050.f); }

// the first bang of air, before the hiss of the consonant itself. Its hiss: Phones.cpp says how loud one is once it runs
inline Hiss3 bang (int p)
{
    if (p == T || p == CH) return { 300, 755, 1.00f, 2500, 4350, 0.86f, 12000, 0.76f }; if (p == D || p == JH) return { 300, 725, 1.00f, 2500, 500, 0.08f, 12000, 0.39f }; return phone (p).against;
}
EV_NUMBER (kBangP, 0.34f);  EV_NUMBER (kBangB, 0.3f);  EV_NUMBER (kBangT, 0.22f);  EV_NUMBER (kBangD, 0.335f);  EV_NUMBER (kBangK, 0.57f);  EV_NUMBER (kBangG, 0.43f);
inline float bangLevel (int p) { switch (p) { case P: return kBangP; case B: return kBangB; case T: case CH: return kBangT; case D: case JH: return kBangD; case K: return kBangK; default: return kBangG; } }

// ------------------------------------------------------------------ how long things take, in seconds
EV_NUMBER (kLean, 0.036f);  EV_NUMBER (kLeanLast, 0.0348f);           // the mouth is on its way before the vowel is over
EV_NUMBER (kLastLong, 1.7f);  EV_NUMBER (kLastHiss, 1.25f);         // sung consonants at the end of a word are longer
EV_NUMBER (kInsideOff, 0.022f);     // "sanc-tus": seconds of quiet breath between the k and the closing of the t
EV_NUMBER (kKeeps, 0.7f);           // when it has to be quicker, bangs keep their length as long as the rest keeps this much
// The t of "street": after an s real singers are shut for 57 to 82 ms and the bang is 5 dB under the s (Larynx set, 97 of them). At 12 to 27 ms and 10 dB nobody hears a t: "sthreet", and it is the s that gets the blame
EV_NUMBER (kShutS, 0.060f);  EV_NUMBER (kWaitS, 0.016f);  EV_NUMBER (kShutLeast, 0.045f);  EV_NUMBER (kFirmS, 1.7f);      // seconds shut, breath after the bang, the least that is left of being shut when it has to go quickly, and how much firmer the bang is
EV_NUMBER (kMost, 0.19f);                                            // however many there are, the vowel can't wait longer than this
// When a key comes up, the last sounds have to be quick: whoever takes a third of a second to get to the t of "night" says it in the middle of the next word
EV_NUMBER (kEndGlide, 0.55f);  EV_NUMBER (kEndShut, 1.f);  EV_NUMBER (kEndPuff, 1.f);       // so much of the usual time for the end of a diphthong, the closed lips and the breath after them. Shorten the lips and nobody understands the t any more; how loud it is hardly matters
EV_NUMBER (kEndGrip, 0.12f);        // how far apart they say it, against how far apart they begin a vowel. At 0.2 a listener misses 1 t in 10 more
EV_NUMBER (kSoon, 0.15f);  EV_NUMBER (kSoonShut, 0.035f);  EV_NUMBER (kCloses, 0.012f);         // played live, a p that comes right after another word: seconds of closed lips, or nobody hears it begin. And how fast the vowel before it ends: behind a tail of "ah" there is no p at all
EV_NUMBER (kTuck, 0.33f);  EV_NUMBER (kTucked, 0.8f);              // and when others have begun the next word already: so much of that again, and so loud
EV_NUMBER (kHurried, 0.6f);       // the end of a word that runs into the next one, against the end of the last one
EV_NUMBER (kQuick, 0.13f);  EV_NUMBER (kQuickMore, 0.24f);          // and when the vowels go by quickly, the consonants between them get shorter too
inline float most (float sung) { return std::min ((float) kMost, kQuick + kQuickMore * sung); }          // sung: seconds the last vowel lasted
inline bool hard (int p) { return p == P || p == T || p == K || p == CH; }
inline bool shuts (int p) { const auto m = phone (p).manner; return m == Stop || m == Affricate; }
inline float shut (int p, bool afterS, bool last) { const auto& m = made (p); return last ? m.shutLast : afterS ? (float) kShutS : m.shut; }
EV_NUMBER (kWaitK, 0.6f);        // times the breath between a k and its vowel
inline float wait (int p, bool afterS, bool beforeStop, bool last) { const auto& m = made (p); if (m.wait <= 0) return 0; return last ? m.waitLast : afterS ? (float) kWaitS : beforeStop ? 0.010f : p == K ? m.wait * kWaitK : m.wait; }

// a run of consonants, as steps. add (phone, stage, seconds): stages 0 as it is, 1 shut, 2 burst, 3 breath
template <class Add> void consonants (const short* c, int count, bool sungBefore, bool last, Add add, bool inside = false)       // inside: the word goes on
{
    bool gap = sungBefore, afterS = false;
    for (int i = 0; i < count; ++i)
    {
        const int p = c[i]; const auto& q = phone (p); const auto& m = made (p); const bool beforeStop = i + 1 < count && shuts (c[i + 1]);
        if (shuts (p))
        {
            if (gap) add (p, 1, shut (p, afterS, last)); else if (m.bar > 0) add (p, 1, m.bar);
            add (p, 2, m.bang); if (q.manner == Affricate) add (p, 0, q.ms * 0.001f); else if (const float w = inside && ! beforeStop && m.wait > 0 ? kInsideOff : wait (p, afterS, beforeStop, last); w > 0) add (p, 3, w);
        }
        else add (p, 0, q.ms * 0.001f * (! last ? 1.f : q.hiss > 0.01f ? kLastHiss : kLastLong));
        gap = true; afterS = p == S;
    }
}
// the end of a syllable after the key has come up
template <class Add> void ending (const short* c, int count, Add add) { consonants (c, count, true, true, [&] (int p, int stage, float s) { add (p, stage, s * (stage == 1 ? (float) kEndShut : stage == 3 ? (float) kEndPuff : 1.f)); }); }
inline double endingTime (const short* c, int count) { double t = 0; ending (c, count, [&] (int, int, float s) { t += s; }); return t; }
inline double timeOf (const short* c, int count, bool sungBefore, bool last) { double t = 0; consonants (c, count, sungBefore, last, [&] (int, int, float s) { t += s; }); return t; }

// ---- when they know what is coming (Sing ahead)
// Measured in 408 phrases of the Larynx set: between two vowels one consonant takes 60 to 120 ms, but two or three of them half of the whole way, however slow the song. That time comes
// from the end of the note before: the vowel is what falls on the beat. Final consonants stretch most, bangs and the breath after them hardly at all
EV_NUMBER (kLonger, 0.60f);  EV_NUMBER (kLongerBy, 1.40f);  EV_NUMBER (kLongest, 1.35f);              // a consonant before its vowel, against the table: so much, and so much more a second of way
EV_NUMBER (kLongerLast, 0.40f);  EV_NUMBER (kLongerLastBy, 2.60f);  EV_NUMBER (kLongestLast, 2.2f);   // and one that ends the word before
EV_NUMBER (kLeanBy, 0.22f);  EV_NUMBER (kLeanMost, 0.10f);            // the mouth leaves a long vowel sooner
EV_NUMBER (kShare, 0.90f);  EV_NUMBER (kShareBy, -0.40f);  EV_NUMBER (kShareLeast, 0.70f);            // how much of the way all of them may take
inline float longer (float way) { return std::clamp (kLonger + kLongerBy * way, 0.75f, (float) kLongest); }
inline float longerLast (float way) { return std::clamp (kLongerLast + kLongerLastBy * way, 0.7f, (float) kLongestLast); }
inline float share (float way) { return std::max ((float) kShareLeast, kShare + kShareBy * way) * way; }
EV_NUMBER (kTurn, 0.05f);      // seconds before the vowel: when the pitch goes to the new note, so that it is halfway 25 ms before, as in the recordings. The end of the old word is still sung on the old one

// ------------------------------------------------------------------ how the mouth moves
// A tongue starts softly, then goes fast, then settles: four small steps one after the other instead of two. After a burst it is already under way
EV_NUMBER (kInto, 4.6573f);       // the approach to a consonant takes this many steps
EV_NUMBER (kPast, 0.2f);     // and aims this much too far, so that it arrives with a swing
EV_NUMBER (kJaw, 0.70f);      // the first resonance opens faster than the others
EV_NUMBER (kGlideEarly, 0.024f);
EV_NUMBER (kNoseFirst, 0.1f);  EV_NUMBER (kNoseAfter, 0.008f);      // the nose opens before the lips close, and is still open for a while after
EV_NUMBER (kBar, 0.16f);        // the voice behind closed lips
EV_NUMBER (kHissRise, 0.0227f);  EV_NUMBER (kRushes, 0.014f);      // how softly a hiss begins, and the one after a burst
EV_NUMBER (kLastSoft, 0.5f);  EV_NUMBER (kLastBreath, 0.55f);    // the last bang of a word is 8 to 10 dB softer than one before a vowel (Larynx set)
EV_NUMBER (kDull, 1800.f);         // Hz: the breath of h and behind p, t and k is a dark one. Any brighter and it cuts: singers have 6 to 12 dB less of it at 3 to 7 kHz than white air through the same mouth
EV_NUMBER (kThrough, 0.4f);        // between two vowels the voice goes on through an h
EV_NUMBER (kLinked, 0.6f);         // "night holy": in front of another consonant a t is hardly let go at all
EV_NUMBER (kInside, 1.25f);        // but "sanc-tus", "fac-tus": inside a word every singer of a choir lets go of the k, and then makes the t
EV_NUMBER (kCrowdSoft, 1.0f);      // eight people and more: how much of the bang is left to each. It was 0.8, as choirs are told to; but clear consonants are what makes it people and not a synth
EV_NUMBER (kManyT, 1.0f);  EV_NUMBER (kManyLoudT, 1.0f);  EV_NUMBER (kManyPuffT, 1.0f);        // a t between two vowels when eight and more sing it: times the breath behind it, times as loud, times as long a hiss after the bang. On top of kDarkT, kLoudT and kPuffT
EV_NUMBER (kInsideOn, 0.0f);      // 1: the k of "sanc-tus" is as firm as kInside says. 0: nothing is ever firmer than usual
EV_NUMBER (kRows, 1.0f);          // the singers behind each mask: how much of the softness of a t, k or p they share with the one in front. 0 as it was, 1 the same
EV_NUMBER (kBangRise, 0.001f);    // seconds: air does not start like a switch
// The t before a vowel, after an s and anywhere else: a "tss" that swells, not a knock that snaps. Real singers (Larynx set): there in 15 ms, gone after 30, and what is below 2.5 kHz 10 dB under the top. Ours was a click with a thud in it, "like a lighter being opened"
EV_NUMBER (kSoftS, 0.0031f);  EV_NUMBER (kThudS, 0.2f);  EV_NUMBER (kLongS, 2.f);  EV_NUMBER (kPuffS, 0.6f);  EV_NUMBER (kTopS, 0.93f);  EV_NUMBER (kUpS, 1.6f);  EV_NUMBER (kDarkS, 0.53f);  EV_NUMBER (kLoudS, 1.25f);        // after an s: seconds in which it grows to e times as much (0: at once); and times: the thud, how long the bang and then the puff take to fade, the top, the pitch of its middle, the dark breath, all of it
EV_NUMBER (kSoftT, 0.0035f);  EV_NUMBER (kThudT, 0.27f);  EV_NUMBER (kLongT, 2.f);  EV_NUMBER (kPuffT, 0.6f);  EV_NUMBER (kTopT, 0.6f);  EV_NUMBER (kUpT, 1.26f);  EV_NUMBER (kDarkT, 0.7f);  EV_NUMBER (kLoudT, 1.15f);        // after anything else
EV_NUMBER (kSoftE, 0.004f);  EV_NUMBER (kThudE, 0.35f);  EV_NUMBER (kLongE, 2.f);  EV_NUMBER (kPuffE, 1.5f);  EV_NUMBER (kTopE, 2.5f);  EV_NUMBER (kUpE, 1.f);  EV_NUMBER (kDarkE, 0.35f);  EV_NUMBER (kLoudE, 1.2f);        // with an s right behind it ("street stood"): there it melts into the s
// A k and a p before a vowel, the same way: seconds in which it grows to e times as much (0: at once); and times: how loud the bang is, how long it takes to fade, the hiss that goes on after it (how loud, how long), the dark breath, the hiss above the main one
EV_NUMBER (kSoftK, 0.003f);  EV_NUMBER (kLoudK, 0.8f);  EV_NUMBER (kLongK, 1.7f);  EV_NUMBER (kAfterK, 1.f);  EV_NUMBER (kPuffK, 2.f);  EV_NUMBER (kDarkK, 0.7f);  EV_NUMBER (kTopK, 3.f);
EV_NUMBER (kSoftP, 0.0014f);  EV_NUMBER (kLoudP, 1.f);  EV_NUMBER (kLongP, 1.f);  EV_NUMBER (kDarkP, 1.f);  EV_NUMBER (kBackK, 0.012f);
EV_NUMBER (kBackT, 0.03f);      // and how softly the voice comes back after it
EV_NUMBER (kGentle, 0.58f);     // a hiss that is given time gets all the way up, a short one never does: with this (the square of it) the loudest are as loud as in the recordings
// Real mouths don't jump into a vowel and stop there: most of the way goes fast, the rest takes a tenth of a second and more
EV_NUMBER (kRest, 0.f);  EV_NUMBER (kRestJaw, 0.f);  EV_NUMBER (kRestFor, 0.09f);     // how much is left for later, and in how many seconds it goes
// The air never stops on its way through a word. A hiss opens into the vowel: it fades before the voice is there, and what still flows is breath
EV_NUMBER (kOpening, 0.020f);  EV_NUMBER (kOpeningLive, 0.f);  EV_NUMBER (kOpened, 0.25f);  EV_NUMBER (kStillAir, 0.f);  EV_NUMBER (kAirGoes, 0.022f);      // real ones: the top of an s is 14 dB down by the time the voice is back (Larynx set). It used to run on at full strength and stop like a switch
EV_NUMBER (kHissLong, 1.35f);  EV_NUMBER (kHissLongLive, 1.f);  // and it is longer than the table says, if they know what is coming: that fading takes time too
EV_NUMBER (kFades, 0.92f);  EV_NUMBER (kSeeps, 0.f);       // and on the way into one, if there is time, the voice fades and the first air seeps through
EV_NUMBER (kCarry, 0.f);      // consonants are carried by the same breath: so much of the dB by which the syllable is louder or softer
// One breath: the voice goes on through every consonant that has one, and only the mouth changes. (dB the voice sinks on m, n, l, r, y between two vowels: real singers 0 to 2, and hardly more up high)
EV_NUMBER (kOn, 0.5f);         // how much of its softness such a consonant keeps, once the voice is going
EV_NUMBER (kBarOn, 0.24f);      // and the voice behind the tongue of a d
EV_NUMBER (kNoseOver, 1.6f);    // times the note: the dip of the nose is never lower. On a high n it used to sit right on the note itself
EV_NUMBER (kShutOver, 1.f);     // times the note: what gets through closed lips
EV_NUMBER (kVibKept, 0.75f);    // of the vibrato goes on into the next note, if there was one: it does not start over
EV_NUMBER (kSigh, 0.9f);        // the air of the voice rises and falls with it, by so much of the dB (real singers: 1 dB for 1 dB)
EV_NUMBER (kFirmT, 1.5f);  EV_NUMBER (kFirm, 1.25f);  EV_NUMBER (kFirmP, 1.6f);        // a t, and a p or a k, anywhere else before a vowel (treble of a t, dB under the vowel: real singers 13 to 16, ours was 19)
EV_NUMBER (kFirstP, 2.0f);  EV_NUMBER (kFirst, 1.35f);       // a p, and a t or a k, at the start of a phrase
EV_NUMBER (kHissSize, 2.f);                                    // an s follows the size of the singer more than the vowels do: women near 9.3 kHz, men near 6 to 7 (Larynx set). At 1 it moves with the rest of the mouth
EV_NUMBER (kHissRoom, 0.25f);                                // how much of an s, sh, f or th the room gets from a singer up close. All of it, and it hangs under the next vowel: "streetsthhh". Who stands in the far half of the room is heard through it, hiss and all, and in a choir it is the many that blur an s, so it does less there
EV_NUMBER (kTop, 0.019f);  EV_NUMBER (kTopFrom, 7000.f);       // the very top of the air in a voice (12 to 16 kHz, dB under the vowel: VocalSet 48 to 50, ours was 58): without it every consonant is a slab of light in the dark
// what a syllable weighs, dB
EV_NUMBER (kLight, -1.8f);  EV_NUMBER (kSchwa, -1.2f);  EV_NUMBER (kClosed, -1.0f);  EV_NUMBER (kWeigh, 0.7f);  EV_NUMBER (kLuck, 0.7f);
// English words. The table of sounds has the vowels of speech and of a careful choir. Singers of English put three of them elsewhere: the oo of "to" and "you" lies far forward, because the tongue
// comes from there (964 against 1527 Hz, all four singers), nobody sings the American r of "her", and "your" is less dark. Measured in the Larynx set (CC BY 4.0) on the same words and notes
// and only what a listener who hears it takes for the same vowel as the singers'. Semitones for the first three resonances.
// Latin and sounds between [brackets] stay as they are, and so does an oo with nothing in front of it
EV_NUMBER (kEnglish, 1.0f); EV_NUMBER (kEnglishOo, 1.0f); EV_NUMBER (kEnglishEr, 0.5f); EV_NUMBER (kEnglishAw, 1.0f); EV_NUMBER (kEnglishHeld, 0.35f); EV_NUMBER (kEnglishIn, 0.25f);      // how far they go there: all three, and each. On a long note the oo settles further back: this much of the way is left, after about so many seconds
inline bool english (const Syllable& w, int vowel, float held, float* st)
{
    if (kEnglish <= 0 || ! w.english || (vowel != UW && vowel != ER && vowel != AO)) return false; const int before = w.onsets > 0 ? w.onset[w.onsets - 1] : (int) w.after; if (w.onsets == 0 && before >= 0) held = 9; float part = 0; const auto set = [&] (float much, float a, float b, float c) { part = much; st[0] = a; st[1] = b; st[2] = c; };
    if (vowel == ER) set (kEnglishEr, 1.8f, -1.0f, 4.5f); else if (vowel == AO) set (kEnglishAw, 0, before == Y ? 5.0f : 2.4f, -0.8f);
    else { const bool tip = before == T || before == D || before == N || before == S || before == Z || before == L || before == TH || before == DH || before == CH || before == JH || before == SH || before == ZH || before == R, dark = w.codas > 0 && w.coda[0] == L; set (kEnglishOo * (kEnglishHeld + (1 - kEnglishHeld) * std::exp (-held / kEnglishIn)), 0, before < 0 ? 0.f : dark ? 1.f : before == Y ? 10.f : tip ? 7.2f : 3.f, 0); }
    for (int i = 0; i < 3; ++i) st[i] *= part * kEnglish; return true;
}
// Every English vowel against the rest of its phrase, as four singers have it (Larynx set, CC BY 4.0, the same words and notes). Ours lay further apart than theirs:
// "and" was the brightest thing in every line, "go", "you" and "her" the darkest. Semitones for the first three resonances, and dB for all that lies above kShelfAt: moving the resonances
// alone made the same tone, but the vowels harder to tell apart
EV_NUMBER (kShelfAt, 1100);
// The open top: dB on all of a singer that lies above kOpenAt, breath and consonants too, on the way out of the mouth. One line on English words, chords on English words, and everything else (Latin and the like: a choir, one person) each have their own
EV_NUMBER (kOpenOne, 2.5f);  EV_NUMBER (kOpen, 2.5f);  EV_NUMBER (kOpenElse, 5.0f);  EV_NUMBER (kOpenElseOne, 5.0f);  EV_NUMBER (kOpenAt, 4500.f);
struct Colour { short vowel; float st[3]; float shelf, many; };      // one voice takes all of it. In a choir only the dark ones get their shine, and the bright ones stay as they are: that is what was picked by ear
inline const Colour& colour (int p)
{
    static constexpr Colour kColour[] = { { AA, { 0, 0, 0 }, 0.46f, 0 }, { AE, { 0, 0, 0 }, -7.00f, 0 }, { AH, { 0, 0, 0 }, 2.74f, 2.74f }, { AO, { 0, 0, 0 }, 4.19f, 4.19f }, { AX, { 0, 0, 0 }, 2.62f, 2.62f }, { AY, { 0, 0, 0 }, -4.85f, 0 }, { EH, { 0, 0, 0 }, -1.46f, 0 },
                                          { ER, { 0, 0, 0 }, 4.65f, 4.65f }, { EY, { 0, 0, 0 }, 0.78f, 0 }, { IH, { 0, 0, 0 }, -1.25f, 0 }, { IY, { 0, 0, 0 }, 1.75f, 0 }, { OW, { 0, 0, 0 }, 6.83f, 6.83f }, { UH, { 0, 0, 0 }, 7.00f, 7.00f }, { UW, { 0, 0, 0 }, 2.65f, 2.65f } };
    static const std::array<Colour, kPhones> all = []
    {
        std::array<Colour, kPhones> a {}; for (const auto& c : kColour) if (c.vowel >= 0) a[(size_t) c.vowel] = c;
       #if defined (EV_TUNE)
        for (int i = 0; i < kPhones; ++i) { auto& c = a[(size_t) i]; const std::string n = std::string (phone (i).name) + "."; if (n.size() < 2) continue; for (int k = 0; k < 3; ++k) c.st[k] = tuned (n + "c" + std::to_string (k + 1), c.st[k]); c.shelf = tuned (n + "shelf", c.shelf); c.many = tuned (n + "many", c.many); }
       #endif
        return a;
    }();
    return all[(size_t) std::clamp (p, 0, (int) kPhones - 1)];
}
// "day", "now", "go", "night": two halves, but nobody stands on the first and then jumps to the second. The mouth is on its way all the time, the tongue ahead of the jaw, and on a short note it doesn't get
// there at all (a tenth to a fifth of a second, the tongue goes 2 semitones and ours went 8). How much of the way is behind them, tongue and jaw: while they hold it, and at the end
EV_NUMBER (kSlides, 1.0f); EV_NUMBER (kSlideTongue, 0.45f); EV_NUMBER (kSlideJaw, 0.2f); EV_NUMBER (kSlideIn, 0.22f); EV_NUMBER (kSlideShort, 0.25f); EV_NUMBER (kSlideLong, 0.8f); EV_NUMBER (kSlideBy, 0.3f);      // 0: as it was. As far as this, after about so many seconds. Where it ends after a short and a long note, and what is long
EV_NUMBER (kHum, 0.67f); EV_NUMBER (kHumIn, 0.05f);      // an m or n that ends a line of English: so much of its voice is left, after about so many seconds. Real singers let it go at once (6 dB down after 80 ms, 17 after 120)
EV_NUMBER (kSlideNear, 0.75f); EV_NUMBER (kSlideNearJaw, 0.45f); EV_NUMBER (kSlideNearShort, 0.6f);      // "day" and "go", whose halves lie close together: more of the way, sooner
EV_NUMBER (kSlideNight, 1.12f); EV_NUMBER (kSlideNow, 1.02f); EV_NUMBER (kSlideNowJaw, 0.0f); EV_NUMBER (kSlideNowTongue, 0.08f); EV_NUMBER (kSlideNowLong, 0.45f); EV_NUMBER (kSlideNowFront, 1.08f);      // where they begin, against the table: the tongue of "night" further forward, "now" a little more open and further forward, "go" and "day" a little further from their ends. "now" stays open while it is held and closes at its end: heard in a choir, closing early sounded weird
inline float slides (int vowel, float held, bool over, bool jaw)
{
    const bool near = vowel == EY || vowel == OW; const float to = jaw ? (near ? kSlideNearJaw : vowel == AW ? kSlideNowJaw : kSlideJaw) : near ? kSlideNear : vowel == AW ? kSlideNowTongue : kSlideTongue, far = to * (1 - std::exp (-std::max (0.f, held - 0.03f) / kSlideIn)), least = near ? kSlideNearShort : vowel == AW ? 0.45f : kSlideShort, most = near ? 1.f : vowel == AW ? kSlideNowLong : kSlideLong;
    return over ? std::max (far, least + (most - least) * (1 - std::exp (-held / kSlideBy))) : far;
}
inline float slidesFrom (int vowel, int f) { return f == 1 ? (vowel == OW ? 1.08f : vowel == EY ? 0.96f : vowel == AY ? kSlideNight : vowel == AW ? kSlideNowFront : 1.f) : f == 0 && vowel == AW ? kSlideNow : 1.f; }
// How uneven are the syllables of a line? Real singers: 3.7 dB (standard deviation within a phrase, all four of the Larynx set 3.4 to 4.4), ours 2.2. An even row of syllables is what a machine reads out
// They get as uneven as this against the average of the text: a lone "oh" weighs what it always did, and no text gets louder or softer as a whole. Latin stays as it is
EV_NUMBER (kUneven, 1.35f);      // 1: off. Times what an English syllable weighs
EV_NUMBER (kBroad, 1.2f);       // dB, before that: "now", "go", "all" are the loudest of all, and "her" is no light syllable
inline float weight (const Syllable& w)
{
    if (w.vowel < 0) return 0; const bool schwa = w.vowel == AX || w.vowel == ER, closed = w.vowel == IY || w.vowel == IH || w.vowel == UW || w.vowel == UH || w.vowel == YY; return kWeigh + (w.light ? kLight : schwa ? kSchwa : 0.f) + (closed ? kClosed : 0.f) + w.more;
}
inline void weigh (std::vector<Syllable>& text)
{
    if (kUneven <= 1) return; const auto heavy = [] (const Syllable& w) { const bool closed = w.vowel == IY || w.vowel == IH || w.vowel == UW || w.vowel == UH, broad = w.vowel == AW || w.vowel == AO || w.vowel == OW || w.vowel == OY; return kUneven * ((w.light ? kLight : w.vowel == AX ? kSchwa : 0.f) + (closed ? kClosed : broad ? kBroad : 0.f)); };
    float was = 0, is = 0; int n = 0; for (auto& w : text) if (w.english && w.vowel >= 0) { w.more = 0; was += weight (w); is += heavy (w); ++n; } if (n > 0) for (auto& w : text) if (w.english && w.vowel >= 0) w.more = heavy (w) - weight (w) + (was - is) / (float) n;
}
static constexpr float kTo90 = 6.68f;       // this many steps until nine tenths of the way
static constexpr int kSteps = 3;       // besides the last one
inline float ease (float* step, float to, float c, float is) { for (int s = 0; s < kSteps; ++s) { step[s] += (to - step[s]) * c; to = step[s]; } return is + (to - is) * c; }
} // namespace diction
} // namespace ev
