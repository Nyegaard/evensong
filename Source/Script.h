// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// What the singers hold in their hands: the words, with the ones you corrected said your way, and where in the song each syllable falls.
#include "Engine.h"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace ev
{
// a word that came out wrong, and how it should be said instead: "ny-gord", or exact sounds, "[n ih] [g ao r]"
struct OwnWord { std::string word, sound; bool english = true; bool operator== (const OwnWord&) const = default; };
struct Token { std::string word; int first = 0, count = 0; };                       // a word of the text, and which syllables it became

std::string plainWord (const std::string&);                                         // small letters, nothing around them
std::vector<Syllable> readWords (const std::string& text, bool english, const std::vector<OwnWord>&, std::vector<Token>* words = nullptr);
const OwnWord* saidOf (const std::vector<OwnWord>&, const std::string& word);             // null: it is said the ordinary way

// "From here in the song on, start at this syllable": put there by hand, on a tile
struct Mark { double beat = 0; int verse = 0, word = 0; bool operator== (const Mark&) const = default; };

// Which syllable was sung where in the song. The audio side writes it down while the song plays, and looks it up when the song starts
// in the middle or comes round again. Counting is by syllable since the words began, so it still fits when you change the words
struct Where
{
    enum Kind : unsigned char { Slurred = 1, Begins = 2, ByKey = 4, ByMark = 8 };      // the vowel before goes on; the count starts here; its verse came from a key or a mark, not from the knob
    double beat = 0; int nth = 0; signed char verse = 0; unsigned char kind = 0;
};
class Places
{
public:
    static constexpr int kMost = 4096; static constexpr double kSame = 0.012;       // beats: closer than this is the same moment
    int count = 0; std::array<Where, kMost> place {};
    int from (double beat) const { return (int) (std::lower_bound (place.begin(), place.begin() + count, beat, [] (const Where& p, double b) { return p.beat < b; }) - place.begin()); }
    void sung (double since, const Where& p)      // what was written between the note before and this one is no longer true
    {
        const int a = from (std::min (since, p.beat - kSame)), b = from (p.beat + kSame); if (b == a) { if (count >= kMost) return; std::move_backward (place.begin() + a, place.begin() + count, place.begin() + count + 1); ++count; } else if (b > a + 1) { std::move (place.begin() + b, place.begin() + count, place.begin() + a + 1); count -= b - a - 1; } place[(size_t) a] = p;
    }
    void recount (const std::vector<Mark>& marks);                                  // the marks have moved: count again from each of them
    std::string written() const; void read (const std::string&);                    // for the project file
};
void tidy (std::vector<Mark>&);                                                     // in order, one for each moment, not too many
inline constexpr int kMarks = 64;
} // namespace ev
