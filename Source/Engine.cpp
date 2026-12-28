// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Engine.h"
#include "Diction.h"
#include "Folds.h"
#include "Mouth.h"
#include "Tract.h"
#include <cstring>

namespace ev
{
static constexpr float kOut = 0.25f, kEven = 0.35f; EV_NUMBER (kHiss, 0.135f); EV_NUMBER (kAirIn, 0.10f);        // how loud the three sources are against each other
// high and low resonances take turns. One after the other from the bottom up, the top would drown in rounding noise and then be blown up again
// And the five that move must never be handed a loud ring from up there: each step they take would cut into it, and that clicks
static constexpr int kTurns[Engine::kFormants] = { 2, 14, 6, 16, 3, 4, 17, 23, 20, 12, 5, 18, 9, 22, 10, 0, 15, 8, 21, 13, 1, 11, 7, 19 };
EV_NUMBER (kVibIn, 0.55f); EV_NUMBER (kVibFolds, 0.10f); EV_NUMBER (kVibLoud, 0.0f); EV_NUMBER (kVibLater, 0.0f);      // the vibrato: seconds until it is all there, how much the folds go along (rd), dB of loudness either way, and by how much of a round that comes after the pitch
EV_NUMBER (kComes, 2.6f); EV_NUMBER (kGoes, 0.3146f); EV_NUMBER (kLet, 0.0f); EV_NUMBER (kLetIn, 0.2f);      // a note comes and goes this quickly, against the Attack and Release knobs
EV_NUMBER (kRingMore, 0.3f);      // on top of the Ring knob, in vowels
static float dbToGain (float db) { return quickExp2 (db * 0.16609640f); }
static bool sonorant (int p) { const auto m = phone (p).manner; return m == Gliding || m == Nasal || m == Vowel; }

Engine::Engine() : folds (Glottis::get())
{
    for (size_t i = 0; i < kThroats; ++i) throat[i].dice.s = 0x1234567u + (std::uint32_t) i * 0x9e3779b9u;
    for (int i = 0; i < (int) habits.size(); ++i) habits[(size_t) i] = habitsOf (i / 4, i % 4);
    shared.fill (-1); want = now = plainValues(); prepare (48000);
}

void Engine::prepare (double rate)
{
    begun = leaving = false; parting = 0; listenAt = 3;
    hostRate = rate; factor = rate > 130000 ? 4 : rate > 65000 ? 2 : 1; sr = rate / factor; dt = (float) (kBlock / sr); tick = 0; time = 0; line.fill ({}); tread = {}; strikeAt = -1e9; first = true; eventCount = keyCount = keysPlanned = 0; pedalDown = false; shared.fill (-1);
    for (int i = 0; i < kThroats; ++i) { const auto d = throat[(size_t) i].dice; throat[(size_t) i] = Throat {}; throat[(size_t) i].dice = d; } for (auto& q : quad) q = Quad {};
    fx.prepare (sr); upL.reset(); upR.reset(); upL2.reset(); upR2.reset(); spareAt = spareCount = 0; bufL.assign (kBlock, 0); bufR = bufS = bufT = bufG = bufH = bufL; chantStep = -1; wasChanting = false; gestureAt = lastOff = -1e9; tidyAt = -1; changed = false; tape.assign ((size_t) (kThroats * kTape), Moment {}); tapeAt = 0; for (auto& m : mover) m = {}; freshKey.fill (false); down.fill (false); onDue.fill (-1); sungFrom.fill (-1); gestureOn = keyAt = -1e9; sustained.fill (false); againCount = hitCount = 0; soonAt.fill (-1e9); for (; steerCount > 0; --steerCount, steerAt = (steerAt + 1) % (int) steers.size()) steerNow (steers[(size_t) steerAt].which, steers[(size_t) steerAt].to);
}

const Syllable& Engine::wordAt (int i, int which) const
{
    static const Syllable ah = [] { Syllable s; s.vowel = AA; s.shown[0] = 'a'; s.shown[1] = 'h'; return s; }(); const auto& v = book[(size_t) which]; return v.count <= 0 || i < 0 ? ah : v.syllable[(size_t) (i % v.count)];
}

// ------------------------------------------------------------------ how long the consonants take
double Engine::lasts (const Seg* s, int n) const { double t = 0; for (int i = 0; i < n; ++i) if (s[i].seconds < 1e6f) t += s[i].seconds; return t * (0.88 + 0.75 * now[Slur]); }
double Engine::timeBefore (const Syllable& s, const Syllable* before) const
{
    if (s.hold) return 0; if (s.way > 0) { Seg seg[24]; if (before != nullptr && (before->hold || before->vowel < 0)) before = nullptr; return lasts (seg, plan (seg, s, before, true, s.way)); }
    double t = 0; if (before != nullptr && ! before->hold && before->vowel >= 0) { if (const int g = phone (before->vowel).glide; g >= 0) t += phone (g).ms * 0.0006; if (before->codas > 0) t += diction::kLean + diction::timeOf (before->coda, before->codas, true, true) * diction::kHurried; } const bool gap = before != nullptr; if (s.onsets > 0) t += (gap && phone (s.onset[0]).manner != Gliding && before->codas == 0 ? diction::kLean : 0) + diction::timeOf (s.onset, s.onsets, gap, false); return std::min (kAheadChant + 0.004, t * (0.88 + 0.75 * now[Slur]));
}
// every sound between the vowel before (if they are still on it) and this one's, and how long it takes
int Engine::plan (Seg* seg, const Syllable& w, const Syllable* before, bool glides, float sung) const
{
    int n = 0; float soft = 1; const bool known = w.way > 0; const float first = known ? diction::longer (w.way) : 1.f, last = known ? diction::longerLast (w.way) : 1.f, lean = known && before != nullptr ? std::clamp (diction::kLeanBy * w.way, (float) diction::kLean, (float) diction::kLeanMost) : (float) diction::kLean;
    const auto add = [&] (int p, Stage st, float sec) { if (n < 23) seg[n++] = { (short) p, st, sec, false, diction::shuts (p) ? soft : known && phone (p).manner == Hiss ? (float) diction::kGentle : 1.f }; };
    static constexpr Stage kStage[4] = { Steady, Shut, Burst, Puff }; const auto consonants = [&] (const short* c, int count, float speed, float stretch, bool isLast, bool sungBefore, bool inside = false) { diction::consonants (c, count, sungBefore, isLast, [&] (int p, int stage, float sec) { add (p, kStage[stage], stage == 2 ? sec : sec * (inside && stage == 3 ? 1.f : speed) * (stage == 3 ? 1.f : stretch) * (! isLast && stage == 0 && phone (p).manner == Hiss && phone (p).voice < 0.01f ? known ? (float) diction::kHissLong : (float) diction::kHissLongLive : 1.f)); }, inside); };
    if (before != nullptr) { if (const int g = phone (before->vowel).glide; g >= 0 && glides) add (g, Steady, phone (g).ms * 0.0006f * std::min (last, 1.6f)); if (before->codas > 0) add (before->coda[0], Lean, lean); const bool inside = w.inside && w.onsets > 0 && diction::shuts (w.onset[0]); soft = inside ? (float) diction::kInside : w.onsets > 0 && phone (w.onset[0]).manner != Gliding ? (float) diction::kLinked : 1.f; consonants (before->coda, before->codas, diction::kHurried, last, true, true, inside); soft = 1; for (int i = 0; i < n; ++i) seg[i].coda = true; }
    if (before != nullptr && n == 0 && w.onsets > 0 && phone (w.onset[0]).manner != Gliding) add (w.onset[0], Lean, lean);
    if (soon && before == nullptr && w.onsets > 0 && diction::hard (w.onset[0])) add (w.onset[0], Shut, diction::kSoonShut);
    consonants (w.onset, w.onsets, 1, first, false, before != nullptr);
    const double all = lasts (seg, n), most = known ? std::min (kAhead - 0.004, (double) diction::share (before != nullptr ? w.way : std::max (w.way, 0.5f))) : want[Ahead] > 0.5f ? kAheadChant : before == nullptr ? (double) diction::kMost : (double) diction::most (sung);
    // however many consonants, the vowel can't wait for ever. What gives is the way there and the closed lips; a bang is as long as a bang is
    if (all > most)
    {
        double bangs = 0; for (int i = 0; i < n; ++i) if (seg[i].stage == Burst || seg[i].stage == Puff) bangs += lasts (seg + i, 1); const double rest = all - bangs, k = most / all, room = rest > 0 ? (most - bangs) / rest : 0; const bool keeps = room > diction::kKeeps; double owed = 0, can = 0; const auto afterS = [&] (int i) { return seg[i].stage == Shut && i > 0 && seg[i - 1].phone == S; };
        for (int i = 0; i < n; ++i) { const float was = seg[i].seconds; seg[i].seconds *= (float) (! keeps ? k : seg[i].stage == Burst || seg[i].stage == Puff ? 1. : room); if (afterS (i)) { const float least = std::min (was, (float) diction::kShutLeast); if (seg[i].seconds < least) { owed += least - seg[i].seconds; seg[i].seconds = least; } } else if (seg[i].stage == Steady || seg[i].stage == Lean) can += seg[i].seconds; }
        if (owed > 0 && can > 0) { const float left = (float) std::max (0.5, 1 - owed / can); for (int i = 0; i < n; ++i) if (seg[i].stage == Steady || seg[i].stage == Lean) seg[i].seconds *= left; }      // an s gives its time to the t behind it
    }
    return n;
}
double Engine::timeAfter (const Syllable& s) const
{
    if (s.hold || s.vowel < 0) return 0; double t = 0; const int g = phone (s.vowel).glide; if (g >= 0) t += phone (g).ms * 0.001 * diction::kEndGlide; if (s.codas > 0) t += diction::kLeanLast + diction::endingTime (s.coda, s.codas); return t * (0.88 + 0.75 * now[Slur]);
}

// ------------------------------------------------------------------ notes in
void Engine::queue (Event e)
{
    if (eventCount >= (int) events.size())       // full. A note may get lost, its end may not
    {
        if (e.kind != 0) return; int on = -1; for (int i = 0; i < eventCount; ++i) if (events[(size_t) i].kind == 1 && events[(size_t) i].press == e.press) on = i; if (on < 0) { happen (e); return; } for (int k = on; k + 1 < eventCount; ++k) events[(size_t) k] = events[(size_t) k + 1]; --eventCount; return;
    }
    e.verse = verse; if (e.put <= 0) e.put = time; int i = eventCount++; while (i > 0 && events[(size_t) i - 1].at > e.at + 1e-9) { events[(size_t) i] = events[(size_t) i - 1]; --i; } events[(size_t) i] = e;
}
int Engine::pickWord (bool slur)       // -2: stay on the vowel
{
    if (time - gestureAt < kTogether) return gestureSlur ? -2 : lastWord; gestureAt = keyAt = time; gestureSlur = slur; if (slur) return -2;
    lastIn = verse; if ((int) want[WordsOn] == OnlyVowels) return lastWord = 0; const int n = std::max (1, wordsHere()); lastWord = nextWord % n; nextWord = (nextWord + 1) % n; return lastWord;
}
void Engine::noteOn (int n, float v)
{
    if (n < 0 || n > 127) return; if (v <= 0) { noteOff (n); return; } const bool legato = keysPlanned > 0 || time - lastOff < kTouching, ringing = rings(); const float ahead = want[Ahead] > 0.5f ? (float) kAhead : 0.f; Event e; e.kind = 1; e.note = n; e.vel = v; e.at = time; e.press = pressOf[(size_t) n] = ++presses; velOf[(size_t) n] = v; sustained[(size_t) n] = false;
    if (want[Chant] > 0.5f) { e.word = -3; if (ahead > 0) { e.at = time + ahead; if (keysPlanned == 0 && ! ringing) freshChant = true; } }      // the chant is planned now and sung later, and so are its keys
    else
    {
        const int before = lastWord, beforeIn = lastIn; if (time - gestureAt >= kTogether) { lastBefore = before; lastBeforeIn = beforeIn; } const bool sameChord = time - gestureAt < kTogether; const float way = (float) std::clamp (time - keyAt, 0.08, 3.0); e.word = pickWord (legato && ! sameChord && (int) want[WordsOn] == AfterBreath); e.slur = e.word == -2;
        if (ahead > 0) { auto next = wordAt (std::max (0, e.word)); if (! sameChord) gestureWay = way; e.way = next.way = gestureWay; if (! sameChord) { const bool shares = (int) want[Hands] != EveryoneEveryKey; const double both = shares && ! e.slur ? std::min ((double) ahead, timeBefore (next, &wordAt (before, beforeIn))) : 0; const bool on = shares && (legato || ringing || (time - lastOff < both && waiting (lastOff - kTouching)));      // consonants that take longer than the gap between the keys: there is no silence to sing, that is one breath
            gestureLead = e.slur ? 0 : on ? both : std::min ((double) ahead, timeBefore (next, nullptr)); gestureWide = 0; if (people::kWide > 0 && crowd.company) { const float from = people::kWideFrom + (want[People] > 0.5f ? 0.5f : 0.f), all = people::kWide * crowd.timing * people::room (way) * (e.slur || next.onsets == 0 ? 1.f : people::wideGrip (next.onset[0])); gestureWide = std::min (all, (float) (ahead - gestureLead) / from); gestureLead += gestureWide * from; }      // the first of them come in before the beat
            gestureOn = time + ahead - gestureLead; if (on || e.slur) joined (gestureOn, legato ? time - kTouching : lastOff - kTouching); else this->before (time + ahead, gestureOn, way); } e.at = gestureOn; e.wide = gestureWide; }
    }
    if (! down[(size_t) n]) { down[(size_t) n] = true; ++keysPlanned; } onDue[(size_t) n] = e.at; sungFrom[(size_t) n] = ahead > 0 && e.word != -3 && ! e.slur ? time + ahead + 0.05 : e.at + 0.02; queue (e);
}
bool Engine::rings() const { return pedalDown && std::any_of (sustained.begin(), sustained.end(), [] (bool s) { return s; }); }      // keys that are up, but the pedal holds them
bool Engine::waiting (double since) const { for (int i = 0; i < eventCount; ++i) if (events[(size_t) i].kind == 0 && events[(size_t) i].put >= since) return true; return false; }
// Keys that came up as this one went down, sung on one breath: the word goes on until the new one takes over, however early that one begins. Its last consonants belong to the change
void Engine::joined (double at, double since)
{
    std::array<Event, 32> moved; int many = 0; for (int i = 0; i < eventCount;) { auto& e = events[(size_t) i]; if (e.kind != 0 || e.put < since || many >= (int) moved.size()) { ++i; continue; } moved[(size_t) many++] = e; for (int k = i; k + 1 < eventCount; ++k) events[(size_t) k] = events[(size_t) k + 1]; --eventCount; }
    const int v = verse; for (int i = 0; i < many; ++i) { auto& m = moved[(size_t) i]; m.at = std::max ({ time, at - 0.001, m.own + 0.001 }); verse = m.verse; queue (m); } verse = v;
}
// a key that came up just before this one went down: that word has to be over when this one's consonants begin. If there isn't time for that, everything gets shorter
void Engine::before (double vowelAt, double starts, float way)
{
    if (tidyAt >= 0 && keyCount == 0 && ! changed) arrange();      // nobody is coming to take these notes over: they end now, and know how much time there is
    const double usual = timeAfter (wordAt (lastBefore, lastBeforeIn)), earliest = vowelAt - way * 0.65; if (usual <= 0) return; std::array<Event, 32> moved; int many = 0;
    for (int i = 0; i < eventCount;) { auto& e = events[(size_t) i]; if (e.kind != 0 || e.way > 0 || e.at + usual <= starts || many >= (int) moved.size()) { ++i; continue; } auto m = e; m.at = std::max ({ time, starts - usual, earliest, m.own + 0.001, sungFrom[(size_t) std::clamp (m.note, 0, 127)] }); if (m.at >= e.at) { ++i; continue; } m.way = (float) std::clamp ((starts - m.at) / usual, 0.4, 1.0); moved[(size_t) many++] = m; for (int k = i; k + 1 < eventCount; ++k) events[(size_t) k] = events[(size_t) k + 1]; --eventCount; }
    for (int i = 0; i < many; ++i) { const int v = verse; verse = moved[(size_t) i].verse; queue (moved[(size_t) i]); verse = v; }
    for (auto& t : throat) if (t.on && t.letGo && ! t.dying && t.segs > 0)       // and one that is ending already hurries
    {
        const double room = starts - time, slow = 0.88 + 0.75 * now[Slur]; double left = t.ending ? 0. : timeAfter (t.word); if (t.left < 1e6) left += t.left; for (int i = t.now + 1; i < t.segs; ++i) if (t.seg[i].seconds < 1e6f) left += t.seg[i].seconds * slow; if (left <= room || left <= 0) continue;
        const float k = (float) std::clamp (room / left, 0.4, 1.0); if (t.left < 1e6) t.left *= k; for (int i = t.now + 1; i < t.segs; ++i) if (t.seg[i].seconds < 1e6f) t.seg[i].seconds *= k; t.ends = std::min (t.ends, k);
    }
}
void Engine::noteOff (int n)
{
    if (n < 0 || n > 127) return; if (down[(size_t) n]) { down[(size_t) n] = false; --keysPlanned; } lastOff = time; if (pedalDown) sustained[(size_t) n] = true; else release (n);
}
void Engine::release (int n)       // the key is up and so is the pedal
{
    Event e; e.kind = 0; e.note = n; e.at = time; e.press = pressOf[(size_t) n]; e.own = onDue[(size_t) n];
    if (want[Ahead] > 0.5f) { e.at = time + kAhead; if (want[Chant] < 0.5f) e.at -= std::min (kAhead, timeAfter (wordAt (lastWord, lastIn))); e.at = std::max ({ e.at, sungFrom[(size_t) n], time + 0.034 }); if (keysPlanned > 0 && (int) want[Hands] != EveryoneEveryKey && onDue[(size_t) n] < gestureOn) e.at = std::max (e.at, gestureOn + 0.001); } queue (e);
}
void Engine::drum (int kind, float v)
{
    if (v <= 0) return; const double ahead = want[Ahead] > 0.5f ? kAhead : 0; if (hitCount < (int) hit.size()) hit[(size_t) hitCount++] = { time + ahead, kind, v };
    if (kind >= (int) want[Drums] || want[Chant] > 0.5f || keysPlanned == 0 || time - gestureAt < kWithDrum) return;      // a key that came with the drum has sung already
    const int before = lastWord, beforeIn = lastIn; const float way = (float) std::clamp (time - keyAt, 0.08, 3.0); Event e; e.kind = 5; e.word = std::max (0, pickWord (false)); auto next = wordAt (e.word); if (ahead > 0) e.way = next.way = gestureWay = way; gestureLead = ahead > 0 ? std::min (ahead, timeBefore (next, (int) want[Hands] != EveryoneEveryKey ? &wordAt (before, beforeIn) : nullptr)) : 0; e.vel = 0.55f + 0.6f * v; e.at = gestureOn = time + ahead - gestureLead; queue (e);
}
void Engine::steer (int which, float to)
{
    const int size = (int) steers.size(); if (want[Ahead] < 0.5f) { for (; steerCount > 0; --steerCount, steerAt = (steerAt + 1) % size) steerNow (steers[(size_t) steerAt].which, steers[(size_t) steerAt].to); steerNow (which, to); return; }
    if (steerCount == size) { for (int i = size - 1; i >= 0; --i) if (auto& s = steers[(size_t) ((steerAt + i) % size)]; s.which == which) { s.to = to; return; } steerNow (which, to); return; } steers[(size_t) ((steerAt + steerCount++) % size)] = { time + kAhead, which, to };      // full: the last of its kind goes where this one wants
}
// a step of the chant begins before its beat, by the length of its consonants. The keys that go down on that beat, or up, belong to it
void Engine::bring (double until)
{
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < eventCount;)
    {
        const auto e = events[(size_t) i]; bool mine = pass == 0 ? e.kind == 0 && e.at <= until + 0.002 : e.kind == 1 && e.word == -3 && e.at <= until + kTogether; if (pass == 0) for (int j = 0; j < i; ++j) mine = mine && ! (events[(size_t) j].kind == 1 && events[(size_t) j].note == e.note);
        if (! mine) { ++i; continue; } for (int k = i; k + 1 < eventCount; ++k) events[(size_t) k] = events[(size_t) k + 1]; --eventCount; happen (e);
    }
}
int Engine::coming (double until) const { int n = 0; for (int i = 0; i < eventCount; ++i) n += events[(size_t) i].kind == 1 && events[(size_t) i].word == -3 && events[(size_t) i].at <= until + kTogether; return n; }
void Engine::pedal (bool d) { pedalDown = d; if (! d) for (int n = 0; n < 128; ++n) if (sustained[(size_t) n]) { sustained[(size_t) n] = false; if (! down[(size_t) n]) release (n); } }
void Engine::allOff (bool atOnce)
{
    eventCount = 0; keyCount = keysPlanned = 0; down.fill (false); sustained.fill (false); againCount = 0; pedalDown = false; for (auto& l : line) l.until = std::min (l.until, time); shared.fill (-1); changed = false; tidyAt = -1; for (auto& t : throat) if (t.on) { if (atOnce) { t.letGo = t.dying = true; t.held = false; t.envGoal = 0; t.quick = true; t.wait = 0; } else finish (t); }
}

void Engine::whole()
{
    if (begun && ! leaving) for (const auto& t : throat) if (t.on) parting = kParting;
    // the keys that are down now begin again, also those that nobody has sung yet
    againCount = 0; for (int n = 0; n < 128; ++n) if ((down[(size_t) n] || sustained[(size_t) n]) && againCount < (int) again.size()) { int i = againCount++; const Held h { n, velOf[(size_t) n], 0, pressOf[(size_t) n] }; while (i > 0 && again[(size_t) i - 1].press > h.press) { again[(size_t) i] = again[(size_t) i - 1]; --i; } again[(size_t) i] = h; } for (auto& l : line) l.until = std::min (l.until, time); keyAt = -1e9;
    eventCount = 0; for (auto& t : throat) if (t.on) { t.letGo = t.dying = t.quick = true; t.held = false; t.envGoal = 0; t.wait = 0; } shared.fill (-1); changed = false; tidyAt = -1; chantOn = wasChanting = false; chantStep = -1; chantFirst = 0; verseKey = -1; first = true; rewind(); onDue.fill (-1); sungFrom.fill (-1); gestureOn = -1; handsWere = (int) want[Hands]; restartKeys = true; stalled = false;
}

void Engine::happen (const Event& e)
{
    const int hands = (int) now[Hands]; const bool all = hands == EveryoneEveryKey; if (e.kind == 3 && e.own > 0) bring (e.own); if (e.kind == 1 || e.kind == 3 || e.kind == 5) crowd.wide = e.wide;
    if (const bool step = e.kind == 3; e.kind == 1 || step || e.kind == 5)
    {
        const double beat = step ? kChantBeats[(size_t) std::clamp ((int) now[ChantRate], 0, 6)] * 60 / clock.bpm : 9; tread.note (time, beat * (step ? std::max (0.4f, now[Gate]) : 1));
        if (time - strikeAt > 0.02) { ++strike; crowd.rush = people::room (time - strikeAt); strikeAt = time; } if (step) crowd.rush = std::min (crowd.rush, people::room (beat));      // chops are tight, however long the rests between them
    }
    if (e.kind == 1)
    {
        int at = -1; for (int i = 0; i < keyCount; ++i) if (keys[(size_t) i].note == e.note) at = i; const bool none = keyCount == 0; if (at < 0) { if (keyCount >= (int) keys.size()) return; at = keyCount++; } keys[(size_t) at] = { e.note, e.vel, ++order, e.press };
        if (e.word == -3) { if (none && want[Ahead] < 0.5f) freshChant = true; else if (chantOn) { if (all) { for (int s = 0; s < kSingers; ++s) if (now[(size_t) singerParam (s, SOn)] > 0.5f) if (const int i = freeThroat(); i >= 0) { auto& t = throat[(size_t) i]; t.chantId = chantId; start (t, s, e.note, partOf (s, scaleMove (e.note, chantMove)), current, e.vel * chantLoud, false); }  together(); } else { freshKey[(size_t) e.note] = true; changed = true; joining = true; } } return; }
        currentSlur = e.slur; if (! e.slur) { current = wordAt (e.word, e.verse); current.way = e.way; wordNow = e.word; } chantMove = 0; chantSize = 0; chantLoud = 1;
        if (all) { for (auto& t : throat) if (t.on && t.held && t.key == e.note) finish (t); for (int s = 0; s < kSingers; ++s) if (now[(size_t) singerParam (s, SOn)] > 0.5f) if (const int i = freeThroat(); i >= 0) { auto s2 = current; if (e.slur) { if (s2.hold) s2 = lastSung; s2.join(); } start (throat[(size_t) i], s, e.note, partOf (s, e.note), s2, e.vel, false); }  together(); }
        else { freshKey[(size_t) e.note] = true; changed = true; }
        if (! current.hold) lastSung = current;
    }
    else if (e.kind == 0)
    {
        for (int i = 0; i < keyCount; ++i) if (keys[(size_t) i].note == e.note && keys[(size_t) i].press == e.press)       // or the key went down again before this was over: then it is that note's now
        {
            for (int k = i; k + 1 < keyCount; ++k) keys[(size_t) k] = keys[(size_t) k + 1]; --keyCount;
            for (auto& t : throat) if (t.on && t.held && t.key == e.note) { t.ends = e.way > 0 ? e.way : 1.f; if (! t.sharedOne) finish (t); }
            if (! all) tidyAt = time + (keyCount == 0 ? want[Ahead] > 0.5f ? kTouching : 0.030 : 0.07); else if (keyCount == 0) chantOn = false; break;      // a moment's patience: the next note may be on its way
        }
    }
    else if (e.kind == 3 || e.kind == 5)       // a step of the chant, or a drum
    {
        if (keyCount == 0) return; current = wordAt (e.word, e.verse); current.way = e.way; wordNow = e.word; currentSlur = joining = false; chantMove = e.move; chantSize = e.size; chantLoud = e.vel; if (e.kind == 3) { chantId = e.note; chantOn = true; } else if (current.hold) return;
        if (all) { for (auto& t : throat) if (t.on && t.held) finish (t); for (int k = 0; k < keyCount; ++k) for (int s = 0; s < kSingers; ++s) if (now[(size_t) singerParam (s, SOn)] > 0.5f) if (const int i = freeThroat(); i >= 0) { auto& t = throat[(size_t) i]; auto w = current; if (w.hold) { w = lastSung; w.join(); } t.chantId = chantId; start (t, s, keys[(size_t) k].note, partOf (s, scaleMove (keys[(size_t) k].note, chantMove)), w, keys[(size_t) k].vel * chantLoud, false); }  together(); }
        else { for (int k = 0; k < keyCount; ++k) freshKey[(size_t) keys[(size_t) k].note] = true; changed = true; } if (! current.hold) lastSung = current;
    }
    else if (e.kind == 4) { for (auto& t : throat) if (t.on && t.held && t.chantId == e.note) { if (t.sharedOne) shared[(size_t) t.singer] = -1; finish (t); } if (e.note == chantId) chantOn = false; }
}

double Engine::scaleMove (double note, int steps) const
{
    if (steps == 0) return note; const int key = (int) now[Key]; const int* sc = kScaleSteps[std::clamp ((int) now[Scale], 0, 6)]; const int n = (int) std::lround (note), rel = ((n - key) % 12 + 12) % 12, base = n - rel; int deg = 0; for (int i = 0; i < 7; ++i) if (sc[i] <= rel) deg = i; const int out = rel - sc[deg]; int d = deg + steps, oct = 0; while (d < 0) { d += 7; --oct; } while (d > 6) { d -= 7; ++oct; } return base + oct * 12 + sc[d] + out + (note - n);
}
double Engine::partOf (int s, double note) const
{
    switch ((int) now[(size_t) singerParam (s, SRole)])
    {
        case OctaveUp: return note + 12; case OctaveDown: return note - 12; case TwoDown: return note - 24; case ThirdUp: return scaleMove (note, 2); case FifthUp: return scaleMove (note, 4); case SixthUp: return scaleMove (note, 5); case ThirdDown: return scaleMove (note, -2); case FourthDown: return scaleMove (note, -3);
        case DroneKey: case DroneFifth: { const double want0 = (int) now[Key] + ((int) now[(size_t) singerParam (s, SRole)] == DroneFifth ? 7 : 0), body = 50 + now[(size_t) singerParam (s, SBody)] * 3.2; return want0 + 12 * std::round ((body - want0) / 12); }
        default: return note;
    }
}

int Engine::freeThroat()
{
    int best = -1; for (int i = 0; i < kThroats; ++i) if (! throat[(size_t) i].on) return i;
    for (int i = 0; i < kThroats; ++i) if (throat[(size_t) i].hurry) { if (throat[(size_t) i].sharedOne && shared[(size_t) throat[(size_t) i].singer] == i) shared[(size_t) throat[(size_t) i].singer] = -1; clearLane (i); return i; }
    for (int i = 0; i < kThroats; ++i) if (throat[(size_t) i].leader >= 0 && (best < 0 || throat[(size_t) i].seat > throat[(size_t) best].seat)) best = i; if (best >= 0) { clearLane (best); return best; }      // somebody in the back row makes room
    // none free: whoever has been let go of the longest, then the oldest
    std::uint32_t oldest = 0xffffffffu; for (int pass = 0; pass < 2 && best < 0; ++pass) for (int i = 0; i < kThroats; ++i) { const auto& t = throat[(size_t) i]; if ((pass == 1 || t.letGo) && t.age < oldest && ! t.sharedOne) { oldest = t.age; best = i; } } if (best >= 0) clearLane (best); return best;
}
// is there a throat for everybody who is about to start? If not, some of the others get a few milliseconds to fall silent first
bool Engine::roomFor (int more)
{
    for (const auto& t : throat) if (! t.on || t.hurry) --more; if (more <= 0) return true;
    const auto worth = [] (const Throat& t) { return (t.leader >= 0 ? (t.fadeTo <= 0 ? 0.0 : 1.0 + 0.1 * (3 - t.seat)) : t.dying ? 2.0 : t.letGo ? 3.0 : t.sharedOne ? 9.0 : 4.0) + 1e-6 * (double) (t.age % 100000u); };
    while (more-- > 0) { Throat* least = nullptr; for (auto& t : throat) if (t.on && ! t.hurry && (least == nullptr || worth (t) < worth (*least))) least = &t; if (least == nullptr) break; auto& t = *least; t.hurry = true; if (t.leader >= 0) t.fadeTo = 0; else { t.letGo = t.dying = t.quick = true; t.held = false; t.envGoal = 0; t.wait = 0; } }
    return false;
}
void Engine::clearLane (int i)
{
    auto& q = quad[(size_t) i / 4]; const int l = i % 4; const auto zero = [l] (F4& v) { v.one (l, 0); };
    for (auto* set : { q.y1, q.y2 }) for (int k = 0; k < kFormants; ++k) zero (set[k]); for (auto* v : { &q.x1, &q.x2, &q.n1, &q.n2, &q.hx1, &q.hx2, &q.hy1[0], &q.hy1[1], &q.hy2[0], &q.hy2[1], &q.hpz1, &q.hpz2, &q.loz1, &q.loz2, &q.ps1, &q.ps2, &q.ox1, &q.ox2, &q.oy1, &q.oy2 }) zero (*v);
}

// a high shelf that may be turned while it sounds
void Engine::turn (Throat& t)
{
    if (t.open == t.openIs) return; t.openIs = t.open; const float a = std::pow (10.f, t.open / 40), g = std::tan (3.14159265f * std::min (0.45f, diction::kOpenAt / (float) sr)) * std::sqrt (a), k = 1.41421356f;
    t.oa1 = 1 / (1 + g * (g + k)); t.oa2 = g * t.oa1; t.oa3 = g * t.oa2; t.om0 = a * a; t.om1 = k * (1 - a) * a; t.om2 = 1 - a * a;
}

// the people behind a mask: they do what the one in front did a moment ago, each with a throat, a pitch and a vibrato of their own
void Engine::gather (int leader, bool late)
{
    const int people = 1 + std::clamp ((int) want[People], 0, 3); std::array<bool, 4> taken {}; int unused = 0; const auto age = throat[(size_t) leader].age; for (const auto& t : throat) { if (! t.on) ++unused; else if (t.leader == leader && t.leadAge == age && t.fadeTo > 0) taken[(size_t) t.seat] = true; }
    for (int seat = 1; seat < people && unused > 12; ++seat)
    {
        if (taken[(size_t) seat]) continue; int f = -1; for (int i = 0; i < kThroats && f < 0; ++i) if (! throat[(size_t) i].on) f = i; if (f < 0) return; --unused; auto& t = throat[(size_t) f]; const auto d = t.dice; clearLane (f); t = Throat {}; t.dice = d; auto& r = t.dice; const auto& front = throat[(size_t) leader];
        t.on = true; t.leader = leader; t.leadAge = age; t.seat = seat; t.singer = front.singer; t.age = age; t.self.who = &kPeople[(size_t) t.singer][(size_t) seat]; const auto& who = *t.self.who; t.self.heard = front.struck; t.self.lag = t.self.lagTo = behind (t, front); t.lag = (int) t.self.lag; t.extra = who.size; t.aside = who.aside; t.back = who.back; t.gain = 0.7071f;
        t.self.aim (r, crowd.tuning, true); t.off = t.self.miss * 0.01f; t.vibAt = 0.3f * r.bell(); t.ph = r.even(); t.fade = late ? 0.f : 1.f;
        t.move.begin (r, habitOf (t), humanAt (now[Loose]), tread.hurry(), touched (front.vel), now[Attack], front.word.onsets > 0 && sonorant (front.word.onset[0]));
    }
}

// the choir as eight people who share the notes
void Engine::arrange()
{
    const bool gesture = changed; changed = false; tidyAt = -1; if ((int) now[Hands] == EveryoneEveryKey) { freshKey.fill (false); joining = false; return; }
    std::array<int, kSingers> who {}; int singers = 0; for (int s = 0; s < kSingers; ++s) if (now[(size_t) singerParam (s, SOn)] > 0.5f) who[(size_t) singers++] = s;
    std::sort (who.begin(), who.begin() + singers, [&] (int a, int b) { const float x = now[(size_t) singerParam (a, SBody)], y = now[(size_t) singerParam (b, SBody)]; return x != y ? x < y : a < b; });
    std::array<Held, 32> k {}; int notes = 0; if ((int) now[Hands] == OneLine) { for (int i = 0; i < keyCount; ++i) if (notes == 0 || keys[(size_t) i].order > k[0].order) { k[0] = keys[(size_t) i]; notes = 1; } } else { for (int i = 0; i < keyCount; ++i) k[(size_t) notes++] = keys[(size_t) i]; std::sort (k.begin(), k.begin() + notes, [] (const Held& a, const Held& b) { return a.note < b.note; }); }
    if (notes == 0 || singers == 0) { for (auto& t : throat) if (t.on && t.held) finish (t); shared.fill (-1); chantOn = false; freshKey.fill (false); joining = false; return; }
    for (int i = 0; i < singers; ++i)
    {
        const int s = who[(size_t) i], at = singers == 1 ? notes - 1 : notes <= singers ? i * notes / singers : (i * (notes - 1) + (singers - 1) / 2) / (singers - 1); const auto& key = k[(size_t) at]; const double pitch = partOf (s, scaleMove (key.note, chantMove)); const float vel = key.vel * chantLoud; int& mine = shared[(size_t) s];
        if (mine >= 0 && (! throat[(size_t) mine].on || ! throat[(size_t) mine].held || throat[(size_t) mine].letGo || throat[(size_t) mine].singer != s)) mine = -1;
        if (mine >= 0)
        {
            auto& t = throat[(size_t) mine]; const bool other = t.key != key.note || std::abs ((t.later.on && t.later.moves ? t.later.pitch : t.turnIn > 0 ? t.turnTo : t.target) - pitch) > 0.01, sings = gesture && ! joining && (freshKey[(size_t) key.note] || other); t.key = key.note; if (sings) t.chantId = chantId;
            if (other || sings) answer (t, other, pitch, sings, vel);
        }
        else if (const int f = freeThroat(); f >= 0)
        {
            auto w = current; if (currentSlur || w.hold) { w = lastSung; w.join(); } auto& t = throat[(size_t) f]; t.chantId = chantId; start (t, s, key.note, pitch, w, vel, false); t.sharedOne = true; mine = f;
        }
    }
    together(); freshKey.fill (false); joining = false;
}

// somebody who is singing already gets another note, another syllable or both. Everybody answers in their own time
void Engine::answer (Throat& t, bool moves, double pitch, bool sings, float vel)
{
    land (t); auto& l = t.later; l.on = true; l.moves = moves; l.pitch = pitch; l.sings = sings; l.speaks = sings && ! currentSlur; l.vel = vel; l.size = (float) chantSize; l.word = current; l.in = 0;
    if (t.wait > 0) { land (t); t.self.late = std::min (t.wait, t.self.late); t.wait -= t.self.late; t.self.fresh = true; return; } if (t.sung < 0.03f && t.now == 0) { land (t); return; }      // hasn't really begun yet
    t.self.late = crowd.wide > 0 ? t.self.startsAround (t.dice, crowd.wide) : t.self.starts (t.dice, crowd.timing * crowd.rush * eager (vel), l.speaks ? people::grip (current) : 1.f); t.self.fresh = true;
}
void Engine::turn (Throat& t, double pitch, bool begun)
{
    const float human = humanAt (now[Loose]); t.turnIn = 0; if (! begun) { t.at = pitch; t.speed = 0; } else { t.move.change (t.dice, habitOf (t), human, tread.hurry(), (float) (pitch - t.target), now[Glide]); t.scooping = false; }
    t.move.fresh (t.dice, line[(size_t) t.singer], time, begun); t.move.lean (line[(size_t) t.singer], pitch, time, human, keyCount == 1 || (int) now[Hands] == OneLine); t.move.single = t.word.english && ! crowd.company && (keyCount == 1 || (int) now[Hands] == OneLine); t.target = pitch; t.vibAge = ! begun || t.vibAge <= now[VibDelay] ? 0.f : now[VibDelay] + diction::kVibKept * std::min (0.55f, t.vibAge - now[VibDelay]);
}
void Engine::land (Throat& t)
{
    auto& l = t.later; if (! l.on) return; l.on = false; if (t.letGo) return; if (t.newsIn > 0) { if (l.sings && l.speaks && ! l.word.hold) t.newsIn = 0; else if (l.moves) t.struckWas = 0; } if (t.turnIn > 0) turn (t, t.turnTo, true);
    const bool speaks = l.sings && l.speaks && ! l.word.hold, waits = l.moves && speaks && l.word.way > 0 && t.wait <= 0;      // they know when the vowel comes: the end of the old word stays on the old note
    if (l.moves && ! waits) turn (t, l.pitch, t.sung >= 0.03f || t.now > 0); t.self.aim (t.dice, crowd.tuning, crowd.company);
    if (l.sings) { t.vel = l.vel; t.stepSize = l.size; if (speaks) { if (t.wait > 0) t.starting = true; say (t, l.word, t.wait > 0); } }
    if (waits) { t.turnTo = l.pitch; t.turnIn = (float) lasts (t.seg, t.segs) - diction::kTurn; if (t.turnIn <= 0) turn (t, l.pitch, true); }
}
// the very first one comes at once, the first on every other note hardly later, the others after that. Late is only ever late against each other
void Engine::together()
{
    if (crowd.wide > 0) { for (auto& t : throat) if (t.on && t.self.fresh) { t.self.fresh = false; const float x = t.self.late = people::within (t.self.late, people::kWideLatest); if (t.later.on) t.later.in = x; else t.wait += x; } return; }
    std::array<float, 128> soonest; soonest.fill (1e9f); float all = 1e9f; const float prompt = people::promptly (now[Loose]) * crowd.rush; const auto note = [] (const Throat& t) { return (size_t) std::clamp ((int) std::lround (t.later.on && t.later.moves ? t.later.pitch : t.turnIn > 0 ? t.turnTo : t.target), 0, 127); };
    for (const auto& t : throat) if (t.on && t.self.fresh) { auto& f = soonest[note (t)]; f = std::min (f, t.self.late); all = std::min (all, f); }
    for (auto& t : throat) if (t.on && t.self.fresh) { t.self.fresh = false; const float x = t.self.late = people::within (t.self.late - soonest[note (t)] + std::min (soonest[note (t)] - all, prompt), t.self.latest); if (t.later.on) t.later.in = x; else t.wait += x; }
}
// how far the ones behind a mask are behind the one in front, in blocks
float Engine::behind (Throat& t, const Throat& front)
{
    if (crowd.wide > 0) return std::clamp (std::min (0.003f + people::kWideBehind * crowd.wide * std::abs (people::kWideHabit * t.self.who->late + std::sqrt (1 - people::kWideHabit * people::kWideHabit) * t.dice.bell()), people::kWideLatest + 0.01f - front.self.late) / dt, 0.003f / dt, kTape - 2.f);
    const float x = 0.003f + 0.0025f * (float) t.seat + std::abs (t.self.startsLate (t.dice, crowd.timing * crowd.rush, people::grip (front.word))); return std::clamp (std::min (x, t.self.latest + 0.01f - front.self.late) / dt, 0.003f / dt, kTape - 2.f);
}

void Engine::start (Throat& t, int s, int key, double pitch, const Syllable& w, float vel, bool)
{
    const int id = t.chantId; const auto d = t.dice; clearLane ((int) (&t - throat.data())); t = Throat {}; t.dice = d; t.chantId = id; auto& r = t.dice; const float loose = now[Loose];
    t.on = t.held = true; t.singer = s; t.key = key; t.age = ++order; t.target = pitch; t.vel = vel; t.stepSize = (float) chantSize;
    t.self.who = &kPeople[(size_t) s][0]; t.wait = now[(size_t) singerParam (s, SLate)]; t.self.late = crowd.wide > 0 ? t.self.startsAround (r, crowd.wide) : t.self.starts (r, crowd.timing * crowd.rush * eager (vel), people::grip (w)); t.self.fresh = true;
    // they slide in from below after a breath, now and then, and hardly ever in the middle of a line
    auto& mine = line[(size_t) s]; if (time - soonAt[(size_t) s] >= kTogether) { soonAt[(size_t) s] = time; soonIs[(size_t) s] = time - mine.until < diction::kSoon; } soon = want[Ahead] < 0.5f && soonIs[(size_t) s]; const auto& habit = habitOf (t); const float human = humanAt (loose), k = std::min (1.f, human), eager = now[Scoop] * now[Scoop], often = 1 + (std::min (1.f, (time - mine.until > 0.15 ? 0.40f : 0.12f) * std::pow (habit.scoop, k) + 0.6f * eager) - 1) * k;
    const float low = now[Scoop] * (r.even() < often ? 1.1f / (0.40f + 0.60f * eager) * std::exp (0.35f * k * r.bell()) : 0.25f * r.even()) + loose * 0.12f * r.even(); t.at = pitch - std::min (low, 2.4f); t.scooping = true; t.slide = 0.10f * std::exp (0.35f * k * r.bell());
    t.self.aim (r, crowd.tuning, crowd.company); t.off = t.self.miss * 0.01f; t.vibAt = 0.3f * r.bell(); t.ph = r.even();
    t.move.begin (r, habit, human, tread.hurry(), touched (vel), now[Attack], w.onsets > 0 && sonorant (w.onset[0])); t.move.fresh (r, mine, time, false); if (keyCount == 1 || (int) now[Hands] != EveryoneEveryKey) t.move.lean (mine, pitch, time, human, keyCount == 1 || (int) now[Hands] == OneLine); t.move.single = w.english && ! crowd.company && (keyCount == 1 || (int) now[Hands] == OneLine); mine.until = 1e9;
    const float attack = now[Attack]; t.env = attack < 0.25f ? 0.9f * std::exp (-attack / 0.09f) : 0; say (t, w, true); soon = false; gather ((int) (&t - throat.data()), false);
}

void Engine::say (Throat& t, const Syllable& w, bool silent)
{
    if (w.hold && ! silent) return; t.struckWas = silent ? 0 : t.struck; t.struck = strike; const auto before = t.word; const bool on = ! silent && ! t.letGo && before.vowel >= 0; int n = plan (t.seg, w, on ? &before : nullptr, t.sung > 0.05f, t.sung);
    t.newsIn = w.way > 0 ? std::max (0.f, (float) lasts (t.seg, n) - diction::kTurn) : 0.f;      // everybody on the same syllable at the same moment, those who stay on their note too
    if (w.vowel >= 0) t.seg[n++] = { w.vowel, Steady, 1e9f }; else { t.letGo = t.ending = true; line[(size_t) t.singer].until = time + lasts (t.seg, n); }       // nothing to hold: it is over when it is said
    t.move.word = std::min (1.f, humanAt (now[Loose])) * (diction::weight (w) + diction::kLuck * t.dice.bell()); t.ends = 1;
    t.linked = ! silent && before.vowel >= 0; if (! t.ending) { t.from = before.vowel; t.fromHeld = t.sung; t.fromEnglish = before.english; } t.word = w; t.segs = n; t.now = 0; t.sung = 0; t.ending = t.ending && w.vowel < 0; if (n == 0) { t.dying = true; return; } enter (t);
}
void Engine::finish (Throat& t)
{
    if (! t.on || t.letGo) return; land (t); t.self.linger = crowd.company ? 0.6f * std::abs (t.self.startsLate (t.dice, crowd.timing * people::room (t.sung), people::gripAfter (t.word))) : 0.f;
    t.letGo = true; t.held = false; t.tucked = false; t.endedAt = line[(size_t) t.singer].until = time;      // it still says what it was saying, however short the note was
}
void Engine::enter (Throat& t) { const auto& s = t.seg[t.now]; t.opened = false; t.left = s.stage == Steady && phone (s.phone).manner == Vowel && s.seconds > 1e6f ? 1e9f : s.seconds * (0.88f + 0.75f * now[Slur]); aim (t, s); t.starting = false; }

// where the resonances are going now, and how fast
void Engine::shape (Throat& t, int at)
{
    const auto& s = t.seg[at]; const auto& p = phone (s.phone); float* g = t.goal; float* k = t.tau; const float lazy = (0.85f + 2.1f * now[Slur]) * t.self.pace (now[Loose]); const bool there = t.follows > 0.5f; const auto rest = [&] { if (! there && ! t.starting) for (int i = 0; i < 5; ++i) t.rest[i] = (i == 0 ? diction::kRestJaw : diction::kRest) * (t.pose[Fm1 + i] - t.vowel[i]); }; const auto speed = [&] (float to90) { for (int i = Fm1; i <= Fm5; ++i) k[i] = to90 / diction::kTo90 * lazy; };
    // the mouth lets go of a consonant: it is already moving when we hear it, so only the last of the steps is left
    const auto leave = [&] (int c, int to) { t.follows = 1; float f[5]; if (to != NoPhone) { t.follows = 0; diction::place (to, t.vowel, f, s.last); } for (int i = 0; i < 5; ++i) { if (to != NoPhone) g[Fm1 + i] = f[i]; for (float& m : t.mid[i]) m = to != NoPhone ? f[i] : t.vowel[i]; k[Fm1 + i] = diction::made (c).go * (i == 0 ? diction::kJaw : 1.f) * lazy; } };
    const auto lets = [&] (int c) { const auto m = phone (c).manner; return m == Stop || m == Affricate || m == Nasal || m == Hiss; };
    if (p.manner == Vowel)
    {
        const int before = at > 0 ? (int) t.seg[at - 1].phone : (int) NoPhone; t.follows = 1; if (before != NoPhone && phone (before).manner != Vowel && lets (before) && p.glide != before) leave (before, NoPhone); else speed (p.move * 0.001f); rest(); return;
    }
    if (p.manner == Breathing) { t.follows = 1; speed (p.move * 0.001f); return; }
    if ((s.stage == Burst || s.stage == Puff) && p.manner != Affricate) { int next = at; while (next + 1 < t.segs && t.seg[next].phone == s.phone) ++next; const int n = t.seg[next].phone; leave (s.phone, phone (n).manner == Gliding ? n : (int) NoPhone); if (t.follows > 0.5f) rest(); return; }
    t.follows = 0; diction::place (s.phone, t.vowel, g, s.last || (s.coda && s.phone == R)); speed (p.move * 0.001f);
    if (s.stage == Lean) { const bool shutsUp = lets (s.phone); for (int i = Fm1; i <= Fm5; ++i) { if (shutsUp) g[i] += (g[i] - t.pose[i]) * diction::kPast; k[i] = s.seconds / diction::kInto * lazy; } }        // a little past the place, so that it is there when the lips meet
    else if (s.stage == Shut) speed (0.027f);
}
// how long before the end of a sound the resonances already leave for the next one
float Engine::early (const Throat& t) const
{
    const auto &a = t.seg[t.now], &b = t.seg[t.now + 1]; if (a.stage != Steady || a.seconds > 1e6f) return 0; const auto m = phone (a.phone).manner; if (m == Vowel) return 0;
    return m == Gliding ? diction::kGlideEarly : m == Breathing ? 0.030f : phone (b.phone).manner == Gliding || b.stage != Steady ? 0.020f : 0.f;
}

// where the mouth is going now, and how fast each part of it gets there
void Engine::aim (Throat& t, const Seg& s)
{
    const auto& p = phone (s.phone); const auto& made = diction::made (s.phone); float* g = t.goal; float* k = t.tau; const bool vowel = p.manner == Vowel, held = p.manner != Vowel && s.seconds > 1e6f, voiced = p.voice > 0.01f; const float lazy = (0.85f + 2.1f * now[Slur]) * t.self.pace (now[Loose]);
    for (int i = B1; i <= B3; ++i) k[i] = p.move * 0.001f / 3.9f * lazy; for (int i = NoseP; i < kPose; ++i) k[i] = 0.007f;
    const auto hiss = [&] (const Hiss3& h) { float f1 = h.f1, w1 = h.w1; if (s.phone == K || s.phone == G) diction::velar (t.vowel, f1, w1); float up = 1; if (s.phone == S || s.phone == Z) { const float b = now[(size_t) singerParam (t.singer, SBody)] + now[Size] + t.extra; up = quickExp2 ((std::clamp (b * diction::kHissSize, std::min (b, -3.f), std::max (b, 5.f)) - b) / 12); } const float v[8] = { f1 * up, w1 * up, h.g1, h.f2 * up, h.w2 * up, h.g2, h.f3 * up, h.g3 }; const bool jump = t.pose[HissP] < 0.03f; for (int i = 0; i < 8; ++i) { g[Hf1 + i] = v[i]; k[Hf1 + i] = 0.009f; if (jump) t.pose[Hf1 + i] = v[i]; } };
    if (! t.early || t.starting) shape (t, t.now); t.early = false; for (int i = 0; i < 3; ++i) g[B1 + i] = p.b[i];
    g[NoseP] = p.nose; g[MuffleP] = 0; g[VoiceP] = p.voice; g[BreathP] = p.breath; g[HissP] = p.hiss; if (p.manner == Breathing && t.linked && t.now == 0) g[VoiceP] = diction::kThrough; if (const bool on = t.linked && ! s.last && voiced && ! vowel; on && (p.manner == Nasal || (p.manner == Gliding && s.phone != W) || s.phone == V)) g[VoiceP] = std::pow (p.voice, (float) diction::kOn); else if (s.last && p.manner == Nasal && t.word.english && s.stage == Steady) { g[VoiceP] = p.voice * diction::kHum; k[VoiceP] = diction::kHumIn; }
    if (const bool far = s.seconds > 0.05f; s.stage == Lean) { g[VoiceP] = 0.92f; g[BreathP] = g[HissP] = 0; if (far && p.manner != Nasal && p.manner != Gliding) { g[VoiceP] = voiced ? 0.8f : (float) diction::kFades; k[VoiceP] = 0.4f * s.seconds; if (p.manner == Hiss) { hiss (p.against); g[HissP] = p.hiss * diction::kSeeps; k[HissP] = k[BreathP] = 0.5f * s.seconds; if (! voiced) g[BreathP] = diction::kStillAir * 0.5f; } } g[NoseP] = p.nose * diction::kNoseFirst; k[NoseP] = 0.012f; }
    else if (s.stage == Shut) { g[VoiceP] = voiced ? t.linked && ! s.last && s.phone == D ? diction::kBarOn : diction::kBar : 0; g[MuffleP] = voiced ? 1.f : 0; g[BreathP] = g[HissP] = 0; g[NoseP] = 0; k[VoiceP] = 0.006f; k[HissP] = k[BreathP] = 0.004f; }
    else if (s.stage == Burst)
    {
        hiss (diction::bang (s.phone)); t.pose[HissP] = diction::bangLevel (s.phone); g[HissP] = p.manner == Affricate ? t.pose[HissP] * 0.5f : 0; k[HissP] = made.fade; g[VoiceP] = voiced ? diction::kBar : 0; g[MuffleP] = voiced ? 0.5f : 0; if (! voiced) g[BreathP] = 0.3f;
    }
    else if (s.stage == Puff) { if (made.after > 0) hiss (p.against); g[VoiceP] = 0; if (made.after > 0) t.pose[HissP] = std::max (t.pose[HissP], p.hiss * made.after); g[HissP] = 0; k[HissP] = s.seconds * 0.6f; k[BreathP] = 0.005f; }
    else if (p.hiss > 0.01f && ! vowel) { hiss (p.against); k[HissP] = p.manner == Affricate ? diction::kRushes : voiced ? 0.012f : diction::kHissRise; k[VoiceP] = 0.010f; }
    else { g[HissP] = 0; if (vowel) { k[VoiceP] = 0.0055f; k[NoseP] = diction::kNoseAfter; if (t.pose[HissP] > 0.02f) k[HissP] = 0.010f; k[BreathP] = diction::kAirGoes; } }
    if (s.last && (s.stage == Burst || s.stage == Puff)) { t.pose[HissP] *= diction::kLastSoft; g[BreathP] *= diction::kLastBreath; g[HissP] *= diction::kLastSoft; }
    // the first sound after a breath is what a word hangs on: nothing before it tells where it begins
    if (! s.last && ! voiced && (s.stage == Burst || s.stage == Puff)) { const auto* bang = &s - (s.stage == Puff ? 1 : 0); if (bang - t.seg > 1 && bang[-1].stage == Shut && bang[-2].phone == S) { t.pose[HissP] *= s.stage == Burst ? (float) diction::kFirmS : 1.f; g[HissP] *= diction::kFirmS; } }
    if (! s.last && ! voiced && (s.stage == Burst || s.stage == Puff)) { const bool first = ! t.linked && t.move.first; const float firm = s.phone == T ? diction::kFirmT : s.phone == P ? diction::kFirmP : s.phone == K ? diction::kFirm : 1.f, more = first ? std::max (firm, (float) (s.phone == P ? diction::kFirstP : diction::kFirst)) : firm; t.pose[HissP] *= s.stage == Burst ? more : 1.f; g[HissP] *= more; g[BreathP] *= more; }
    // a t swells and hisses, it does not knock
    t.rise = 0;
    if (s.phone == T && ! s.last && (s.stage == Burst || s.stage == Puff))
    {
        const auto* bang = &s - (s.stage == Puff ? 1 : 0); const bool afterS = bang - t.seg > 1 && bang[-1].stage == Shut && bang[-2].phone == S; const auto* then = &s; while (then + 1 < t.seg + t.segs && then->phone == T) ++then; const bool beforeS = then->phone == S; const auto n = [&] (float s_, float t_, float e_) { return afterS ? s_ : beforeS ? e_ : t_; }; const auto many = [&] (float k_) { return afterS || beforeS ? 1.f : 1 + (k_ - 1) * crowd.crowded; };
        t.rise = n (diction::kSoftS, diction::kSoftT, diction::kSoftE); g[BreathP] *= n (diction::kDarkS, diction::kDarkT, diction::kDarkE) * many (diction::kManyT); k[HissP] *= s.stage == Puff ? n (diction::kPuffS, diction::kPuffT, diction::kPuffE) * many (diction::kManyPuffT) : n (diction::kLongS, diction::kLongT, diction::kLongE);
        auto h = s.stage == Burst ? diction::bang (T) : p.against; h.g1 *= n (diction::kThudS, diction::kThudT, diction::kThudE); h.f2 *= n (diction::kUpS, diction::kUpT, diction::kUpE); h.g3 *= n (diction::kTopS, diction::kTopT, diction::kTopE);
        const float was = t.pose[HissP]; if (s.stage == Burst) t.pose[HissP] = 0; hiss (h); t.pose[HissP] = was * (s.stage == Burst ? n (diction::kLoudS, diction::kLoudT, diction::kLoudE) * many (diction::kManyLoudT) : 1.f);
    }
    if ((s.phone == K || s.phone == P) && ! s.last && (s.stage == Burst || s.stage == Puff))
    {
        const bool isK = s.phone == K, bang = s.stage == Burst; t.rise = isK ? diction::kSoftK : diction::kSoftP; g[BreathP] *= isK ? diction::kDarkK : diction::kDarkP;
        t.pose[HissP] *= bang ? (isK ? t.move.single ? diction::kLoudKOne : diction::kLoudK : t.move.single ? diction::kLoudPOne : diction::kLoudP) : isK ? diction::kAfterK : 1.f; k[HissP] *= bang ? (isK ? diction::kLongK : diction::kLongP) : isK ? diction::kPuffK : 1.f; if (isK) { g[Hf1 + 5] *= diction::kTopK; if (bang) t.pose[Hf1 + 5] = g[Hf1 + 5]; }
    }
    if (&s > t.seg && (&s)[-1].phone == K && (&s)[-1].stage != Shut && (vowel || p.manner == Gliding)) k[VoiceP] = std::max (k[VoiceP], (float) diction::kBackK);
    if (&s > t.seg && (&s)[-1].phone == T && (&s)[-1].stage != Shut && (vowel || p.manner == Gliding)) k[VoiceP] = std::max (k[VoiceP], (float) diction::kBackT);
    // nobody's bang has to be heard above everybody else's
    if (const float soft = s.soft * (s.stage == Burst || s.stage == Puff ? crowd.light : 1.f); (soft < 1 || (soft > 1 && diction::kInsideOn > 0.5f)) && ! vowel) { const float own = s.stage == Burst || s.stage == Puff ? soft : std::sqrt (soft); g[HissP] *= own; g[BreathP] *= own; if (s.stage == Burst || s.stage == Puff) t.pose[HissP] *= own; }
    if (held) { g[VoiceP] = std::max (g[VoiceP], voiced ? 0.9f : 0.f); }       // "mm": a consonant that carries the note
    if (t.starting) { for (int i = 0; i < 5; ++i) { t.pose[Fm1 + i] = t.follows > 0.5f ? t.vowel[i] : g[Fm1 + i]; for (float& m : t.mid[i]) m = t.pose[Fm1 + i]; } for (int i = B1; i <= NoseP; ++i) t.pose[i] = g[i]; if (vowel) t.pose[VoiceP] = 0.3f; }
}

// ------------------------------------------------------------------ the chant
void Engine::chant()
{
    const bool on = now[Chant] > 0.5f; if (! on) { if (wasChanting) { for (auto& t : throat) if (t.on && t.held) finish (t); shared.fill (-1); chantOn = false; keyCount = 0; for (int i = 0; i < eventCount;) if (events[(size_t) i].kind >= 3 || (events[(size_t) i].kind == 1 && events[(size_t) i].word == -3)) { for (int k = i; k + 1 < eventCount; ++k) events[(size_t) k] = events[(size_t) k + 1]; --eventCount; } else ++i; } wasChanting = false; stepNow = -1; return; }
    if (! wasChanting) { wasChanting = true; chantStep = -1; for (auto& t : throat) if (t.on && t.held) finish (t); shared.fill (-1); if (keyCount > 0) freshChant = true; }
    const auto& lane = book[(size_t) verse].lane; const int len = std::clamp (lane.length, 1, kSteps); const double per = kChantBeats[(size_t) std::clamp ((int) now[ChantRate], 0, 6)], perBeat = 60 / clock.bpm;
    if (want[Ahead] > 0.5f ? keysPlanned == 0 && ! rings() : keyCount == 0) { stepNow = -1; freshChant = false; chantStep = -1; return; }
    if (freshChant && ! clock.running) { chantBeat = 0; chantStep = -1; } if (clock.running != wasRunning) chantStep = -1; wasRunning = clock.running;
    const double beat = clock.running ? clock.beat : chantBeat; chantBeat = (clock.running ? clock.beat : chantBeat) + dt / perBeat; const double pos = beat / per + 1e-6; long long i = (long long) std::floor (pos); const double late = now[Swing] * 0.5, in = pos - (double) i; if ((i & 1) && in < late) --i;
    const double from = pos - ((double) i + ((i & 1) ? late : 0)); const bool begins = freshChant; if (begins) { if ((int) now[Restart] == 1) chantFirst = 0; freshChant = false; if (from > 0.6 && clock.running) { chantStep = i; return; } } if (i == chantStep) return; chantStep = i;
    const int at = (int) (((i % len) + len) % len); stepNow = at; const auto& st = lane.step[(size_t) at]; if (st.kind != Sing) { if (st.kind == Rest) { Event e; e.kind = 4; e.note = chantId; e.at = time + (want[Ahead] > 0.5f ? kAhead : 0); queue (e); } return; }
    int word = 0; const int count = std::max (1, wordsHere()); if ((int) now[Restart] == 0) { for (int k = 0; k < at; ++k) word += lane.step[(size_t) k].kind == Sing; } else word = (int) chantFirst; chantFirst = (word + 1) % count; word %= count;
    int holds = 0; while (holds + 1 < len && lane.step[(size_t) ((at + holds + 1) % len)].kind == Hold) ++holds; const bool endless = holds + 1 >= len; const double ahead = want[Ahead] > 0.5f ? kAhead : 0; const auto& w = wordAt (word); const int times = std::max (1, (int) st.times); const double stepSec = per * perBeat; const auto& after = lane.step[(size_t) ((at + holds + 1) % len)];
    for (int k = 0; k < times; ++k)
    {
        const double start = time + k * stepSec / times, part = stepSec / times, lead = ahead > 0 ? std::min (ahead, timeBefore (w, nullptr)) : 0; Event e; e.kind = 3; e.word = word; e.move = st.move; e.size = st.size; e.vel = st.loud * 1.25f; e.note = ++chantSerial; e.at = start + ahead - lead; if (ahead > 0) e.own = start + ahead; queue (e);
        const double gate = now[Gate], length = k + 1 < times ? part * gate : part * gate + holds * stepSec; if (endless || (gate > 0.985 && (k + 1 < times || after.kind == Sing))) continue; Event off; off.kind = 4; off.note = chantSerial; off.at = std::max (e.at + 0.02, start + ahead + length - (ahead > 0 ? std::min (ahead, timeAfter (w)) : 0)); queue (off);
    }
}

// ------------------------------------------------------------------ the movers
void Engine::movers()
{
    const float bpmRate = (float) (clock.bpm / 60); const double here = clock.beat - (want[Ahead] > 0.5f ? kAhead * bpmRate : 0); for (int m = 0; m < kMovers; ++m)
    {
        auto& v = mover[(size_t) m]; const double per = kMoverBeats[(size_t) std::clamp ((int) want[(size_t) moverParam (m, MRate)], 0, 10)]; if (clock.running) v.at = here / per; else v.at += dt * bpmRate / per; const long long r = (long long) std::floor (v.at); const float x = (float) (v.at - (double) r); if (r != v.round) { v.round = r; v.from = v.to; Dice d; d.s = ((std::uint32_t) r * 2654435761u) ^ (0x5bd1e995u * (std::uint32_t) (m + 1)); if (d.s == 0) d.s = 1; d.next(); d.next(); v.to = d.both(); }
        float y = 0; switch ((int) want[(size_t) moverParam (m, MShape)]) { case Sine: y = quickSin (x); break; case Triangle: y = x < 0.25f ? 4 * x : x < 0.75f ? 2 - 4 * x : 4 * x - 4; break; case RampUp: y = 2 * x - 1; break; case RampDown: y = 1 - 2 * x; break; case SquareWave: y = x < 0.5f ? 1.f : -1.f; break; case Jumps: y = v.to; break; default: y = v.from + (v.to - v.from) * (0.5f - 0.5f * quickCos (x * 0.5f)); } v.value += (y - v.value) * std::min (1.f, dt / 0.006f);
    }
}

// ------------------------------------------------------------------ every 32 samples: where everything is going
void Engine::tellOthers (int at)
{
    const int mode = (int) want[MidiOut]; if (mode == NoNotes && sentCount == 0) return; for (auto& s : singing) s.fill (0);
    if (mode != NoNotes) for (const auto& t : throat) if (t.on && t.held && ! t.letGo && t.leader < 0 && t.wait <= 0 && (t.newsIn <= 0 || t.struckWas != 0)) if (const int n = (int) std::lround (t.target); n >= 0 && n < 128) { const auto c = (size_t) (mode == ChannelEach ? t.singer : 0); auto& s = singing[c][(size_t) n]; auto& v = singingVel[c][(size_t) n]; if (s == 0) v = 0; s = std::max (s, (t.newsIn > 0 ? t.struckWas : t.struck) + 1); v = std::max (v, t.vel); }
    const auto tell = [&] (size_t c, size_t n, float v) { if (toldCount >= (int) told.size()) return false; told[(size_t) toldCount++] = { at, (int) c, (int) n, v }; return true; };      // no room: it waits for the next round
    for (size_t c = 0; c < kSingers; ++c) for (size_t n = 0; n < 128; ++n) if (auto& s = sent[c][n]; s != 0 && singing[c][n] != s && (singing[c][n] == 0 || singing[c][n] > s)) if (tell (c, n, 0)) { s = 0; --sentCount; }
    for (size_t c = 0; c < kSingers; ++c) for (size_t n = 0; n < 128; ++n) if (singing[c][n] != 0 && sent[c][n] == 0) if (tell (c, n, std::clamp (singingVel[c][n], 0.01f, 1.f))) { sent[c][n] = singing[c][n]; ++sentCount; }
}
void Engine::control()
{
    for (int i = 0; i < hitCount;) if (const auto h = hit[(size_t) i]; h.at <= time + 0.5 * dt) { hitVel = h.vel; ++hits[(size_t) h.kind]; if (h.kind == 0) { duckTo = 0.4f + 0.6f * h.vel; duckHold = 0.045f; } for (int k = i; k + 1 < hitCount; ++k) hit[(size_t) k] = hit[(size_t) k + 1]; --hitCount; } else ++i;
    // ---- the knobs, smoothed, with the movers and the wheel on top
    for (; steerCount > 0 && (want[Ahead] < 0.5f || steers[(size_t) steerAt].at <= time + 0.5 * dt); --steerCount, steerAt = (steerAt + 1) % (int) steers.size()) steerNow (steers[(size_t) steerAt].which, steers[(size_t) steerAt].to);
    movers(); Values aimAt = want; const auto& d = defs(); for (int m = 0; m < kMovers; ++m) { const int t = kTargets[(size_t) std::clamp ((int) want[(size_t) moverParam (m, MTarget)], 0, kTargetCount - 1)]; const float amount = want[(size_t) moverParam (m, MAmount)]; if (t < 0 || amount == 0) continue; const auto& q = d[(size_t) t]; aimAt[(size_t) t] = fromTurn (q, toTurn (q, aimAt[(size_t) t]) + mover[(size_t) m].value * amount * 0.5f); }
    wheelNow += (wheelTo - wheelNow) * std::min (1.f, dt / 0.02f); pressNow += (pressTo - pressNow) * std::min (1.f, dt / 0.03f); bendNow += (bendTo - bendNow) * std::min (1.f, dt / 0.006f);
    aimAt[Effort] = aimAt[Effort] + (1 - aimAt[Effort]) * wheelNow * 0.95f; aimAt[Effort] = std::min (1.f, aimAt[Effort] + pressNow * 0.15f); const float k = first ? 1.f : std::min (1.f, dt / 0.012f); for (size_t i = 0; i < kParams; ++i) if (d[i].show == Choice || d[i].show == Switch || d[i].show == Whole) now[i] = aimAt[i]; else now[i] += (aimAt[i] - now[i]) * (i == Size ? std::min (k, dt / 0.04f) : k); first = false;
    if (const int v = std::clamp ((int) want[VerseP], 0, kVerses - 1); v != verseWas) { verseWas = v; verseKey = -1; } const int v = verseKey >= 0 ? verseKey : verseWas; if (v != verse) { verse = v; nextWord = 0; chantFirst = 0; chantStep = -1; } verseNow = verse;
    // ---- what they hear of each other: how far off everybody on the same note is, and where the whole choir is heading
    listenAt = (listenAt + 1) & 3; if (listenAt == 0 || restartKeys) { int on = 0; for (int s = 0; s < kSingers; ++s) on += now[(size_t) singerParam (s, SOn)] > 0.5f; crowd.begin (crowdDice, 4 * dt, now[Loose], on * (1 + (int) want[People]) > 1); crowd.light = 1 - (1 - diction::kCrowdSoft) * std::clamp ((float) (on * (1 + (int) want[People]) - 1) / 7.f, 0.f, 1.f); crowd.crowded = std::clamp ((float) (on * (1 + (int) want[People]) - 1) / 7.f, 0.f, 1.f); for (const auto& t : throat) if (t.on) crowd.hear (t.target, t.self.miss); }
    const int handsAre = (int) want[Hands]; if (const int h = handsAre; h != handsWere && ! restartKeys) { handsWere = h; for (auto& t : throat) if (t.on && t.held) finish (t); shared.fill (-1); }      // everybody finds a new place
    if (restartKeys) { restartKeys = false; handsWere = handsAre; keyCount = 0; bool any = false; const int many = std::exchange (againCount, 0);
        for (int i = 0; i < many; ++i) { const auto h = again[(size_t) i]; const auto n = (size_t) h.note; if (pressOf[n] != h.press || ! (down[n] || sustained[n])) continue; if (now[Chant] > 0.5f) { keys[(size_t) keyCount] = h; keys[(size_t) keyCount++].order = ++order; continue; } if (! down[n]) continue; Event e; e.kind = 1; e.note = h.note; e.vel = h.vel; e.press = h.press; e.at = time + 0.005; e.word = any ? lastWord : pickWord (false); any = true; onDue[n] = e.at; queue (e); } }      // the old ones are gone first: the first of the new comes at once now
    // ---- what has been waiting for its moment
    if (stalled) stalled = time < stallTo;
    else if (eventCount > 0 && events[0].at <= time + 0.5 * dt)
    {
        const bool all = (int) now[Hands] == EveryoneEveryKey; int singers = 0, more = 0; for (int s = 0; s < kSingers; ++s) if (now[(size_t) singerParam (s, SOn)] > 0.5f && (all || shared[(size_t) s] < 0)) ++singers;
        for (int i = 0; i < eventCount && events[(size_t) i].at <= time + 0.5 * dt; ++i) if (const auto& e = events[(size_t) i]; e.kind == 3 || e.kind == 5 || (e.kind == 1 && (e.word != -3 || chantOn))) more = all ? more + singers * (e.kind != 1 ? keyCount + (e.kind == 3 && e.own > 0 ? coming (e.own) : 0) : 1) : singers;
        if (more > 0 && ! roomFor (std::min (more, (int) kThroats))) { stalled = true; stallTo = time + 0.008; }
    }
    // keys that go up make room before the ones that go down at the same moment
    if (! stalled) for (int i = 0; i < eventCount && events[(size_t) i].at <= time + 0.5 * dt; ++i) if (events[(size_t) i].kind == 0) { bool mine = true; for (int j = 0; j < i; ++j) mine = mine && ! (events[(size_t) j].kind == 1 && events[(size_t) j].note == events[(size_t) i].note); if (! mine) continue; const auto e = events[(size_t) i]; for (int j = i; j + 1 < eventCount; ++j) events[(size_t) j] = events[(size_t) j + 1]; --eventCount; --i; happen (e); }
    while (! stalled && eventCount > 0 && events[0].at <= time + 0.5 * dt) { const auto e = events[0]; for (int i = 0; i + 1 < eventCount; ++i) events[(size_t) i] = events[(size_t) i + 1]; --eventCount; if (changed && (e.kind == 0 || e.kind >= 3 || (e.kind == 1 && e.slur != currentSlur))) arrange(); happen (e); }
    if (changed || (tidyAt >= 0 && time >= tidyAt)) arrange(); chant(); while (! stalled && eventCount > 0 && events[0].at <= time + 0.5 * dt && events[0].kind >= 3) { const auto e = events[0]; for (int i = 0; i + 1 < eventCount; ++i) events[(size_t) i] = events[(size_t) i + 1]; --eventCount; happen (e); } if (changed) arrange();

    std::array<std::uint32_t, kSingers> newest {}; int sounding = 0; float led[5]; MouthMap::at (now[MouthX], now[MouthY], led); const float lead = now[Lead], wide = now[Wide], slurMove = 0.012f + 0.03f * now[Slur];
    ledNow[0] += (led[0] - ledNow[0]) * std::min (1.f, dt / slurMove); for (int i = 1; i < 5; ++i) ledNow[i] += (led[i] - ledNow[i]) * std::min (1.f, dt / slurMove);
    for (auto& q : quad) if (q.moving) { q.moving = false; for (int j = 5; j < kFormants; ++j) q.da[j] = q.db[j] = q.dc[j] = F4 (0.f); }
    tapeAt = (tapeAt + 1) & (kTape - 1); const int people = 1 + std::clamp ((int) want[People], 0, 3); float alone = 0; for (int s = 0; s < kSingers; ++s) alone += now[(size_t) singerParam (s, SOn)] > 0.5f; alone = 1 / std::sqrt (std::max (1.f, alone * (float) people));
    if (people != peopleWere) { peopleWere = people; for (auto& t : throat) if (t.on && t.leader >= 0 && t.seat >= people) t.fadeTo = 0; for (int i = 0; i < kThroats; ++i) if (throat[(size_t) i].on && throat[(size_t) i].leader < 0 && throat[(size_t) i].held) gather (i, true); }
    std::array<int, kThroats> rows {}; for (const auto& t : throat) if (t.on && t.leader >= 0 && t.fadeTo > 0 && throat[(size_t) t.leader].age == t.leadAge) ++rows[(size_t) t.leader];
    for (int i = 0; i < kThroats; ++i)
    {
        auto& t = throat[(size_t) i]; auto& note = tape[(size_t) (i * kTape + tapeAt)]; note.age = 0; if (! t.on) continue; const bool along = t.leader >= 0;
        if (along)
        {
            auto& self = t.self; const auto& front = throat[(size_t) t.leader]; if (front.age == t.leadAge && front.struck != self.heard) { self.heard = front.struck; self.lagTo = behind (t, front); }      // another syllable: another moment
            // on a vowel nobody hears them catch up or fall back
            if (t.begun) { if (t.saying >= 0 && phone (t.saying).manner == Vowel && t.sung > 0.03f) self.lag += std::clamp (self.lagTo - self.lag, -3.f, 0.5f); self.lag = std::clamp (self.lag, 2.f, kTape - 2.f); t.lag = (int) self.lag; }
            const auto& m = tape[(size_t) (t.leader * kTape + ((tapeAt - t.lag) & (kTape - 1)))];
            if (m.age == t.leadAge && m.age != 0)
            {
                if (! t.begun) { t.begun = true; t.at = m.at - now[Loose] * 0.25f * t.dice.even(); }
                else if (std::abs (m.target - t.target) > 0.01) { self.aim (t.dice, crowd.tuning, true); t.move.change (t.dice, habitOf (t), humanAt (now[Loose]), tread.hurry(), (float) (m.target - t.target), now[Glide]); }
                std::copy (m.pose, m.pose + kPose, t.pose); t.target = m.target; t.vel = m.vel; t.env = m.env; t.vibAge = m.vibAge - 0.05f * (float) t.seat; t.sung = m.sung; t.stepIs = m.stepIs; t.saying = m.phone; t.rise = diction::kRows >= 1 ? m.rise : m.rise > 0 ? 0.001f + diction::kRows * (m.rise - 0.001f) : 0.001f; t.dying = m.dying; t.scooping = m.scooping; t.move.with (front.move); t.shelf = m.shelf; t.open = m.open; turn (t);
            }
            else if (! t.begun) { if (++t.idle > 4 * kTape && throat[(size_t) t.leader].age != t.leadAge) t.on = false; t.av = t.ah = t.af = t.aw = avTo[i] = ahTo[i] = afTo[i] = awTo[i] = 0; continue; } else t.fadeTo = 0;      // the one in front is gone
            t.fade += (t.fadeTo - t.fade) * std::min (1.f, dt / (t.fadeTo > 0 ? 0.03f : t.hurry ? 0.0013f : 0.008f)); if (t.fadeTo == 0 && t.fade < 1e-3f) { t.on = false; clearLane (i); t.av = t.ah = t.af = t.aw = t.gl = t.gr = t.gs = 0; continue; }
        }
        if (t.wait > 0) { t.wait -= dt; if (t.wait > 0) { t.av = t.ah = t.af = t.aw = avTo[i] = ahTo[i] = afTo[i] = awTo[i] = 0; continue; } }
        const auto own = [&] (int p) { return now[(size_t) singerParam (t.singer, p)]; };
        if (t.later.on && (t.later.in -= dt) <= 0) land (t);
        if (listenAt == 0) t.self.listen (4 * dt, crowd.others (t.target), crowd.together, crowd.company ? crowd.timing : 0.f); t.off += (t.self.beside() - t.off) * std::min (1.f, dt / 0.02f);
        if (! along)
        {
        // ---- which vowel, before the consonants lean on it
        { const auto& w = phone (t.seg[t.now].phone); const int vowelNow = w.manner == Vowel ? t.seg[t.now].phone : t.word.vowel >= 0 && phone (t.word.vowel).manner == Vowel ? t.word.vowel : (int) AX; const auto& q = phone (vowelNow); const bool fresh = t.vowel[0] < 1; float st[3]; const bool there = diction::english (t.word, vowelNow, t.sung, st), over = vowelNow == GlideI || vowelNow == GlideU; const int from = over ? (int) t.from : vowelNow, to = from >= 0 ? (int) phone (from).glide : (int) NoPhone; const bool slides = diction::kSlides > 0.5f && to >= 0 && (over ? t.fromEnglish : t.word.english); for (int f = 0; f < 5; ++f) { const float own4 = f < 3 && from >= 0 && (over ? t.fromEnglish : t.word.english) ? quickExp2 (diction::colour (from).st[f] / 12) : 1.f; const float begin = slides ? phone (from).f[f] * diction::slidesFrom (from, f) : 0; const float at = (slides ? begin * std::pow (phone (to).f[f] / begin, diction::slides (from, over ? t.fromHeld : t.sung, over, f == 0)) : there && f < 3 ? q.f[f] * quickExp2 (st[f] / 12) : q.f[f]) * (over && ! slides ? 1.f : own4); t.vowel[f] = at + (ledNow[f] - at) * lead; } t.move.settle (t.held && keyCount > 0 ? t.word.english && ! crowd.company && (keyCount == 1 || (int) now[Hands] == OneLine) : t.move.single); t.shelfTo = from >= 0 && (over ? t.fromEnglish : t.word.english) ? dbToGain (t.move.single ? diction::colour (from).shelf : diction::colour (from).many) - 1 : 0.f; if (fresh) { t.shelf = t.shelfTo; t.starting = true; aim (t, t.seg[t.now]); t.starting = false; } t.shelf += (t.shelfTo - t.shelf) * std::min (1.f, dt / 0.03f);
          const float openTo = ! t.word.english ? crowd.company ? diction::kOpenElse : diction::kOpenElseOne : t.move.single ? diction::kOpenOne : diction::kOpen; t.open = fresh || std::abs (openTo - t.open) < 1e-3f ? openTo : t.open + (openTo - t.open) * std::min (1.f, dt / kOpenSmooth);
          turn (t); }
        // ---- the next sound of the syllable
        if (! t.early && t.now + 1 < t.segs && t.left < early (t)) { t.early = true; shape (t, t.now + 1); }
        if (const auto& s = t.seg[t.now]; ! t.opened && s.stage == Steady && t.left < (t.word.way > 0 ? diction::kOpening : diction::kOpeningLive) && t.now + 1 < t.segs && phone (s.phone).manner == Hiss)        // the tongue lets go of a hiss before the voice is there
        {
            t.opened = true; if (const auto m = phone (t.seg[t.now + 1].phone).manner; m == Vowel || m == Gliding) { t.goal[HissP] *= diction::kOpened; t.tau[HissP] = 0.5f * (t.word.way > 0 ? diction::kOpening : diction::kOpeningLive); if (phone (s.phone).voice < 0.01f) { t.goal[BreathP] = std::max (t.goal[BreathP], (float) diction::kStillAir); t.tau[BreathP] = 0.4f * diction::kOpening; } }
        }
        t.left -= dt; while (t.left <= 0 && t.now + 1 < t.segs) { const float over = t.left; ++t.now; enter (t); t.left += over; } 
        if (t.newsIn > 0) t.newsIn -= dt; if (t.turnIn > 0 && (t.turnIn -= dt) <= 0) turn (t, t.turnTo, true);
        t.saying = t.seg[t.now].phone; const bool onVowel = t.left > 1e6f; if (onVowel) t.sung += dt;
        if (t.letGo && ! t.closes && strikeAt > t.endedAt) { t.closes = true; t.shuts = current.onsets > 0 && ! sonorant (current.onset[0]); }
        if (t.letGo && ! t.dying && ! t.tucked && strikeAt > t.endedAt && want[Ahead] < 0.5f)       // the next word has begun without this one
        {
            t.tucked = true; t.self.linger = 0; if (t.ending) for (int part = t.now; part < t.segs; ++part) { auto& s = t.seg[part]; if (s.seconds > 1e6f) continue; if (part > t.now) s.seconds *= diction::kTuck; else t.left *= diction::kTuck; if (part > t.now || s.stage == Lean || s.stage == Shut) s.soft *= diction::kTucked; }
        }
        if (t.letGo && ! t.dying && (t.self.linger -= dt) <= 0)
        {
            if (! t.ending && onVowel && t.sung > 0.055f)
            {
                t.ending = true; const auto w = t.word; t.from = w.vowel; t.fromHeld = t.sung; t.fromEnglish = w.english; Syllable rest; rest.vowel = NoPhone; (void) rest; int n = 0; const auto add = [&] (int p, Stage st, float sec) { if (n < 23) t.seg[n++] = { (short) p, st, sec * (t.tucked ? (float) diction::kTuck : t.ends), true, t.tucked ? (float) diction::kTucked : 1.f }; }; if (const int g = w.vowel >= 0 ? phone (w.vowel).glide : -1; g >= 0) add (g, Steady, phone (g).ms * 0.001f * diction::kEndGlide);
                if (w.codas > 0 && phone (w.coda[0]).manner != Gliding) add (w.coda[0], Lean, diction::kLeanLast);
                static constexpr Stage kStage[4] = { Steady, Shut, Burst, Puff }; diction::ending (w.coda, w.codas, [&] (int p, int stage, float sec) { add (p, kStage[stage], sec); });
                if (n > 0) { t.segs = n; t.now = 0; enter (t); } else t.dying = true;
            }
            else if (t.ending && t.now + 1 >= t.segs && t.left <= 0) t.dying = true;
            if (t.dying) t.envGoal = 0;
        }
        // ---- the mouth moves
        { const float goes = quickExp (-dt / diction::kRestFor); for (float& r : t.rest) r *= goes; }
        for (int f = 0; f < 5; ++f) { const float to = t.follows > 0.5f ? t.vowel[f] + t.rest[f] : t.goal[Fm1 + f], c = 1 - quickExp (-dt / t.tau[Fm1 + f]); t.pose[Fm1 + f] = diction::ease (t.mid[f], to, c, t.pose[Fm1 + f]); } 
        for (int j = B1; j < kPose; ++j) t.pose[j] += (t.goal[j] - t.pose[j]) * (1 - quickExp (-dt / t.tau[j]));
        }
        const float dic = now[Diction];
        // ---- the pitch: a scoop, a glide, vibrato, and nobody's perfect
        const float loose = now[Loose], human = humanAt (loose), glideT = t.scooping ? t.slide : std::max (0.007f, now[Glide] * t.move.glide); const auto& habit = habitOf (t); const double w0 = 4.4 / glideT, damp = 1 - 0.28 * loose, h = dt / 2; for (int r = 0; r < 2; ++r) { t.speed += h * (w0 * w0 * (t.target - t.at) - 2 * damp * w0 * t.speed); t.at += h * t.speed; }
        if (t.scooping && std::abs (t.target - t.at) < 0.02 && std::abs (t.speed) < 1) t.scooping = false;
        if (t.scooping && t.sung > 0.35f) t.scooping = false;
        t.vibAge += dt;
        const float vx = std::clamp ((t.vibAge - now[VibDelay]) / kVibIn, 0.f, 1.f), deepTo = std::min (1.2f, now[Vibrato] * own (SShake) + pressNow * 0.35f) * vx * vx * (3 - 2 * vx); t.deep += (deepTo - t.deep) * std::min (1.f, dt / 0.04f);
        const float deep = t.deep * t.move.vibWide; t.move.step (t.dice, habit, dt, human, std::min (1.f, t.deep * 3), t.sung > 0, t.letGo || t.dying);
        t.vibAt += dt * now[VibRate] * t.move.vibSpeed; if (t.vibAt >= 1) { t.vibAt -= std::floor (t.vibAt); t.move.round (t.dice, habit, human); }
        const float vib = quickSin (t.vibAt) * deep;
        const double semis = t.at + vib * 0.95f + t.off + t.move.cents * 0.01f + bendNow * now[BendRange];
        const float f0 = std::clamp (440.f * quickExp2 ((float) (semis - 69) / 12), 16.f, (float) (0.24 * sr)); t.f0 = f0;
        // ---- how hard they sing
        const float effort = std::clamp (now[Effort] + own (STone) * 0.16f - (along ? 0.012f * (float) t.seat : 0.f) + (t.vel - 0.72f) * now[Touch] * 0.55f + t.self.swell, 0.f, 1.f);
        // louder and softer by singing harder and softer. It is the lungs that move here and not the will: nobody starts to whisper or growl by it, and the air of a breathy voice falls half as far as the voice
        float rest = t.move.push + kVibLoud * deep * quickSin (t.vibAt - kVibLater + 1); const float sigh = dbToGain (diction::kSigh * rest), push = effort + harder (effort, rest), moved = dbToGain (rest);
        t.mood += (-t.mood * dt / 0.25f) + t.dice.bell() * std::sqrt (2 * dt / 0.25f); t.apart += t.pose[VoiceP] < 0.4f ? (1 - t.apart) * std::min (1.f, dt / 0.10f) : -t.apart * std::min (1.f, dt / (kFolds.meet * std::sqrt (std::min (1.f, now[Attack] / 0.03f)) * (1.32f - 0.44f * std::min (1.f, t.vel))));
        // the folds of a pressed singer do what other people's do when they sing a little harder
        const float closing = push * (kFolds.ends + (1 - kFolds.ends) * t.env) + t.mood * loose * (kFolds.wanderSoft + kFolds.wander * smooth ((effort - 0.3f) * 5)) - 0.6f * t.self.who->press;
        t.asked = effort; t.octave = (float) (semis - 57) / 12; const Way way = t.way = wayAt (effort, push, closing, t.octave, own (SBody) + now[Size] + t.extra, now[Breath], t.apart, t.self.who->press, 2 * now[Chest] - 1);
        t.growl = std::min (1.f, now[Growl] + way.growl); t.rd = std::clamp (way.rd + deep * kVibFolds * quickSin (t.vibAt + 0.2f), 0.3f, 2.7f);
        if (! along) { const float to = rows[(size_t) i] == 0 ? 1.f : rows[(size_t) i] == 1 ? 0.866f : rows[(size_t) i] == 2 ? 0.792f : 0.746f; t.share = t.share < 0 ? to : t.share + (to - t.share) * std::min (1.f, dt / 0.05f); } else if (const auto& front = throat[(size_t) t.leader]; front.age == t.leadAge && front.share > 0) t.share = front.share;
        const float among = t.share < 0 ? 0.8f : t.share, lvl = among * t.gain * t.fade * dbToGain (own (SLevel)) * (1 - now[Touch] * 0.55f + now[Touch] * 0.55f * std::min (1.35f, t.vel * 1.3f)),
            wh = dbToGain (way.voiceDb) * moved, asked = dbToGain (way.askedDb), carried = dbToGain (diction::kCarry * t.move.line());
        const auto& ph = phone (t.saying < 0 ? (int) AA : (int) t.saying); const float con = ph.manner == Vowel ? 1.f : std::min (1.f, 0.35f + 0.65f * dic) ;
        avTo[i] = t.pose[VoiceP] * wh * con;
        const float loud = t.move.single ? diction::kLoudOne : diction::kLoud; awTo[i] = kAirIn * t.pose[VoiceP] * t.self.who->air * wh * con * way.hiss * (1 - 0.8f * now[Overtone]); ahTo[i] = kAirIn * (t.pose[VoiceP] * t.self.who->air * way.air * sigh + t.pose[BreathP] * 0.42f * loud * carried * dic * (0.55f + 0.45f * asked)); { const float puff = kAirIn * t.pose[BreathP] * 0.42f * loud * carried * dic * (0.55f + 0.45f * asked); t.dull = puff / (ahTo[i] + 1e-9f); }
        afTo[i] = kHiss * loud * carried * t.pose[HissP] * dic * (0.40f + 0.60f * asked); if (afTo[i] > t.af) afTo[i] = t.rise > 0 ? std::min (afTo[i], std::max (t.af, 0.03f * afTo[i]) * quickExp (dt / t.rise)) : t.af + (afTo[i] - t.af) * std::min (1.f, dt / diction::kBangRise);
        // ---- how it comes and goes
        const float attack = now[Attack], release = now[Release];
        const bool abrupt = t.quick || (t.dying && t.word.codas > 0 && t.ending && t.saying >= 0 && ! sonorant (t.saying)); t.goneFor = t.dying ? t.goneFor + dt : 0.f; const float lets = t.dying && t.move.single && ! t.hurry && ! abrupt ? 1 - kLet * quickExp (-t.goneFor / (kLetIn * std::min (1.f, t.sung / 0.6f) + 1e-4f)) : 1.f; if (along) {} else if (t.dying) t.env *= quickExp (-dt * lets / (t.hurry ? 0.0013f : t.quick ? 0.004f : abrupt ? 0.012f : t.shuts ? diction::kCloses + (release * kGoes - diction::kCloses) * std::clamp ((release - 0.35f) / 0.65f, 0.f, 1.f) : (t.word.codas > 0 ? std::min (release, 0.25f) : release) * kGoes)); else t.env += (1.04f - t.env) * (1 - quickExp (-dt * kComes / attack)); t.env = std::min (1.f, t.env);
        if (! along && t.dying && t.env < 2e-3f) t.env *= quickExp (-dt / 0.008f);      // the last whisper of it fades, or eight voices stopping together would tick
        if (! along && t.dying && t.env < 1e-5f) { t.on = false; if (t.sharedOne && shared[(size_t) t.singer] == i) shared[(size_t) t.singer] = -1; clearLane (i); t.av = t.ah = t.af = t.aw = t.gl = t.gr = t.gs = 0; continue; }
        if (! along) t.stepIs = t.bodyWas < -50 ? t.stepSize : t.stepIs + (t.stepSize - t.stepIs) * std::min (1.f, dt / 0.025f); coefficients (t, i, t.bodyWas < -50); t.even += (t.evenTo - t.even) * std::min (1.f, dt / (t.sung < 0.12f ? 0.025f : 0.16f)); avTo[i] *= t.even; awTo[i] *= t.even;
        t.topTo = diction::kTop * avTo[i] * (0.6f + 1.8f * now[Breath]) * (1 - t.pose[MuffleP]) * (1 - 0.7f * t.pose[NoseP]) * (1 - 0.8f * now[Overtone]);
        if (! along) { note.age = t.age; std::copy (t.pose, t.pose + kPose, note.pose); note.at = t.at; note.target = t.target; note.vel = t.vel; note.env = t.env; note.vibAge = t.vibAge; note.sung = t.sung; note.stepIs = t.stepIs; note.phone = t.saying; note.rise = t.rise; note.dying = t.dying; note.scooping = t.scooping; note.shelf = t.shelf; note.open = t.open; }
        const float pan = std::clamp ((own (SPan) + t.aside) * wide, -1.f, 1.f), far = std::min (1.f, own (SFar) + t.back), direct = lvl * t.env * (1 - 0.72f * far), side = quickCos ((pan + 1) * 0.125f), other = quickSin ((pan + 1) * 0.125f); t.glTo = direct * side * 1.4142f; t.grTo = direct * other * 1.4142f; { const float to = ph.manner == Hiss && ph.voice < 0.5f ? 1 - 0.4f * std::min (1.f, ph.voice * 2) : 0.f; t.hissing += (to - t.hissing) * std::min (1.f, dt / (to > t.hissing ? 0.004f : 0.020f)); } t.spareTo = (1 - diction::kHissRoom) * alone * std::clamp (2 - 2 * far, 0.f, 1.f) * t.hissing; t.gsTo = lvl * t.env * (0.16f + 0.75f * far) * (1 - t.spareTo); t.panL = side * 1.4142f; t.panR = other * 1.4142f; const int gap = (int) std::lround (std::abs (pan) * 0.00028 * sr); t.delayL = pan > 0 ? std::min (31, gap) : 0; t.delayR = pan < 0 ? std::min (31, gap) : 0; t.air = 1 - quickExp ((float) (-6.2831853 * 20000 * quickExp2 (-2.1f * far) / sr));
        ++sounding; if (! along && t.age > newest[(size_t) t.singer]) { newest[(size_t) t.singer] = t.age; auto& s = watch[(size_t) t.singer]; s.jaw = t.pose[Fm1]; s.tongue = t.pose[Fm2]; s.hz = f0; s.hiss = t.pose[HissP]; s.nose = t.pose[NoseP]; s.phone = t.saying; s.level = t.level * t.env * lvl / among; }
    }
    for (int s = 0; s < kSingers; ++s) if (newest[(size_t) s] == 0) { watch[(size_t) s].level = 0; watch[(size_t) s].hz = 0; watch[(size_t) s].phone = NoPhone; watch[(size_t) s].hiss = 0; } throatsNow = sounding;
    time += dt;
}

// what the mouth's shape means for the filters
void Engine::coefficients (Throat& t, int index, bool jump)
{
    auto& q = quad[(size_t) index / 4]; const int l = index % 4; const float per = 1.f / (float) sr, body = now[(size_t) singerParam (t.singer, SBody)] + now[Size] + t.stepIs + t.extra, s = quickExp2 (body / 12);
    const Way& way = t.way; const float narrow = quickExp2 (-2.f * now[Overtone]);      // a tongue that lets one overtone out keeps the high ones in
    const Tract tract (body - t.extra, t.extra, way.bottom); const float vowel = Tract::part (t.pose[VoiceP], 0.7f, 1); float f[5], b[5]; tract.shape (t.pose + Fm1, t.pose + B1, vowel, f, b); Tract::open (t.f0, b); f[0] *= way.jaw; tract.murmur (t.pose[NoseP], f);
    // the ring: three resonances move together
    const float ring = std::min (1.f, now[Ring] + kRingMore * vowel) * (1 - std::min (1.f, t.pose[HissP] * 2)); tract.ring (ring, f, b);
    t.self.mouth (f, b);
    if (jump) { float x, y; t.self.turning (sr, x, y); q.own1.one (l, x); q.own2.one (l, y); }
    // a singer opens the jaw before the note runs past the first resonance
    Tract::high (t.pose[Fm2], t.f0, vowel, f);
    f[1] = std::max (f[1], f[0] + 170 * s); f[2] = std::max (f[2], f[1] + 190 * s); f[3] = std::max (f[3], f[2] + 180 * s); f[4] = std::max (f[4], f[3] + 220 * s);
    const float nose = std::min (1.f, t.pose[NoseP] + now[Nose] * 0.75f * (1 - t.pose[NoseP])); b[0] += 45 * nose * now[Nose];
    if (const float o = now[Overtone]; o > 0.001f)
    {
        const float wanted = 620 * std::pow (2500.f / 620, now[MouthX]); int n = std::max (3, (int) std::lround (wanted / t.f0)); if (std::abs (wanted / t.f0 - (float) t.over) < 0.62f && t.over >= 3) n = t.over; t.over = n; const float to = (float) n * t.f0; t.overF += (to - t.overF) * (t.overF < 1 ? 1.f : std::min (1.f, dt / 0.022f)); f[0] += (std::max (260 * s, t.f0 * 1.05f) - f[0]) * o * 0.85f; b[0] += 70 * o; f[1] += (t.overF * 0.992f - f[1]) * o; f[2] += (t.overF * 1.012f - f[2]) * o; b[1] += (44 - b[1]) * o; b[2] += (56 - b[2]) * o; f[3] = std::max (f[3], f[2] + 700); f[4] = std::max (f[4], f[3] + 700);
    }
    const auto set = [&] (F4& cell, F4& step, float to) { if (jump) { cell.one (l, to); step.one (l, 0); } else step.one (l, (to - cell.one (l)) * (1.f / kBlock)); };
    const auto resonance = [&] (int k, float hz, float width) { hz = std::min (hz, 0.485f * (float) sr); const float room = std::min (1.f, (0.485f - hz * per) * 22), r = quickExp (-3.14159265f * width * per) * room * (2 - room), c = -r * r, m = 2 * r * quickCos (hz * per); set (q.b[k], q.db[k], m); set (q.c[k], q.dc[k], c); set (q.a[k], q.da[k], 1 - m - c); };
    for (int k = 0; k < 5; ++k) resonance (k, f[k], b[k]);
    // the mouth makes some notes on some vowels far louder than others. Work out how loud this one will be, and lean against it like a singer does. Only against the mouth: what the
    // lungs and the folds are up to at this moment, opening up a note or swelling with the others, has to be heard
    if (jump || (++t.evenAt & (t.sung < 0.15f || t.saying < 0 || phone (t.saying).manner != Vowel ? 3 : 7)) == 0)
    {
        const Way calm = wayAt (t.asked, t.asked, t.asked - 0.6f * t.self.who->press, t.octave, body - t.stepIs, now[Breath], 0, t.self.who->press, 2 * now[Chest] - 1);
        float ff[5], bb[5], top[5]; for (int k = 0; k < 5; ++k) { ff[k] = f[k]; bb[k] = 0.25f * b[k] * b[k]; const float w = f[k] * f[k] + bb[k]; top[k] = w * w; }
        const int skip = std::max (1, (int) (5200 / t.f0 / 30)); float sum = 0; const float below = Tract::kBelowAt * tract.up[7], lift = tract.below * (2 + tract.below), close = calm.shut * narrow, dull = 1 / (close * close), dark = 1 / (calm.top * calm.top); for (int h = 0; h < Glottis::kOvertones; h += skip) { const float hz = t.f0 * (float) (h + 1); if (hz > 5600) break;
            float g = folds.overtone (std::clamp (calm.rd, 0.3f, 2.7f), h);
            g *= g * (float) skip / ((1 + hz * hz * dull) * (1 + hz * hz * dark)); for (int k = 0; k < 5; ++k) { const float lo = hz - ff[k], hi = hz + ff[k]; g *= top[k] / ((lo * lo + bb[k]) * (hi * hi + bb[k])); } const float h2 = hz * hz; sum += g * (1 + lift / (1 + h2 / (below * below))) * (h2 / (h2 + 9000)) * (1 + 1.5f * h2 / (h2 + 2.2e6f)); }
        t.evenTo = std::clamp (std::pow (kEven / (sum + 1e-9f), 0.47f), 0.02f, 9.f); if (jump) t.even = t.evenTo;
    }
    if (jump || std::abs (s - t.bodyWas) > 1e-4f)
    {
        // what lies beside the throat. The hiss is made further forward and never meets it
        { float c[5]; tract.beside ((float) sr, c); for (int j = 0; j < 5; ++j) q.pk[j].one (l, c[j]); }
        t.bodyWas = s; q.moving = true; t.below = tract.below; t.belowAt = 1 - quickExp (-6.2831853f * Tract::kBelowAt * tract.up[7] * per);
        for (int k = 5; k < kFormants; ++k) { const float hz = tract.above (k); resonance (k, hz, Tract::widthAbove (hz)); }      // the ones that would end up past half the sample rate fade away before they get there
    }
    // the nose: a hump that a dip sits on, until the dip moves away
    const float overTo = std::max (1.f, diction::kNoseOver * 440.f * quickExp2 ((float) (t.target - 69) / 12) / (480 * s)); t.noseOver = jump || std::abs (overTo - t.noseOver) < 1e-4f ? overTo : t.noseOver + (overTo - t.noseOver) * 0.02f;      // goes with the note, not with its vibrato, and slowly: this filter rings
    // (wider, too, the higher it goes: the hump comes to lie on the note, and would ring with it)
    if (const float over = t.noseOver, at = nose + 8 * s + 30 * over; jump || std::abs (at - t.noseAt) > 1e-5f)
    { t.noseAt = at; t.noseStill = false; const float hump = 270 * s * over, dip = (270 + 210 * nose) * s * over, r = quickExp (-3.14159265f * 95 * over * over * per), cp = -r * r, bp = 2 * r * quickCos (hump * per), bz = 2 * r * quickCos (dip * per), a = 1 / (1 - bz - cp), cell[3] = { a, -bz * a, -cp * a }, pole[3] = { 1 - bp - cp, bp, cp }; for (int j = 0; j < 3; ++j) { set (q.nz[j], q.dnz[j], cell[j]); q.np[j].one (l, pole[j]); } }
    else if (! t.noseStill) { t.noseStill = true; for (auto& d : q.dnz) d.one (l, 0); }
    // the hiss, if there is any
    if (jump || t.pose[HissP] > 1e-4f || t.af > 1e-6f) { const float hs = quickExp2 (body / 12); const auto put = [&] (F4& cell, float v) { cell.one (l, v); }; for (int j = 0; j < 2; ++j) { const float hz = std::min (std::max (100.f, t.pose[Hf1 + 3 * j] * hs), 0.46f * (float) sr), w = std::clamp (t.pose[Hw1 + 3 * j] * hs, 60.f, 0.3f * (float) sr), g = t.pose[Hg1 + 3 * j], r = quickExp (-3.14159265f * w * per); put (q.ha[j], g * (1 - r * r) * 0.5f * std::sqrt (0.5f * (float) sr / (w * 1.5708f)) * 1.7f); put (q.hb[j], 2 * r * quickCos (hz * per)); put (q.hc[j], -r * r); } put (q.hp, 1 - quickExp (-6.2831853f * std::min (t.pose[Hf3] * hs, 0.45f * (float) sr) * per)); put (q.hg3, t.pose[Hg3] * 1.6f); put (q.lo, 1 - quickExp (-6.2831853f * std::min (t.pose[Hf1] * hs * (t.pose[Hf1] > 2000 ? 0.80f : 0.45f), 0.3f * (float) sr) * per)); }
    const float topHz = way.top + (std::max (330 * s, diction::kShutOver * t.f0) - way.top) * std::min (1.f, t.pose[MuffleP]);
    t.tiltTo = 1 - quickExp (-6.2831853f * std::min (topHz, 0.45f * (float) sr) * per); t.shutTo = 1 - quickExp (-6.2831853f * std::min (way.shut * narrow, 0.45f * (float) sr) * per);
}

// ------------------------------------------------------------------ the sound
void Engine::synth (float* L, float* R, float* SL, float* SR, float* HL, float* HR, int n)
{
    const float shelfAt = 1 - quickExp ((float) (-6.2831853 * diction::kShelfAt / sr)), each = 1.f / kBlock, sighAt = 1 - quickExp ((float) (-6.2831853 * 4200 / sr)), dullAt = 1 - quickExp ((float) (-6.2831853 * diction::kDull / sr)), topAt = 1 - quickExp ((float) (-6.2831853 * diction::kTopFrom / sr)); for (int g = 0; g < kPlayers; ++g)
    {
        bool any = false; for (int l = 0; l < 4; ++l) { const auto& t = throat[(size_t) (g * 4 + l)]; any = any || (t.on && t.wait <= 0 && (t.leader < 0 || t.begun)); } if (! any) continue; auto& q = quad[(size_t) g]; std::fill (laneIn.begin(), laneIn.begin() + 4 * n, 0.f); std::fill (laneHiss.begin(), laneHiss.begin() + 4 * n, 0.f);
        // ---- the folds and the breath
        for (int l = 0; l < 4; ++l)
        {
            const int i = g * 4 + l; auto& t = throat[(size_t) i]; if (! t.on || t.wait > 0 || (t.leader >= 0 && ! t.begun)) continue; const float incTo = t.f0 / (float) sr; if (t.inc <= 0) t.inc = incTo; const float dInc = (incTo - t.inc) * each, dv = (avTo[i] - t.av) * each, dh = (ahTo[i] - t.ah) * each, df = (afTo[i] - t.af) * each, dw = (awTo[i] - t.aw) * each, sung = std::min (1.f, std::max (t.av, avTo[i]) * 25);
            const auto w = folds.find (t.rd, std::max (t.inc, incTo) * 1.01f); auto& r = t.dice; const float gr = t.growl, loose = 0.35f + 0.65f * now[Loose], voicedHiss = std::min (1.f, t.pose[VoiceP] * 1.6f);
            t.tilt += (t.tiltTo - t.tilt) * 0.3f; t.shut += (t.shutTo - t.shut) * 0.3f; float ty = t.ty, aw = t.aw, under = t.under, lower = t.lower; const float shelf = t.shelf; const float belowAt = t.belowAt, lift = t.below;
            float* tp = &laneTop[(size_t) l]; float topLow = t.topLow, top = t.top; const float dTop = (t.topTo - t.top) * each; float ph = t.ph, inc = t.inc, av = t.av, ah = t.ah, af = t.af, tz = t.tz, sigh = t.sigh, dark = t.dark; const float soft = sighAt, dull = t.dull; float gust = 1, stir = 1; float* in = &laneIn[(size_t) l]; float* hs = &laneHiss[(size_t) l];
            for (int k = 0; k < n; ++k)
            {
                inc += dInc; av += dv; ah += dh; af += df; aw += dw; ph += inc * t.jit;
                if (ph >= 1)       // a new cycle: never quite like the last one
                {
                    ph -= 1; ++t.round; t.jit = 1 + r.bell() * (kFolds.jitter * loose + 0.016f * gr); float a = 1 + r.bell() * kFolds.shimmer * loose; if (gr > 0.001f) { const bool weak = (t.round & 1) != 0; a *= (weak ? 1 - 0.78f * gr : 1 + 0.25f * gr) * (1 - 0.4f * gr * r.even()); if (weak) t.jit *= 1 + 0.03f * gr; }
                    t.amp = a;
                }
                const float p = ph * Glottis::kLen; const int j = (int) p; const float f = p - (float) j; const auto look = [&] (const float* x) { return x[j] + (x[j + 1] - x[j]) * f; }; const float a = look (w.a0) + (look (w.a1) - look (w.a0)) * w.shape, b = look (w.b0) + (look (w.b1) - look (w.b0)) * w.shape; const float pulse = (a + (b - a) * w.level) * t.amp;
                ty += (pulse - ty) * t.shut; tz += (ty - tz) * t.tilt; under += (tz - under) * belowAt;
                if ((k & 3) == 0) { const int g0 = (int) (ph * Glottis::kAir); gust = w.air0[g0] + (w.air1[g0] - w.air0[g0]) * w.shape + 0.9f * gr * (r.even() - 0.5f); stir = 1 + (gust * 0.84f - 1) * sung; }        // four samples are nothing to a breath
                const float n1 = r.both() * 1.7320508f, n2 = r.both() * 1.7320508f;
                sigh += (n1 - sigh) * soft; const float air = sigh * 1.55f + n1 * 0.10f; dark += (air - dark) * dullAt;
                lower += (tz - lower) * shelfAt; const float voice = (tz + shelf * (tz - lower) + lift * under) * av;
                in[k * 4] = voice + (air + (dark - air) * dull) * ah * stir + (n1 - sigh * kFolds.rumble) * aw * gust;
                top += dTop; topLow += (n1 - topLow) * topAt; tp[k * 4] = (n1 - topLow) * top * gust;
                hs[k * 4] = n2 * af * (1 + 0.245f * voicedHiss) * (1 + 0.7f * voicedHiss * (gust - 1));
            }
            t.topLow = topLow; t.top = top; t.ph = ph; t.inc = inc; t.av = av; t.ah = ah; t.af = af; t.tz = tz; t.sigh = sigh; t.dark = dark; t.ty = ty; t.aw = aw; t.under = under; t.lower = lower;
        }
        // ---- the mouths, four at a time
        // The resonances hang in a chain, each waiting for the one above. So four stretches of the chain work side by side, each on the sample the one before it has just finished: the same sums in a third of the time
        const int steps = q.moving ? kFormants : 5; F4 pipe[3];
        const auto stretch = [&q, steps] (int from, F4 y) { for (int i = from; i < from + kFormants / 4; ++i) { const int m = kTurns[i]; if (m < steps) { q.a[m] += q.da[m]; q.b[m] += q.db[m]; q.c[m] += q.dc[m]; } const F4 o = q.a[m] * y + (q.b[m] * q.y1[m] + q.c[m] * q.y2[m]); q.y2[m] = q.y1[m]; q.y1[m] = o; y = o; } return y; };
        for (int k = 0; k < n + 3; ++k)
        {
            if (k >= 3) { float* out = &laneOut[(size_t) (k - 3) * 4]; (stretch (18, pipe[2]) + F4::load (out)).store (out); }
            if (k >= 2 && k < n + 2) pipe[2] = stretch (12, pipe[1]);
            if (k >= 1 && k < n + 1) pipe[1] = stretch (6, pipe[0]);
            if (k >= n) continue;
            const F4 x0 = F4::load (&laneIn[(size_t) k * 4]), x = q.pk[0] * x0 + q.ps1; q.ps1 = q.pk[1] * x0 - q.pk[3] * x + q.ps2; q.ps2 = q.pk[2] * x0 - q.pk[4] * x; for (int j = 0; j < 3; ++j) q.nz[j] += q.dnz[j]; const F4 z = q.nz[0] * x + q.nz[1] * q.x1 + q.nz[2] * q.x2; q.x2 = q.x1; q.x1 = x; F4 y = q.np[0] * z + q.np[1] * q.n1 + q.np[2] * q.n2; q.n2 = q.n1; q.n1 = y;
            { const F4 o = q.own2 * (y - q.oy2) + q.own1 * (q.ox1 - q.oy1) + q.ox2; q.ox2 = q.ox1; q.ox1 = y; q.oy2 = q.oy1; q.oy1 = o; y = o; }
            pipe[0] = stretch (0, y);
            F4 h = F4::load (&laneHiss[(size_t) k * 4]); q.loz1 += (h - q.loz1) * q.lo; h = h - q.loz1; q.loz2 += (h - q.loz2) * q.lo; h = h - q.loz2; const F4 edge = h - q.hx2; q.hx2 = q.hx1; q.hx1 = h; F4 s; for (int j = 0; j < 2; ++j) { const F4 o = q.ha[j] * edge + q.hb[j] * q.hy1[j] + q.hc[j] * q.hy2[j]; q.hy2[j] = q.hy1[j]; q.hy1[j] = o; s += o; } q.hpz1 += (h - q.hpz1) * q.hp; const F4 h1 = h - q.hpz1; q.hpz2 += (h1 - q.hpz2) * q.hp; s += (h1 - q.hpz2) * q.hg3; s.store (&laneOut[(size_t) k * 4]);
        }
        // ---- to their places
        for (int l = 0; l < 4; ++l)
        {
            const int i = g * 4 + l; auto& t = throat[(size_t) i]; if (! t.on || t.wait > 0 || (t.leader >= 0 && ! t.begun)) continue; const float dl = (t.glTo - t.gl) * each, dr = (t.grTo - t.gr) * each, ds = (t.gsTo - t.gs) * each, dh = (t.spareTo - t.spare) * each; float spared = t.spare, gl = t.gl, gr = t.gr, gs = t.gs, az = t.airZ, sum = 0; int at = t.pastAt; const float* out = &laneOut[(size_t) l]; const float* tp = &laneTop[(size_t) l];
            const bool opens = t.openIs != 0; if (! opens) t.o1 = t.o2 = 0;
            for (int k = 0; k < n; ++k) { float v = (out[k * 4] + tp[k * 4]) * kOut; sum += v * v; if (opens) { const float v3 = v - t.o2, v1 = t.oa1 * t.o1 + t.oa2 * v3, v2 = t.o2 + t.oa2 * t.o1 + t.oa3 * v3; t.o1 = 2 * v1 - t.o1; t.o2 = 2 * v2 - t.o2; v = t.om0 * v + t.om1 * v1 + t.om2 * v2; } az += (v - az) * t.air; at = (at + 1) & 31; t.past[(size_t) at] = az; gl += dl; gr += dr; gs += ds; spared += dh; const float l1 = t.past[(size_t) ((at - t.delayL) & 31)] * gl, r1 = t.past[(size_t) ((at - t.delayR) & 31)] * gr, s = az * gs; L[k] += l1; R[k] += r1; SL[k] += s * t.panL; SR[k] += s * t.panR; HL[k] += l1 * spared; HR[k] += r1 * spared; }
            t.gl = gl; t.gr = gr; t.gs = gs; t.spare = spared; t.airZ = az; t.pastAt = at; t.level += (std::sqrt (sum / (float) n) - t.level) * 0.12f; if (! std::isfinite (az)) { clearLane (i); t.airZ = t.o1 = t.o2 = 0; t.past.fill (0); t.on = false; if (t.sharedOne) shared[(size_t) t.singer] = -1; }
        }
    }
}

void Engine::render (float* L, float* R, int n, const Values& v, const Clock& c)
{
    want = v; clock = c; clock.bpm = std::clamp (clock.bpm, 20.0, 999.0); int done = 0; toldCount = 0; const double perSample = clock.bpm / 60 / sr;
    while (done < n)
    {
        if (factor > 1 && spareAt < spareCount) { L[done] = spare[(size_t) spareAt * 2]; R[done] = spare[(size_t) spareAt * 2 + 1]; ++spareAt; ++done; continue; }
        if (tick == 0)
        {
            // a whole new sound: the old mouths stay as they are and fade for 3 ms. If they took the new shape while they sang, it would snap
            if (leaving && --parting == 0) { leaving = false; for (int i = 0; i < kThroats; ++i) if (auto& t = throat[(size_t) i]; t.on) { t.on = false; clearLane (i); t.av = t.ah = t.af = t.aw = t.gl = t.gr = t.gs = 0; } }
            else if (! leaving && parting > 0) { leaving = true; for (auto& q : quad) { for (int k = 0; k < kFormants; ++k) q.da[k] = q.db[k] = q.dc[k] = F4 (0.f); for (auto& x : q.dnz) x = F4 (0.f); } }
            begun = true; if (! leaving) control(); tellOthers (done);
        }
        const int m = factor > 1 ? std::min ((n - done + factor - 1) / factor, kBlock - tick) : std::min (n - done, kBlock - tick); std::fill (bufL.begin(), bufL.begin() + m, 0.f); std::fill (bufR.begin(), bufR.begin() + m, 0.f); std::fill (bufS.begin(), bufS.begin() + m, 0.f); std::fill (bufT.begin(), bufT.begin() + m, 0.f); std::fill (bufG.begin(), bufG.begin() + m, 0.f); std::fill (bufH.begin(), bufH.begin() + m, 0.f);
        synth (bufL.data(), bufR.data(), bufS.data(), bufT.data(), bufG.data(), bufH.data(), m); if (leaving) for (int i = 0; i < m; ++i) { const float g = ((float) parting - (float) (tick + i) / kBlock) / kParting; for (auto* b : { &bufL, &bufR, &bufS, &bufT, &bufG, &bufH }) (*b)[(size_t) i] *= g; }
        fx.process (bufL.data(), bufR.data(), bufS.data(), bufT.data(), bufG.data(), bufH.data(), m, now, clock.bpm);
        if (duckTo > 0 || duckIs > 1e-4f)
        {
            const float dip = 1 - std::exp (-1.f / (0.004f * (float) sr)), up = std::exp (-1.f / ((float) std::clamp (0.22 * 60 / clock.bpm, 0.05, 0.16) * (float) sr)), depth = now[Duck];
            for (int i = 0; i < m; ++i) { if (duckTo > 0) { duckIs += (duckTo - duckIs) * dip; if ((duckHold -= 1.f / (float) sr) <= 0) duckTo = 0; } else duckIs *= up; const float g = 1 - depth * std::min (1.f, duckIs); bufL[(size_t) i] *= g; bufR[(size_t) i] *= g; }
        }
        tick = (tick + m) % kBlock; clock.beat += m * perSample;
        if (factor == 1) { std::memcpy (L + done, bufL.data(), (size_t) m * 4); std::memcpy (R + done, bufR.data(), (size_t) m * 4); done += m; }
        else
        {
            spareAt = spareCount = 0; const auto out = [&] (float l, float r) { spare[(size_t) spareCount * 2] = l; spare[(size_t) spareCount * 2 + 1] = r; ++spareCount; };
            for (int k = 0; k < m; ++k) { float a, b, e, f; upL.process (bufL[(size_t) k], a, b); upR.process (bufR[(size_t) k], e, f); if (factor == 2) { out (a, e); out (b, f); continue; } float p, q, r, s, p2, q2, r2, s2; upL2.process (a, p, q); upL2.process (b, r, s); upR2.process (e, p2, q2); upR2.process (f, r2, s2); out (p, p2); out (q, q2); out (r, r2); out (s, s2); }
        }
    }
    if (factor > 1) for (int i = 0; i < n; ++i) { L[i] = std::clamp (L[i], -1.f, 1.f); R[i] = std::clamp (R[i], -1.f, 1.f); }
    float peak = 0; for (int i = 0; i < n; ++i) peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i]))); loudness = std::max (peak, loudness.load() * 0.93f);
}
} // namespace ev
