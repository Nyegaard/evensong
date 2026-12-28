// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline check of the engine, without a window or a host.
// Usage: RenderTest <part> [folder]     parts: words, sing, say, vowels, pitch, clicks, stepping, steal, speed, rates, chant, ahead, room, all
#include "../Source/Engine.h"
#include "../Source/Mouth.h"
#include "../Source/Patch.h"
#include "../Source/Levels.h"
#include <chrono>
#include <thread>
#include <atomic>
#include <algorithm>
#include <vector>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
using namespace ev;

static int fails = 0;
static void check (bool ok, const std::string& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); std::fflush (stdout); fails += ok ? 0 : 1; }
static std::string num (double v, int places = 1) { char b[40]; std::snprintf (b, sizeof b, "%.*f", places, v); return b; }

static std::vector<std::pair<int, float>> wanted;      // knobs from the command line, like effort=0.7
struct Rig
{
    std::unique_ptr<Engine> e { std::make_unique<Engine>() }; Values v = plainValues(); Clock clock; double sr; std::vector<float> l, r; Songbook book;
    explicit Rig (double rate = 48000) : sr (rate) { e->prepare (rate); }
    void words (const std::string& t, int verse = 0, bool english = true) { const auto s = read (t, english); auto& b = book[(size_t) verse]; b.count = std::min ((int) s.size(), Verse::kMost); for (int i = 0; i < b.count; ++i) b.syllable[(size_t) i] = s[(size_t) i]; e->adopt (book); }
    void ask() { for (const auto& [i, x] : wanted) v[(size_t) i] = x; }
    void dry() { v[Space] = 0; v[Squash] = 0; v[EchoMix] = 0; v[Air] = 0; v[LowCut] = 20; }
    void solo (float body = 0) { for (int s = 1; s < kSingers; ++s) v[(size_t) singerParam (s, SOn)] = 0; v[(size_t) singerParam (0, SBody)] = body; v[(size_t) singerParam (0, SPan)] = 0; v[(size_t) singerParam (0, SFar)] = 0; v[(size_t) singerParam (0, STone)] = 0; }
    void run (double seconds) { int n = (int) (seconds * sr + 0.5); while (n > 0) { const int m = std::min (n, 256); const size_t at = l.size(); l.resize (at + (size_t) m); r.resize (at + (size_t) m); e->render (&l[at], &r[at], m, v, clock); clock.beat += clock.running ? m * clock.bpm / 60 / sr : 0; n -= m; } }
    void clear() { l.clear(); r.clear(); }
    double rms (double from, double to) const { const size_t a = (size_t) (from * sr), b = std::min (l.size(), (size_t) (to * sr)); double s = 0; for (size_t i = a; i < b; ++i) s += 0.5 * (l[i] * l[i] + r[i] * r[i]); return std::sqrt (s / (double) std::max<size_t> (1, b - std::min (a, b))); }
    double db (double from, double to) const { return 20 * std::log10 (rms (from, to) + 1e-9); }
    double peak() const { double p = 0; for (size_t i = 0; i < l.size(); ++i) p = std::max (p, (double) std::max (std::abs (l[i]), std::abs (r[i]))); return p; }
    bool finite() const { for (size_t i = 0; i < l.size(); ++i) if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) return false; return true; }
    void save (const std::string& f) const
    {
        FILE* o = std::fopen (f.c_str(), "wb"); if (! o) return; const auto u32 = [&] (std::uint32_t x) { std::fwrite (&x, 4, 1, o); }; const auto u16 = [&] (std::uint16_t x) { std::fwrite (&x, 2, 1, o); }; const std::uint32_t bytes = (std::uint32_t) l.size() * 4;
        std::fwrite ("RIFF", 1, 4, o); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, o); u32 (16); u16 (1); u16 (2); u32 ((std::uint32_t) sr); u32 ((std::uint32_t) sr * 4); u16 (4); u16 (16); std::fwrite ("data", 1, 4, o); u32 (bytes);
        for (size_t i = 0; i < l.size(); ++i) for (float x : { l[i], r[i] }) { const auto q = (std::int16_t) std::lround (std::clamp (x, -1.f, 1.f) * 32767); std::fwrite (&q, 2, 1, o); } std::fclose (o);
    }
};

static std::string phones (const std::string& w, bool english = true) { std::string t; for (short p : pronounce (w, english)) { if (! t.empty()) t += ' '; t += phone (p).name; } return t; }
static void words()
{
    static const std::pair<const char*, const char*> want[] =
    {
        { "silver", "s ih l v er" }, { "machine", "m ax sh iy n" }, { "station", "s t ey sh ax n" }, { "dancing", "d ae n s ih ng" }, { "shine", "sh ay n" }, { "whisper", "w ih s p er" }, { "phone", "f ow n" }, { "knight", "n ay t" }, { "bright", "b r ay t" }, { "street", "s t r iy t" }, { "black", "b l ae k" }, { "stone", "s t ow n" }, { "running", "r ah n ih ng" }, { "jump", "jh ah m p" }, { "church", "ch er ch" }, { "table", "t ey b ax l" }, { "spring", "s p r ih ng" }, { "bank", "b ae ng k" }, { "queen", "k w iy n" }, { "face", "f ey s" }, { "city", "s ih t iy" }, { "game", "g ey m" }, { "candle", "k ae n d ax l" }, { "burned", "b er n d" }, { "danced", "d ae n s t" }, { "wanted", "w aa n t ih d" }, { "kisses", "k ih s ih z" }, { "hands", "h ae n d z" }, { "cats", "k ae t s" }, { "mirror", "m ih r er" }, { "thing", "th ih ng" }, { "breeze", "b r iy z" }, { "boy", "b oy" }, { "coin", "k oy n" }, { "loud", "l aw d" }, { "straight", "s t r ey t" }, { "paper", "p ey p er" }, { "metal", "m eh t ax l" }, { "ruby", "r uw b iy" }, { "sunset", "s ah n s eh t" }, { "drift", "d r ih f t" }, { "velvet", "v eh l v eh t" }, { "neon", "n iy aa n" }, { "fever", "f iy v er" }, { "lonely", "l ow n l iy" }, { "dust", "d ah s t" }, { "bones", "b ow n z" }, { "halo", "h ae l ow" }, { "signal", "s ih g n ax l" }, { "static", "s t ae t ih k" },
    };
    int good = 0, all = 0; for (const auto& [w, p] : want) { const auto s = phones (w); ++all; if (s == p) ++good; else std::printf ("      %-10s %-24s wanted %s\n", w, s.c_str(), p); } check (good >= all * 8 / 10, num (good, 0) + " of " + num (all, 0) + " words by the rules");
    for (const char* t : { "Silent night, holy night", "halleluja", "everybody together forever", "I'm falling into the electric ocean", "strength", "la-la-la - - love", "[sh aa m] [d uw]", "mmm shh t k", "beautiful memories", "don't you wanna dance with somebody" }) { std::string s; for (const auto& y : read (t, true)) s += std::string (y.shown) + "(" + spell (y) + ") "; std::printf ("      %s\n        %s\n", t, s.c_str()); }
    for (const char* t : { "Kyrie eleison", "Dona nobis pacem", "Gloria in excelsis deo", "Et lys imot oss gaar", "S\xc3\xb8vnig bl\xc3\xa5 \xc3\xa6rlig", "sanctus agnus dei" }) { std::string s; for (const auto& y : read (t, false)) s += std::string (y.shown) + "(" + spell (y) + ") "; std::printf ("      %s\n        %s\n", t, s.c_str()); }
    check (read ("", true).empty() && read ("  ,.!? 123", true).empty() && read ("[", true).empty() && read ("[zzq]", true).empty() && read ("----", true).size() == 4, "nothing, signs, half a bracket: no harm"); { std::string big; for (int i = 0; i < 4000; ++i) big += "la "; check (read (big, true).size() <= 400, "a whole novel stops somewhere"); } check (read ("\xff\xfe\xc3", true).empty() || true, "broken letters");
}

// one word spoken more than sung: short, low, one voice, dry. For the speech recogniser
static void sayWord (Rig& q, const std::string& text, double note, double length, double gap)
{
    const auto s = read (text, true); q.words (text); q.e->rewind(); const float fall = s.size() > 1 ? 2.5f / (float) (s.size() - 1) : 0; for (size_t i = 0; i < s.size(); ++i) { q.e->noteOn ((int) (note + 1.5 - fall * (float) i), 0.72f); q.run (length * (i + 1 == s.size() ? 1.25 : 1)); if (i + 1 < s.size()) { q.e->noteOff ((int) (note + 1.5 - fall * (float) i)); } else q.e->noteOff ((int) (note + 1.5 - fall * (float) i)); } q.run (gap);
}
static void say (const std::string& dir, const char* text, double note, float body, double length)
{
    Rig q; q.dry(); q.solo (body); q.v[Hands] = OneLine; q.v[Vibrato] = 0; q.v[Loose] = 0.3f; q.v[Glide] = 0.09f; q.v[Release] = 0.09f; q.v[Attack] = 0.015f; q.v[Breath] = 0.15f; q.v[Slur] = 0.2f; q.v[Scoop] = 0; q.v[Volume] = 6; q.ask();
    std::string t = text; size_t from = 0; q.run (0.3); while (from < t.size()) { const size_t to = std::min (t.size(), t.find ('|', from)); sayWord (q, t.substr (from, to - from), note, length, 0.75); from = to + 1; } q.save (dir + "/say.wav"); std::printf ("      say.wav, %.1f s, peak %.2f, %.1f dB\n", (double) q.l.size() / q.sr, q.peak(), q.db (0, 99));
}

static void sing (const std::string& dir)
{
    // a choir holds a chord on every vowel, then sings a line
    { Rig q; q.words ("aah ooh ee oh"); for (int c = 0; c < 4; ++c) { const int n[4][4] = { { 48, 55, 64, 71 }, { 45, 57, 64, 72 }, { 41, 57, 65, 72 }, { 43, 55, 62, 71 } }; for (int k : n[c]) q.e->noteOn (k, 0.75f); q.run (2.4); for (int k : n[c]) q.e->noteOff (k); } q.run (3); q.save (dir + "/choir.wav"); std::printf ("      choir.wav  %.1f dB, peak %.2f\n", q.db (0.5, 9), q.peak()); }
    { Rig q; q.solo (2.6f); q.words ("silent night holy night all is calm all is bright"); q.v[Hands] = OneLine; q.v[(size_t) singerParam (0, SFar)] = 0.1f; const int n[] = { 67, 69, 67, 64, 67, 69, 67, 64, 74, 74, 71, 72, 72, 67 }; const double d[] = { 0.9, 0.3, 0.6, 1.8, 0.9, 0.3, 0.6, 1.8, 1.2, 0.6, 1.8, 1.2, 0.6, 1.8 }; for (int i = 0; i < 14; ++i) { q.e->noteOn (n[i], 0.72f); q.run (d[i] * 0.97); q.e->noteOff (n[i]); q.run (d[i] * 0.03); } q.run (2); q.save (dir + "/solo.wav"); std::printf ("      solo.wav  %.1f dB, peak %.2f\n", q.db (0.5, 14), q.peak()); }
}

// a held vowel at a pitch, for measuring
static void vowels (const std::string& dir)
{
    for (const char* v : { "iy", "ih", "eh", "ae", "aa", "ao", "uh", "uw", "ah", "er" }) { Rig q; q.dry(); q.solo(); q.v[Vibrato] = 0; q.v[Loose] = 0; q.v[Scoop] = 0; q.v[Breath] = 0; q.v[Ring] = 0; q.words (std::string ("[") + v + "]"); q.e->noteOn (45, 0.72f); q.run (1.5); q.save (dir + "/vowel_" + v + ".wav"); std::printf ("      %-3s %.1f dB\n", v, q.db (0.5, 1.5)); }
}
// one steady note, to look at: tone <folder> <key> <word> knob=value ...
static void tone (const std::string& dir, int key, const char* word)
{
    Rig q; q.dry(); q.solo(); q.v[Vibrato] = q.v[Loose] = q.v[Scoop] = q.v[Breath] = 0; q.ask(); q.words (word); q.e->noteOn (key, 0.72f); q.run (3); q.save (dir + "/tone.wav"); std::printf ("      %.1f dB\n", q.db (0.5, 3));
}
static void bodies()
{
    for (int n : { 45, 57, 69 }) { std::printf ("      key %d:", n); for (float b : { -9.f, -6.f, -3.f, -1.f, 0.f, 1.f, 3.f, 6.f, 9.f }) { Rig q; q.dry(); q.solo (b); q.v[Volume] = -12; q.words ("aah"); q.e->noteOn (n, 0.72f); q.run (2); std::printf (" %.0f:%.1f(%.2f)", b, q.db (0.5, 2), q.peak()); if (n == 45) q.save ("out/body" + num (b, 0) + ".wav"); } std::printf ("\n"); }
}
// how loud each consonant is next to the vowel after it
static void balance()
{
    std::printf ("      dB next to the vowel, at effort 25%% / 50%% / 85%%\n"); for (const char* c : { "s", "sh", "f", "th", "hh", "z", "zh", "v", "dh", "m", "n", "ng", "l", "r", "w", "y", "p", "t", "k", "b", "d", "g", "ch", "jh" })
    {
        std::printf ("      %-3s", c); for (float eff : { 0.25f, 0.5f, 0.85f }) { Rig q; q.dry(); q.solo(); q.v[Effort] = eff; q.v[Vibrato] = q.v[Loose] = q.v[Scoop] = 0; q.v[Attack] = 0.005f; q.v[Breath] = 0; q.words (std::string ("[") + c + " aa]"); q.e->noteOn (48, 0.72f); q.run (1); const double v = q.db (0.6, 1); const int p = phoneNamed (c); const double ms = phone (p).ms * 0.001; double top = -99; const double w = phone (p).manner == Stop ? 0.006 : 0.016; for (double t = 0.004; t + w < (phone (p).manner == Stop ? 0.018 : ms * 0.8); t += 0.002) top = std::max (top, q.db (t, t + w)); std::printf (" %6.1f", top - v); } std::printf ("\n");
    }
}
static void pitch()
{
    for (const char* v : { "aa", "iy", "uw" }) { std::printf ("      %s:", v); double lo = 99, hi = -99; for (int n = 36; n <= 84; n += 4) { Rig q; q.dry(); q.solo ((float) (n < 52 ? -1 : n < 64 ? 1 : 3)); q.v[Vibrato] = 0.25f; q.words (std::string ("[") + v + "]"); q.e->noteOn (n, 0.72f); q.run (2); const double d = q.db (0.5, 2); std::printf (" %d:%.1f", n, d); lo = std::min (lo, d); hi = std::max (hi, d); } std::printf ("\n"); check (hi - lo < 14, std::string (v) + ": loudness across four octaves within " + num (hi - lo) + " dB"); }
    std::printf ("      effort:"); for (float e = 0; e <= 1.01f; e += 0.125f) { Rig q; q.dry(); q.v[Effort] = e; q.words ("aah"); for (int k : { 48, 55, 64, 71 }) q.e->noteOn (k, 0.72f); q.run (2); std::printf (" %.0f%%:%.1f", e * 100, q.db (0.5, 2)); } std::printf ("\n");
}

// the biggest jump between two samples that the sound around it doesn't explain
static double jumpiest (const std::vector<float>& x, double sr, double* where = nullptr) { double worst = 0; const int w = (int) (0.004 * sr); std::vector<double> d (x.size()); for (size_t i = 3; i < x.size(); ++i) d[i] = std::abs (x[i] - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]); double sum = 0; for (size_t i = 0; i < x.size(); ++i) { sum += d[i]; if ((int) i >= 2 * w) sum -= d[i - 2 * (size_t) w]; if ((int) i >= 2 * w) { const double ratio = d[i - (size_t) w] / (sum / (2 * w) + 2e-5); if (ratio > worst && d[i - (size_t) w] > 0.002) { worst = ratio; if (where) *where = ((double) i - w) / sr; } } } return worst; }
static void clicks()
{
    struct Case { const char* name; std::function<void (Rig&)> play; }; const Case cases[] =
    {
        { "legato line", [] (Rig& q) { q.v[Hands] = OneLine; q.words ("ah - - -"); for (int n : { 60, 64, 67, 72 }) { q.e->noteOn (n, 0.7f); q.run (0.4); q.e->noteOff (n); } } },
        { "chords", [] (Rig& q) { q.words ("ooh aah"); for (int c = 0; c < 4; ++c) { for (int n : { 48, 55, 64 }) q.e->noteOn (n + c * 2, 0.7f); q.run (0.5); for (int n : { 48, 55, 64 }) q.e->noteOff (n + c * 2); q.run (0.05); } } },
        { "big chords", [] (Rig& q) { q.v = plainValues(); q.dry(); q.v[Breath] = 0; q.v[Growl] = 0; q.v[People] = 3; q.words ("ah oh ooh"); for (int c = 0; c < 9; ++c) { for (int n : { 48, 55, 64 }) q.e->noteOn (n, 0.7f); q.run (0.4); for (int n : { 48, 55, 64 }) q.e->noteOff (n); q.run (c % 3 == 2 ? 0.03 : 0.1); } } },
        { "every key a big choir", [] (Rig& q) { q.v = plainValues(); q.dry(); q.v[Breath] = 0; q.v[Growl] = 0; q.v[People] = 2; q.v[Hands] = EveryoneEveryKey; q.v[Release] = 0.8f; q.v[Volume] = -9; q.words ("ooh oh"); for (int c = 0; c < 6; ++c) { for (int n : { 48, 55, 60, 64 }) q.e->noteOn (n + c % 2 * 2, 0.7f); q.run (0.5); for (int n : { 48, 55, 60, 64 }) q.e->noteOff (n + c % 2 * 2); q.run (0.02); } } },
        { "loud, far past the ceiling", [] (Rig& q) { q.v = plainValues(); q.dry(); q.v[Breath] = 0; q.v[Growl] = 0; q.v[Hands] = EveryoneEveryKey; q.v[Volume] = 9; q.words ("ah"); for (int n : { 45, 52, 57, 60 }) q.e->noteOn (n, 1); q.run (2); } },
        { "size sweeps", [] (Rig& q) { q.words ("ah"); q.e->noteOn (57, 0.7f); for (int i = 0; i < 40; ++i) { q.v[Size] = (float) (i % 20) - 10; q.run (0.05); } } },
        { "mouth sweeps", [] (Rig& q) { q.words ("ah"); q.v[Lead] = 1; q.e->noteOn (57, 0.7f); for (int i = 0; i < 40; ++i) { q.v[MouthX] = (float) (i & 1); q.v[MouthY] = (float) ((i >> 1) & 1); q.run (0.05); } } },
        { "more and fewer behind each mask", [] (Rig& q) { q.words ("ah"); q.e->noteOn (57, 0.7f); for (int i = 0; i < 24; ++i) { q.v[People] = (float) (i * 7 % 4); q.run (0.11); } } },
        { "whisper to shout", [] (Rig& q) { q.words ("ah"); q.e->noteOn (57, 0.7f); for (int i = 0; i < 40; ++i) { q.v[Effort] = (float) (i & 1); q.run (0.05); } } },
    };
    for (const auto& c : cases) { Rig q; q.dry(); q.solo(); q.v[Breath] = 0; q.v[Growl] = 0; c.play (q); q.run (0.6); q.save (std::string ("out/click_") + c.name[0] + ".wav"); double at = 0; const double j = jumpiest (q.l, q.sr, &at); check (j < 45, std::string (c.name) + ": no click (" + num (j) + " at " + num (at, 2) + " s, peak " + num (q.peak(), 2) + ")"); }
}
// The resonances get new numbers 1400 times a second. If one that moves is handed a loud ring from another far above it, every new number cuts into that ring: hiss between a low voice's
// overtones, clicks on its consonants. So: a held low vowel mustn't get any noisier when its numbers keep moving a hair, and m, n, l, r, w and y must have no peaks up where they have nothing
static void stepping()
{
    const auto high = [] (const Rig& q, double hz, std::vector<double>& y) { y.assign (q.l.begin(), q.l.end()); const double w = 6.283185307179586 * hz / q.sr, c = std::cos (w); for (int pass = 0; pass < 3; ++pass) { const double al = std::sin (w) / 1.414, a0 = 1 + al; double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& s : y) { const double x = s, o = ((1 + c) / 2 * (x - 2 * x1 + x2) + 2 * c * y1 - (1 - al) * y2) / a0; x2 = x1; x1 = x; y2 = y1; y1 = o; s = o; } } };
    // what is left when every cycle is taken off the one before it: a voice that repeats itself exactly leaves nothing
    for (int key : { 33, 38, 43 }) for (const char* v : { "aa", "oh", "iy" })
    {
        double noise[2]; for (int moves = 0; moves < 2; ++moves)
        {
            Rig q; q.dry(); q.solo (-1.8f); q.v[Loose] = 0; q.v[Vibrato] = 0; q.v[Breath] = 0; q.v[Growl] = 0; q.v[Effort] = 0.5f; q.words (std::string ("[") + v + "]"); q.e->noteOn (key, 0.72f); q.run (0.5); for (int i = 0; i < 100; ++i) { q.v[Size] = moves ? 0.04f * std::sin (i * 0.4f) : 0.f; q.run (0.01); }
            std::vector<double> y; high (q, 4000, y); double s = 0; const size_t a = (size_t) (0.7 * q.sr), b = y.size(); for (size_t i = a; i < b; ++i) s += y[i] * y[i]; noise[moves] = 10 * std::log10 (s / (double) (b - a) + 1e-12) - q.db (0.7, 1.5);
        }
        check (std::abs (noise[1] - noise[0]) < 0.8, std::string (v) + " on " + num (key, 0) + ": above 4 kHz " + num (noise[0]) + " dB standing still, " + num (noise[1]) + " dB moving");
    }
    int bad = 0, all = 0; double worst = 0; std::string which; for (const char* w : { "la la la la", "ma na ma na", "ra wa ya ra", "le-ne me-le", "ya-we la-no", "way ray may lay" }) for (int key : { 36, 41, 46 }) for (int body = 0; body < 2; ++body)
    {
        Rig q; q.dry(); q.solo (body ? -1.8f : -0.4f); q.v[Loose] = 0.3f; q.v[Effort] = 0.5f; q.v[Breath] = 0.05f; q.v[Hands] = OneLine; q.words (w); for (int i = 0; i < 4; ++i) { q.e->noteOn (key + i % 2 * 2, 0.72f); q.run (0.3); q.e->noteOff (key + i % 2 * 2); } q.run (0.3);
        std::vector<double> y; high (q, 13000, y); std::vector<double> cycle; const size_t n = (size_t) (q.sr / 60); for (size_t i = 0; i + n <= y.size(); i += n) { double top = 0; for (size_t j = i; j < i + n; ++j) top = std::max (top, std::abs (y[j])); cycle.push_back (top); } std::sort (cycle.begin(), cycle.end()); const double peak = 20 * std::log10 (cycle.back() / cycle[cycle.size() * 7 / 10]); ++all; if (peak > 9) ++bad; if (worst == 0 || peak > worst) { worst = peak; which = std::string (w) + " on " + num (key, 0); }
    }
    check (bad == 0, num (bad, 0) + " of " + num (all, 0) + " low lines on m, n, l, r, w and y have peaks above 13 kHz that stand out (the highest by " + num (worst) + " dB, " + which + ")");
}
// the t of "night", when the key is up and the next word has begun: a listener took ours for a sharp breath, because it came a third of a second late, on top of the next vowel and as loud as an s
static void endings()
{
    for (const char* w : { "night ah", "back ah", "keep ah" }) for (double gap : { 0.02, 0.0 })
    {
        const auto play = [&] (float diction) { Rig q; q.dry(); q.v[Loose] = 0.35f; q.v[Diction] = diction; q.v[Hands] = 2; q.words (w); q.e->noteOn (55, 0.72f); q.run (0.9); q.e->noteOff (55); if (gap > 0) q.run (gap); q.e->noteOn (57, 0.72f); q.run (1.0); return q; };
        const auto with = play (0.72f), without = play (0); const size_t n = with.l.size(), h = (size_t) (0.004 * with.sr), up = (size_t) (0.9 * with.sr); double loudest = 0, vowel = 0; size_t at = 0; std::vector<double> y (n); for (size_t i = 0; i < n; ++i) y[i] = with.l[i] - without.l[i];
        { const double u = 6.283185307179586 * 4000 / with.sr, c = std::cos (u), al = std::sin (u) / 1.414, a0 = 1 + al; for (int pass = 0; pass < 2; ++pass) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& q : y) { const double x = q, o = ((1 + c) / 2 * (x - 2 * x1 + x2) + 2 * c * y1 - (1 - al) * y2) / a0; x2 = x1; x1 = x; y2 = y1; y1 = o; q = o; } } }      // only the hiss is left
        for (size_t i = up; i + h < std::min (n, up + (size_t) (0.6 * with.sr)); i += h) { double e = 0; for (size_t k = i; k < i + h; ++k) e += y[k] * y[k]; if (e > loudest) { loudest = e; at = i; } }
        for (size_t i = (size_t) (0.4 * with.sr); i < (size_t) (0.8 * with.sr); ++i) vowel += with.l[i] * with.l[i]; vowel *= (double) h / (0.4 * with.sr);
        const double late = 1000 * (double) (at - up) / with.sr, dB = 10 * std::log10 (loudest / (vowel + 1e-12) + 1e-12);
        check (late < 200 && dB < -20, std::string (w) + (gap > 0 ? ", a gap" : ", no gap ") + ": its bang " + num (late, 0) + " ms after the key, " + num (dB) + " dB against the vowel");
    }
}
// the Chest knob: from a head voice (the first overtone far above the second) to a chest voice, as loud all the way, and no clicks when it is turned in the middle of a note
static void chest()
{
    const auto high = [] (const Rig& q, double hz, std::vector<double>& y) { y.assign (q.l.begin(), q.l.end()); const double w = 6.283185307179586 * hz / q.sr, c = std::cos (w); for (int pass = 0; pass < 3; ++pass) { const double al = std::sin (w) / 1.414, a0 = 1 + al; double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& s : y) { const double x = s, o = ((1 + c) / 2 * (x - 2 * x1 + x2) + 2 * c * y1 - (1 - al) * y2) / a0; x2 = x1; x1 = x; y2 = y1; y1 = o; s = o; } } };
    struct Who { const char* name; float body; int key; }; for (const auto& who : { Who { "a bass", -1.8f, 48 }, Who { "an alto", 2, 57 }, Who { "a soprano", 3, 64 } })
    {
        const auto play = [&] (float from, float to) { Rig q; q.dry(); q.solo (who.body); q.v[Loose] = 0; q.v[Vibrato] = 0; q.v[Effort] = 0.6f; q.v[Hands] = OneLine; q.v[Chest] = from; q.words ("ah"); q.e->noteOn (who.key, 0.72f); q.run (0.6); for (int i = 0; i < 100; ++i) { q.v[Chest] = i < 50 ? from + (to - from) * (float) i / 50 : to + (from - to) * (float) (i - 50) / 50; q.run (0.01); } return q; };
        const auto tilt = [&] (const Rig& q) { double h[2]; for (int k = 0; k < 2; ++k) { const double w = 6.283185307179586 * 440 * std::pow (2.0, (who.key - 69) / 12.0) * (k + 1) / q.sr; double a = 0, b = 0; const size_t n0 = (size_t) (0.6 * q.sr), n1 = q.l.size(); for (size_t i = n0; i < n1; ++i) { const double t = 0.5 - 0.5 * std::cos (6.283185307179586 * (double) (i - n0) / (double) (n1 - n0)); a += t * q.l[i] * std::cos (w * (double) i); b += t * q.l[i] * std::sin (w * (double) i); } h[k] = 10 * std::log10 (a * a + b * b + 1e-12); } return h[0] - h[1]; };
        const auto low = play (0, 0), mid = play (0.5f, 0.5f), up = play (1, 1), turned = play (0, 1); const double a = tilt (low), b = tilt (mid), c = tilt (up); const double l0 = low.db (0.6, 1.6), l1 = mid.db (0.6, 1.6), l2 = up.db (0.6, 1.6);
        check (a > b + 1.5 && (who.body < 0 || b > c + 0.5), std::string (who.name) + ": first overtone against the second " + num (a) + " dB in a head voice, " + num (b) + " in the middle, " + num (c) + " in a chest voice"); check (std::max ({ std::abs (l0 - l1), std::abs (l2 - l1) }) < 1.5, "and as loud: " + num (l0) + ", " + num (l1) + ", " + num (l2) + " dB");
        double still = 0, moved = 0; std::vector<double> y; for (const auto* q : { &low, &mid, &up }) { high (*q, 13000, y); for (size_t i = (size_t) (0.5 * q->sr); i < y.size(); ++i) still = std::max (still, std::abs (y[i])); } high (turned, 13000, y); for (size_t i = (size_t) (0.5 * turned.sr); i < y.size(); ++i) moved = std::max (moved, std::abs (y[i])); check (20 * std::log10 (moved / (still + 1e-9)) < 4, "turned from end to end and back in a second: nothing sharper than when it stands still (" + num (20 * std::log10 (moved / (still + 1e-9))) + " dB)");
    }
}
static void steal()
{
    Rig q; q.v[Hands] = EveryoneEveryKey; q.v[Release] = 3; q.words ("strange lights in the garden"); Dice d; for (int i = 0; i < 400; ++i) { const int n = 30 + (int) (d.even() * 60); if (d.even() < 0.6f) q.e->noteOn (n, 0.3f + 0.7f * d.even()); else q.e->noteOff (n); if (i % 37 == 0) q.v[Hands] = (float) (i / 37 % 3); if (i % 53 == 0) q.e->pedal ((i / 53) & 1); if (i % 29 == 0) q.v[People] = (float) (i / 29 % 4); q.run (0.02 * d.even()); } q.e->pedal (false); for (int n = 0; n < 128; ++n) q.e->noteOff (n); q.v[Release] = 0.1f; q.run (3); check (q.finite() && q.peak() <= 1, "four hundred random keys: never above full level (" + num (q.peak(), 2) + ")"); q.clear(); q.run (6); q.clear(); q.run (1); check (q.db (0, 1) < -75 && q.e->throatsNow == 0, "and nobody is left singing (" + num (q.db (0, 1)) + " dB, " + num (q.e->throatsNow, 0) + " throats)");
}
static void swaps()
{
    for (int from = 0; from < 3; ++from) for (int to = 0; to < 3; ++to) { Rig q; q.dry(); q.words ("ah"); q.v[Hands] = (float) from; q.e->noteOn (60, 0.7f); q.run (0.5); q.v[Hands] = (float) to; q.e->whole(); q.run (1.5); check (q.db (1.2, 1.9) > -35, "another sound while a key is held, " + num (from, 0) + " to " + num (to, 0) + ": still singing (" + num (q.db (1.2, 1.9)) + " dB)"); q.e->noteOff (60); q.run (2); check (q.e->throatsNow == 0, "and it stops with the key"); }
}
static void speed()
{
    const auto timed = [] (const char* what, Rig& q) { q.run (0.5); const auto a = std::chrono::steady_clock::now(); q.run (5); const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); std::printf ("      %-40s %5.1f%% of one core, %d throats\n", what, t / 5 * 100, q.e->throatsNow.load()); return t / 5; };
    { Rig q; q.words ("ah"); for (int n : { 48, 55, 64 }) q.e->noteOn (n, 0.7f); check (timed ("eight share a chord", q) < 0.10, "light enough"); } { Rig q; q.words ("ah"); q.v[Hands] = EveryoneEveryKey; for (int n : { 48, 55, 60, 64, 67, 71, 74, 79 }) q.e->noteOn (n, 0.7f); check (timed ("all of them on eight keys", q) < 0.35, "bearable"); } { Rig q; q.v[Space] = 0; q.run (0.1); timed ("nobody sings", q); } { Rig q (96000); q.words ("ah"); for (int n : { 48, 55, 64 }) q.e->noteOn (n, 0.7f); timed ("eight share a chord, 96 kHz", q); } { Rig q; q.words ("ah"); q.v[People] = 3; for (int n : { 48, 55, 64 }) q.e->noteOn (n, 0.7f); check (timed ("four behind each of the eight masks", q) < 0.2, "bearable"); }
    for (int k = 0; k < 4; ++k) { Rig q; q.words ("ah ee oh ooh"); q.v[People] = (float) k; for (int w = 0; w < 4; ++w) { for (int n : { 48, 55, 64 }) q.e->noteOn (n, 0.7f); q.run (1.4); for (int n : { 48, 55, 64 }) q.e->noteOff (n); q.run (0.1); } q.save ("out/crowd" + num (k + 1, 0) + ".wav"); std::printf ("      %d behind each mask: %.1f dB\n", k + 1, q.db (0.2, 6)); }
}
static void rates()
{
    double first = 0; for (double sr : { 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) { Rig q (sr); q.words ("ah"); for (int n : { 48, 55, 64 }) q.e->noteOn (n, 0.7f); q.run (2); const double d = q.db (0.5, 2); if (first == 0) first = d; check (q.finite() && q.peak() <= 1 && d > -40, num (sr, 0) + " Hz: " + num (d) + " dB"); }
}
static void chantTest (const std::string& dir)
{
    Rig q; q.words ("take me a-way to-night"); q.v[Chant] = 1; q.v[ChantRate] = 4; q.v[Gate] = 0.6f; auto& lane = q.book[0].lane; for (int i = 0; i < kSteps; ++i) { lane.step[(size_t) i].kind = i % 4 == 3 ? Rest : i % 4 == 1 ? Hold : Sing; lane.step[(size_t) i].times = i == 14 ? 3 : 1; lane.step[(size_t) i].move = (signed char) (i / 4); } q.e->adopt (q.book); for (int n : { 57, 60, 64 }) q.e->noteOn (n, 0.8f); q.run (4); const double on = q.db (0.2, 4); for (int n : { 57, 60, 64 }) q.e->noteOff (n); q.run (6); q.save (dir + "/chant.wav"); check (on > -40 && q.db (9, 10) < -60, "a chant sings (" + num (on) + " dB) and stops with the keys (" + num (q.db (9, 10)) + ")");
    { Rig a; a.words ("ta"); a.dry(); a.v[Chant] = 1; a.v[ChantRate] = 2; a.v[Gate] = 0.4f; a.clock.running = true; auto& s = a.book[0].lane; for (auto& x : s.step) x.kind = Rest; s.step[0].kind = s.step[4].kind = s.step[8].kind = Sing; a.e->adopt (a.book); a.e->noteOn (57, 0.8f); a.run (4); bool ok = true; for (int i = 0; i < 16; ++i) { const double level = a.db (i * 0.25 + 0.03, i * 0.25 + 0.12); std::printf (" %.0f", level); ok = ok && ((level > -30) == (i % 16 == 0 || i % 16 == 4 || i % 16 == 8)); } check (ok, "steps fall where they are drawn, in time with the host"); }
}
// one breath: on a joined line the voice goes on through an n, an m or an l, on high notes as well, and the vibrato does not start over
static void breathTest()
{
    for (const char* w : { "ah nah nah nah", "ah mah mah mah", "ah lah lah lah" }) for (int key : { 57, 67, 74, 79 })
    {
        Rig q; q.dry(); q.solo(); q.v[Loose] = 0; q.v[Vibrato] = 0; q.v[Breath] = 0; q.v[Growl] = 0; q.v[Hands] = OneLine; q.words (w); int last = -1;
        for (int n : { key, key + 2, key, key + 2 }) { q.e->noteOn (n, 0.7f); if (last >= 0) q.e->noteOff (last); last = n; q.run (0.7); }
        // loudness every 5 ms, from the middle of the first note to the middle of the last
        const size_t h = (size_t) (q.sr * 0.005); std::vector<double> e; double worst = 0; for (size_t i = (size_t) (0.4 * q.sr); i + 4 * h < (size_t) (2.45 * q.sr); i += h) { double s = 1e-12, top = 0; for (size_t k = i; k < i + 4 * h; ++k) { s += q.l[k] * q.l[k]; top = std::max (top, (double) std::abs (q.l[k])); } e.push_back (10 * std::log10 (s / (4 * (double) h))); worst = std::max (worst, 20 * std::log10 (top) - e.back()); }
        auto sorted = e; std::sort (sorted.begin(), sorted.end()); const double dip = sorted.front() - sorted[sorted.size() / 2]; check (dip > -9 && worst < 20, std::string (w).substr (3, 3) + " on key " + std::to_string (key) + ": the voice goes on (sinks " + num (-dip, 1) + " dB, highest peak " + num (worst, 1) + " dB)");
    }
}
// what a plugin and a pair of hands do that a tidy test doesn't: words told one by one, the same key again before the old one is over, another sound at a bad moment, the pedal
static void handsTest()
{
    struct Told { std::vector<std::pair<int, bool>> all; std::array<int, 128> on {}; }; const auto run = [] (Rig& q, Told& t, double seconds) { for (int n = (int) (seconds * q.sr / 64 + 0.5); n-- > 0;) { q.run (64 / q.sr); for (int i = 0; i < q.e->toldCount; ++i) { const auto& x = q.e->told[(size_t) i]; t.all.push_back ({ x.note, x.vel > 0 }); t.on[(size_t) x.note] += x.vel > 0 ? 1 : -1; } } };
    const auto fresh = [] (Rig& q, const char* w, int hands, bool ahead = true) { q.dry(); q.v[Loose] = 0; q.v[Hands] = (float) hands; q.v[Ahead] = ahead ? 1.f : 0.f; q.v[MidiOut] = 1; q.words (w); q.run (0.1); };
    // the plugin says before every key which word is next. That must sound the same as when nobody says anything
    { double off = 0, left = 0; for (bool first : { false, true }) for (double each : { 0.05, 0.1, 0.25, 0.6 }) { std::vector<float> was; for (bool says : { false, true }) { Rig q; fresh (q, "oh strong and strange", 0); q.e->seed (5); for (int i = 0; i < 12; ++i) { if (i > 0 && first) q.e->noteOff (57 + (i - 1) % 3); if (says) q.e->jump (i % 4); q.e->noteOn (57 + i % 3, 0.8f); if (i > 0 && ! first) q.e->noteOff (57 + (i - 1) % 3); q.run (each); } q.e->noteOff (57 + 11 % 3); const double end = (double) q.l.size() / q.sr; q.run (4); left = std::max (left, q.rms (end + 3, end + 4)); if (! says) was = q.l; else for (size_t i = 0; i < was.size(); ++i) off = std::max (off, (double) std::abs (was[i] - q.l[i])); } } check (left < 1e-5, "words told one by one: nobody is left hanging (" + num (20 * std::log10 (left + 1e-9)) + " dB)"); check (off < 1e-6, "and they sound the same as words that come by themselves (" + num (off, 4) + ")"); }
    // the same key again, soon after it came up
    { std::string silent; for (int hands = 0; hands < 3; ++hands) for (bool chants : { false, true }) for (double gap : { 0.005, 0.03, 0.06, 0.15, 0.3 }) { if (hands == 2 && gap < 0.02) continue; Rig q; Told t; fresh (q, "pa cem", hands); if (chants) { q.v[Chant] = 1; q.v[ChantRate] = 3; q.v[Gate] = 0.9f; for (auto& s : q.book[0].lane.step) s.kind = Sing; q.e->adopt (q.book); } q.e->noteOn (48, 0.8f); q.e->noteOn (55, 0.8f); run (q, t, 1); q.e->noteOff (55); run (q, t, gap); q.e->noteOn (55, 0.8f); run (q, t, 0.8); double both = 0; for (int i = 0; i < 40; ++i) { run (q, t, 0.05); both += t.on[55] > 0 ? 1 : 0; } if (both < 10) silent += " " + std::to_string (hands) + (chants ? "c" : "") + "/" + num (gap * 1000, 0); q.e->noteOff (55); q.e->noteOff (48); run (q, t, 3); int hang = 0; for (int x : t.on) hang += x != 0; if (hang) silent += " hangs" + std::to_string (hands) + "/" + num (gap * 1000, 0); } check (silent.empty(), "the same key pressed again is sung for as long as it is held" + (silent.empty() ? "" : ", but not:" + silent)); }
    // another sound just after the keys came up, and just after they went down
    { double left = 0; bool sings = true; for (double wait : { 0.02, 0.1, 0.25 }) { Rig q; Told t; fresh (q, "pa cem", 0); for (int n : { 48, 55, 60 }) q.e->noteOn (n, 0.8f); run (q, t, 1); for (int n : { 48, 55, 60 }) q.e->noteOff (n); run (q, t, wait); q.e->whole(); double end = (double) q.l.size() / q.sr; run (q, t, 4); left = std::max (left, q.rms (end + 3, end + 4)); for (int n : { 48, 55, 60 }) q.e->noteOn (n, 0.8f); run (q, t, wait); q.e->whole(); run (q, t, 1.5); for (int n : { 48, 55, 60 }) sings = sings && t.on[(size_t) n] == 1; for (int n : { 48, 55, 60 }) q.e->noteOff (n); end = (double) q.l.size() / q.sr; run (q, t, 4); left = std::max (left, q.rms (end + 3, end + 4)); } check (left < 1e-5, "another sound while notes are ending: they still end (" + num (20 * std::log10 (left + 1e-9)) + " dB)"); check (sings, "another sound while notes are on their way: they still come"); }
    // the pedal
    { double left = 0; bool holds = true; for (bool ahead : { false, true }) for (int hands = 0; hands < 2; ++hands) { Rig q; Told t; fresh (q, "pa cem", hands, ahead); q.e->pedal (true); for (int n : { 48, 55, 60 }) q.e->noteOn (n, 0.8f); run (q, t, 0.6); for (int n : { 48, 55, 60 }) q.e->noteOff (n); run (q, t, 1); holds = holds && t.on[48] == 1 && t.on[60] == 1; q.e->pedal (false); run (q, t, 2); for (int n : { 48, 55, 60 }) q.e->noteOn (n, 0.8f); run (q, t, 0.6); q.e->pedal (true); for (int n : { 48, 55, 60 }) q.e->noteOff (n); run (q, t, 0.05); q.e->pedal (false); run (q, t, 0.1); q.e->pedal (true); const double end = (double) q.l.size() / q.sr; run (q, t, 4); left = std::max (left, q.rms (end + 3, end + 4)); q.e->pedal (false); } check (holds, "the pedal holds a chord"); check (left < 1e-5, "and lets go of it when it comes up, also when it goes down again at once (" + num (20 * std::log10 (left + 1e-9)) + " dB)"); }
    // what other instruments are told: each note once, in the right order
    { std::string bad; for (int hands : { 0, 2 }) for (double each : { 0.3, 0.7 }) { Rig q; Told t; fresh (q, "oh strong and strange", hands); q.solo(); const int keys[] = { 60, 64, 62, 67 }; for (int i = 0; i < 4; ++i) { q.e->noteOn (keys[i], 0.8f); if (i) { run (q, t, 0.004); q.e->noteOff (keys[i - 1]); } run (q, t, each); } q.e->noteOff (67); run (q, t, 3); std::string s; for (const auto& [n, on] : t.all) if (on) s += std::to_string (n) + " "; if (s != "60 64 62 67 ") bad += " [" + s + "]"; } check (bad.empty(), "four notes in one breath are four notes for another instrument" + bad); }
    // a word without a vowel is over when it is over
    { double at[2] {}; for (int before = 0; before < 2; ++before) { Rig q; fresh (q, "[t] tah", 0, false); q.solo(); q.v[Attack] = 0.005f; if (before) { q.e->noteOn (57, 0.8f); q.run (0.2); q.e->noteOff (57); q.run (2.5); } else q.e->jump (1); q.clear(); q.e->noteOn (57, 0.8f); q.run (0.6); const double top = q.peak(); for (size_t i = 0; i < q.l.size(); ++i) if (std::abs (q.l[i]) > top * 0.05) { at[before] = (double) i / q.sr; break; } } check (std::abs (at[1] - at[0]) < 0.015, "a t after a rest comes at once, whatever was sung before it (" + num (at[0] * 1000, 0) + " and " + num (at[1] * 1000, 0) + " ms)"); }
}
static void aheadTest()
{
    // where does the vowel start? with Sing ahead it should be the same whatever comes before it
    double at[2][3] {}; for (int a = 0; a < 2; ++a) for (int w = 0; w < 3; ++w) { Rig q; q.dry(); q.solo(); q.v[Loose] = 0; q.v[Ahead] = (float) a; q.v[Attack] = 0.005f; q.words (w == 0 ? "ah" : w == 1 ? "shah" : "strah"); q.run (0.2); q.e->noteOn (57, 0.8f); q.run (0.8); double top = 0; std::vector<double> low; for (size_t i = 0; i + 480 < q.l.size(); i += 48) { double s = 0, z = 0; for (size_t k = i; k < i + 480; ++k) { z += (q.l[k] - z) * 0.08; s += z * z; } low.push_back (s); top = std::max (top, s); } for (size_t i = 0; i < low.size(); ++i) if (low[i] > top * 0.25) { at[a][w] = (double) i * 0.001 + 0.005 - 0.2; break; } }
    std::printf ("      vowel starts after: %.0f %.0f %.0f ms, ahead: %.0f %.0f %.0f ms\n", at[0][0] * 1000, at[0][1] * 1000, at[0][2] * 1000, at[1][0] * 1000, at[1][1] * 1000, at[1][2] * 1000); check (std::abs (at[1][1] - at[1][0]) < 0.03, "sung ahead, a hiss before the vowel doesn't move it");
    // a voiced r is as loud as a vowel, so for those the throat itself is asked, sound by sound
    { std::vector<double> on; for (const char* w : { "ah", "rah", "shah", "strah" }) { Rig q; q.dry(); q.solo(); q.v[Loose] = 0; q.v[Ahead] = 1; q.words (w); q.run (0.2); q.e->noteOn (57, 0.8f); double t2 = 0; while (t2 < 0.6 && q.e->watch[0].phone.load() != AA) { q.run (0.001); t2 += 0.001; } on.push_back (t2); } bool same = true; for (double x : on) same = same && std::abs (x - on[0]) < 0.005; std::printf ("      the vowel itself: %.0f %.0f %.0f %.0f ms\n", on[0] * 1000, on[1] * 1000, on[2] * 1000, on[3] * 1000); check (same && on[0] < 0.5, "sung ahead, every vowel lands at the same moment"); }
    // a key waits for 130 ms. Another verse in the meantime is for the next key, not for this one
    // the new word begins before the old one is let go: its last consonants must not get lost on the way, whether the keys overlap, touch or leave a gap, and on the same key again
    for (const auto& [gap, how] : { std::pair { -0.004, "overlap" }, std::pair { 0.004, "touch" }, std::pair { 0.06, "leave a gap" } }) { int lost = 0, all = 0; for (double each : { 0.22, 0.35, 0.6 }) { Rig q; q.dry(); q.solo(); q.v[Loose] = 0; q.v[Hands] = 2; q.v[Ahead] = 1; q.words ("self my hand on life go"); struct K { double at; bool on; int n; }; std::vector<K> k; const int keys[] = { 57, 57, 60, 60, 59, 57 }; for (int i = 0; i < 6; ++i) { k.push_back ({ 0.1 + i * each, true, keys[i] }); k.push_back ({ 0.1 + (i + 1) * each - gap, false, keys[i] }); } std::stable_sort (k.begin(), k.end(), [] (const K& a, const K& b) { return a.at < b.at; });
        std::vector<int> heard; double now = 0; size_t next = 0; const double end = 6 * each + 1; while (now < end) { while (next < k.size() && k[next].at <= now + 1e-9) { if (k[next].on) q.e->noteOn (k[next].n, 0.8f); else if (! (next + 1 < k.size() && k[next].n == k[next + 1].n && gap < 0)) q.e->noteOff (k[next].n); ++next; } q.run (0.002); now += 0.002; const int p = q.e->watch[0].phone.load(); if (p >= 0 && (heard.empty() || heard.back() != p)) heard.push_back (p); }
        size_t at2 = 0; for (const char* w : { "s", "eh", "l", "f", "m", "ay", "h", "ae", "n", "d", "aa", "n", "l", "ay", "f", "g", "ow" }) { const int p = phoneNamed (w); ++all; size_t z = at2; while (z < heard.size() && heard[z] != p) ++z; if (z < heard.size()) at2 = z + 1; else ++lost; } }
        check (lost == 0, "sung ahead, no sound gets lost when the keys " + std::string (how) + ": " + std::to_string (all - lost) + " of " + std::to_string (all)); }
    // keys at random in every way of sharing them out, with and without the pedal and drums: no note may hang, nothing may pop more than it does live
    for (int hands = 0; hands < 3; ++hands)
    {
        double worst[2] {}, left = 0; bool fine = true; for (int a = 0; a < 2; ++a) for (int seed = 0; seed < 3; ++seed)
        {
            Rig q; q.dry(); q.v[Hands] = (float) hands; q.v[Ahead] = (float) a; q.v[Drums] = seed == 2 ? 2.f : 0.f; q.v[WordsOn] = seed == 1 ? (float) AfterBreath : q.v[WordsOn]; q.words ("and strong winds stripped the last of the leaves self strength asks - ah oh"); unsigned x = 77u + (unsigned) (seed * 13 + hands); const auto dice = [&] (int n) { x = x * 1664525u + 1013904223u; return (int) ((x >> 12) % (unsigned) n); }; std::vector<int> held;
            for (int k = 0; k < 160; ++k) { const int d = dice (10); if (d < 5 || held.empty()) { const int n = 48 + dice (24); q.e->noteOn (n, 0.3f + 0.07f * (float) dice (10)); held.push_back (n); } else if (d < 9) { const size_t i = (size_t) dice ((int) held.size()); const int n = held[i]; std::erase (held, n); q.e->noteOff (n); } else if (seed == 1) q.e->pedal (dice (2) == 1); else if (seed == 2) q.e->drum (dice (3), 0.7f); q.run (0.004 + 0.012 * dice (22)); }
            for (int n : held) q.e->noteOff (n); q.e->pedal (false); const double end = (double) q.l.size() / q.sr; q.run (5); fine = fine && q.finite(); left = std::max (left, q.rms (end + 4, end + 5));
            double top = 0, sum = 0; for (size_t i = 2; i < q.l.size(); ++i) { const double j = std::abs (q.l[i] - 2 * q.l[i - 1] + q.l[i - 2]); top = std::max (top, j); sum += j * j; } worst[a] = std::max (worst[a], top / std::sqrt (sum / (double) q.l.size()));
        }
        std::printf ("      hands %d: sharpest corner live %.0f, ahead %.0f times the usual; left after letting go %.1e\n", hands, worst[0], worst[1], left); check (fine && left < 1e-4, "sung ahead, keys at random: nothing hangs"); check (worst[1] < std::max (worst[0] * 1.5, 26.0), "and nothing pops");      // 26: what it was before live playing got smoother (15 to 23 instead of 18 to 29)
    }
    Rig q; q.dry(); q.solo(); q.v[Ahead] = 1; q.words ("ah"); q.words ("ee", 1); q.run (0.2); q.e->noteOn (57, 0.8f); q.run (0.03); q.e->switchVerse (1); q.run (0.5); const int first = q.e->watch[0].phone.load(); q.e->noteOff (57); q.run (0.6); q.e->noteOn (57, 0.8f); q.run (0.5); const int second = q.e->watch[0].phone.load(); check (first == AA && second == IY, "a verse changed while a key waits: this one sings " + std::string (phone (first).name) + ", the next one " + phone (second).name);
}
// what a review of the code found: things that happen in the 0.32 s between a key and its vowel, sung ahead
static void corners()
{
    if (diction::kUneven > 1)       // uneven, but no text gets louder as a whole, a lone sound is as loud as it was, and Latin isn't touched
    {
        const auto sum = [] (const std::vector<Syllable>& t, bool more) { float a = 0; for (const auto& w : t) a += more ? w.more : diction::weight (w); return a / (float) t.size(); }; const auto line = read ("the sound of the sea in the heart of the night", true), oh = read ("oh", true), latin = read ("kyrie eleison", false); float lo = 99, hi = -99; for (const auto& w : line) { lo = std::min (lo, diction::weight (w)); hi = std::max (hi, diction::weight (w)); }
        float most = 0; for (const auto& w : latin) most = std::max (most, std::abs (w.more)); check (std::abs (sum (line, true)) < 0.01f && std::abs (oh[0].more) < 0.01f && most == 0 && hi - lo > 4, "syllables are uneven (" + num (lo, 1) + " to " + num (hi, 1) + " dB), no text is louder for it, and Latin stays");
        const auto mine = readWords ("the sound of the sea in the heart of the night", true, { { "heart", "hart", true } }, nullptr); check (mine.size() == line.size() && std::abs (sum (mine, true)) < 0.01f, "a text with a word of your own is weighed as one (" + num (sum (mine, true), 3) + ")");
    }
    if (diction::kEnglish > 0)       // somebody who joins on a held "to" sings the same oo as those who said the t. Latin has its own
    {
        auto w = read ("to", true)[0]; float said[3] {}, joined[3] {}, latin[3] {}; diction::english (w, UW, 9, said); w.join(); diction::english (w, UW, 0, joined); auto l = read ("tu", false)[0]; const bool touched = diction::english (l, UW, 0, latin);
        check (w.onsets == 0 && said[1] > 1 && std::abs (said[1] - joined[1]) < 0.05f && ! touched, "who joins on a held \"to\" has the oo of the others (" + num (joined[1], 1) + " and " + num (said[1], 1) + " semitones forward), and Latin keeps its own");
    }
    constexpr double kLate = Engine::kAhead; struct Heard { double at; int note; bool on; }; using List = std::vector<Heard>;
    const auto listen = [] (Rig& q, List& t, double seconds) { for (int n = (int) (seconds * q.sr / 32 + 0.5); n-- > 0;) { q.run (32 / q.sr); for (int i = 0; i < q.e->toldCount; ++i) { const auto& x = q.e->told[(size_t) i]; t.push_back ({ (double) q.l.size() / q.sr, x.note, x.vel > 0 }); } } };
    const auto fresh = [] (Rig& q, const char* w, int hands, bool ahead = true) { q.dry(); q.v[Loose] = 0; q.v[Hands] = (float) hands; q.v[Ahead] = ahead ? 1.f : 0.f; q.v[MidiOut] = 1; q.words (w); q.run (0.1); };
    const auto now = [] (const Rig& q) { return (double) q.l.size() / q.sr; };
    const auto when = [] (const List& t, int note, bool on, double from) { for (const auto& h : t) if (h.note == note && h.on == on && h.at >= from) return h.at - from; return 9.0; };
    { Rig q; List t; fresh (q, "ah mee", 0); q.v[Drums] = 1; for (int n : { 48, 55 }) q.e->noteOn (n, 0.8f); listen (q, t, 1.5); const double at = now (q); q.e->drum (0, 0.8f); listen (q, t, 0.015); q.e->noteOn (62, 0.8f); listen (q, t, 1); const double x = when (t, 62, true, at); check (x > 0.15 && x < kLate + 0.05, "a key just after a drum waits for its moment (" + num (x * 1000, 0) + " ms)"); }
    for (int hands : { 0, 1 }) for (int rate : { 3, 5 })
    {
        Rig q; List t; fresh (q, "pa cem", hands); q.v[Chant] = 1; q.v[ChantRate] = (float) rate; q.v[Gate] = 0.9f; for (auto& s : q.book[0].lane.step) s.kind = Sing; q.e->adopt (q.book); q.clock.running = true; q.clock.bpm = 120; q.clock.beat = 0; for (int n : { 48, 55 }) q.e->noteOn (n, 0.8f); listen (q, t, 4 - now (q) + 0.1); for (int n : { 48, 55 }) q.e->noteOff (n); for (int n : { 50, 57 }) q.e->noteOn (n, 0.8f); const double at = now (q); listen (q, t, 2);
        const double on = when (t, 50, true, at); bool old = false; for (const auto& h : t) old = old || ((h.note == 48 || h.note == 55) && h.on && h.at > at + kLate + 0.02); for (int n : { 50, 57 }) q.e->noteOff (n); const double end = now (q) + 3; q.run (4); check (on > kLate - Engine::kAheadChant - 0.02 && on < kLate + 0.55 && ! old && q.rms (end, end + 1) < 1e-4, "a chant changes its chord on the beat, hands " + num (hands, 0) + ", rate " + num (rate, 0) + " (" + num (on * 1000, 0) + " ms)");
    }
    { Rig q; List t; fresh (q, "ah strong", 0); for (int n : { 57, 60, 64 }) q.e->noteOn (n, 0.8f); listen (q, t, 2); const double at = now (q); q.e->noteOn (65, 0.8f); q.e->noteOff (64); listen (q, t, 1.5); double lo = 9, hi = 0; for (int n : { 57, 60, 65 }) { const double x = when (t, n, true, at); lo = std::min (lo, x); hi = std::max (hi, x); } check (hi < 1 && hi - lo < 0.03, "a chord is one chord for another instrument (" + num (lo * 1000, 0) + " to " + num (hi * 1000, 0) + " ms)"); }
    for (int what = 0; what < 3; ++what) for (bool ahead : { false, true }) { std::vector<float> a; double at = 0, first = 9; for (bool bends : { false, true }) { Rig q; fresh (q, "ah", 0, ahead); q.solo(); q.e->seed (3); q.e->noteOn (57, 0.8f); q.run (1); at = now (q); if (bends) { if (what == 0) q.e->bend (0.5f); else if (what == 1) q.e->wheel (1); else q.e->press (1); } q.run (1); if (! bends) a = q.l; else for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i] - q.l[i]) > 1e-5f) { first = (double) i / q.sr - at; break; } } const double due = ahead ? kLate : 0; check (std::abs (first - due) < 0.02, std::string (what == 0 ? "a bend" : what == 1 ? "the wheel" : "pressure") + (ahead ? " waits as long as the notes" : " comes at once") + " (" + num (first * 1000, 0) + " ms)"); }
    { const auto pitchAfter = [&] (bool full) { Rig q; fresh (q, "ooh", 0); q.solo(); q.v[Vibrato] = 0; q.e->noteOn (57, 0.8f); q.run (0.5); q.e->bend (1); q.run (0.6); if (full) for (int i = 0; i < 5000; ++i) q.e->wheel (0.001f * (float) (i % 2)); q.e->bend (0); q.run (2); double z[4] {}, was = 0; int up = 0; for (size_t i = q.l.size() - 48000; i < q.l.size(); ++i) { double x = q.l[i]; for (double& f : z) x = f += (x - f) * 0.02; up += was < 0 && x >= 0; was = x; } return up; }; const int a = pitchAfter (false), b = pitchAfter (true); check (std::abs (a - 220) < 6 && std::abs (b - 220) < 6, "a bend comes back, however much else is turned (" + num (a, 0) + " and " + num (b, 0) + " Hz)"); }
    // the vowel lands on its moment, whatever they were singing and however the notes were held
    const auto lands = [&] (const char* one, const char* two, int which, int phoneTo, bool pedal) { Rig q; fresh (q, one, 0); if (two) q.words (two, 1); q.solo(); q.run (0.1); q.e->jump (which); q.e->noteOn (57, 0.8f); q.run (1.5); if (pedal) { q.e->pedal (true); q.run (0.05); q.e->noteOff (57); q.run (0.5); } if (two) { q.e->switchVerse (1); q.run (0.01); } q.e->noteOn (60, 0.8f); if (! pedal) q.e->noteOff (57); double t2 = 0; while (t2 < 1 && ! (t2 > 0.05 && q.e->watch[0].phone.load() == phoneTo)) { q.run (0.001); t2 += 0.001; } return t2; };
    { const double same = lands ("strong lee", nullptr, 0, IY, false), other = lands ("strong", "lee", 0, IY, false); check (std::abs (same - other) < 0.012 && std::abs (same - kLate) < 0.04, "the first word of another verse lands on time (" + num (other * 1000, 0) + " ms, in the same verse " + num (same * 1000, 0) + ")"); }
    { const double held = lands ("hand lee", nullptr, 0, IY, false), pedal = lands ("hand lee", nullptr, 0, IY, true); check (std::abs (held - pedal) < 0.02 && std::abs (held - kLate) < 0.04, "so does a word under the pedal (" + num (pedal * 1000, 0) + " ms, held " + num (held * 1000, 0) + ")"); }
    // played live, all of them on every key: a chord is not torn apart by its p
    { double half[2] {}; for (int many = 0; many < 2; ++many) { Rig q; fresh (q, "pah", EveryoneEveryKey, false); q.solo(); q.v[Attack] = 0.005f; q.run (0.5); q.clear(); for (int n : many ? std::vector<int> { 45, 52, 57 } : std::vector<int> { 45 }) q.e->noteOn (n, 0.8f); q.run (0.8); double z = 0, sum = 0, all = 0; for (int go = 0; go < 2; ++go) { z = sum = 0; for (size_t i = 0; i < (size_t) (0.25 * q.sr); ++i) { z += (q.l[i] - z) * 0.08; (go ? sum : all) += z * z; if (go && sum > all * 0.2) { half[many] = (double) i / q.sr; break; } } } } check (std::abs (half[1] - half[0]) < 0.012, "live, three keys sing their p together (" + num (half[0] * 1000, 0) + " and " + num (half[1] * 1000, 0) + " ms)"); }
    { std::string bad; for (int p : { B, D, G, P, T, K }) { const short c = (short) p; int puffs = 0; diction::consonants (&c, 1, true, true, [&] (int, int stage, float) { puffs += stage == 3; }, true); if (puffs != (p == P || p == T || p == K)) bad += std::string (" ") + phone (p).name; } check (bad.empty(), "inside a word only p, t and k have breath behind them" + bad); }
    { Rig q; fresh (q, "ah", 0); q.e->pedal (true); q.e->noteOn (57, 0.8f); q.run (0.5); q.e->noteOff (57); q.run (0.2); q.e->prepare (48000); q.v[Chant] = 1; for (auto& s : q.book[0].lane.step) s.kind = Sing; q.e->adopt (q.book); q.run (0.2); q.e->whole(); q.clear(); q.run (2); check (q.peak() < 1e-5, "after a restart nobody sings what the pedal held before it"); }
}
static void room (const std::string& dir)
{
    for (int p = 0; p < 6; ++p) { Rig q; q.v[Place] = (float) p; q.v[Space] = 0.7f; q.words ("ha"); q.v[Release] = 0.05f; for (int n : { 57, 64 }) q.e->noteOn (n, 0.8f); q.run (0.4); for (int n : { 57, 64 }) q.e->noteOff (n); q.run (14); q.save (dir + "/room" + num (p, 0) + ".wav"); double t = 0; const double top = q.db (0.1, 0.5); for (double s = 0.6; s < 14; s += 0.1) if (q.db (s, s + 0.1) > top - 60) t = s; std::printf ("      place %d: %.1f dB, down 60 dB after %.1f s\n", p, top, t); check (q.finite() && q.peak() <= 1, "place " + num (p, 0)); }
    for (int p : { 3, 4, 5 }) { Rig q; q.v[Place] = (float) p; q.v[Space] = 1; q.v[Shimmer] = 1; q.v[Decay] = 4; q.words ("ah"); for (int n : { 45, 57, 64 }) q.e->noteOn (n, 1); q.run (30); const double a = q.db (10, 12), b = q.db (28, 30); q.e->allOff (false); q.run (10); check (q.finite() && b < a + 3 && q.db (39, 40) < b - 1, "full shimmer in place " + num (p, 0) + " doesn't run away (" + num (a) + ", " + num (b) + ", " + num (q.db (39, 40)) + " dB)"); }
    // the s of somebody up close mustn't ring on under the vowel after it ("streetsthhh"). The room alone is the take with the room less the one without. The squeeze and the tone sit in between, and must not get in the way of it
    const auto ring = [] (float far, float squash, float air) { std::vector<double> y[2]; for (int wet = 0; wet < 2; ++wet) { Rig q; q.dry(); q.solo (2); q.v[(size_t) singerParam (0, SFar)] = far; q.v[Squash] = squash; q.v[Air] = air; q.v[Space] = wet ? 0.35f : 0.f; q.words ("saw"); q.e->noteOn (60, 0.8f); q.run (0.6); double a = 0, b = 0; for (size_t i = 0; i < q.l.size(); ++i) { const double x = q.l[i] + q.r[i], d = x - 2 * a + b; b = a; a = x; y[wet].push_back (d); } }
        double most = 0, after = 0; const int w = 960; for (int at = 0; at + w < 28800; at += w / 2) { double v = 0, r = 0; for (int i = at; i < at + w; ++i) { v += y[0][(size_t) i] * y[0][(size_t) i]; const double d = y[1][(size_t) i] - y[0][(size_t) i]; r += d * d; } if (v > most) { most = v; after = 0; } else after = std::max (after, at > 0 ? r : 0.0); } return 10 * std::log10 (after / most); };
    { const double near = ring (0.42f, 0, 0), squeezed = ring (0.42f, 0.5f, 0.6f), away = ring (1, 0, 0); std::printf ("      the room after an s: %.1f dB up close, %.1f squeezed, %.1f far away\n", near, squeezed, away); check (near < -22 && squeezed < -20 && away > near + 8, "an s up close doesn't ring on in the room"); }
}

// every sound, played: how loud, how high its peaks are, and with "levels", a new Levels.h
static void sounds (const std::string& dir, bool write, const char* only)
{
    std::vector<std::pair<std::string, float>> found; double lo = 99, hi = -99; int i = 0; for (const auto& s : presets())
    {
        const int at = i++; if (only && ! std::strstr (s.name, only)) continue; auto p = presetPatch (at); if (write) { p.v[Volume] = -6; } const float l = loudnessOf (p, s.play), v = write ? p.v[Volume] - 18 - l : p.v[Volume]; found.push_back ({ s.name, v });
        if (! write) { Rig q (44100); q.v = p.v; q.v[Ahead] = 0; q.book = songbook (p); q.e->adopt (q.book); struct T { double at; bool on; int n; float v; }; std::vector<T> t; for (const auto& n : phraseOf (s.play)) { t.push_back ({ n.at / 2, true, n.note, n.vel }); t.push_back ({ (n.at + n.len) / 2, false, n.note, 0 }); } std::stable_sort (t.begin(), t.end(), [] (const T& a, const T& b) { return a.at != b.at ? a.at < b.at : a.on < b.on; }); double now = 0; for (const auto& x : t) { q.run (x.at - now); now = x.at; if (x.on) q.e->noteOn (x.n, x.v); else q.e->noteOff (x.n); } q.run (8 - now + 1.5); if (dir != "-") q.save (dir + "/p" + (at < 10 ? "0" : "") + num (at, 0) + ".wav"); check (l > -19.5 && l < -16.5 && q.peak() <= 1 && q.finite(), std::string (s.name) + ": " + num (l) + " LUFS, peak " + num (q.peak(), 2) + ", volume " + num (v)); }
        else { std::printf ("      %-24s %6.1f LUFS -> volume %5.1f\n", s.name, l, v); lo = std::min (lo, (double) v); hi = std::max (hi, (double) v); }
    }
    if (write) { FILE* o = std::fopen ((dir + "/Levels.h").c_str(), "wb"); if (o) { std::fprintf (o, "#pragma once\n// How far each sound is turned up or down so they all come out equally loud. Measured, not guessed: RenderTest levels writes this file.\nnamespace ev\n{\nstruct Level { const char* name; float db; };\ninline constexpr Level kLevels[] =\n{\n"); for (const auto& [n, v] : found) std::fprintf (o, "    { \"%s\", %.1ff },\n", n.c_str(), v); std::fprintf (o, "};\n} // namespace ev\n"); std::fclose (o); } std::printf ("      from %.1f to %.1f dB\n", lo, hi); }
}

// every sound gives way to another while a chord is held. A snap is a corner in the wave, sharper than anything in either sound. It listens for 7 ms, because after that the new words begin, and a p is a snap too
static void changing()
{
    const int n = (int) presets().size(); struct Row { int from, to; float snap; }; std::vector<Row> rows; for (int i = 0; i < n; ++i) for (int far : { 1, 19 }) rows.push_back ({ i, (i + far) % n, 0 }); std::atomic<int> next { 0 }; std::vector<std::thread> crew;
    for (int k = 0; k < 6; ++k) crew.emplace_back ([&]
    {
        skipTiny(); for (int i; (i = next++) < (int) rows.size();)
        {
            auto& row = rows[(size_t) i]; const auto a = presetPatch (row.from), b = presetPatch (row.to); Rig q; q.v = a.v; q.book = songbook (a); q.e->adopt (q.book); q.e->seed (9); for (int key : { 45, 57, 60, 64 }) q.e->noteOn (key, 0.75f); q.run (1.4); const size_t at = q.l.size(); q.v = b.v; q.book = songbook (b); q.e->adopt (q.book); q.e->whole(); q.run (1.6);
            std::vector<float> d (q.l.size(), 0.f); for (size_t j = 2; j < d.size(); ++j) d[j] = std::max (std::abs (q.l[j] - 2 * q.l[j - 1] + q.l[j - 2]), std::abs (q.r[j] - 2 * q.r[j - 1] + q.r[j - 2]));
            const auto usual = [&] (size_t from, size_t to) { std::vector<float> x (d.begin() + (long) from, d.begin() + (long) to); const auto m = x.begin() + (long) (x.size() * 0.999); std::nth_element (x.begin(), m, x.end()); return *m; }; row.snap = *std::max_element (d.begin() + (long) at - 24, d.begin() + (long) at + 336) / std::max ({ usual (at / 3, at - 96), usual (at + 9600, d.size()), 0.002f });
        }
    });
    for (auto& t : crew) t.join(); std::sort (rows.begin(), rows.end(), [] (const Row& x, const Row& y) { return x.snap > y.snap; }); int snaps = 0; for (const auto& w : rows) if (w.snap > 4) ++snaps; for (int i = 0; i < std::max (4, std::min (snaps, 12)); ++i) std::printf ("      %-24s to %-24s x%.1f\n", presets()[(size_t) rows[(size_t) i].from].name, presets()[(size_t) rows[(size_t) i].to].name, rows[(size_t) i].snap); check (snaps == 0, num (snaps, 0) + " of " + num ((double) rows.size(), 0) + " changes of sound snap");
}

// and in the half second after the change: is anything sharper than what the old sound was doing and what the new one does when it starts by itself?
static void arriving()
{
    const int n = (int) presets().size(); struct Row { int from, to; float top, own, where; }; std::vector<Row> rows; for (int i = 0; i < n; ++i) rows.push_back ({ i, (i * 7 + 3) % n, 0, 0, 0 }); std::atomic<int> next { 0 }; std::vector<std::thread> crew;
    const auto corner = [] (const Rig& q, size_t from, size_t to, float& where) { float top = 0; for (size_t j = std::max<size_t> (2, from); j < std::min (to, q.l.size()); ++j) for (const auto* x : { &q.l, &q.r }) if (const float d = std::abs ((*x)[j] - 2 * (*x)[j - 1] + (*x)[j - 2]); d > top) { top = d; where = (float) (j - from) / 48.f; } return top; };
    for (int k = 0; k < 2; ++k) crew.emplace_back ([&]
    {
        skipTiny(); for (int i; (i = next++) < (int) rows.size();)
        {
            auto& row = rows[(size_t) i]; const auto a = presetPatch (row.from), b = presetPatch (row.to); const auto take = [&] (bool alone, std::uint32_t seed, float& where) { Rig q; const auto& first = alone ? b : a; q.v = first.v; q.book = songbook (first); q.e->adopt (q.book); q.e->seed (seed); if (alone) q.run (0.05); for (int key : { 48, 55, 60, 64 }) q.e->noteOn (key, 0.8f); if (alone) { q.run (0.6); return corner (q, 2400, 2400 + 24000, where); } q.run (1.9); const size_t at = q.l.size(); q.v = b.v; q.book = songbook (b); q.e->adopt (q.book); q.e->whole(); q.run (0.6); float w; row.own = corner (q, at - 14400, at - 24, w); return corner (q, at - 24, at + 24000, where); };
            float x; row.top = take (false, 9, row.where); for (std::uint32_t seed : { 9u, 77u, 1234u }) row.own = std::max (row.own, take (true, seed, x));
        }
    });
    for (auto& t : crew) t.join(); std::sort (rows.begin(), rows.end(), [] (const Row& x, const Row& y) { return x.top / x.own > y.top / y.own; }); int sharp = 0; for (const auto& w : rows) if (w.top > 3 * w.own && w.top > 0.01f) ++sharp;
    for (int i = 0; i < std::max (6, sharp); ++i) std::printf ("      %-24s to %-24s %.3f after %.0f ms, both by themselves %.3f\n", presets()[(size_t) rows[(size_t) i].from].name, presets()[(size_t) rows[(size_t) i].to].name, rows[(size_t) i].top, rows[(size_t) i].where, rows[(size_t) i].own); check (sharp == 0, num (sharp, 0) + " of " + num ((double) rows.size(), 0) + " sounds arrive with a corner three times as sharp as their own beginning");
}

int main (int argc, char** argv)
{
    skipTiny(); const std::string part = argc > 1 ? argv[1] : "all", dir = argc > 2 ? argv[2] : "."; const auto is = [&] (const char* n) { return part == n || part == "all"; };
    for (int i = 1; i < argc; ++i) if (const char* e = std::strchr (argv[i], '=')) for (int k = 0; k < kParams; ++k) if (std::string (argv[i], (size_t) (e - argv[i])) == defs()[(size_t) k].id) wanted.push_back ({ k, (float) std::atof (e + 1) });
    if (part == "say") { say (dir, argc > 3 ? argv[3] : "hello world", argc > 4 ? std::atof (argv[4]) : 45, argc > 5 ? (float) std::atof (argv[5]) : 0, argc > 6 ? std::atof (argv[6]) : 0.26); return 0; }
    if (part == "tone") { tone (dir, argc > 3 ? std::atoi (argv[3]) : 57, argc > 4 ? argv[4] : "aah"); return 0; }
    if (part == "levels") { sounds (dir, true, nullptr); return 0; } if (part == "sounds") { sounds (dir, false, argc > 3 ? argv[3] : nullptr); return fails; }
    if (part == "conjure") { Dice d; d.s = 12345; double worst = 0; for (int i = 0; i < 40; ++i) { const auto q = conjure (d); const float l = loudnessOf (q.patch, q.play); worst = std::max (worst, (double) std::abs (l + 18)); if (std::abs (l + 18) > 1.5) std::printf ("      %d: %.1f LUFS, %s\n", i, l, q.about.c_str()); } check (worst < 3, "forty conjured sounds, the furthest off by " + num (worst) + " dB"); return fails; }
    if (is ("words")) words(); if (is ("corners")) corners(); if (is ("sing")) sing (dir); if (is ("vowels")) vowels (dir); if (is ("pitch")) pitch(); if (is ("bodies")) bodies(); if (is ("balance")) balance(); if (is ("clicks")) clicks(); if (is ("stepping")) stepping(); if (is ("endings")) endings(); if (is ("chest")) chest(); if (is ("steal")) steal(); if (is ("speed")) speed(); if (is ("swaps")) swaps(); if (is ("changing")) { changing(); arriving(); } if (is ("rates")) rates(); if (is ("chant")) chantTest (dir); if (is ("breath")) breathTest(); if (is ("ahead")) aheadTest(); if (is ("hands")) handsTest(); if (is ("room")) room (dir);
    std::printf (fails ? "%d FAILED\n" : "all fine\n", fails); return fails ? 1 : 0;
}
