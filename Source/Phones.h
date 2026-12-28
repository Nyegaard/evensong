// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Every sound a mouth can make here, as numbers: where the resonances of the throat sit, whether the voice is on, and what
// the air hisses against. The consonants start from Klatt's published tables (1980), the vowels from measured speech.
#include <array>
#include <string>
#include <vector>

namespace ev
{
enum PhoneId : short
{
    NoPhone = -1,
    // vowels
    IY, IH, EY, EH, AE, AA, AO, OW, UH, UW, AH, AX, ER, AY, AW, OY, EE, OH, AAH, OE, YY,
    // the ends that vowels glide to
    GlideI, GlideU,
    // consonants
    W, Y, R, L, M, N, NG, P, B, T, D, K, G, F, V, TH, DH, S, Z, SH, ZH, HH, CH, JH,
    TAP,                        // the r of Latin, Italian and Norwegian: the tip of the tongue touches once, and the mouth stays with the vowels
    kPhones
};

enum Manner : unsigned char { Vowel, Gliding, Nasal, Stop, Hiss, Breathing, Affricate };

// what the air hisses against, as two humps and everything above a limit
struct Hiss3 { float f1, w1, g1, f2, w2, g2, f3, g3; };

struct Phone
{
    const char* name;           // as you write it between [brackets]
    Manner manner;
    float f[5];                 // resonances of a grown man's throat, 17.5 cm. Others are scaled from it
    float b[3];                 // how wide the first three are
    float follow;               // consonants: how much the second resonance leans towards the vowel next to it
    float voice, breath, hiss;  // how much of each, 0 to 1
    float nose;                 // 0 to 1
    float ms;                   // how long it takes when sung at an ordinary speed
    float move;                 // ms: how fast the mouth gets there
    Hiss3 against;
    short glide;                // vowels in two halves: where they end
};
const Phone& phone (int);
int phoneNamed (const std::string&);

// one step of a song: what is sung on one note
struct Syllable
{
    static constexpr int kMost = 5;
    short onset[kMost] {}, coda[kMost] {}, vowel = AA;
    unsigned char onsets = 0, codas = 0;
    bool hold = false;          // "-": stay on the vowel before, just move the note
    bool inside = false;        // the word has begun before this one: "sanc-tus"
    bool light = false;         // the, of, and: nobody leans on these
    bool english = false;       // read as English: its vowels are said as English singers say them (diction::english)
    short after = NoPhone;      // somebody who joins on the vowel leaves the consonants out, but the mouth has come from here
    void join() { if (onsets > 0) after = onset[onsets - 1]; onsets = 0; }
    float more = 0;             // dB: how much more it weighs than it would by itself, for the company it is in (diction::weigh)
    float way = 0;              // seconds from the vowel before to this one, if they know (they do when they sing ahead)
    char shown[14] {};          // the letters it came from
};

// words into syllables. As in English, or every letter as it's spelled (Latin, Italian, Scandinavian, nonsense)
std::vector<Syllable> read (const std::string& utf8, bool english);
std::string spell (const Syllable&);                                    // "h-ah", for showing
std::vector<short> pronounce (const std::string& word, bool english);   // one word, for the tests
} // namespace ev
