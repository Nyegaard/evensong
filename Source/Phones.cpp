// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Phones.h"
#include "Diction.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <unordered_map>

namespace ev
{
// ------------------------------------------------------------------ the table
// Fitted to the hiss of English as it is sung (medians of the men in the Larynx Microphone set and VocalSet; women's lie higher by the size of the mouth)
static constexpr Hiss3 kNo { 2000, 2000, 0, 6000, 4000, 0, 9000, 0 };
static constexpr Hiss3 kS  { 4403, 20000, -2.456f, 7451, 4090, 2.876f, 13000, 1.5f };
static constexpr Hiss3 kZ  { 2374, 20000, -1.12f, 7605, 3900, 1.792f, 13000, 0.985f };
static constexpr Hiss3 kSh { 300, 365, 0.05f, 3700, 1500, 0.68f, 12000, 1.30f };
static constexpr Hiss3 kCh { 300, 1500, 0.20f, 3050, 700, 1.30f, 12000, 0.90f };
static constexpr Hiss3 kFf { 300, 5250, 0.32f, 9150, 4950, 0.31f, 12000, 0.41f };
static constexpr Hiss3 kTh { 300, 5150, 0.33f, 9000, 9000, 0.27f, 11500, 0.25f };
static constexpr Hiss3 kVv { 300, 5250, 0.18f, 9150, 4950, 0.17f, 12000, 0.22f };
static constexpr Hiss3 kDh { 300, 5250, 0.18f, 9150, 4950, 0.17f, 12000, 0.17f };
static constexpr Hiss3 kP  { 300, 300, 1.00f, 2500, 1050, 0.06f, 12000, 0.10f };
static constexpr Hiss3 kT  { 300, 1550, 0.55f, 4800, 4050, 0.98f, 12000, 1.00f };
static constexpr Hiss3 kKk { 1900, 700, 1.00f, 3900, 800, 0.08f, 10000, 0 };          // the first hump follows the vowel, see Diction.h

static const Phone kTable[kPhones] =
{
    // name   manner  resonances                       widths            follow voice breath hiss  nose  ms   move  hiss  glide
    { "iy",  Vowel,  { 305, 2080, 2620, 3420, 4300 }, { 52, 90, 160 },  0,     1,    0.0f, 0,    0,    0,   48,   kNo, NoPhone },
    { "ih",  Vowel,  { 410, 1880, 2500, 3400, 4300 }, { 55, 90, 140 },  0,     1,    0.0f, 0,    0,    0,   45,   kNo, NoPhone },
    { "ey",  Vowel,  { 475, 1840, 2500, 3400, 4300 }, { 58, 90, 150 },  0,     1,    0.0f, 0,    0,    0,   48,   kNo, GlideI },
    { "eh",  Vowel,  { 535, 1690, 2440, 3400, 4300 }, { 62, 90, 140 },  0,     1,    0.0f, 0,    0,    0,   45,   kNo, NoPhone },
    { "ae",  Vowel,  { 680, 1620, 2460, 3400, 4300 }, { 72, 100, 150 }, 0,     1,    0.0f, 0,    0,    0,   48,   kNo, NoPhone },
    { "aa",  Vowel,  { 700, 1110, 2600, 3400, 4300 }, { 74, 74, 130 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, NoPhone },
    { "ao",  Vowel,  { 590, 880, 2600, 3380, 4250 },  { 66, 72, 120 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, NoPhone },
    { "ow",  Vowel,  { 500, 960, 2540, 3360, 4250 },  { 60, 72, 110 },  0,     1,    0.0f, 0,    0,    0,   52,   kNo, GlideU },
    { "uh",  Vowel,  { 455, 1050, 2440, 3340, 4250 }, { 58, 78, 110 },  0,     1,    0.0f, 0,    0,    0,   46,   kNo, NoPhone },
    { "uw",  Vowel,  { 340, 930, 2400, 3300, 4200 },  { 56, 78, 110 },  0,     1,    0.0f, 0,    0,    0,   54,   kNo, NoPhone },
    { "ah",  Vowel,  { 640, 1210, 2540, 3400, 4300 }, { 70, 78, 130 },  0,     1,    0.0f, 0,    0,    0,   46,   kNo, NoPhone },
    { "ax",  Vowel,  { 500, 1430, 2450, 3400, 4300 }, { 62, 85, 130 },  0,     1,    0.0f, 0,    0,    0,   42,   kNo, NoPhone },
    { "er",  Vowel,  { 480, 1330, 1710, 3300, 4200 }, { 60, 80, 105 },  0,     1,    0.0f, 0,    0,    0,   54,   kNo, NoPhone },
    { "ay",  Vowel,  { 700, 1190, 2540, 3400, 4300 }, { 74, 80, 130 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, GlideI },
    { "aw",  Vowel,  { 700, 1210, 2540, 3400, 4300 }, { 74, 80, 130 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, GlideU },
    { "oy",  Vowel,  { 550, 880, 2560, 3380, 4250 },  { 64, 74, 120 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, GlideI },
    { "ee",  Vowel,  { 535, 1730, 2460, 3400, 4300 }, { 60, 90, 145 },  0,     1,    0.0f, 0,    0,    0,   48,   kNo, NoPhone },
    { "oh",  Vowel,  { 500, 860, 2580, 3360, 4250 },  { 60, 72, 110 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, NoPhone },
    { "a",   Vowel,  { 715, 1270, 2560, 3400, 4300 }, { 74, 80, 130 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, NoPhone },
    { "oe",  Vowel,  { 395, 1470, 2190, 3300, 4250 }, { 56, 85, 120 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, NoPhone },
    { "yy",  Vowel,  { 300, 1720, 2130, 3300, 4250 }, { 54, 88, 130 },  0,     1,    0.0f, 0,    0,    0,   50,   kNo, NoPhone },

    { "",    Vowel,  { 330, 2110, 2630, 3420, 4300 }, { 55, 90, 150 },  0,     1,    0.0f, 0,    0,    105, 62,   kNo, NoPhone },
    { "",    Vowel,  { 380, 900, 2440, 3340, 4250 },  { 56, 78, 110 },  0,     1,    0.0f, 0,    0,    105, 62,   kNo, NoPhone },

    { "w",   Gliding,{ 290, 640, 2150, 3200, 4200 },  { 50, 80, 90 },   0.05f, 0.62f, 0, 0, 0, 70, 42, kNo, NoPhone },
    { "y",   Gliding,{ 262, 2150, 3000, 3600, 4400 }, { 45, 120, 200 }, 0.05f, 0.55f, 0, 0, 0, 61, 40, kNo, NoPhone },
    { "r",   Gliding,{ 325, 1120, 1480, 3200, 4200 }, { 60, 90, 110 },  0.12f, 0.708f, 0, 0, 0, 66, 38, kNo, NoPhone },
    { "l",   Gliding,{ 335, 1120, 2820, 3400, 4300 }, { 60, 110, 230 }, 0.15f, 0.75f, 0, 0, 0.12f, 62, 24, kNo, NoPhone },
    { "m",   Nasal,  { 260, 1000, 2130, 3250, 4200 }, { 70, 170, 200 }, 0.10f, 1.0f, 0, 0, 1, 70, 20, kNo, NoPhone },
    { "n",   Nasal,  { 300, 1500, 2470, 3350, 4250 }, { 145, 220, 240 }, 0.15f, 0.8f, 0, 0, 1, 62, 20, kNo, NoPhone },
    { "ng",  Nasal,  { 300, 1900, 2350, 3350, 4250 }, { 70, 240, 240 }, 0.35f, 0.65f, 0, 0, 1, 92, 24, kNo, NoPhone },
    { "p",   Stop,   { 320, 800, 2150, 3250, 4200 },  { 190, 150, 220 },0.42f, 0, 0.3f, 0.16f, 0, 52, 20, kP, NoPhone },
    { "b",   Stop,   { 215, 750, 2150, 3250, 4200 },  { 60, 110, 130 }, 0.42f, 0.17f, 0, 0.16f, 0, 46, 18, kP, NoPhone },
    { "t",   Stop,   { 340, 1760, 2620, 3450, 4300 }, { 190, 130, 220 },0.36f, 0, 0.66f, 0.37f, 0, 56, 20, kT, NoPhone },
    { "d",   Stop,   { 215, 1760, 2620, 3450, 4300 }, { 60, 100, 170 }, 0.36f, 0.17f, 0, 0.37f, 0, 46, 18, kT, NoPhone },
    { "k",   Stop,   { 320, 1900, 2500, 3400, 4300 }, { 190, 160, 260 },0.78f, 0, 0.45f, 0.35f, 0, 60, 24, kKk, NoPhone },
    { "g",   Stop,   { 215, 1900, 2500, 3400, 4300 }, { 60, 150, 250 }, 0.78f, 0.17f, 0, 0.35f, 0, 48, 22, kKk, NoPhone },
    { "f",   Hiss,   { 340, 1050, 2100, 3300, 4250 }, { 160, 120, 150 },0.40f, 0, 0.05f, 0.25f, 0, 104, 26, kFf, NoPhone },
    { "v",   Hiss,   { 245, 1050, 2100, 3300, 4250 }, { 60, 100, 130 }, 0.40f, 0.212f, 0, 0.15f, 0, 73, 24, kVv, NoPhone },
    { "th",  Hiss,   { 330, 1340, 2540, 3400, 4300 }, { 160, 100, 200 },0.36f, 0, 0.05f, 0.16f, 0, 96, 26, kTh, NoPhone },
    { "dh",  Hiss,   { 270, 1340, 2540, 3400, 4300 }, { 60, 90, 170 },  0.36f, 0.15f, 0, 0.19f, 0, 62, 24, kDh, NoPhone },
    { "s",   Hiss,   { 325, 1520, 2560, 3450, 4300 }, { 170, 90, 200 }, 0.32f, 0, 0.04f, 0.6f, 0, 100, 26, kS, NoPhone },
    { "z",   Hiss,   { 245, 1520, 2560, 3450, 4300 }, { 65, 80, 180 },  0.32f, 0.38f, 0, 0.38f, 0, 80, 26, kZ, NoPhone },
    { "sh",  Hiss,   { 310, 1840, 2700, 3450, 4300 }, { 170, 100, 280 },0.22f, 0, 0.05f, 0.72f, 0, 112, 30, kSh, NoPhone },
    { "zh",  Hiss,   { 260, 1840, 2700, 3450, 4300 }, { 65, 90, 260 },  0.22f, 0.703f, 0, 0.4f, 0, 84, 30, kSh, NoPhone },
    { "h",   Breathing,{ 0, 0, 0, 0, 0 },               { 190, 130, 180 },1.00f, 0,    0.4f, 0.02f, 0,  82,  30,   kFf,  NoPhone },
    { "ch",  Affricate, { 330, 1800, 2750, 3450, 4300 }, { 180, 90, 280 }, 0.22f, 0, 0.08f, 0.5f, 0, 88, 26, kCh, NoPhone },
    { "jh",  Affricate, { 250, 1800, 2750, 3450, 4300 }, { 60, 80, 270 },  0.22f, 0.16f, 0, 0.458f, 0, 45, 26, kCh, NoPhone },
    { "rr",  Gliding,{ 330, 1600, 2500, 3400, 4300 }, { 80, 120, 180 }, 0.50f, 0.30f, 0, 0, 0, 30, 9, kNo, NoPhone },
};
#if defined (EV_TUNE)       // experiments: every number of the table can come from the file, "z.voice 0.4"
} // namespace ev
#include "Diction.h"
namespace ev
{
static const std::array<Phone, kPhones>& tunedTable()
{
    static const std::array<Phone, kPhones> all = []
    {
        std::array<Phone, kPhones> a; for (int i = 0; i < kPhones; ++i)
        {
            Phone q = kTable[i]; const std::string n = std::string (q.name) + "."; const auto t = [&] (const char* what, float v) { return tuned (n + what, v); }; Hiss3 h = q.against;
            for (int k = 0; k < 5; ++k) q.f[k] = t (("f" + std::to_string (k + 1)).c_str(), q.f[k]); for (int k = 0; k < 3; ++k) q.b[k] = t (("b" + std::to_string (k + 1)).c_str(), q.b[k]);
            q.voice = t ("voice", q.voice); q.breath = t ("breath", q.breath); q.hiss = t ("hiss", q.hiss); q.nose = t ("nose", q.nose); q.ms = t ("ms", q.ms); q.move = t ("move", q.move); h.g1 = t ("g1", h.g1); h.g2 = t ("g2", h.g2); h.g3 = t ("g3", h.g3); h.f2 = t ("h2", h.f2); h.w2 = t ("w2", h.w2); h.f1 = t ("h1", h.f1); h.w1 = t ("w1", h.w1); h.f3 = t ("h3", h.f3); q.against = h; a[(size_t) i] = q;
        }
        return a;
    }();
    return all;
}
const Phone& phone (int p) { return tunedTable()[(size_t) (p >= 0 && p < kPhones ? p : (int) AX)]; }
#else
const Phone& phone (int p) { return kTable[p >= 0 && p < kPhones ? p : (int) AX]; }
#endif

int phoneNamed (const std::string& s)
{
    static const std::map<std::string, int> also { { "i", IY }, { "e", EE }, { "o", OH }, { "u", UW }, { "oo", UW }, { "ee", IY }, { "uu", UH }, { "aah", AAH }, { "ooh", UW }, { "hh", HH }, { "j", JH }, { "c", K }, { "q", K }, { "eu", OE } };
    if (s.empty()) return NoPhone;
    for (int i = 0; i < kPhones; ++i) if (s == kTable[i].name) return i;
    const auto it = also.find (s); return it == also.end() ? (int) NoPhone : it->second;
}
static bool isVowel (int p) { return p >= 0 && p <= YY; }

// ------------------------------------------------------------------ English, a letter at a time
// The idea and the notation are those of the US Navy's 1976 rules: what stands to the left, the letters, what stands to the
// right, and how it sounds. # some vowels, : any consonants, ^ one consonant, . a voiced one, + one of e i y, % an ending
// (e er es ed ing ely), & one of s c g z x j ch sh, @ one of t s r d l z n j th ch sh, _ the edge of a word.
struct Rule { const char *left, *text, *right, *sound; };
static const Rule kA[] = { { "", "a", "_", "ax" }, { "_", "are", "_", "aa r" }, { "_", "ar", "o", "ax r" }, { "", "ar", "#", "eh r" }, { "^", "as", "#", "ey s" }, { "", "a", "wa", "ax" }, { "", "aw", "", "ao" }, { "_:", "any", "", "eh n iy" }, { "", "a", "^+#", "ey" }, { "#:", "ally", "", "ax l iy" }, { "_", "al", "#", "ax l" }, { "", "again", "", "ax g eh n" }, { "#:", "ag", "e", "ih jh" }, { "", "a", "^+:#", "ae" }, { "_:", "a", "^+_", "ey" }, { "", "a", "^%", "ey" }, { "_", "arr", "", "ax r" }, { "", "arr", "", "ae r" }, { "_:", "ar", "_", "aa r" }, { "", "ar", "_", "er" }, { "", "ar", "", "aa r" }, { "", "air", "", "eh r" }, { "", "ai", "", "ey" }, { "", "ay", "", "ey" }, { "", "au", "", "ao" }, { "#:", "al", "_", "ax l" }, { "#:", "als", "_", "ax l z" }, { "", "alk", "", "ao k" }, { "", "al", "^", "ao l" }, { "_:", "able", "", "ey b ax l" }, { "", "able", "", "ax b ax l" }, { "", "ang", "+", "ey n jh" }, { "", "ah", "", "aa" }, { "", "a", "", "ae" } };
static const Rule kB[] = { { "_", "be", "^#", "b ih" }, { "", "being", "", "b iy ih ng" }, { "_", "both", "_", "b ow th" }, { "_", "bus", "#", "b ih z" }, { "", "buil", "", "b ih l" }, { "", "bb", "", "b" }, { "m", "b", "_", "" }, { "", "b", "", "b" } };
static const Rule kC[] = { { "_", "ch", "^", "k" }, { "^e", "ch", "", "k" }, { "", "ch", "", "ch" }, { "_s", "ci", "#", "s ay" }, { "", "ci", "a", "sh" }, { "", "ci", "o", "sh" }, { "", "ci", "en", "sh" }, { "", "cc", "+", "k s" }, { "", "c", "+", "s" }, { "", "ck", "", "k" }, { "", "cc", "", "k" }, { "", "com", "%", "k ah m" }, { "", "c", "", "k" } };
static const Rule kD[] = { { "#:", "ded", "_", "d ih d" }, { ".e", "d", "_", "d" }, { "#:^e", "d", "_", "t" }, { "_", "de", "^#", "d ih" }, { "_", "do", "_", "d uw" }, { "_", "does", "", "d ah z" }, { "_", "doing", "", "d uw ih ng" }, { "_", "dow", "", "d aw" }, { "", "du", "a", "jh uw" }, { "", "dd", "", "d" }, { "", "dge", "", "jh" }, { "", "dg", "", "jh" }, { "", "d", "", "d" } };
static const Rule kE[] = { { "#:", "e", "_", "" }, { "'^:", "e", "_", "" }, { "_:", "e", "_", "iy" }, { "#", "ed", "_", "d" }, { "#:", "e", "d_", "" }, { "", "ev", "er", "eh v" }, { "", "e", "^%", "iy" }, { "", "eri", "#", "iy r iy" }, { "", "eri", "", "eh r ih" }, { "#:", "er", "#", "er" }, { "", "er", "#", "eh r" }, { "", "er", "", "er" }, { "_", "even", "", "iy v ax n" }, { "#:", "e", "w", "" }, { "@", "ew", "", "uw" }, { "", "ew", "", "y uw" }, { "", "e", "o", "iy" }, { "#:&", "es", "_", "ih z" }, { "#:", "e", "s_", "" }, { "#:", "ely", "_", "l iy" }, { "#:", "ement", "", "m ax n t" }, { "", "eful", "", "f ax l" }, { "", "ee", "", "iy" }, { "", "earn", "", "er n" }, { "_", "ear", "^", "er" }, { "", "ead", "", "eh d" }, { "#:", "ea", "_", "iy ax" }, { "", "ea", "su", "eh" }, { "", "ea", "", "iy" }, { "", "eigh", "", "ey" }, { "", "ei", "", "iy" }, { "_", "eye", "", "ay" }, { "", "ey", "", "iy" }, { "", "eu", "", "y uw" }, { "", "eh", "", "eh" }, { "", "e", "", "eh" } };
static const Rule kF[] = { { "", "ful", "", "f ax l" }, { "", "ff", "", "f" }, { "", "f", "", "f" } };
static const Rule kG[] = { { "", "giv", "", "g ih v" }, { "_", "g", "i^", "g" }, { "", "ge", "t", "g eh" }, { "su", "gges", "", "g jh eh s" }, { "", "gg", "", "g" }, { "_b#", "g", "", "g" }, { "", "g", "+", "jh" }, { "", "great", "", "g r ey t" }, { "#", "gh", "", "" }, { "_", "gn", "", "n" }, { "", "gn", "_", "n" }, { "", "g", "", "g" } };
static const Rule kH[] = { { "_", "hav", "", "h ae v" }, { "_", "here", "", "h iy r" }, { "_", "hour", "", "aw er" }, { "", "how", "", "h aw" }, { "", "h", "#", "h" }, { "", "h", "", "" } };
static const Rule kI[] = { { "_", "in", "", "ih n" }, { "_", "i", "_", "ay" }, { "", "in", "d_", "ay n" }, { "", "ier", "", "iy er" }, { "#:r", "ied", "", "iy d" }, { "", "ied", "_", "ay d" }, { "", "ien", "", "iy eh n" }, { "", "ie", "t", "ay eh" }, { "_:", "ie", "_", "ay" }, { "_:", "i", "%", "ay" }, { "", "i", "%", "iy" }, { "", "ie", "", "iy" }, { "", "i", "^+:#", "ih" }, { "", "ir", "#", "ay r" }, { "", "iz", "%", "ay z" }, { "", "is", "%", "ay z" }, { "", "i", "d%", "ay" }, { "+^", "i", "^+", "ih" }, { "", "i", "t%", "ay" }, { "#:^", "i", "^+", "ih" }, { "", "i", "^+", "ay" }, { "", "ir", "", "er" }, { "", "igh", "", "ay" }, { "", "ild", "", "ay l d" }, { "", "ign", "_", "ay n" }, { "", "ign", "^", "ay n" }, { "", "ign", "%", "ay n" }, { "", "ique", "", "iy k" }, { "", "i", "", "ih" } };
static const Rule kJ[] = { { "", "j", "", "jh" } };
static const Rule kK[] = { { "_", "k", "n", "" }, { "", "kk", "", "k" }, { "", "k", "", "k" } };
static const Rule kL[] = { { "", "lo", "c#", "l ow" }, { "l", "l", "", "" }, { "#:^", "l", "%", "ax l" }, { "", "lead", "", "l iy d" }, { "", "ll", "", "l" }, { "", "l", "", "l" } };
static const Rule kM[] = { { "", "mov", "", "m uw v" }, { "", "mm", "", "m" }, { "", "m", "", "m" } };
static const Rule kN[] = { { "e", "ng", "+", "n jh" }, { "", "ng", "r", "ng g" }, { "", "ng", "#", "ng g" }, { "", "ngl", "%", "ng g ax l" }, { "", "ng", "", "ng" }, { "", "nk", "", "ng k" }, { "_", "now", "_", "n aw" }, { "", "nn", "", "n" }, { "", "n", "", "n" } };
static const Rule kO[] = { { "", "of", "_", "ax v" }, { "", "orough", "", "er ow" }, { "#:", "or", "_", "er" }, { "#:", "ors", "_", "er z" }, { "", "or", "", "ao r" }, { "_", "one", "", "w ah n" }, { "", "ow", "", "ow" }, { "_", "over", "", "ow v er" }, { "", "ov", "", "ah v" }, { "", "o", "^%", "ow" }, { "", "o", "^en", "ow" }, { "", "o", "^i#", "ow" }, { "", "ol", "d", "ow l" }, { "", "ought", "", "ao t" }, { "", "ough", "", "ah f" }, { "_", "ou", "", "aw" }, { "h", "ou", "s#", "aw" }, { "", "ous", "", "ax s" }, { "", "our", "", "ao r" }, { "", "ould", "", "uh d" }, { "^", "ou", "^l", "ah" }, { "", "oup", "", "uw p" }, { "", "ou", "", "aw" }, { "", "oy", "", "oy" }, { "", "oing", "", "ow ih ng" }, { "", "oi", "", "oy" }, { "", "oor", "", "ao r" }, { "", "ook", "", "uh k" }, { "", "ood", "", "uh d" }, { "", "oo", "", "uw" }, { "", "o", "e", "ow" }, { "", "o", "_", "ow" }, { "", "oa", "", "ow" }, { "_", "only", "", "ow n l iy" }, { "_", "once", "", "w ah n s" }, { "", "on't", "", "ow n t" }, { "c", "o", "n", "aa" }, { "", "o", "ng", "ao" }, { "_:^", "o", "n", "ah" }, { "i", "on", "", "ax n" }, { "#:", "on", "_", "ax n" }, { "#^", "on", "", "ax n" }, { "", "o", "st_", "ow" }, { "", "of", "^", "ao f" }, { "", "other", "", "ah dh er" }, { "", "oss", "_", "ao s" }, { "#:^", "om", "", "ah m" }, { "", "oh", "", "ow" }, { "", "o", "", "aa" } };
static const Rule kP_[] = { { "", "ph", "", "f" }, { "", "peop", "", "p iy p" }, { "", "pow", "", "p aw" }, { "", "put", "_", "p uh t" }, { "", "pp", "", "p" }, { "_", "ps", "", "s" }, { "", "p", "", "p" } };
static const Rule kQ[] = { { "", "quar", "", "k w ao r" }, { "", "qu", "", "k w" }, { "", "q", "", "k" } };
static const Rule kR[] = { { "_", "re", "^#", "r iy" }, { "", "rr", "", "r" }, { "", "rh", "", "r" }, { "", "r", "", "r" } };
static const Rule kS_[] = { { "", "sh", "", "sh" }, { "#", "sion", "", "zh ax n" }, { "", "some", "", "s ah m" }, { "#", "sur", "#", "zh er" }, { "", "sur", "#", "sh er" }, { "#", "su", "#", "zh uw" }, { "#", "ssu", "#", "sh uw" }, { "#", "sed", "_", "z d" }, { "#", "s", "#", "z" }, { "", "said", "", "s eh d" }, { "^", "sion", "", "sh ax n" }, { "", "ss", "", "s" }, { ".", "s", "_", "z" }, { "#:.e", "s", "_", "z" }, { "#:^#", "s", "_", "s" }, { "u", "s", "_", "s" }, { "_:#", "s", "_", "z" }, { "_", "sch", "", "s k" }, { "", "s", "c+", "" }, { "#", "sm", "", "z ax m" }, { "", "s", "", "s" } };
static const Rule kT_[] = { { "_", "the", "_", "dh ax" }, { "", "to", "_", "t uw" }, { "", "that", "_", "dh ae t" }, { "_", "this", "_", "dh ih s" }, { "_", "they", "", "dh ey" }, { "_", "there", "", "dh eh r" }, { "", "ther", "", "dh er" }, { "", "their", "", "dh eh r" }, { "_", "than", "_", "dh ae n" }, { "_", "them", "_", "dh eh m" }, { "_", "these", "_", "dh iy z" }, { "_", "then", "", "dh eh n" }, { "", "through", "", "th r uw" }, { "", "those", "", "dh ow z" }, { "", "though", "_", "dh ow" }, { "_", "thus", "", "dh ah s" }, { "", "th", "", "th" }, { "#:", "ted", "_", "t ih d" }, { "s", "ti", "#n", "ch" }, { "", "ti", "o", "sh" }, { "", "ti", "a", "sh" }, { "", "tien", "", "sh ax n" }, { "", "tur", "#", "ch er" }, { "", "tu", "a", "ch uw" }, { "_", "two", "", "t uw" }, { "", "tch", "", "ch" }, { "", "tt", "", "t" }, { "", "t", "", "t" } };
static const Rule kU[] = { { "_", "un", "i", "y uw n" }, { "_", "un", "", "ah n" }, { "_", "upon", "", "ax p ao n" }, { "@", "ur", "#", "uh r" }, { "", "ur", "#", "y uh r" }, { "", "ur", "", "er" }, { "", "u", "^_", "ah" }, { "", "u", "^^", "ah" }, { "", "uy", "", "ay" }, { "_g", "u", "#", "" }, { "g", "u", "%", "" }, { "g", "u", "#", "w" }, { "#n", "u", "", "y uw" }, { "@", "u", "", "uw" }, { "", "uh", "", "ah" }, { "", "u", "", "y uw" } };
static const Rule kV[] = { { "", "view", "", "v y uw" }, { "", "v", "", "v" } };
static const Rule kW[] = { { "_", "were", "", "w er" }, { "", "wa", "s", "w aa" }, { "", "wa", "t", "w aa" }, { "", "where", "", "w eh r" }, { "", "what", "", "w ah t" }, { "", "whol", "", "h ow l" }, { "", "who", "", "h uw" }, { "", "wh", "", "w" }, { "", "war", "", "w ao r" }, { "", "wor", "^", "w er" }, { "", "wr", "", "r" }, { "", "wa", "nt", "w aa" }, { "", "w", "", "w" } };
static const Rule kX[] = { { "_", "x", "", "z" }, { "", "x", "", "k s" } };
static const Rule kY_[] = { { "", "young", "", "y ah ng" }, { "_", "you", "", "y uw" }, { "_", "yes", "", "y eh s" }, { "_", "y", "", "y" }, { "#:^", "y", "_", "iy" }, { "#:^", "y", "i", "iy" }, { "_:", "y", "_", "ay" }, { "_:", "y", "#", "ay" }, { "_:", "y", "^+:#", "ih" }, { "_:", "y", "^#", "ay" }, { "", "y", "", "ih" } };
static const Rule kZ_[] = { { "", "zz", "", "z" }, { "", "z", "", "z" } };

struct Book { const Rule* r; size_t n; };
template <size_t N> static Book book (const Rule (&r)[N]) { return { r, N }; }
static Book rulesFor (char c)
{
    static const Book all[26] = { book (kA), book (kB), book (kC), book (kD), book (kE), book (kF), book (kG), book (kH), book (kI), book (kJ), book (kK), book (kL), book (kM), book (kN), book (kO), book (kP_), book (kQ), book (kR), book (kS_), book (kT_), book (kU), book (kV), book (kW), book (kX), book (kY_), book (kZ_) };
    return all[c - 'a'];
}
static bool vowelLetter (char c) { return std::strchr ("aeiouy", c) != nullptr && c != 0; }
static bool consonantLetter (char c) { return c >= 'a' && c <= 'z' && ! vowelLetter (c); }

// w has a _ at both ends. at: the letter next to the text, dir: which way
static bool fits (const std::string& w, int at, const char* pattern, int dir)
{
    const int n = (int) std::strlen (pattern); const auto letter = [&] (int i) { return i >= 0 && i < (int) w.size() ? w[(size_t) i] : '_'; };
    for (int k = 0; k < n; ++k)
    {
        const char p = pattern[dir > 0 ? k : n - 1 - k]; const char c = letter (at);
        if (std::isalpha ((unsigned char) p) || p == '\'' || p == '_') { if (c != p) return false; at += dir; }
        else if (p == '#') { if (! vowelLetter (c)) return false; while (vowelLetter (letter (at))) at += dir; }
        else if (p == ':') { while (consonantLetter (letter (at))) at += dir; }
        else if (p == '^') { if (! consonantLetter (c)) return false; at += dir; }
        else if (p == '.') { if (std::strchr ("bdvgjlmnrwz", c) == nullptr || c == 0) return false; at += dir; }
        else if (p == '+') { if (c != 'e' && c != 'i' && c != 'y') return false; at += dir; }
        else if (p == '&') { if (c == 'h' && (letter (at + dir) == 'c' || letter (at + dir) == 's')) at += 2 * dir; else if (std::strchr ("scgzxj", c) != nullptr) at += dir; else return false; }
        else if (p == '@') { if (c == 'h' && std::strchr ("tcs", letter (at + dir)) != nullptr) at += 2 * dir; else if (std::strchr ("tsrdlznj", c) != nullptr) at += dir; else return false; }
        else if (p == '%')      // only ever to the right
        {
            if (c == 'i' && letter (at + 1) == 'n' && letter (at + 2) == 'g') at += 3;
            else if (c == 'e') { ++at; const char d = letter (at); if (d == 'l' && letter (at + 1) == 'y') at += 2; else if (d == 'r' || d == 's' || d == 'd') ++at; else if (d != '_') return false; }
            else return false;
        }
    }
    return true;
}

struct Said { short phone; int from; };       // from: the letter it started at

static std::vector<short> phonesOf (const char* s)
{
    std::vector<short> v; std::string one; for (const char* c = s;; ++c) { if (*c == ' ' || *c == 0) { if (! one.empty()) if (const int p = phoneNamed (one); p >= 0) v.push_back ((short) p); one.clear(); if (*c == 0) break; } else one += *c; } return v;
}

static std::vector<Said> byRule (const std::string& word)
{
    std::vector<Said> out; const std::string w = "_" + word + "_"; size_t i = 1;
    while (i + 1 < w.size())
    {
        const char c = w[i]; if (c < 'a' || c > 'z') { ++i; continue; }
        const Book b = rulesFor (c); bool done = false;
        for (size_t r = 0; r < b.n && ! done; ++r)
        {
            const auto& q = b.r[r]; const size_t n = std::strlen (q.text);
            if (w.compare (i, n, q.text) != 0 || ! fits (w, (int) i - 1, q.left, -1) || ! fits (w, (int) (i + n), q.right, 1)) continue;
            for (short p : phonesOf (q.sound)) out.push_back ({ p, (int) i - 1 });
            i += n; done = true;
        }
        if (! done) ++i;
    }
    return out;
}

// words the rules get wrong, and that songs are full of. A dot parts the syllables
static const std::unordered_map<std::string, const char*>& known()
{
    static const std::unordered_map<std::string, const char*> m
    {
        { "love", "l ah v" }, { "loves", "l ah v z" }, { "loved", "l ah v d" }, { "lover", "l ah . v er" }, { "loving", "l ah . v ih ng" }, { "above", "ax . b ah v" }, { "dove", "d ah v" }, { "come", "k ah m" }, { "comes", "k ah m z" }, { "coming", "k ah . m ih ng" }, { "become", "b ih . k ah m" }, { "some", "s ah m" }, { "done", "d ah n" }, { "gone", "g ao n" }, { "none", "n ah n" }, { "won", "w ah n" }, { "son", "s ah n" }, { "ton", "t ah n" },
        { "one", "w ah n" }, { "ones", "w ah n z" }, { "once", "w ah n s" }, { "someone", "s ah m . w ah n" }, { "everyone", "eh v . r iy . w ah n" }, { "anyone", "eh . n iy . w ah n" }, { "alone", "ax . l ow n" }, { "a", "ax" }, { "an", "ae n" }, { "the", "dh ax" }, { "of", "ax v" }, { "to", "t uw" }, { "do", "d uw" }, { "who", "h uw" }, { "you", "y uw" }, { "your", "y ao r" }, { "you're", "y ao r" }, { "yours", "y ao r z" }, { "youre", "y ao r" },
        { "i'm", "ay m" }, { "i'll", "ay l" }, { "i've", "ay v" }, { "i'd", "ay d" }, { "it's", "ih t s" }, { "don't", "d ow n t" }, { "dont", "d ow n t" }, { "won't", "w ow n t" }, { "can't", "k ae n t" }, { "cant", "k ae n t" }, { "you'll", "y uw l" }, { "we'll", "w iy l" }, { "we're", "w iy r" }, { "they're", "dh eh r" }, { "isn't", "ih . z ax n t" }, { "ain't", "ey n t" }, { "gonna", "g ah . n ax" }, { "wanna", "w aa . n ax" }, { "gotta", "g aa . t ax" }, { "let's", "l eh t s" },
        { "was", "w ah z" }, { "is", "ih z" }, { "his", "h ih z" }, { "as", "ae z" }, { "has", "h ae z" }, { "says", "s eh z" }, { "said", "s eh d" }, { "are", "aa r" }, { "were", "w er" }, { "where", "w eh r" }, { "there", "dh eh r" }, { "here", "h iy r" }, { "hear", "h iy r" }, { "heard", "h er d" }, { "heart", "h aa r t" }, { "hearts", "h aa r t s" }, { "earth", "er th" }, { "learn", "l er n" }, { "tear", "t iy r" }, { "tears", "t iy r z" }, { "wear", "w eh r" }, { "bear", "b eh r" }, { "fear", "f iy r" }, { "near", "n iy r" }, { "dear", "d iy r" }, { "year", "y iy r" }, { "years", "y iy r z" },
        { "fire", "f ay er" }, { "desire", "d ih . z ay er" }, { "higher", "h ay . er" }, { "wire", "w ay er" }, { "power", "p aw . er" }, { "flower", "f l aw . er" }, { "flowers", "f l aw . er z" }, { "hour", "aw er" }, { "hours", "aw er z" }, { "our", "aw er" }, { "tower", "t aw . er" }, { "shower", "sh aw . er" },
        { "night", "n ay t" }, { "tonight", "t ax . n ay t" }, { "light", "l ay t" }, { "lights", "l ay t s" }, { "midnight", "m ih d . n ay t" }, { "moonlight", "m uw n . l ay t" }, { "eye", "ay" }, { "eyes", "ay z" }, { "goodbye", "g uh d . b ay" }, { "bye", "b ay" }, { "die", "d ay" }, { "lie", "l ay" }, { "lies", "l ay z" }, { "cry", "k r ay" }, { "sky", "s k ay" }, { "skies", "s k ay z" }, { "child", "ch ay l d" }, { "children", "ch ih l . d r ax n" }, { "wild", "w ay l d" }, { "mind", "m ay n d" }, { "find", "f ay n d" }, { "kind", "k ay n d" }, { "blind", "b l ay n d" }, { "behind", "b ih . h ay n d" }, { "wind", "w ih n d" }, { "climb", "k l ay m" }, { "island", "ay . l ax n d" },
        { "live", "l ih v" }, { "lives", "l ih v z" }, { "living", "l ih . v ih ng" }, { "alive", "ax . l ay v" }, { "give", "g ih v" }, { "gives", "g ih v z" }, { "given", "g ih . v ax n" }, { "forgive", "f er . g ih v" }, { "have", "h ae v" }, { "having", "h ae . v ih ng" }, { "heaven", "h eh . v ax n" }, { "heavens", "h eh . v ax n z" }, { "heavenly", "h eh . v ax n . l iy" }, { "ever", "eh . v er" }, { "never", "n eh . v er" }, { "forever", "f er . eh . v er" }, { "every", "eh v . r iy" }, { "everything", "eh v . r iy . th ih ng" }, { "everybody", "eh v . r iy . b aa . d iy" }, { "very", "v eh . r iy" }, { "over", "ow . v er" }, { "river", "r ih . v er" }, { "silver", "s ih l . v er" },
        { "baby", "b ey . b iy" }, { "lady", "l ey . d iy" }, { "crazy", "k r ey . z iy" }, { "away", "ax . w ey" }, { "today", "t ax . d ey" }, { "always", "ao l . w ey z" }, { "maybe", "m ey . b iy" }, { "they", "dh ey" }, { "great", "g r ey t" }, { "break", "b r ey k" }, { "breaking", "b r ey . k ih ng" }, { "angel", "ey n . jh ax l" }, { "angels", "ey n . jh ax l z" }, { "strange", "s t r ey n jh" }, { "change", "ch ey n jh" }, { "danger", "d ey n . jh er" }, { "taste", "t ey s t" }, { "waste", "w ey s t" }, { "again", "ax . g eh n" }, { "against", "ax . g eh n s t" },
        { "world", "w er l d" }, { "word", "w er d" }, { "words", "w er d z" }, { "work", "w er k" }, { "girl", "g er l" }, { "girls", "g er l z" }, { "bird", "b er d" }, { "burn", "b er n" }, { "burning", "b er . n ih ng" }, { "turn", "t er n" }, { "return", "r ih . t er n" }, { "together", "t ax . g eh . dh er" }, { "mother", "m ah . dh er" }, { "father", "f aa . dh er" }, { "brother", "b r ah . dh er" }, { "sister", "s ih s . t er" }, { "another", "ax . n ah . dh er" }, { "other", "ah . dh er" }, { "nothing", "n ah . th ih ng" }, { "something", "s ah m . th ih ng" },
        { "good", "g uh d" }, { "could", "k uh d" }, { "would", "w uh d" }, { "should", "sh uh d" }, { "look", "l uh k" }, { "took", "t uh k" }, { "put", "p uh t" }, { "pull", "p uh l" }, { "push", "p uh sh" }, { "full", "f uh l" }, { "blood", "b l ah d" }, { "flood", "f l ah d" }, { "foot", "f uh t" }, { "move", "m uw v" }, { "moving", "m uw . v ih ng" }, { "lose", "l uw z" }, { "losing", "l uw . z ih ng" }, { "choose", "ch uw z" }, { "through", "th r uw" }, { "true", "t r uw" }, { "blue", "b l uw" }, { "new", "n uw" }, { "knew", "n uw" }, { "music", "m y uw . z ih k" }, { "beautiful", "b y uw . t ih . f ax l" }, { "beauty", "b y uw . t iy" }, { "human", "h y uw . m ax n" }, { "soup", "s uw p" }, { "group", "g r uw p" }, { "shoe", "sh uw" }, { "shoes", "sh uw z" }, { "ruin", "r uw . ih n" }, { "truth", "t r uw th" }, { "move", "m uw v" }, { "youth", "y uw th" },
        { "only", "ow n . l iy" }, { "both", "b ow th" }, { "ghost", "g ow s t" }, { "most", "m ow s t" }, { "soul", "s ow l" }, { "souls", "s ow l z" }, { "gold", "g ow l d" }, { "golden", "g ow l . d ax n" }, { "cold", "k ow l d" }, { "hold", "h ow l d" }, { "old", "ow l d" }, { "ocean", "ow . sh ax n" }, { "holy", "h ow . l iy" }, { "open", "ow . p ax n" }, { "know", "n ow" }, { "known", "n ow n" }, { "show", "sh ow" }, { "slow", "s l ow" }, { "snow", "s n ow" }, { "glow", "g l ow" }, { "grow", "g r ow" }, { "below", "b ih . l ow" }, { "window", "w ih n . d ow" }, { "shadow", "sh ae . d ow" }, { "shadows", "sh ae . d ow z" }, { "tomorrow", "t ax . m aa . r ow" }, { "sorrow", "s aa . r ow" }, { "follow", "f aa . l ow" }, { "hollow", "h aa . l ow" }, { "hello", "h eh . l ow" }, { "though", "dh ow" }, { "radio", "r ey . d iy . ow" }, { "echo", "eh . k ow" }, { "silence", "s ay . l ax n s" }, { "silent", "s ay . l ax n t" }, { "violence", "v ay . ax . l ax n s" }, { "quiet", "k w ay . ax t" },
        { "now", "n aw" }, { "how", "h aw" }, { "down", "d aw n" }, { "town", "t aw n" }, { "crown", "k r aw n" }, { "drown", "d r aw n" }, { "brown", "b r aw n" }, { "crowd", "k r aw d" }, { "about", "ax . b aw t" }, { "around", "ax . r aw n d" }, { "sound", "s aw n d" }, { "ground", "g r aw n d" }, { "house", "h aw s" }, { "mountain", "m aw n . t ax n" }, { "without", "w ih dh . aw t" }, { "allow", "ax . l aw" }, { "wow", "w aw" },
        { "all", "ao l" }, { "call", "k ao l" }, { "calling", "k ao . l ih ng" }, { "fall", "f ao l" }, { "falling", "f ao . l ih ng" }, { "wall", "w ao l" }, { "walls", "w ao l z" }, { "small", "s m ao l" }, { "walk", "w ao k" }, { "talk", "t ao k" }, { "water", "w ao . t er" }, { "daughter", "d ao . t er" }, { "thought", "th ao t" }, { "bought", "b ao t" }, { "caught", "k ao t" }, { "lost", "l ao s t" }, { "long", "l ao ng" }, { "song", "s ao ng" }, { "songs", "s ao ng z" }, { "strong", "s t r ao ng" }, { "wrong", "r ao ng" }, { "along", "ax . l ao ng" }, { "belong", "b ih . l ao ng" }, { "war", "w ao r" }, { "warm", "w ao r m" }, { "door", "d ao r" }, { "floor", "f l ao r" }, { "four", "f ao r" }, { "for", "f ao r" }, { "before", "b ih . f ao r" }, { "more", "m ao r" }, { "story", "s t ao . r iy" }, { "glory", "g l ao . r iy" }, { "because", "b ih . k ah z" }, { "want", "w aa n t" }, { "watch", "w aa ch" }, { "god", "g aa d" }, { "body", "b aa . d iy" }, { "sorry", "s aa . r iy" }, { "stop", "s t aa p" },
        { "people", "p iy . p ax l" }, { "believe", "b ih . l iy v" }, { "leave", "l iy v" }, { "dream", "d r iy m" }, { "dreams", "d r iy m z" }, { "dreaming", "d r iy . m ih ng" }, { "sea", "s iy" }, { "me", "m iy" }, { "be", "b iy" }, { "he", "h iy" }, { "she", "sh iy" }, { "we", "w iy" }, { "been", "b ih n" }, { "being", "b iy . ih ng" }, { "secret", "s iy . k r ax t" }, { "evening", "iy v . n ih ng" }, { "even", "iy . v ax n" }, { "evil", "iy . v ax l" }, { "peace", "p iy s" }, { "piece", "p iy s" }, { "memory", "m eh . m er . iy" }, { "memories", "m eh . m er . iy z" }, { "machine", "m ax . sh iy n" }, { "ready", "r eh . d iy" }, { "dead", "d eh d" }, { "head", "h eh d" }, { "bread", "b r eh d" }, { "breath", "b r eh th" }, { "breathe", "b r iy dh" }, { "breathing", "b r iy . dh ih ng" }, { "death", "d eh th" }, { "friend", "f r eh n d" }, { "friends", "f r eh n d z" }, { "many", "m eh . n iy" }, { "any", "eh . n iy" }, { "yeah", "y eh" }, { "yea", "y ey" }, { "yes", "y eh s" }, { "said", "s eh d" }, { "weapon", "w eh . p ax n" }, { "treasure", "t r eh . zh er" }, { "pleasure", "p l eh . zh er" }, { "measure", "m eh . zh er" },
        { "with", "w ih dh" }, { "this", "dh ih s" }, { "that", "dh ae t" }, { "then", "dh eh n" }, { "than", "dh ae n" }, { "them", "dh eh m" }, { "their", "dh eh r" }, { "these", "dh iy z" }, { "those", "dh ow z" }, { "what", "w ah t" }, { "woman", "w uh . m ax n" }, { "women", "w ih . m ax n" }, { "pretty", "p r ih . t iy" }, { "city", "s ih . t iy" }, { "busy", "b ih . z iy" }, { "building", "b ih l . d ih ng" }, { "money", "m ah . n iy" }, { "honey", "h ah . n iy" }, { "sunny", "s ah . n iy" }, { "funny", "f ah . n iy" }, { "young", "y ah ng" }, { "touch", "t ah ch" }, { "enough", "ih . n ah f" }, { "rough", "r ah f" }, { "tough", "t ah f" }, { "trouble", "t r ah . b ax l" }, { "double", "d ah . b ax l" }, { "country", "k ah n . t r iy" }, { "wonder", "w ah n . d er" }, { "wonderful", "w ah n . d er . f ax l" }, { "under", "ah n . d er" }, { "summer", "s ah . m er" }, { "winter", "w ih n . t er" }, { "color", "k ah . l er" }, { "colour", "k ah . l er" }, { "colors", "k ah . l er z" }, { "colours", "k ah . l er z" },
        { "computer", "k ax m . p y uw . t er" }, { "robot", "r ow . b aa t" }, { "robots", "r ow . b aa t s" }, { "electric", "ih . l eh k . t r ih k" }, { "electricity", "ih . l eh k . t r ih . s ih . t iy" }, { "universe", "y uw . n ih . v er s" }, { "energy", "eh . n er . jh iy" }, { "gravity", "g r ae . v ih . t iy" }, { "diamond", "d ay . m ax n d" }, { "diamonds", "d ay . m ax n d z" }, { "science", "s ay . ax n s" }, { "violet", "v ay . ax . l ax t" }, { "lion", "l ay . ax n" }, { "giant", "jh ay . ax n t" }, { "magic", "m ae . jh ih k" }, { "image", "ih . m ih jh" }, { "voice", "v oy s" }, { "voices", "v oy . s ih z" }, { "tongue", "t ah ng" }, { "language", "l ae ng . g w ih jh" }, { "finger", "f ih ng . g er" }, { "hunger", "h ah ng . g er" }, { "anger", "ae ng . g er" }, { "stronger", "s t r ao ng . g er" }, { "singer", "s ih . ng er" }, { "singing", "s ih . ng ih ng" }, { "ringing", "r ih . ng ih ng" }, { "bringing", "b r ih . ng ih ng" }, { "choir", "k w ay er" }, { "chorus", "k ao . r ax s" }, { "evensong", "iy . v ax n . s ao ng" }, { "christmas", "k r ih s . m ax s" }, { "wassail", "w aa . s ey l" },
        { "halleluja", "h aa . l eh . l uw . y aa" }, { "hallelujah", "h aa . l eh . l uw . y aa" }, { "alleluia", "aa . l eh . l uw . y aa" }, { "amen", "aa . m eh n" }, { "gloria", "g l ao . r iy . aa" }, { "jesus", "jh iy . z ax s" }, { "lord", "l ao r d" }, { "king", "k ih ng" }, { "queen", "k w iy n" }, { "sun", "s ah n" }, { "moon", "m uw n" }, { "star", "s t aa r" }, { "stars", "s t aa r z" }, { "soon", "s uw n" }, { "rain", "r ey n" }, { "storm", "s t ao r m" }, { "thunder", "th ah n . d er" }, { "lightning", "l ay t . n ih ng" }, { "heavy", "h eh . v iy" }, { "ready", "r eh . d iy" }, { "steady", "s t eh . d iy" }, { "feel", "f iy l" }, { "feeling", "f iy . l ih ng" }, { "real", "r iy l" }, { "really", "r iy . l iy" }, { "idea", "ay . d iy . ax" }, { "area", "eh . r iy . ax" }, { "being", "b iy . ih ng" }, { "going", "g ow . ih ng" }, { "doing", "d uw . ih ng" }, { "into", "ih n . t uw" }, { "upon", "ax . p aa n" }, { "until", "ax n . t ih l" }, { "else", "eh l s" }, { "whole", "h ow l" }, { "listen", "l ih . s ax n" }, { "fallen", "f ao . l ax n" }, { "broken", "b r ow . k ax n" }, { "chosen", "ch ow . z ax n" }, { "frozen", "f r ow . z ax n" }, { "hidden", "h ih . d ax n" }, { "garden", "g aa r . d ax n" }, { "burden", "b er . d ax n" },
        { "oh", "ow" }, { "ooh", "uw" }, { "oo", "uw" }, { "ah", "aa" }, { "aah", "aa" }, { "eh", "eh" }, { "ee", "iy" }, { "uh", "ah" }, { "mm", "[m]" }, { "mmm", "[m]" }, { "hmm", "h [m]" }, { "hm", "h [m]" }, { "la", "l aa" }, { "na", "n aa" }, { "da", "d aa" }, { "ba", "b aa" }, { "ma", "m aa" }, { "pa", "p aa" }, { "ya", "y aa" }, { "ra", "r aa" }, { "sha", "sh aa" }, { "ha", "h aa" }, { "wa", "w aa" }, { "ta", "t aa" }, { "ka", "k aa" }, { "ga", "g aa" }, { "fa", "f aa" }, { "va", "v aa" }, { "za", "z aa" }, { "doo", "d uw" }, { "dum", "d ah m" }, { "bum", "b ah m" }, { "bah", "b aa" }, { "nah", "n aa" }, { "hey", "h ey" }, { "ay", "ey" }, { "ayy", "ey" }, { "ohh", "ow" }, { "whoa", "w ow" }, { "woah", "w ow" }, { "woo", "w uw" }, { "ri", "r iy" }, { "mi", "m iy" }, { "ti", "t iy" }, { "si", "s iy" }, { "di", "d iy" }, { "ni", "n iy" }, { "li", "l iy" }, { "ki", "k iy" }, { "re", "r ey" }, { "ne", "n ey" }, { "de", "d ey" }, { "le", "l ey" }, { "te", "t ey" }, { "ke", "k ey" }, { "ve", "v ey" }, { "so", "s ow" }, { "sol", "s ow l" }, { "no", "n ow" }, { "go", "g ow" }, { "lo", "l ow" }, { "mo", "m ow" }, { "ro", "r ow" }, { "yo", "y ow" }, { "bo", "b ow" }, { "ko", "k ow" }, { "lu", "l uw" }, { "nu", "n uw" }, { "ru", "r uw" }, { "su", "s uw" }, { "mu", "m uw" }, { "ku", "k uw" }, { "du", "d uw" }, { "bu", "b uw" }, { "zu", "z uw" }, { "yu", "y uw" },
    };
    return m;
}

// ------------------------------------------------------------------ as it's spelled
static std::vector<Said> bySpelling (const std::vector<std::string>& letters)       // each one UTF-8 letter, small
{
    std::vector<Said> out; const int n = (int) letters.size(); const auto at = [&] (int i) { return i >= 0 && i < n ? letters[(size_t) i] : std::string(); };
    const auto soft = [&] (const std::string& s) { return s == "e" || s == "i" || s == "y" || s == "\xc3\xa6"; }; const auto add = [&] (int p, int from) { out.push_back ({ (short) p, from }); };
    const short rolled = diction::kTap > 0.5f ? TAP : R;
    // a few church words that no rule gets right without spoiling German and Norwegian: pi-e, Ky-ri-e, Ye-su
    { std::string w; for (const auto& l : letters) w += l; if (w == "pie") return { { P, 0 }, { IY, 1 }, { EE, 2 } }; if (w == "kyrie") return { { K, 0 }, { IY, 1 }, { rolled, 2 }, { IY, 3 }, { EE, 4 } };
      if (w == "iesu" || w == "iesus" || w == "iesum") { add (Y, 0); add (EE, 1); add (S, 2); add (UW, 3); if (n == 5) add (w[4] == 's' ? S : M, 4); return out; } }
    for (int i = 0; i < n; ++i)
    {
        const auto c = at (i), d = at (i + 1); int used = 1;
        if (c == "a") { if (d == "a") { add (AO, i); used = 2; } else add (AAH, i); }
        else if (c == "e") { if (d == "e") used = 2; add (d == "e" ? EE : EE, i); }
        else if (c == "i") { if (d == "e" && i + 2 == n) { add (IY, i); used = 2; } else if ((d == "a" || d == "o" || d == "u") && i > 0 && false) add (Y, i); else add (IY, i); }
        else if (c == "o") { if (d == "e" && i + 2 < n) { add (OE, i); used = 2; } else { if (d == "o") used = 2; add (d == "o" ? UW : OH, i); } }
        else if (c == "u") add (UW, i);
        else if (c == "y") { if (d.size() == 1 && vowelLetter (d[0]) && (i == 0 || (at (i - 1).size() == 1 && vowelLetter (at (i - 1)[0])))) add (Y, i); else add (YY, i); }
        else if (c == "\xc3\xa6" || c == "\xc3\xa4") add (AE, i);                                   // ae, a with dots
        else if (c == "\xc3\xb8" || c == "\xc3\xb6") add (OE, i);                                   // o with a stroke, o with dots
        else if (c == "\xc3\xa5") add (AO, i);                                                      // a with a ring
        else if (c == "\xc3\xbc") add (YY, i);
        else if (c == "\xc3\xa9" || c == "\xc3\xa8" || c == "\xc3\xaa") add (EE, i);
        else if (c == "\xc3\xa1" || c == "\xc3\xa0" || c == "\xc3\xa2") add (AAH, i); else if (c == "\xc3\xad") add (IY, i); else if (c == "\xc3\xb3" || c == "\xc3\xb2" || c == "\xc3\xb4") add (OH, i); else if (c == "\xc3\xba") add (UW, i);
        else if (c == "\xc3\xb1") { add (N, i); add (Y, i); }
        else if (c == "b") add (B, i); else if (c == "d") add (D, i); else if (c == "f") add (F, i); else if (c == "k") { add (K, i); if (d == "h") used = 2; }
        else if (c == "h") add (HH, i); else if (c == "j") add (Y, i); else if (c == "l") add (L, i); else if (c == "m") add (M, i);
        else if (c == "n") { if (d == "g" && ! (at (i + 2).size() == 1 && vowelLetter (at (i + 2)[0]))) { add (NG, i); used = 2; } else add (d == "k" || d == "q" || d == "x" || (d == "c" && ! soft (at (i + 2)) && at (i + 2) != "h") ? NG : N, i); }        // "sanctus": the tongue is on its way to the k
        else if (c == "c") { if (d == "h") { add (K, i); used = 2; } else if (d == "k") { add (K, i); used = 2; } else if (soft (d)) add (CH, i); else add (K, i); }
        else if (c == "g") { if (d == "n") { add (N, i); add (Y, i); used = 2; } else if (d == "h") { add (G, i); used = 2; } else add (G, i); }
        else if (c == "p") { if (d == "h") { add (F, i); used = 2; } else add (P, i); }
        else if (c == "q") { add (K, i); if (d == "u") { add (W, i + 1); used = 2; } }
        else if (c == "r") add (rolled, i);
        else if (c == "s") { if (d == "h") { add (SH, i); used = 2; } else if (d == "c" && soft (at (i + 2))) { add (SH, i); used = 2; } else if (d == "k" && at (i + 2) == "j") { add (SH, i); used = 3; } else if (d == "j") { add (SH, i); used = 2; } else add (S, i); }
        else if (c == "t") { if (d == "h") { add (T, i); used = 2; } else add (T, i); }
        else if (c == "v") add (V, i); else if (c == "w") add (V, i); else if (c == "x") { add (K, i); add (S, i); } else if (c == "z") { add (D, i); add (Z, i); }
        if (used == 1 && d == c && c.size() == 1 && ! vowelLetter (c[0])) used = 2;        // a double letter is one sound
        i += used - 1;
    }
    return out;
}

// ------------------------------------------------------------------ syllables
// may these consonants start a syllable together?
static bool canStart (const std::vector<short>& c)
{
    const auto in = [] (int p, std::initializer_list<int> l) { return std::find (l.begin(), l.end(), p) != l.end(); };
    if (c.empty()) return true; if (c.size() == 1) return c[0] != NG && c[0] != ZH;
    if (c.size() == 2)
    {
        const int a = c[0], b = c[1]; if (a == S) return in (b, { P, T, K, M, N, L, W, F }); if (b == Y) return in (a, { P, B, K, G, F, V, M, N, HH, T, D });
        if (b == L) return in (a, { P, B, K, G, F, SH }); if (b == R || b == TAP) return in (a, { P, B, T, D, K, G, F, TH, SH, V }); if (b == W) return in (a, { T, D, K, G, TH, SH }); return a == D && b == Z;
    }
    return c.size() == 3 && c[0] == S && in (c[1], { P, T, K }) && in (c[2], { R, TAP, L, W, Y });
}
static void copyShown (Syllable& s, const std::string& t) { size_t n = std::min (t.size(), sizeof (s.shown) - 1); while (n > 0 && n < t.size() && ((unsigned char) t[n] & 0xc0) == 0x80) --n; std::memcpy (s.shown, t.data(), n); s.shown[n] = 0; }

// said: the sounds of one word. letters: its letters. dots: where the syllables part, if somebody decided
static void cut (const std::vector<Said>& said, const std::vector<std::string>& letters, const std::vector<int>& dots, std::vector<Syllable>& out)
{
    std::vector<int> vowels; for (int i = 0; i < (int) said.size(); ++i) if (isVowel (said[(size_t) i].phone)) vowels.push_back (i);
    const auto textOf = [&] (int a, int b) { std::string t; for (int i = std::max (0, a); i < std::min ((int) letters.size(), b); ++i) t += letters[(size_t) i]; return t; };
    if (vowels.empty())      // "mm", "shh": the longest sound carries the note
    {
        if (said.empty()) return; Syllable s; int main = 0; for (int i = 0; i < (int) said.size(); ++i) if (phone (said[(size_t) i].phone).manner == Nasal || phone (said[(size_t) i].phone).manner == Gliding) { main = i; break; }
        if (phone (said[(size_t) main].phone).manner == Stop || phone (said[(size_t) main].phone).manner == Affricate) { for (const auto& p : said) if (s.onsets < Syllable::kMost) s.onset[s.onsets++] = p.phone; s.vowel = NoPhone; }       // "t", "k": just that
        else { for (int i = 0; i < main && s.onsets < Syllable::kMost; ++i) s.onset[s.onsets++] = said[(size_t) i].phone; s.vowel = said[(size_t) main].phone; for (int i = main + 1; i < (int) said.size() && s.codas < Syllable::kMost; ++i) s.coda[s.codas++] = said[(size_t) i].phone; }
        copyShown (s, textOf (0, (int) letters.size())); out.push_back (s); return;
    }
    std::vector<int> starts { 0 };
    for (size_t v = 1; v < vowels.size(); ++v)
    {
        const int a = vowels[v - 1] + 1, b = vowels[v]; int at = -1; for (int d : dots) if (d >= a && d <= b) at = d;
        if (at < 0) { at = a; for (; at < b; ++at) { std::vector<short> c; for (int i = at; i < b; ++i) c.push_back (said[(size_t) i].phone); if (canStart (c)) break; } }
        starts.push_back (at);
    }
    for (size_t v = 0; v < vowels.size(); ++v)
    {
        Syllable s; s.inside = v > 0; const int from = starts[v], to = v + 1 < starts.size() ? starts[v + 1] : (int) said.size();
        for (int i = from; i < vowels[v] && s.onsets < Syllable::kMost; ++i) s.onset[s.onsets++] = said[(size_t) i].phone;
        s.vowel = said[(size_t) vowels[v]].phone;
        for (int i = vowels[v] + 1; i < to && s.codas < Syllable::kMost; ++i) s.coda[s.codas++] = said[(size_t) i].phone;
        const int la = v == 0 ? 0 : said[(size_t) from].from, lb = v + 1 < starts.size() ? said[(size_t) starts[v + 1]].from : (int) letters.size(); copyShown (s, textOf (la, lb)); out.push_back (s);
    }
}

static std::vector<std::string> lettersOf (const std::string& s)      // small letters
{
    std::vector<std::string> v; for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = (unsigned char) s[i]; const size_t n = std::min (s.size() - i, (size_t) (c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4)); std::string one = s.substr (i, n);
        if (n == 1) one[0] = (char) std::tolower (c); else if (n == 2 && c == 0xc3 && (unsigned char) one[1] >= 0x80 && (unsigned char) one[1] <= 0x9e && (unsigned char) one[1] != 0x97) one[1] = (char) ((unsigned char) one[1] + 0x20);
        if (one == "\xe2\x80\x99" || one == "\xe2\x80\x98") one = "'"; v.push_back (one); i += n;
    } return v;
}

// The words that real singers give 1.8 dB less than others on the same note (408 phrases of the Larynx set). The mouth is as open in them as in any other
static bool little (const std::string& w)
{
    static const char* const all[] = { "a", "am", "an", "and", "are", "as", "at", "be", "but", "can", "for", "from", "had", "has", "if", "in", "is", "of", "on", "or", "so", "than", "that", "the", "to", "was", "were", "will" }; return std::any_of (std::begin (all), std::end (all), [&] (const char* x) { return w == x; });
}
static void readWord (const std::string& word, bool english, std::vector<Syllable>& out)
{
    const auto all = lettersOf (word); std::vector<std::string> letters; for (const auto& c : all) if (c == "'" || c.size() > 1 || std::isalpha ((unsigned char) c[0])) letters.push_back (c); if (letters.empty()) return;
    if (! english) { cut (bySpelling (letters), letters, {}, out); return; }
    std::string plain; for (const auto& c : letters) plain += c.size() == 1 ? c : c == "\xc3\xa9" || c == "\xc3\xa8" ? std::string ("e") : c == "\xc3\xb8" || c == "\xc3\xb6" ? std::string ("o") : c == "\xc3\xa5" || c == "\xc3\xa4" || c == "\xc3\xa6" ? std::string ("a") : c == "\xc3\xbc" ? std::string ("u") : std::string();
    if (const auto it = known().find (plain); it != known().end())
    {
        std::vector<Said> said; std::vector<int> dots; std::string s = it->second, one; std::vector<std::string> bits; for (char c : s + " ") { if (c == ' ') { if (! one.empty()) bits.push_back (one); one.clear(); } else one += c; }
        int sounds = 0; for (const auto& b : bits) sounds += b != "."; int k = 0; for (const auto& b : bits) { if (b == ".") { dots.push_back ((int) said.size()); continue; } const std::string name = b.front() == '[' ? b.substr (1, b.size() - 2) : b; said.push_back ({ (short) phoneNamed (name), k * (int) letters.size() / std::max (1, sounds) }); ++k; }
        std::vector<Syllable> mine; cut (said, letters, dots, mine);
        // show the letters where the word is really parted: before the consonant that goes with the next vowel
        if (mine.size() > 1)
        {
            std::vector<size_t> at { 0 }; size_t from = 0; const auto V = [&] (size_t i) { return i < plain.size() && vowelLetter (plain[i]); };
            for (size_t m = 1; m < mine.size(); ++m) { size_t i = from; while (i < plain.size() && ! V (i)) ++i; while (V (i)) ++i; size_t j = i; while (j < plain.size() && ! V (j)) ++j; size_t cutAt = i; if (j - i >= 2 || mine[m - 1].codas > 0) cutAt = mine[m].onsets == 0 ? j : std::min (j, std::max (i, j - std::min<size_t> (mine[m].onsets, j - i))); if (cutAt <= from || cutAt >= plain.size()) cutAt = std::min (plain.size() - 1, from + std::max<size_t> (1, (plain.size() - from) / (mine.size() - m + 1))); at.push_back (cutAt); from = cutAt; }
            at.push_back (plain.size()); if (plain.size() == letters.size()) for (size_t m = 0; m < mine.size(); ++m) copyShown (mine[m], plain.substr (at[m], at[m + 1] > at[m] ? at[m + 1] - at[m] : 0));
        }
        if (little (plain)) for (auto& s : mine) s.light = true; out.insert (out.end(), mine.begin(), mine.end()); return;
    }
    cut (byRule (plain), letters, {}, out);
}

std::vector<Syllable> read (const std::string& text, bool english)
{
    std::vector<Syllable> out; std::string word; bool inside = false; std::string raw;
    const auto done = [&] { const auto had = out.size(); if (! word.empty()) readWord (word, english, out); for (auto i = had; i < out.size(); ++i) out[i].english = english; word.clear(); };
    for (size_t i = 0; i <= text.size() && out.size() < 400; ++i)
    {
        const char c = i < text.size() ? text[i] : ' ';
        if (inside)
        {
            if (c != ']' && i < text.size()) { raw += c; continue; } inside = false; std::vector<Said> said; std::vector<std::string> shown; std::string one; int k = 0;
            for (char d : raw + " ") { d = (char) std::tolower ((unsigned char) d); if (d == ' ' || d == '-' || d == ',') { if (const int p = phoneNamed (one); p >= 0) { said.push_back ({ (short) p, k++ }); shown.push_back (one); } one.clear(); } else one += d; } cut (said, shown, {}, out); raw.clear(); continue;
        }
        if (c == '[') { done(); inside = true; continue; }
        const bool space = c == ' ' || c == '\n' || c == '\t' || c == '\r', dash = c == '-' || c == '_' || c == '~';
        if (dash) { const bool alone = word.empty() && (i == 0 || text[i - 1] == ' ' || text[i - 1] == '-' || text[i - 1] == '_' || text[i - 1] == '~' || text[i - 1] == '\n'); done(); if (alone) { Syllable s; s.hold = true; s.vowel = NoPhone; copyShown (s, "-"); out.push_back (s); } continue; }
        if (space || (c > 0 && c != '\'' && ! std::isalpha ((unsigned char) c))) { done(); continue; }
        word += c;
    }
    diction::weigh (out); return out;
}
std::vector<short> pronounce (const std::string& w, bool english) { std::vector<short> v; for (const auto& s : read (w, english)) { for (int i = 0; i < s.onsets; ++i) v.push_back (s.onset[i]); if (s.vowel >= 0) v.push_back (s.vowel); for (int i = 0; i < s.codas; ++i) v.push_back (s.coda[i]); } return v; }
std::string spell (const Syllable& s)
{
    if (s.hold) return "stays on the vowel"; std::string t; const auto add = [&] (int p) { if (! t.empty()) t += "-"; t += phone (p).name; }; for (int i = 0; i < s.onsets; ++i) add (s.onset[i]); if (s.vowel >= 0) add (s.vowel); for (int i = 0; i < s.codas; ++i) add (s.coda[i]); return t;
}
} // namespace ev
