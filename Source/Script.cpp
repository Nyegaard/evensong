// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Script.h"
#include "Diction.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace ev
{
// ------------------------------------------------------------------ words said your way
static bool isLetter (char c) { return c < 0 || c == '\'' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }      // as in Phones: a byte outside ASCII belongs to the word
static size_t letterAt (const std::string& s, size_t i) { size_t n = 1; while (i + n < s.size() && ((unsigned char) s[i + n] & 0xc0) == 0x80) ++n; return n; }
std::string plainWord (const std::string& w)
{
    std::string t; for (size_t i = 0; i < w.size(); ++i)
    {
        const auto c = (unsigned char) w[i]; if (c >= 'A' && c <= 'Z') t += (char) (c + 32); else if (c == 0xc3 && i + 1 < w.size()) { auto d = (unsigned char) w[++i]; if (d >= 0x80 && d <= 0x9e && d != 0x97) d = (unsigned char) (d + 0x20); t += (char) c; t += (char) d; } else if (isLetter ((char) c)) t += (char) c;
    }
    while (! t.empty() && t.front() == '\'') t.erase (t.begin()); while (! t.empty() && t.back() == '\'') t.pop_back(); return t;
}
const OwnWord* saidOf (const std::vector<OwnWord>& all, const std::string& word) { const auto w = plainWord (word); if (w.empty()) return nullptr; for (const auto& s : all) if (s.word == w && ! s.sound.empty()) return &s; return nullptr; }

// the word as you typed it, shared out over the syllables it is said with
static void name (std::vector<Syllable>& v, const std::string& word)
{
    std::vector<size_t> share; size_t all = 0; for (const auto& s : v) { const size_t n = std::max<size_t> (1, std::strlen (s.shown)); share.push_back (n); all += n; } std::vector<size_t> starts; for (size_t i = 0; i < word.size(); i += letterAt (word, i)) starts.push_back (i); starts.push_back (word.size()); const size_t letters = starts.size() - 1; size_t past = 0, was = 0;
    for (size_t k = 0; k < v.size(); ++k) { past += share[k]; size_t to = k + 1 == v.size() ? letters : (size_t) std::lround ((double) past * (double) letters / (double) all); to = std::clamp (to, was, letters); std::string part = word.substr (starts[was], starts[to] - starts[was]); while (part.size() >= sizeof (Syllable::shown)) { size_t cut = part.size() - 1; while (cut > 0 && ((unsigned char) part[cut] & 0xc0) == 0x80) --cut; part.resize (cut); } auto& out = v[k].shown; std::memset (out, 0, sizeof out); std::memcpy (out, part.c_str(), part.size()); was = to; }
}

std::vector<Syllable> readWords (const std::string& text, bool english, const std::vector<OwnWord>& said, std::vector<Token>* words)
{
    if (said.empty() && words == nullptr) return read (text, english); std::vector<Syllable> out; std::string rest; std::vector<Token> plain; int between = 0;
    const auto flush = [&] { if (rest.empty()) return; auto v = read (rest, english); int at = (int) out.size(), sum = 0; for (auto& t : plain) { t.count = (int) read (t.word, english).size(); sum += t.count + t.first; } if (words != nullptr && sum + between == (int) v.size()) for (auto& t : plain) { at += t.first; words->push_back ({ t.word, at, t.count }); at += t.count; } out.insert (out.end(), v.begin(), v.end()); rest.clear(); plain.clear(); between = 0; };
    // everything you didn't correct goes to the reader in one piece, as it stands. Token::first counts what comes between the words while it is being collected: holds and bare sounds
    for (size_t i = 0; i < text.size() && out.size() < 400;)
    {
        const char c = text[i]; if (c == '[') { size_t e = text.find (']', i); e = e == std::string::npos ? text.size() : e + 1; const auto raw = text.substr (i, e - i); rest += raw; between += (int) read (raw, english).size(); i = e; continue; }
        if (! isLetter (c)) { const bool dash = c == '-' || c == '_' || c == '~', alone = dash && (i == 0 || std::strchr (" -_~\n", text[i - 1]) != nullptr); between += alone; rest += c; ++i; continue; }
        size_t e = i; while (e < text.size() && isLetter (text[e])) ++e; const auto word = text.substr (i, e - i); i = e; const auto* s = saidOf (said, word); auto way = s != nullptr ? read (s->sound, s->english) : std::vector<Syllable>();
        if (way.empty()) { rest += word; plain.push_back ({ word, between, 0 }); between = 0; continue; } flush(); between = 0; name (way, word); if (words != nullptr) words->push_back ({ word, (int) out.size(), (int) way.size() }); out.insert (out.end(), way.begin(), way.end());
        if (e < text.size() && (text[e] == '-' || text[e] == '_' || text[e] == '~')) ++i;      // let-ters: the dash only cuts
    }
    flush(); if (out.size() > 400) out.resize (400); diction::weigh (out); return out;
}

// ------------------------------------------------------------------ where in the song
void Places::recount (const std::vector<Mark>& marks)
{
    size_t m = 0; for (int i = 0; i < count; ++i)
    {
        auto& p = place[(size_t) i]; const Mark* now = nullptr; while (m < marks.size() && marks[m].beat <= p.beat + 0.06) now = &marks[m++]; const bool slurred = (p.kind & Where::Slurred) != 0;
        if (now != nullptr) { p.nth = now->word - (slurred ? 1 : 0); p.verse = (signed char) now->verse; p.kind = (unsigned char) (Where::Begins | Where::ByKey | Where::ByMark | (slurred ? Where::Slurred : 0)); continue; }
        if (((p.kind & Where::Begins) != 0 && (p.kind & Where::ByMark) == 0) || i == 0) { if ((p.kind & Where::ByMark) != 0) { p.nth = 0; p.kind = (unsigned char) (Where::Begins | (slurred ? Where::Slurred : 0)); } continue; }
        const auto& w = place[(size_t) i - 1]; p.nth = w.nth + (slurred ? 0 : 1); p.verse = w.verse; p.kind = (unsigned char) ((slurred ? Where::Slurred : 0) | (w.kind & Where::ByKey));
    }
}
std::string Places::written() const
{
    std::string s; long long was = 0; for (int i = 0; i < count; ++i) { const auto& p = place[(size_t) i]; const long long at = std::llround (p.beat * 960); if (! s.empty()) s += ' '; s += std::to_string (at - was); was = at; const bool follows = i > 0 && (p.kind & (Where::Slurred | Where::Begins | Where::ByMark)) == 0 && p.nth == place[(size_t) i - 1].nth + 1 && p.verse == place[(size_t) i - 1].verse && (p.kind & Where::ByKey) == (place[(size_t) i - 1].kind & Where::ByKey); if (! follows) s += ":" + std::to_string (p.nth) + ":" + std::to_string ((int) p.verse) + ":" + std::to_string ((int) p.kind); } return s;
}
void Places::read (const std::string& s)
{
    count = 0; long long at = 0; const char* c = s.c_str(); while (*c != 0 && count < kMost)
    {
        char* e = nullptr; const long long step = std::strtoll (c, &e, 10); if (e == c) break; c = e; at += std::clamp (step, -100000000LL, 100000000LL); Where p; p.beat = (double) at / 960; if (count > 0) { const auto& w = place[(size_t) count - 1]; p.nth = w.nth + 1; p.verse = w.verse; p.kind = (unsigned char) (w.kind & Where::ByKey); }
        if (*c == ':') { long part[3] = { 0, 0, 0 }; for (auto& x : part) if (*c == ':') { ++c; x = std::strtol (c, &e, 10); if (e == c) break; c = e; } p.nth = (int) std::clamp (part[0], -1L, 1000000L); p.verse = (signed char) std::clamp (part[1], 0L, (long) kVerses - 1); p.kind = (unsigned char) (part[2] & 15); }
        if (count == 0 || p.beat > place[(size_t) count - 1].beat) place[(size_t) count++] = p; while (*c == ' ') ++c;
    }
}
void tidy (std::vector<Mark>& m)
{
    for (auto& x : m) { x.beat = std::isfinite (x.beat) ? std::clamp (x.beat, 0.0, 1e6) : 0; x.verse = std::clamp (x.verse, 0, kVerses - 1); x.word = std::clamp (x.word, 0, Verse::kMost - 1); } std::stable_sort (m.begin(), m.end(), [] (const Mark& a, const Mark& b) { return a.beat < b.beat; }); for (size_t i = 1; i < m.size();) if (m[i].beat - m[i - 1].beat < 0.05) m.erase (m.begin() + (long) i - 1); else ++i; if (m.size() > (size_t) kMarks) m.resize ((size_t) kMarks);
}
} // namespace ev
