// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// What happens to the voices once they have left the mouths: three-band squeeze, grit, tone, echo, and six places to stand in.
#include "Params.h"
#include "Simd.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ev
{
inline constexpr double kPi = 3.14159265358979323846;

// Two chains of all-pass filters that cancel each other above half the rate (Valenzuela and Constantinides). Used both ways.
struct HalfBand
{
    static constexpr int kN = 8; std::array<double, kN> coef {}, px {}, py {};
    HalfBand()
    {
        const double transition = 0.03, k = std::pow (std::tan ((1.0 - transition * 2.0) * kPi / 4.0), 2.0), kk = std::pow (1.0 - k * k, 0.25), e = 0.5 * (1.0 - kk) / (1.0 + kk), e4 = e * e * e * e, q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = kN * 2 + 1;
        for (int c = 1; c <= kN; ++c)
        {
            double num = 0, den = 0.5; for (int i = 0; i < 12; ++i) num += std::pow (q, i * (i + 1)) * std::sin ((i * 2 + 1) * c * kPi / order) * (i & 1 ? -1 : 1); for (int i = 1; i < 12; ++i) den += std::pow (q, i * i) * std::cos (i * 2 * c * kPi / order) * (i & 1 ? -1 : 1);
            const double w = num * std::pow (q, 0.25) / den, ww = w * w, x = std::sqrt ((1.0 - ww * k) * (1.0 - ww / k)) / (1.0 + ww); coef[(size_t) c - 1] = (1.0 - x) / (1.0 + x);
        }
    }
    void reset() { px.fill (0); py.fill (0); }
    void both (double& a, double& b)
    {
        for (size_t i = 0; i < kN; i += 2)
        {
            const double ya = (a - py[i]) * coef[i] + px[i], yb = (b - py[i + 1]) * coef[i + 1] + px[i + 1];
            px[i] = a; py[i] = a = ya; px[i + 1] = b; py[i + 1] = b = yb;
        }
    }
};
struct Halver : HalfBand { float process (double first, double second) { double a = second, b = first; both (a, b); return (float) (0.5 * (a + b)); } };
struct Doubler : HalfBand { void process (float in, float& first, float& second) { double a = in, b = in; both (a, b); first = (float) a; second = (float) b; } };

// a filter with three outputs that can be turned while it runs
struct Svf
{
    float g = 0.1f, k = 1, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0;
    void set (double hz, double q, double sr) { g = (float) std::tan (kPi * std::min (hz, 0.47 * sr) / sr); k = (float) (1 / q); a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void reset() { s1 = s2 = 0; }
    void run (float x, float& low, float& band, float& high) { const float v3 = x - s2; band = a1 * s1 + a2 * v3; low = s2 + a2 * s1 + a3 * v3; s1 = 2 * band - s1; s2 = 2 * low - s2; high = x - k * band - low; }
    float low (float x) { float l, b, h; run (x, l, b, h); return l; }
    float high (float x) { float l, b, h; run (x, l, b, h); return h; }
};

// a delay read between samples with a four-point curve
class DelayLine
{
public:
    void prepare (int longest) { size_t n = 16; while (n < (size_t) longest + 8) n <<= 1; buf.assign (n, 0.f); mask = (int) n - 1; w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); }
    void write (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }        // after this, at (1) is the sample just written
    float at (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    float read (float d) const
    {
        d = std::max (2.f, d); const int i = (int) d; const float f = d - (float) i, a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c); return ((c3 * f + c2) * f + c1) * f + b;
    }
    int size() const { return mask + 1; }
private:
    std::vector<float> buf { std::vector<float> (16, 0.f) }; int mask = 15, w = 0;
};

inline float softly (float x) { x = std::clamp (x, -3.f, 3.f); const float q = x * x; return x * (27 + q) / (27 + 9 * q); }      // like tanh
// the same curve, but the average of it between this moment and the last one instead of a single point: far less of what doesn't belong to the note folds back down
struct Softer
{
    double x = 0, area = 1.4648163848908126; void reset() { x = 0; area = 1.4648163848908126; }
    static double under (double a) { const double t = std::min (3.0, std::abs (a)), q = t * t; return q / 18 + 4.0 / 3 * std::log (q + 3) + (std::abs (a) - t); }
    float operator() (float to) { const double next = under (to), step = to - x, y = std::abs (step) > 1e-3 ? (next - area) / step : (double) softly ((float) (0.5 * (to + x))); x = to; area = next; return (float) y; }
};
inline float glideBy (double seconds, double sr) { return (float) (1 - std::exp (-1 / (std::max (1e-5, seconds) * sr))); }
inline float nearer (float at, float to, float by) { return at <= 0 || std::abs (to / at - 1) < 0.002f ? to : at * std::pow (to / at, by); }      // a filter on its way somewhere else, one step a block: a jump would tick

// ------------------------------------------------------------------ three bands, squeezed from both ends
class Squeeze
{
public:
    void prepare (double rate) { sr = rate; for (auto& c : ch) { c = {}; c.lowA.set (240, 0.70710678, sr); c.lowB = c.lowA; c.restA = c.restB = c.lowA; c.midA.set (3300, 0.70710678, sr); c.midB = c.topA = c.topB = c.midA; c.lag.set (3300, 0.70710678, sr); c.turnA = c.lowA; c.turnB = c.lag; } env.fill (1e-9f); gain.fill (1); much = -1; near16 = glideBy (0.012, sr / 16); up = glideBy (0.006, sr); down = glideBy (0.13, sr); mix = -1; }
    // heldL and heldR are a part of L and R that is wanted by itself as well: it takes the same turns and the same gains, so it can be taken away again afterwards. It has no say in the gains
    void process (float* L, float* R, float* heldL, float* heldR, bool holding, int n, float amount)      // up to 64 samples
    {
        const size_t all = holding ? 4 : 2; float* in4[4] = { L, R, heldL, heldR };
        // The bands turn the wave a little on their way. The untouched sound takes the same turns, always, so that fading the squeeze in or out never sets the two against each other
        for (size_t c = 0; c < all; ++c) { auto& q = ch[c]; const float* x = in4[c]; for (int i = 0; i < n; ++i) { float l, b, h; q.turnA.run (x[i], l, b, h); const float t = l + h - q.turnA.k * b; q.turnB.run (t, l, b, h); plain[c][(size_t) i] = l + h - q.turnB.k * b; } }
        const float target = amount < 0.001f ? 0.f : 1.f; if (mix < 0) mix = target; if (target == 0 && mix <= 0) { asleep = true; much = 0; for (size_t c = 0; c < all; ++c) std::copy_n (plain[c].begin(), n, in4[c]); return; } if (asleep) { asleep = false; env.fill (1e-4f); for (auto& c : ch) for (auto* f : { &c.lowA, &c.lowB, &c.restA, &c.restB, &c.midA, &c.midB, &c.topA, &c.topB, &c.lag }) f->reset(); }
        if (much < 0) much = amount;
        const float by = 1 / (float) (0.02 * sr);
        static constexpr float high[3] = { -21, -23, -31 }, low[3] = { -34, -35, -43 }, makeup[3] = { 0.5f, 1.5f, 3.5f };      // dB. Where it pushes down, where it lifts, and what is given back
        for (int i = 0; i < n; i += 16)
        {
            const int m = std::min (16, n - i); much += (amount - much) * near16; float b[4][3][16]; float* x[4] = { L + i, R + i, heldL + i, heldR + i };
            for (size_t c = 0; c < all; ++c) for (int k = 0; k < m; ++k)
            {
                auto& q = ch[c]; const float in = x[c][k], lo = q.lowB.low (q.lowA.low (in)), rest = q.restB.high (q.restA.high (in)); b[c][1][k] = q.midB.low (q.midA.low (rest)); b[c][2][k] = q.topB.high (q.topA.high (rest)); float l, bd, h; q.lag.run (lo, l, bd, h); b[c][0][k] = l + h - q.lag.k * bd * 1.f;      // the low band goes through the same turn as the other two
            }
            for (size_t j = 0; j < 3; ++j)
            {
                float e = env[j]; for (int k = 0; k < m; ++k) { const float p = 0.5f * (b[0][j][k] * b[0][j][k] + b[1][j][k] * b[1][j][k]) + 1e-12f; e += (p - e) * (p > e ? up : down); } env[j] = e;
                const float db = 10 * std::log10 (e); float g = 0; if (db > high[j]) g = (high[j] - db) * 0.72f; else if (db < low[j]) g = std::min (17.f, (low[j] - db) * 0.62f) * std::clamp ((db + 74) / 14, 0.f, 1.f);
                const float to = std::pow (10.f, (g + makeup[j]) * much / 20), from = gain[j], step = (to - from) / 16; for (size_t c = 0; c < all; ++c) { float v = from; for (int k = 0; k < m; ++k) b[c][j][k] *= v += step; } gain[j] = from + step * (float) m;
            }
            for (int k = 0; k < m; ++k) { mix = target > mix ? std::min (1.f, mix + by) : std::max (target, mix - by); for (size_t c = 0; c < all; ++c) { const float wet = b[c][0][k] + b[c][1][k] + b[c][2][k]; const float dry = plain[c][(size_t) (i + k)]; x[c][k] = mix >= 1 ? wet : dry + (wet - dry) * mix; } }
        }
    }
private:
    struct Channel { Svf lowA, lowB, restA, restB, midA, midB, topA, topB, lag, turnA, turnB; }; std::array<Channel, 4> ch; std::array<std::array<float, 64>, 4> plain {}; std::array<float, 3> env {}, gain {}; float up = 0, down = 0, mix = -1, much = -1, near16 = 0.03f; double sr = 48000; bool asleep = true;
};

// ------------------------------------------------------------------ grit: worked out at twice the rate, and never louder for it
class Dirt
{
public:
    void prepare (double rate) { sr = rate; for (auto& c : ch) { c = {}; c.pre.set (110, 0.6, sr); c.block.set (25, 0.7, sr); } in2 = out2 = went = 1e-6f; slow = glideBy (0.12, sr); step = glideBy (0.0104, sr); mix = 0; dr = 2.2f; awake = false; }
    void process (float* L, float* R, int n, float amount)
    {
        if (amount < 0.001f && mix < 0.001f) { awake = false; return; } if (! awake) { awake = true; for (auto& c : ch) { c.pre.reset(); c.block.reset(); c.up.reset(); c.down.reset(); c.one.reset(); } in2 = out2 = went = 1e-9f; mix = 0; dr = 2.2f; }
        float* x[2] = { L, R }; const float target = std::min (1.f, amount * 6), drive = 2.2f * std::pow (34.f, amount), lean = 0.22f * amount, rest = softly (lean);
        for (int i = 0; i < n; ++i)
        {
            mix += (target - mix) * step; const float dr0 = dr; dr += (drive - dr) * step; float y[2], a2 = 0, b2 = 0, s2 = 0;
            for (size_t c = 0; c < 2; ++c) { const float dry = x[c][i]; float l, b, h, p, q; ch[c].pre.run (dry, l, b, h); const float s = h + 0.35f * l; ch[c].up.process (s, p, q); const float first = ch[c].one (p * dr + lean) - rest, second = ch[c].one (q * dr + lean) - rest; y[c] = ch[c].block.high (ch[c].down.process (first, second)); a2 += dry * dry; b2 += y[c] * y[c]; s2 += s * s; }
            // how loud it has become is measured slowly. How much louder more drive makes it is known at once, so turning the knob doesn't jump out first and come back later
            if (dr != dr0) { const float r = std::sqrt (went), by = dr * (1 + r * dr0) / (dr0 * (1 + r * dr)); out2 *= by * by; }
            in2 += (a2 - in2) * slow; out2 += (b2 - out2) * slow; went += (s2 - went) * slow; const float g = std::sqrt ((in2 + 1e-9f) / (out2 + 1e-7f)); for (size_t c = 0; c < 2; ++c) x[c][i] += (y[c] * g - x[c][i]) * mix;
        }
    }
    float dirty() const { return awake ? mix : 0.f; }
private:
    struct Channel { Svf pre, block; Doubler up; Halver down; Softer one; }; std::array<Channel, 2> ch; float in2 = 0, out2 = 0, went = 0, slow = 0, step = 0.002f, mix = 0, dr = 2; double sr = 48000; bool awake = false;
};

// ------------------------------------------------------------------ echo, from side to side
class Echo
{
public:
    void prepare (double rate) { sr = rate; for (auto& c : ch) { c.line.prepare ((int) (4.2 * sr)); c.lp = c.hp = {}; c.lp.set (6000, 0.6, sr); c.hp.set (220, 0.6, sr); } len = was = 0; fade = 1; level = duck = 0; step = glideBy (0.021, sr); }
    void clear() { for (auto& c : ch) { c.line.reset(); c.lp.reset(); c.hp.reset(); } level = duck = 0; }
    void process (float* L, float* R, float* roomL, float* roomR, int n, float mix, double seconds, float back, float tone, float room)
    {
        const float to = (float) (std::clamp (seconds, 0.02, 4.0) * sr); if (len == 0) len = was = to; if (std::abs (to - len) > 0.5f && fade >= 1) { was = len; len = to; fade = 0; }
        if (mix < 0.001f && level < 1e-5f) { level = 0; for (int i = 0; i < n; ++i) { ch[0].line.write (0); ch[1].line.write (0); } return; }
        const double hz = 900 * std::pow (16.0, (double) tone); for (auto& c : ch) c.lp.set (hz, 0.6, sr); const float across = 1 / (float) (0.05 * sr), quick = glideBy (0.008, sr), slow = glideBy (0.28, sr);
        for (int i = 0; i < n; ++i)
        {
            level += (mix - level) * step; const float dry = std::max (std::abs (L[i]), std::abs (R[i])); duck += (dry - duck) * (dry > duck ? quick : slow); const float quieter = 1 / (1 + 5.5f * duck); fade = std::min (1.f, fade + across);
            const auto tap = [&] (const DelayLine& d) { const float a = d.read (len); return fade >= 1 ? a : a * fade + d.read (was) * (1 - fade); }; const float a = tap (ch[0].line), b = tap (ch[1].line);
            const float fa = softly (ch[0].hp.high (ch[0].lp.low (a)) * 1.02f), fb = softly (ch[1].hp.high (ch[1].lp.low (b)) * 1.02f), in = 0.5f * (L[i] + R[i]); ch[0].line.write (in * 1.15f + fb * back); ch[1].line.write (fa * (0.25f + 0.75f * std::sqrt (back)));
            const float g = level * quieter * 1.2f, oa = (fa + 0.18f * fb) * g, ob = (fb * 1.05f + 0.18f * fa) * g; L[i] += oa; R[i] += ob; roomL[i] += oa * room; roomR[i] += ob * room;
        }
    }
private:
    struct Channel { DelayLine line; Svf lp, hp; }; std::array<Channel, 2> ch; double sr = 48000; float len = 0, was = 0, fade = 1, level = 0, duck = 0, step = 0.001f;
};

// ------------------------------------------------------------------ the places. Sixteen delays that all feed each other
constexpr float kSend = 0.62f;      // how much of the singers up close the room hears
struct PlaceKind { double size, seconds, damp, pre, low; float early, stir, level; };
inline constexpr PlaceKind kPlaces[6] =
{
    { 0.20,  0.28, 7000,  1, 1.0, 0.75f, 0.2f, 1.00f },       // booth
    { 0.40,  0.65, 6500,  5, 1.0, 0.62f, 0.4f, 0.95f },       // living room
    { 0.85,  2.30, 6200, 16, 1.1, 0.45f, 0.8f, 0.80f },       // chapel
    { 1.45,  5.60, 5200, 30, 1.2, 0.32f, 1.0f, 0.66f },       // cathedral
    { 1.90, 12.00, 2700, 38, 1.4, 0.15f, 1.3f, 0.52f },       // cistern
    { 1.70, 22.00, 8500, 45, 0.8, 0.00f, 3.2f, 0.40f },       // nowhere
};
class Hall
{
public:
    static constexpr int kLines = 16;
    void prepare (double rate)
    {
        sr = rate; for (auto& l : line) l.prepare ((int) (0.24 * sr) + 64); for (auto& c : diff) for (auto& d : c) d.prepare ((int) (0.03 * sr) + 64); for (auto& p : pre) p.prepare ((int) (0.2 * sr)); for (auto& s : shift) s.prepare ((int) (0.25 * sr));
        for (size_t c = 0; c < 2; ++c) { cut[c] = shimHigh[c] = shimLow[c] = {}; cut[c].set (130, 0.6, sr); shimHigh[c].set (500, 0.6, sr); shimLow[c].set (7500, 0.6, sr); } for (int i = 0; i < kLines; ++i) { turn[(size_t) i] = (float) i * 0.618034f; turn[(size_t) i] -= std::floor (turn[(size_t) i]); pace[(size_t) i] = (float) ((0.11 + 0.037 * i) * 32 / sr); } lp.fill (0); bass.fill (0); off.fill (0); step.fill (0); place = -1; tick = 0; head = 0; lastL = lastR = 0; quiet = 1; shimStep = glideBy (0.042, sr);
    }
    void clear() { for (auto& l : line) l.reset(); for (auto& c : diff) for (auto& d : c) d.reset(); for (auto& p : pre) p.reset(); for (auto& s : shift) s.reset(); for (auto* f : { &cut, &shimHigh, &shimLow }) for (auto& q : *f) q.reset(); lp.fill (0); bass.fill (0); lastL = lastR = 0; }      // nobody has made a sound in here yet
    void set (int newPlace, float tail)
    {
        if (newPlace == place && tail == lastTail) return; if (newPlace != place) { if (place >= 0) { swapTo = newPlace; swapTail = tail; if (newPlace != place) return; } place = newPlace; } lastTail = tail; swapTo = -1; apply();
    }
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, float shimmer)
    {
        const auto& k = kPlaces[std::max (0, place)]; static constexpr float early[2][6] = { { 7.1f, 12.7f, 19.3f, 27.1f, 38.9f, 53.3f }, { 8.9f, 14.3f, 17.9f, 31.1f, 42.7f, 49.9f } }, eg[6] = { 0.72f, -0.60f, 0.52f, 0.43f, -0.35f, 0.29f };
        int tap[2][6]; for (int c = 0; c < 2; ++c) for (int t = 0; t < 6; ++t) tap[c][t] = preLen + (int) (early[c][t] * (0.35 + 0.65 * std::min (1.6, k.size)) * 0.001 * sr); const float shimTo = shimmer * 0.62f * shimSafe; const float grain = (float) (0.085 * sr);
        for (int i = 0; i < n; ++i)
        {
            if (swapTo >= 0) { quiet -= 1.f / (0.06f * (float) sr); if (quiet <= 0) { quiet = 0; place = swapTo; lastTail = swapTail; swapTo = -1; for (auto& l : line) l.reset(); for (auto& c : diff) for (auto& d : c) d.reset(); lp.fill (0); bass.fill (0); lastL = lastR = 0; apply(); } } else if (quiet < 1) quiet = std::min (1.f, quiet + 1.f / (0.03f * (float) sr));
            if (tick-- == 0) { tick = 31; for (size_t j = 0; j < kLines; ++j) { turn[j] += pace[j]; turn[j] -= std::floor (turn[j]); step[j] = (stir * (quickSin (turn[j]) + 0.4f * quickSin (turn[j] * 2.0f + (float) j * 0.17f)) - off[j]) / 32; } }
            // an octave up: two readers running twice as fast, one fading in while the other fades out
            shim += (shimTo - shim) * shimStep; float sl = 0, sr2 = 0;
            if (shim > 1e-4f) { shift[0].write (lastL); shift[1].write (lastR); head += 1; if (head >= grain) head -= grain; for (int h = 0; h < 2; ++h) { float p = head + (h ? grain * 0.5f : 0.f); if (p >= grain) p -= grain; const float d = grain - p + 4, w = 0.5f - 0.5f * quickCos (p / grain); sl += w * shift[0].read (d); sr2 += w * shift[1].read (d); } sl = softly (shimLow[0].low (shimHigh[0].high (sl)) * shim); sr2 = softly (shimLow[1].low (shimHigh[1].high (sr2)) * shim); }
            float x[2] = { cut[0].high (inL[i]), cut[1].high (inR[i]) }; pre[0].write (x[0]); pre[1].write (x[1]); x[0] = pre[0].at (preLen) + sr2; x[1] = pre[1].at (preLen) + sl; float e[2] = { 0, 0 }; if (k.early > 0) for (int t = 0; t < 6; ++t) { e[0] += eg[t] * pre[(size_t) (t & 1)].at (tap[0][t]); e[1] += eg[t] * pre[(size_t) (1 - (t & 1))].at (tap[1][t]); }
            for (size_t c = 0; c < 2; ++c) for (size_t d = 0; d < 4; ++d) { const float g = d < 2 ? 0.72f : 0.62f, z = d == 3 ? diff[c][d].read (dlen[c][d] + off[c * 2 + 5]) : diff[c][d].at ((int) dlen[c][d]), v = x[c] - g * z; diff[c][d].write (v); x[c] = z + g * v; }
            float y[kLines]; for (size_t j = 0; j < kLines; ++j) { off[j] += step[j]; const float v = line[j].read (len[j] + off[j]); lp[j] += (v - lp[j]) * damp; bass[j] += (lp[j] - bass[j]) * bassAt; y[j] = (lp[j] + bass[j] * bassUp) * gain[j]; }
            float l = 0, r = 0; for (size_t j = 0; j < kLines; j += 2) { l += (j & 4 ? -y[j] : y[j]); r += (j & 8 ? -y[j + 1] : y[j + 1]); } l *= 0.5f; r *= 0.5f; lastL = l; lastR = r;
            for (int h = 1; h < kLines; h <<= 1) for (int j = 0; j < kLines; ++j) if (! (j & h)) { const float a = y[j], b = y[j + h]; y[j] = a + b; y[j + h] = a - b; }
            for (size_t j = 0; j < kLines; ++j) line[j].write (x[j & 1] * (j & 2 ? -0.36f : 0.36f) + y[j] * 0.25f);
            outL[i] = (l + e[0] * k.early) * k.level * loud * quiet; outR[i] = (r + e[1] * k.early) * k.level * loud * quiet;
        }
    }
private:
    void apply()
    {
        const auto& k = kPlaces[std::max (0, place)]; static constexpr double ms[kLines] = { 31.13, 35.71, 39.43, 43.97, 47.59, 52.37, 57.11, 61.73, 66.89, 71.33, 77.03, 82.81, 88.37, 94.73, 101.51, 109.19 }, dms[4] = { 4.71, 3.61, 12.73, 9.31 };
        const double rt = std::min (45.0, k.seconds * lastTail); shimSafe = (float) std::min (1.0, std::pow (9 / rt, 0.5)); for (size_t i = 0; i < kLines; ++i) { len[i] = (float) std::min (0.235 * sr, ms[i] * k.size * 0.001 * sr); gain[i] = (float) std::pow (10.0, -3.0 * len[i] / (sr * rt)); }
        for (size_t c = 0; c < 2; ++c) for (size_t d = 0; d < 4; ++d) dlen[c][d] = (float) std::max (12.0, dms[d] * (c ? 1.07 : 1.0) * (0.45 + 0.55 * std::min (1.5, k.size)) * 0.001 * sr);
        damp = (float) (1 - std::exp (-2 * kPi * std::min (k.damp * std::pow (std::max (0.3, k.size), 0.4) * 1.9, 0.42 * sr) / sr)); bassAt = (float) (1 - std::exp (-2 * kPi * 240 / sr)); bassUp = 0;
        // the bottom may last a little longer than the middle, but never for ever
        { double worst = 0; for (size_t i = 0; i < kLines; ++i) worst = std::max (worst, (double) gain[i]); bassUp = (float) std::min ((k.low - 1) * 0.02, 0.9995 / worst - 1); }
        preLen = std::max (1, (int) (k.pre * 0.001 * sr)); stir = (float) (0.00011 * sr) * k.stir; loud = (float) (1.0 / std::pow (rt / k.seconds, 0.35));
    }
    double sr = 48000; int place = -1, swapTo = -1, preLen = 1, tick = 0; float lastTail = 1, swapTail = 1, damp = 1, bassAt = 0, bassUp = 0, stir = 0, loud = 1, shimSafe = 1, shim = 0, shimStep = 0.0005f, head = 0, lastL = 0, lastR = 0, quiet = 1;
    std::array<DelayLine, kLines> line; std::array<float, kLines> len {}, gain {}, lp {}, bass {}, turn {}, pace {}, off {}, step {}; std::array<std::array<DelayLine, 4>, 2> diff; std::array<std::array<float, 4>, 2> dlen {}; std::array<DelayLine, 2> pre, shift; std::array<Svf, 2> cut, shimHigh, shimLow;
};

// ------------------------------------------------------------------ never past full level. It hears everything a millisecond early, so it can lean back gently before the peak is there
class Ceiling
{
public:
    void prepare (double rate) { n = std::clamp ((int) (0.0012 * rate), 8, kMost); back = glideBy (0.09, rate); need.fill (1); soft.fill (1); for (auto& p : past) p.fill (0); at = 0; least = env = 1; left = 0; sum = n; }
    void process (float& l, float& r)
    {
        const float p = std::max (std::abs (l), std::abs (r)), g = p > kTop ? kTop / p : 1.f; need[(size_t) at] = g;
        if (g <= least) { least = g; left = n; } else if (--left <= 0) { least = 1; for (int i = 0; i < n; ++i) if (const int j = at - i < 0 ? at - i + n : at - i; need[(size_t) j] < least) { least = need[(size_t) j]; left = n - i; } if (least >= 1) left = n; }
        env = std::min (least, env + (1 - env) * back); if (env > 0.99999f) env = std::min (least, 1.f); sum += env - soft[(size_t) at]; soft[(size_t) at] = env;
        const int next = at + 1 < n ? at + 1 : 0; const float outL = past[0][(size_t) next], outR = past[1][(size_t) next]; past[0][(size_t) at] = l; past[1][(size_t) at] = r; at = next; if (at == 0) { sum = 0; for (int i = 0; i < n; ++i) sum += soft[(size_t) i]; } const float gain = (float) (sum / n); l = outL * gain; r = outR * gain;
    }
private:
    static constexpr int kMost = 128; static constexpr float kTop = 0.89f; int n = 58, at = 0, left = 0; float back = 0.0003f, least = 1, env = 1; double sum = 58; std::array<float, kMost> need {}, soft {}; std::array<std::array<float, kMost>, 2> past {};
};

// ------------------------------------------------------------------ all of it in a row
class Effects
{
public:
    void prepare (double rate)
    {
        sr = rate; squeeze.prepare (sr); dirt.prepare (sr); echo.prepare (sr); hall.prepare (sr); for (auto& t : tone) t = {}; cutAt = topAt = thinAt = -1; lift = 1; vol = dark = -1; near_ = clean = 1; far_ = 0; ceiling.prepare (sr); deep.set (105, 0.70710678, sr); deep.reset(); hallAsleep = true; heldFor = 0;
        perBlock = 0.12f; perBlockFor = 0; slowly = glideBy (0.021, sr); quickly = glideBy (0.0104, sr); for (auto* b : { &roomL, &roomR, &wetL, &wetR, &backL, &backR }) b->assign (64, 0.f);
    }
    // up to 64 samples. farL and farR: what the singers further away add to the room. Everything glides by the clock and not by the block, so a host with odd blocks hears the same
    // heldL and heldR: the part of L and R that the room should not get
    void process (float* L, float* R, const float* farL, const float* farR, const float* heldL, const float* heldR, int n, const Values& v, double bpm)
    {
        if (n <= 0) return; for (int i = 0; i < n; ++i) if (! std::isfinite (L[i] + R[i])) L[i] = R[i] = 0; for (int i = 0; i < n; ++i) { const float a = heldL[i], b = heldR[i]; const bool fine = std::isfinite (a + b); backL[(size_t) i] = fine ? a : 0.f; backR[(size_t) i] = fine ? b : 0.f; if (a != 0 || b != 0) heldFor = 8192; else if (heldFor > 0) --heldFor; } const bool holding = heldFor > 0;
        squeeze.process (L, R, backL.data(), backR.data(), holding, n, v[Squash]); dirt.process (L, R, n, v[Grit]);
        // ---- tone
        if (n != perBlockFor) { perBlockFor = n; perBlock = glideBy (0.0052, sr / n); }
        const float air = v[Air], thin = air < 0 ? -air : 0.f, top = 19000.f * std::pow (0.13f, thin), thinTo = 40 + 330 * thin * thin, liftTo = air > 0 ? std::pow (10.f, air * 11 / 20) : 1.f, darkTo = thin > 0.001f ? 1.f : 0.f; if (dark < 0) dark = darkTo;
        if (const float to = std::max (1.f, v[LowCut]); to != cutAt) { cutAt = nearer (cutAt, to, perBlock); for (auto& t : tone) { t.cutA.set (cutAt, 0.5412, sr); t.cutB.set (cutAt, 1.3066, sr); } }
        if (top != topAt) { topAt = nearer (topAt, top, perBlock); for (auto& t : tone) { t.top.set (topAt, 0.66, sr); t.shelf.set (7200, 0.62, sr); } } if (thinTo != thinAt) { thinAt = nearer (thinAt, thinTo, perBlock); for (auto& t : tone) t.thin.set (thinAt, 0.7, sr); }
        for (int i = 0; i < n; ++i)
        {
            lift += (liftTo - lift) * slowly; dark += (darkTo - dark) * quickly; if (std::abs (darkTo - dark) < 1e-4f) dark = darkTo; const float half = std::sqrt (lift); float* x[4] = { L + i, R + i, backL.data() + i, backR.data() + i };
            for (size_t c = 0; c < (holding ? 4u : 2u); ++c) { auto& t = tone[c]; float s = t.cutB.high (t.cutA.high (*x[c])), l, b, h; t.shelf.run (s, l, b, h); s = l + b * t.shelf.k * half + h * lift; s += (t.thin.high (t.top.low (s)) - s) * dark; *x[c] = s; }
        }
        // ---- echo, then the room
        const float space = v[Space], cleanTo = 1 - v[Grit] * 0.7f, send = kSend, clear = holding ? 1 - dirt.dirty() : 0.f; for (int i = 0; i < n; ++i) { clean += (cleanTo - clean) * quickly; const bool fine = std::isfinite (farL[i] + farR[i]); roomL[(size_t) i] = (L[i] - backL[(size_t) i] * clear) * send + (fine ? farL[i] * clean : 0.f); roomR[(size_t) i] = (R[i] - backR[(size_t) i] * clear) * send + (fine ? farR[i] * clean : 0.f); }
        echo.process (L, R, roomL.data(), roomR.data(), n, v[EchoMix], kEchoBeats[(size_t) std::clamp ((int) v[EchoTime], 0, 7)] * 60 / bpm, v[EchoBack], v[EchoTone], 0.5f);
        hall.set ((int) v[Place], v[Decay]); if (space > 0.0005f || far_ > 1e-5f) { if (hallAsleep) { hallAsleep = false; hall.clear(); } hall.process (roomL.data(), roomR.data(), wetL.data(), wetR.data(), n, v[Shimmer]); } else { hallAsleep = true; std::fill (wetL.begin(), wetL.end(), 0.f); std::fill (wetR.begin(), wetR.end(), 0.f); }
        const float nearTo = space < 0.5f ? 1.f : 1.f - 0.92f * (space - 0.5f) * 2.f, farTo = 1.5f * std::pow (space, 1.35f), volTo = std::pow (10.f, v[Volume] / 20); if (vol < 0) { vol = volTo; near_ = nearTo; far_ = farTo; clean = cleanTo; }
        for (int i = 0; i < n; ++i)
        {
            near_ += (nearTo - near_) * quickly; far_ += (farTo - far_) * quickly; vol += (volTo - vol) * quickly; float l = (L[i] * near_ + wetL[(size_t) i] * far_) * vol, r = (R[i] * near_ + wetR[(size_t) i] * far_) * vol;
            { const float middle = 0.5f * (l + r), side = deep.high (0.5f * (l - r)); l = middle + side; r = middle - side; }      // the deepest notes come from the middle: the same on headphones, in a club and on a telephone
            if (! std::isfinite (l + r)) { l = r = 0; broken = true; } ceiling.process (l, r); L[i] = std::isfinite (l) ? std::clamp (l, -0.98f, 0.98f) : 0.f; R[i] = std::isfinite (r) ? std::clamp (r, -0.98f, 0.98f) : 0.f;
        }
        if (broken) { broken = false; squeeze.prepare (sr); dirt.prepare (sr); echo.clear(); hall.clear(); deep.reset(); for (auto& t : tone) t = {}; cutAt = topAt = thinAt = -1; }      // something that isn't a number: start again, and don't let it go round for ever
    }
private:
    struct Tone { Svf cutA, cutB, top, shelf, thin; };
    double sr = 48000; Squeeze squeeze; Dirt dirt; Echo echo; Hall hall; std::array<Tone, 4> tone; Svf deep; int perBlockFor = 0, heldFor = 0; float perBlock = 0.12f, slowly = 0.001f, quickly = 0.002f, cutAt = -1, topAt = -1, thinAt = -1, lift = 1, clean = 1, near_ = 1, far_ = 0, vol = -1, dark = -1; bool hallAsleep = true, broken = false; Ceiling ceiling; std::vector<float> roomL, roomR, wetL, wetR, backL, backR;
};
} // namespace ev
