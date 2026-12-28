// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Four numbers at a time: one lane per throat. Plain SSE on a PC, NEON on a newer Mac, and ordinary loops anywhere else.
#include <cmath>
#include <cstdint>
#include <cstring>
#if defined (_M_X64) || defined (__x86_64__) || defined (__SSE2__)
 #include <emmintrin.h>
 #include <xmmintrin.h>
 #define EV_SSE 1
#elif defined (__ARM_NEON)
 #include <arm_neon.h>
 #define EV_NEON 1
#endif

namespace ev
{
// a room that dies away gets very quiet numbers, and those are slow: from here on, this thread takes them for nothing
inline void skipTiny()
{
#if EV_SSE
    _mm_setcsr (_mm_getcsr() | 0x8040);
#elif defined (__aarch64__)
    std::uint64_t x; __asm__ __volatile__ ("mrs %0, fpcr" : "=r" (x)); x |= 1ull << 24; __asm__ __volatile__ ("msr fpcr, %0" : : "r" (x));
#endif
}

struct F4
{
    // one of the four, without moving the other three about
    float one (int i) const { float x; std::memcpy (&x, reinterpret_cast<const char*> (this) + 4 * i, 4); return x; }
    void one (int i, float x) { std::memcpy (reinterpret_cast<char*> (this) + 4 * i, &x, 4); }
#if EV_SSE
    __m128 v;
    F4() : v (_mm_setzero_ps()) {}
    F4 (__m128 x) : v (x) {}
    F4 (float x) : v (_mm_set1_ps (x)) {}
    static F4 load (const float* p) { return _mm_loadu_ps (p); }
    void store (float* p) const { _mm_storeu_ps (p, v); }
    friend F4 operator+ (F4 a, F4 b) { return _mm_add_ps (a.v, b.v); }
    friend F4 operator- (F4 a, F4 b) { return _mm_sub_ps (a.v, b.v); }
    friend F4 operator* (F4 a, F4 b) { return _mm_mul_ps (a.v, b.v); }
#elif EV_NEON
    float32x4_t v;
    F4() : v (vdupq_n_f32 (0)) {}
    F4 (float32x4_t x) : v (x) {}
    F4 (float x) : v (vdupq_n_f32 (x)) {}
    static F4 load (const float* p) { return vld1q_f32 (p); }
    void store (float* p) const { vst1q_f32 (p, v); }
    friend F4 operator+ (F4 a, F4 b) { return vaddq_f32 (a.v, b.v); }
    friend F4 operator- (F4 a, F4 b) { return vsubq_f32 (a.v, b.v); }
    friend F4 operator* (F4 a, F4 b) { return vmulq_f32 (a.v, b.v); }
#else
    float v[4];
    F4() : v { 0, 0, 0, 0 } {}
    F4 (float x) : v { x, x, x, x } {}
    static F4 load (const float* p) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; }
    void store (float* p) const { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
    friend F4 operator+ (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; }
    friend F4 operator- (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] -= b.v[i]; return a; }
    friend F4 operator* (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
#endif
    F4& operator+= (F4 b) { return *this = *this + b; }
    F4& operator-= (F4 b) { return *this = *this - b; }
    F4& operator*= (F4 b) { return *this = *this * b; }
};

// quick versions of the slow functions, good to about one part in 10,000: more than an ear or a formant asks for
inline float quickExp2 (float x)
{
    x = x < -60.f ? -60.f : x > 60.f ? 60.f : x;
    const float fl = std::floor (x), f = x - fl;
    union { std::int32_t i; float f; } u; u.i = ((std::int32_t) fl + 127) << 23;
    return u.f * (1.f + f * (0.6931472f + f * (0.2401597f + f * (0.0558263f + f * 0.0089893f + f * f * 0.0018776f))));
}
inline float quickExp (float x) { return quickExp2 (x * 1.4426950f); }
inline float quickCos (float turns)      // of a whole turn: 0.25 is a right angle
{
    turns -= std::floor (turns + 0.5f);                       // -0.5 to 0.5
    float a = turns < 0 ? -turns : turns; const bool far = a > 0.25f; if (far) a = 0.5f - a;
    const float x = a * 6.2831853f, x2 = x * x, c = 1.f - x2 * (0.5f - x2 * (0.041666667f - x2 * (0.0013888397f - x2 * 0.0000247609f)));
    return far ? -c : c;
}
inline float quickSin (float turns) { return quickCos (turns - 0.25f); }
} // namespace ev
