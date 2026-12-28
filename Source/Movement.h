// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// How one voice moves in time. Nobody holds a note still, opens up the same way twice or lands exactly on the next note.
//
// The sizes and speeds were measured in VocalSet (Wilkins and others 2018, CC BY 4.0) with the notes of Annotated-VocalSet (Faghih and
// Timoney 2022, CC BY 4.0): eighteen singers, 320 held notes, 8000 note changes, 1950 starts. Lab\ has the scripts. Where they are
// soloists and this is a choir, the size here is about four fifths of theirs.
//
// Habits is what belongs to a person and stays the same. Movement is one throat singing one note after another, with dice of its own.
// "human" comes from the Loose knob: 0 a machine, 1 people (the knob's default), 2.2 at the far end.
#include "Simd.h"
#include "Tune.h"
#include <algorithm>
#include <cmath>

namespace ev
{
struct Habits       // 1 is the middle of the eighteen
{
    float trembleHz = 4.9f, trembleQ = 1.3f, tremble = 1;       // the small tremble nobody can hold back: how fast, how much of a rhythm, how big
    float wander = 1, swell = 1;                                 // the slow drift of the pitch, and of how hard they sing
    float vibRate = 1, vibWide = 1, vibLive = 1;                // vibrato: speed and width against the knobs, and how restless it is
    float glide = 1, past = 1;                                  // from note to note: how long it takes, how far they shoot past
    float rise = 1, scoop = 1;                                  // how gently they open up, how often they slide in from below
};

inline float probit (float u) { u = std::clamp (u, 0.02f, 0.98f); return 0.5513f * std::log (u / (1 - u)); }       // from an even spread to a bell curve
// What People.h's table doesn't say about its thirty-two people. Person 0 is the middle. The eight in front (0, 4, 8 ...) are spread as evenly as
// all of them, and no two habits go together. Each letter is a place in the row from the least to the most
inline constexpr const char* kSpread[] =
{
    "@;<:5>KA8O27J0G=L6B9END13CIH?4FM", "@3LHGMJ1<;9ANO0475D>8E:C2=BIK6F?", "@FD1O5B0=7GHK26N4:J?;AC8E<L93IM>",
    "@2;O9F=>J7N5EAC:<3GI4HM1L86B0D?K", "@E<;6J4KLC=9F71NI0M>2G:O8HB5?D3A", "@?M0GE7B59CF2LD;O13N8AK6=4J>H<:I", "@8:A;9?<2ILBM5H467CF>0DOJ1KEG3=N"
};
inline Habits habitsOf (int person)
{
    const auto z = [person] (int habit) { return person % 32 == 0 ? 0.f : probit (((float) (kSpread[habit][person % 32] - '0') + 0.5f) / 32); }; Habits h;
    h.trembleQ *= std::exp (0.40f * z (0)); h.wander = std::exp (0.25f * z (1)); h.swell = std::exp (0.25f * z (2)); h.vibLive = std::exp (0.25f * z (3));
    h.past = std::exp (0.45f * z (4)); h.rise = std::exp (0.35f * z (5)); h.scoop = std::exp (0.30f * z (6)); return h;
}

inline float humanAt (float loose) { const float far = (loose - 0.35f) / 0.65f; return far < 0 ? loose / 0.35f : 1 + far * (0.7f + 0.5f * far); }
// how fast they are being played, and so how much of a hurry they are in: 0 none, 1 no time to open up. A chord somebody rolls is not a fast passage:
// very short steps count only when there are two in a row
struct Tread
{
    double at = -1e9, step = 9; float last = 0;
    void note (double now, double atMost) { if (now - at < 0.055) return; const double d = std::min (now - at, 9.0), before = step; at = now; step = d; last = std::clamp ((0.55f - (float) std::min (atMost, d < 0.12 ? std::max (d, before) : d)) / 0.40f, 0.f, 1.f); }
    float hurry() const { return last; }
};

// where a singer's line has been, however many throats it went through
struct Line { double home = 0, pitch = 0, at = -1e9, until = -1e9, began = -1e9; };

struct Movement
{
    EV_MEMBER (kHigher, 0.1705f); EV_MEMBER (kHigherMost, 4.0f); EV_MEMBER (kHigherLine, 0.87f); EV_MEMBER (kHigherLineMost, 4.5f); EV_MEMBER (kLowerLineMost, 4.8f);        // singing up takes more: real singers get 0.7 dB louder a semitone, classically trained ones 0.9
    // The breath. A note that is held grows for a second or so and then dies away (VocalSet, the Larynx songs: 2 to 3 dB, ours stood still), and a phrase starts a little under its height and sinks as the air runs out
    EV_MEMBER (kSwellFrom, 0.8f); EV_MEMBER (kSwell, 5.0746f); EV_MEMBER (kSwellIn, 0.45f); EV_MEMBER (kDies, 2.2f); EV_MEMBER (kDiesAfter, 1.4f); EV_MEMBER (kDiesIn, 2.2f);
    EV_MEMBER (kSwellFromOne, 0.8f); EV_MEMBER (kSwellOne, 3.3f); EV_MEMBER (kSwellInOne, 0.25f); EV_MEMBER (kDiesOne, 2.6f); EV_MEMBER (kDiesAfterOne, 0.8f); EV_MEMBER (kDiesInOne, 1.45f);      // the same for one line on English words: people who sing a song start a note at its height and ease off
    EV_MEMBER (kLineFrom, 0.0f); EV_MEMBER (kLineIn, 0.9f); EV_MEMBER (kRunsOut, 4.3926f); EV_MEMBER (kRunsOutIn, 6.0f); EV_MEMBER (kNewBreath, 0.35f);
    EV_MEMBER (kGap, 4.6f); EV_MEMBER (kOpens, 0.17f);       // a note starts this many dB below itself, and opens up in about this many seconds
    EV_MEMBER (kTremble, 7.0f); EV_MEMBER (kTwitch, 4.4f); EV_MEMBER (kStray, 3.5f); EV_MEMBER (kOwnSwell, 0.75f); EV_MEMBER (kVibWild, 0.04f); EV_MEMBER (kVibBreathes, 0.15f); EV_MEMBER (kShoot, 35.f);      // cents: the tremble, the quick and the slow drift. dB: everybody's own swell. How uneven the vibrato is from round to round, and in width. Cents past the next note
    float cents = 0;            // besides the glide and the vibrato
    float push = 0;             // dB: how much harder or softer they sing than they were asked to
    float glide = 1;            // how long the way to this note takes, against the knob
    float vibSpeed = 1, vibWide = 1;
    float word = 0;             // dB: what the syllable weighs

    // a new note after silence. gap: dB below the note they begin at. hums: an l, an m or the like comes first, which is soft enough as it is
    template <class Luck> void begin (Luck& r, const Habits& h, float human, float hurry, float vel, float attack, bool hums)
    {
        const float k = std::min (1.f, human); const float weighs = word; *this = Movement {}; word = weighs; lift = word; lively = r.bell(); restless = kVibWild * human * h.vibLive * r.bell(); rough = r.bell(); quick = 0.6f * rough; wander = drift = r.bell(); swell = force = r.bell(); wide = width = r.bell(); setSizes (h, human);
        x = size * r.bell() * 0.7f; v = size * w * r.bell() * 0.7f; vibNote = 1 + 0.04f * human * r.bell(); vibSpeed = speed (h, human);
        // Two stages, as real ones: the attack knob brings the first part at once, so that a key feels like a key, and only the last few dB open up: sooner when it was
        // hit hard, later with a slower attack. Someone who turned the attack to nothing wants it crisp; a very slow one does most of it by itself
        const float crisp = std::clamp (std::log (attack / 0.008f) * 0.7566f, 0.f, 1.f), slow = 1 / (1 + 2.5f * std::max (0.f, attack - 0.05f)), hard = std::clamp (vel, 0.2f, 1.1f);
        gap = kGap * k * std::pow (h.rise, 0.8f * k) * std::exp (0.32f * k * r.bell()) * (1.76f - 1.05f * hard) * (1 - 0.80f * hurry) * crisp * slow * (hums ? 0.65f : 1.f); gap = 7 * gap / (7 + std::max (0.f, gap - 3)); opens = kOpens * std::pow (std::max (1.f, attack / 0.03f), 0.35f) * std::exp (0.38f * k * r.bell()) * (1.32f - 0.44f * hard) * (1 - 0.6f * hurry); from = to = total(); pushFrom = pushTo = swells - gap;
    }
    // on to another note without a breath. steps: semitones. seconds: the Glide knob
    template <class Luck> void change (Luck& r, const Habits& h, float human, float hurry, float steps, float seconds)
    {
        const float k = std::min (1.f, human), far = std::abs (steps); if (far < 0.05f) return;
        glide = (1 + 0.14f * k) * std::pow (h.glide, k) * std::exp (0.25f * human * r.bell()) * (1 + k * ((steps > 0 ? 0.06f : -0.08f) + 0.035f * std::max (0.f, far - 4))); if (r.even() < 0.10f * k) glide *= 1.6f; glide = std::clamp (glide, 0.55f, 2.6f - 1.4f * hurry);
        const float takes = seconds * glide, z = std::min (0.9f, 0.5f / Q), y = std::sqrt (1 - z * z), first = std::exp (-z / y * std::atan2 (y, z));      // how much of a push is left when it turns
        const float size0 = kShoot * human * std::pow (h.past, k) * std::exp (0.60f * std::min (1.3f, human) * r.bell()) * (steps > 0 ? 1.1f : 0.75f) * std::min (1.f, 7 / far) * std::min (1.f, takes / 0.04f) / (1 + takes * takes * 30);
        kick = (steps > 0 ? 1.f : -1.f) * std::min (size0, 90.f) * w / first; kickIn = 0.42f * takes + 0.012f;
        gap = std::max (gap, std::min (3.5f, 1.2f * k * std::exp (0.5f * k * r.bell()) * (1 - 0.6f * hurry)) * std::min (1.f, takes / 0.05f)); opens = std::max (opens, 0.12f);
    }
    // every 32 samples. shaking: 0 to 1, how much of a vibrato there is. open: the mouth is on the vowel, or on its way to it. leaving: the note is over
    template <class Luck> void step (Luck& r, const Habits& h, float dt, float human, float shaking, bool open, bool leaving)
    {
        if (--left <= 0)
        {
            every = std::max (1, (int) (0.0053f / dt + 0.5f)); left = every; const float T = dt * (float) every; if (T != tick) { tick = T; const auto pole = [T] (float tau, float& a, float& b) { a = std::exp (-T / tau); b = std::sqrt (1 - a * a); }; pole (0.014f, aq, bq); pole (0.9f, aw, bw); pole (1.0f, as, bs); pole (0.5f, av, bv); pole (3.f, al, bl); }
            lively = al * lively + bl * r.bell(); const float near = std::min (1.f, T / 0.045f); drift = aw * drift + bw * r.bell(); wander += (drift - wander) * near; rough = aq * rough + bq * r.bell(); quick += (rough - quick) * (1 - aq); force = as * force + bs * r.bell(); swell += (force - swell) * near; width = av * width + bv * r.bell(); wide += (width - wide) * near; setSizes (h, human);
            calm = 1 - 0.45f * shaking; const float s = size * (1 - 0.65f * shaking) * std::sqrt (2 / (T * w * Q)); if (kickIn > 0 && (kickIn -= T) <= 0) v += kick; v += T * (w * w * (s * r.bell() - x) - w / Q * v); x += T * v; from = to; to = total();
            gap *= quickExp (-T * (open ? 1.f : 0.8f) / opens); lift += (liftTo + word - lift) * std::min (1.f, T / 0.09f); pushFrom = pushTo; { held += T; lineAge += T; const float up = single ? kSwellOne * (1 - quickExp (-held / kSwellInOne)) : kSwell * (1 - quickExp (-held / kSwellIn)), dies = single ? kDiesOne * (1 - quickExp (-std::max (0.f, held - kDiesAfterOne) / kDiesInOne)) : kDies * (1 - quickExp (-std::max (0.f, held - kDiesAfter) / kDiesIn)), to2 = std::min (1.f, human) * (own * (up - dies - (single ? kSwellFromOne : kSwellFrom)) - kLineFrom * quickExp (-lineAge / kLineIn) - kRunsOut * (1 - quickExp (-lineAge / kRunsOutIn)) + 0.5f * kRunsOut); arch += (to2 - arch) * std::min (1.f, T / 0.08f); } pushTo = swells - gap + lift + arch; closing += ((leaving ? 1.f : 0.f) - closing) * std::min (1.f, T / 0.25f);
        }
        const float past = (float) left / (float) every; cents = to + (from - to) * past; push = pushTo + (pushFrom - pushTo) * past;      // a random walk in steps would be a noise of its own: everything here is smoothed, and slides from one value to the next
    }
    // a new round of the vibrato: never quite as long as the last one. At the end of a note they speed up
    template <class Luck> void round (Luck& r, const Habits& h, float human) { restless = kVibWild * human * h.vibLive * r.bell(); vibSpeed = speed (h, human); }
    // singing up a line takes more, and coming down again less. A second of silence, and it is a new line
    void lean (Line& l, double pitch, double now, float human, bool alone)
    {
        if (now - l.until > 0.9) l.home = pitch; else l.home += (l.pitch - l.home) * (1 - std::exp (-(now - l.at) / 4)); l.at = now; l.pitch = pitch; liftTo = std::min (1.f, human) * (alone ? std::clamp (kHigherLine * (float) (pitch - l.home), -kLowerLineMost, kHigherLineMost) : std::clamp (kHigher * (float) (pitch - l.home), -kHigherMost, kHigherMost));
    }
    // a new note: it swells again. After a breath the phrase begins again as well
    template <class Luck> void fresh (Luck& r, Line& l, double now, bool begun) { if (now - l.until > kNewBreath) l.began = now; first = ! begun && l.began == now; held = 0; lineAge = (float) std::min (60.0, now - l.began); own = quickExp (0.25f * r.bell()); if (! begun) arch = -std::min (1.f, humanNow) * (kSwellFrom + kLineFrom * quickExp (-lineAge / kLineIn)); }
    bool single = false;       // one person, one line of a song in English
    void settle (bool one) { if (held < 0.15f) single = one; }        // the first key of a chord is alone for a moment, and the next key of a line is not, when they overlap: so this is settled a little later
    bool first = false;        // the first syllable after a breath
    void with (const Movement& front) { liftTo = front.liftTo; word = front.word; single = front.single; held = front.held; lineAge = front.lineAge; }        // the ones behind a mask go up and down the same line
    float closing = 0;
    float line() const { return lift + arch; }         // dB: how far this syllable stands above or below the line

private:
    float total() const { return x + (kTwitch * quick + kStray * wander * wanderBy * calm) * humanNow; }
    float speed (const Habits& h, float human) const { return (1 + (h.vibRate - 1) * (0.3f + 0.7f * std::min (1.f, human))) * vibNote * (1 + restless) * (1 + 0.22f * closing * std::min (1.f, human)); }
    void setSizes (const Habits& h, float human)
    {
        const float k = std::min (1.f, human); w = 6.2831853f * h.trembleHz; Q = h.trembleQ; humanNow = human; wanderBy = h.wander; size = kTremble * human * h.tremble * quickExp (0.35f * lively - 0.06f); swells = kOwnSwell * human * h.swell * swell; vibWide = (1 + (h.vibWide - 1) * k) * quickExp (kVibBreathes * std::min (1.4f, human) * h.vibLive * wide);
    }
    float held = 0, lineAge = 0, arch = 0, own = 1;
    float x = 0, v = 0, w = 30, Q = 1.3f, size = 0, rough = 0, quick = 0, wander = 0, drift = 0, wanderBy = 1, calm = 1, swell = 0, force = 0, swells = 0, pushFrom = 0, pushTo = 0, wide = 0, width = 0, lively = 0, restless = 0, humanNow = 0, from = 0, to = 0, kick = 0, kickIn = 0, gap = 0, opens = 0.17f, lift = 0, liftTo = 0, vibNote = 1;
    float tick = 0, aq = 0, bq = 0, aw = 0, bw = 0, as = 0, bs = 0, av = 0, bv = 0, al = 0, bl = 0; int left = 0, every = 8;
};
} // namespace ev
