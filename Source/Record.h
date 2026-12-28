// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// What you can take along into your song: the last thing they sang, sung once more by a choir of its own, faster than you could listen, so
// nothing you hear is disturbed. As it was, as a loop, every singer by themselves, or as notes. No JUCE.
#include "Patch.h"
#include <atomic>

namespace ev
{
// what came in, as it came in. at: seconds, beat: where in the song. nth: the syllable this key began with (counted since the words began), -1 when it didn't begin one
struct Played
{
    enum Kind : unsigned char { Off, On, BendTo, WheelTo, PressTo, PedalTo, Drum, Cut };       // Cut: the song started, stopped or jumped
    double at = 0, beat = 0; float value = 0, bpm = 120; int nth = -1; short note = 0; unsigned char kind = On; signed char verse = 0; bool running = false;
};
struct Session
{
    Patch patch; double rate = 44100, bpm = 120, beat = 0, beats = 4; bool running = false; std::vector<Played> events;      // beat: where in the song it begins, on a bar. beats: how long, in whole bars. events: their at counts from there
    std::uint64_t print() const;                                                                                    // two that are alike sound alike
};
Session sessionFrom (std::vector<Played> log, double now, double barBeats);                    // the last thing that was sung, from the first key of it. No events: nothing was
Session sessionOf (int phrase, double bpm);                                                     // one of the phrases that Play plays

struct Take { std::vector<float> l, r; int singer = -1; bool empty() const { return l.empty(); } float peak() const; };
struct Sung { double beat = 0, length = 0; int note = 60; float vel = 0.8f; int channel = 1; };
using Halt = std::atomic<bool>;                                                                 // set it, and the recording is given up: nothing comes back
enum TakeKind { WithItsRoom, AsLoop, EachAlone, kTakes };
std::vector<Take> record (const Session&, int kind, const Halt* = nullptr, std::vector<Sung>* notes = nullptr);
bool heard (const Values&, int singer);                                                         // is this one on, not silenced, and not outshone by somebody's solo?
void quieten (Values&);                                                                         // turns down everybody who isn't heard. At once, also in the middle of a note
} // namespace ev
