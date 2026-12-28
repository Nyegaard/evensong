// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Glottis.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace ev
{
static constexpr double kPi = 3.14159265358979323846;

float Glottis::rd (int s) { return 0.3f * std::pow (2.7f / 0.3f, (float) s / (float) (kShapes - 1)); }

static void fft (std::vector<std::complex<double>>& a, bool back)
{
    const size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double w = 2 * kPi / (double) len * (back ? 1 : -1); std::vector<std::complex<double>> tw (len / 2); for (size_t k = 0; k < len / 2; ++k) tw[k] = std::polar (1.0, w * (double) k);
        for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * tw[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
    }
    if (back) for (auto& x : a) x /= (double) n;
}

// one cycle of the pulse, 0 to 1, with the closing at te. Fant's 1995 shortcuts from one number to all four times, except that these folds close at once:
// how softly they really do it is a filter (Folds.h), so that it can follow the effort and not only the shape
struct Pulse
{
    double tp, te, ta, eps = 0, alpha = 0, wg, e0 = 1;
    explicit Pulse (double rd)
    {
        const double ra = std::max (0.0025, (-1 + 4.8 * rd) / 100), rk = (22.4 + 11.8 * rd) / 100, rg = 1 / (4 * ((0.11 * rd / (0.5 + 1.2 * rk)) - ra) / rk);
        ta = 0.001; tp = 1 / (2 * rg); te = tp * (1 + rk); wg = kPi / tp;
        const double left = 1 - te; eps = 1 / ta; for (int i = 0; i < 60; ++i) eps = (1 - std::exp (-eps * left)) / ta;
        // the air that goes out has to come to a stop: find the growth that makes the whole cycle sum to nothing
        const double back = -(1 / (eps * ta)) * ((1 - std::exp (-eps * left)) / eps - left * std::exp (-eps * left));
        const auto total = [&] (double a) { const double e = -1 / (std::exp (a * te) * std::sin (wg * te)); const double open = e / (a * a + wg * wg) * (std::exp (a * te) * (a * std::sin (wg * te) - wg * std::cos (wg * te)) + wg); return open + back; };
        double lo = -60, hi = 120; for (int i = 0; i < 100; ++i) { const double m = 0.5 * (lo + hi); if (total (m) > 0) lo = m; else hi = m; } alpha = 0.5 * (lo + hi); e0 = -1 / (std::exp (alpha * te) * std::sin (wg * te));
    }
    double at (double t) const { return t <= te ? e0 * std::exp (alpha * t) * std::sin (wg * t) : -(1 / (eps * ta)) * (std::exp (-eps * (t - te)) - std::exp (-eps * (1 - te))); }
};

Glottis::Glottis() : data ((size_t) (kShapes * kLevels * (kLen + 1)), 0.f)
{
    std::vector<std::complex<double>> a ((size_t) kLen), b;
    for (int s = 0; s < kShapes; ++s)
    {
        const Pulse p (rd (s)); constexpr int fine = 8;       // averaged over eight points, so the snap itself doesn't fold
        for (int i = 0; i < kLen; ++i) { double v = 0; for (int k = 0; k < fine; ++k) { double t = ((double) i + ((double) k + 0.5) / fine - 0.5) / kLen - kShut + p.te; t -= std::floor (t); v += p.at (t); } a[(size_t) i] = v / fine; }
        fft (a, false); for (int h = 0; h < kOvertones; ++h) strength[(size_t) s][(size_t) h] = (float) (2 * std::abs (a[(size_t) h + 1]) / kLen);
        {
            // the air that goes through at every moment, and the noise it makes: the root of the flow, of which some never stops
            std::vector<double> flow ((size_t) kAir); double sum = 0, least = 1e9, most = -1e9; for (int i = 0; i < kAir; ++i) { for (int k = 0; k < kLen / kAir; ++k) { double t = ((double) i + ((double) k + 0.5) * kAir / kLen) / kAir - kShut + p.te; t -= std::floor (t); sum += p.at (t); } flow[(size_t) i] = sum; least = std::min (least, sum); most = std::max (most, sum); }
            const double r = rd (s), moving = std::max (30.0, 379 / r - 91), always = 83 * r * 0.69 + 34; double all = 0; auto& g = air[(size_t) s];
            for (int i = 0; i < kAir; ++i) { const double v = std::sqrt ((moving * (flow[(size_t) i] - least) / (most - least) + always) / (moving + always)); g[(size_t) i] = (float) v; all += v * v; }
            for (int i = 0; i < kAir; ++i) g[(size_t) i] /= (float) std::sqrt (all / kAir); g[kAir] = g[0];
        }
        for (int l = 0; l < kLevels; ++l)
        {
            const double most = 1024.0 * std::pow (0.5, 0.5 * l); b = a; b[0] = 0;       // how many overtones are left at this level
            for (int h = 1; h <= kLen / 2; ++h) { const double g = h <= most ? 1.0 : 0.0; b[(size_t) h] *= g; if (h < kLen / 2) b[(size_t) (kLen - h)] *= g; }
            fft (b, true); float* w = &data[(size_t) ((s * kLevels + l) * (kLen + 1))]; for (int i = 0; i < kLen; ++i) w[i] = (float) b[(size_t) i].real(); w[kLen] = w[0];
        }
    }
}
float Glottis::place (float r) { return std::log (std::clamp (r, 0.3f, 2.7f) / 0.3f) / std::log (9.f) * (float) (kShapes - 1); }
const Glottis& Glottis::get() { static const Glottis g; return g; }

Glottis::Where Glottis::find (float r, float step) const
{
    float s = place (r); int si = std::min (kShapes - 2, (int) s); s -= (float) si;
    // level l holds 1024 / 2^(l/2) overtones; the brighter one of the two has to stay below half the sample rate as well
    float l = 2.f * std::log2 (std::max (1e-6f, step) * 1024.f / 0.49f); l = std::clamp (l, 0.f, (float) kLevels - 2.001f); const int li = (int) l; const float f = l - (float) li;      // brighter: li + 1 is safe, li + 2 darker
    const int hi = std::min (kLevels - 1, li + 1), lo = std::min (kLevels - 1, li + 2);
    return { wave (si, lo), wave (si + 1, lo), wave (si, hi), wave (si + 1, hi), s, 1.f - f, air[(size_t) si].data(), air[(size_t) si + 1].data() };
}
} // namespace ev
