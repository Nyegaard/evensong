// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// A whole sound: where every knob stands, and what they sing
#include "Script.h"
#include <string>

namespace ev
{
struct Words
{
    std::string text; bool english = true; Lane lane;
    bool operator== (const Words&) const = default;
};
struct Patch
{
    Values v = plainValues(); std::array<Words, kVerses> verse;
    std::vector<OwnWord> said; std::vector<Mark> marks;      // yours, and the song's: another sound leaves them alone
    bool operator== (const Patch&) const = default;
};
Songbook songbook (const Patch&);
Lane anyLane (Dice&);                // one nobody has heard
Lane plainLane();                    // a rhythm that suits anything

// "x..x-.2.": x sings, X loudly, o softly, - holds on, . rests, 2 3 4 say it that many times within the step
Lane laneFrom (const char* steps, std::initializer_list<int> moves = {}, std::initializer_list<int> sizes = {});

enum Phrase { Fits, SlowChords, Stabs, Tune, BassLine, LongChord, LongNote, Carol, Holy, kPhrases };
inline double phraseBeats (int which) { return which == Carol ? 48.0 : which == Holy ? 32.0 : 16.0; }      // then it starts over

struct Preset { const char *group, *name, *about; int play; void (*make) (Patch&); };
const std::vector<Preset>& presets();
Patch presetPatch (int);
struct Conjured { Patch patch; std::string about; int play = SlowChords; };
Conjured conjure (Dice&);
float loudnessOf (const Patch&, int phrase);         // in LUFS or close to it, by singing it quickly where nobody hears it

struct PhraseNote { double at, len; int note; float vel; };
const std::vector<PhraseNote>& phraseOf (int);       // sixteen beats, round and round
} // namespace ev
