// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Render.h"

namespace ev
{
static const char* const kVertex = R"(#version 150
in vec2 at; out vec2 uv; void main() { uv = at; gl_Position = vec4 (at, 0.0, 1.0); }
)";

static const char* const kFragment1 = R"(#version 150
in vec2 uv; out vec4 color;
uniform float aspect, time, loud, pixel; uniform int place, count;
uniform vec4 spot[8];      // x, y, size, how far
uniform vec4 mouth[8];     // jaw, width, level, eyes
uniform vec4 pose[8];      // yaw, pitch, seed, pointed at
uniform vec4 tint[8];      // colour, hiss
uniform vec4 pane[8];      // the windows: colour, how lit
const float PI = 3.14159265;

float hash (float n) { return fract (sin (n * 127.1) * 43758.5453); }
float hash2 (vec2 p) { return fract (sin (dot (p, vec2 (127.1, 311.7))) * 43758.5453); }
float noise (vec2 p) { vec2 i = floor (p), f = fract (p); f = f * f * (3.0 - 2.0 * f); return mix (mix (hash2 (i), hash2 (i + vec2 (1, 0)), f.x), mix (hash2 (i + vec2 (0, 1)), hash2 (i + vec2 (1, 1)), f.x), f.y); }
float fbm (vec2 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 4; ++i) { s += a * noise (p); p = p * 2.03 + vec2 (17.3, 9.1); a *= 0.5; } return s; }
float smin (float a, float b, float k) { float h = clamp (0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix (b, a, h) - k * h * (1.0 - h); }
float smax (float a, float b, float k) { return -smin (-a, -b, k); }
float egg (vec3 p, vec3 r) { float k0 = length (p / r), k1 = length (p / (r * r)); return k0 * (k0 - 1.0) / k1; }
float stick (vec3 p, vec3 a, vec3 b, float ra, float rb) { vec3 pa = p - a, ba = b - a; float h = clamp (dot (pa, ba) / dot (ba, ba), 0.0, 1.0); return length (pa - ba * h) - mix (ra, rb, h); }
mat2 turn (float a) { float c = cos (a), s = sin (a); return mat2 (c, -s, s, c); }

// ------------------------------------------------------------------ one singer. The face is two units high and looks at you along -z
vec4 gM, gP; vec3 gT;
float wide() { return mix (0.13, 0.30, gM.y); } float open() { return 0.012 + 0.24 * gM.x; }
vec2 slot (vec2 q, float w, float h) { float s = w - h; if (s > 0.0) q.x -= clamp (q.x, -s, s); else q.y -= clamp (q.y, s, -s); return q; }
vec3 toFace (vec3 p) { p.y += 0.85; p.yz = turn (gP.y) * p.yz; p.xz = turn (gP.x) * p.xz; p.y -= 0.85; return p; }

float face (vec3 p, out float lips)
{
    float j = gM.x, k = hash (gP.z + 3.0), broad = mix (0.92, 1.08, hash (gP.z)), x = abs (p.x);
    vec3 q = vec3 (p.x / broad, p.y, p.z), m = vec3 (x / broad, p.y, p.z);
    float d = egg (q - vec3 (0.0, 0.10, 0.05), vec3 (0.70, 0.93, 0.68));
    d = smin (d, egg (q - vec3 (0.0, -0.56 - 0.13 * j, -0.17), vec3 (0.40, 0.36 + 0.05 * j, 0.38)), 0.22);                 // jaw
    d = smin (d, length (m - vec3 (0.34, -0.13 + 0.03 * j, -0.38)) - 0.21, 0.20);                                              // cheeks
    d = smin (d, stick (m, vec3 (0.10, 0.33, -0.60), vec3 (0.46, 0.35 - 0.05 * k, -0.42), 0.055, 0.045), 0.10);              // brow
    d = smax (d, -(length (m - vec3 (0.265, 0.155, -0.80)) - 0.20), 0.09);                                                      // eye sockets
    float nose = stick (q, vec3 (0.0, 0.27, -0.60), vec3 (0.0, -0.10, -0.80 - 0.05 * k), 0.045, 0.080 + 0.02 * k); nose = smin (nose, length (m - vec3 (0.075, -0.135, -0.68)) - 0.055, 0.05); d = smin (d, nose, 0.07);
    float lids = egg (m - vec3 (0.265, 0.135, -0.555), vec3 (0.150, 0.095, 0.085)); d = smin (d, lids, 0.03);
    vec3 e = m - vec3 (0.265, 0.115, -0.60); e.y += 0.35 * e.x * e.x; d = max (d, -(length (vec3 (slot (e.xy, 0.125, 0.010 + 0.055 * gM.w), 0.0)) - (0.008 + 0.050 * gM.w)));      // the slit between the lids
    vec3 c = q - vec3 (0.0, -0.445 - 0.055 * j, -0.60); c.z -= 0.55 * c.x * c.x; float w = wide(), h = open(); vec2 s = slot (c.xy, w, h); float r = min (w, h), ring = length (s) - r;
    float fat = 0.040 + 0.012 * smoothstep (0.0, 0.15, -c.y) - 0.018 * smoothstep (0.55, 1.0, abs (c.x) / (w + 0.05)); fat *= 1.0 - 0.16 * smoothstep (0.05, 0.0, abs (c.x)) * step (0.0, c.y);
    lips = length (vec2 (ring - 0.018, c.z - 0.012)) - fat; d = smin (d, lips, 0.055); d = max (d, -max (ring + 0.006, abs (c.z) - 0.5)); return d;
}
vec2 figure (vec3 p)      // how far, and what: 1 porcelain, 2 cloth, 3 lips, 4 the light inside
{
    vec3 f = toFace (p); float lips, d = face (f, lips); d = max (d, -(d + 0.075)); d = max (d, f.z - 0.02); vec2 best = vec2 (d, lips < 0.012 ? 3.0 : 1.0);
    float core = egg (f - vec3 (0.0, -0.18, 0.02), vec3 (0.50, 0.72, 0.34)); if (core < best.x) best = vec2 (core, 4.0);
    float a = atan (f.x, f.z), fold = 0.020 * sin (a * 7.0 + f.y * 2.2 + gP.z) * smoothstep (1.35, 0.5, f.y) + 0.007 * sin (a * 15.0 - f.y * 4.0) * smoothstep (1.2, 0.3, f.y); float hood = egg (f - vec3 (0.0, 0.14, 0.20), vec3 (0.98, 1.24, 1.00)) + fold; hood = max (hood, -(hood + 0.07)); hood = smax (hood, -egg (f - vec3 (0.0, 0.0, -0.80), vec3 (0.80, 1.06, 1.05)), 0.05);
    float b = atan (p.x, p.z + 0.2), pleat = 0.040 * sin (b * 17.0 + gP.z * 5.0) * smoothstep (-1.1, -2.0, p.y); float robe = egg (p - vec3 (0.0, -2.25, 0.35), vec3 (1.62, 1.22, 0.92)) + pleat; robe = smin (robe, egg (p - vec3 (0.0, -4.2, 0.35), vec3 (1.9, 2.4, 1.1)) + pleat, 0.4); robe = smin (robe, length (vec3 (p.x, (p.y + 1.12) * 1.3, p.z - 0.25)) - 0.62, 0.35);
    float cloth = smin (hood, robe, 0.14); if (cloth < best.x) best = vec2 (cloth, 2.0); return best;
}
vec3 normal (vec3 p, float e) { vec2 h = vec2 (e, -e); return normalize (h.xyy * figure (p + h.xyy).x + h.yyx * figure (p + h.yyx).x + h.yxy * figure (p + h.yxy).x + h.xxx * figure (p + h.xxx).x); }
)";

static const char* const kFragment2 = R"(
// what is painted on the porcelain
float paint (vec3 p, out float gold)
{
    float s = gP.z, x = abs (p.x), kind = floor (hash (s + 9.0) * 4.0), v = 0.0; gold = 0.0; vec2 e = vec2 (x - 0.265, p.y - 0.13);
    if (kind < 1.0) { v = smoothstep (0.012, 0.0, abs (x - 0.265) - 0.030 * smoothstep (-0.62, 0.0, p.y)) * step (p.y, 0.02) * step (-0.62, p.y); gold = smoothstep (0.03, 0.015, length (vec2 (p.x, p.y - 0.62))); }
    else if (kind < 2.0) { float d = abs (e.x) / 0.15 + abs (e.y) / 0.42; v = smoothstep (1.04, 0.98, d) * smoothstep (0.80, 0.86, d); gold = smoothstep (0.02, 0.0, abs (p.x)) * step (0.36, p.y); }
    else if (kind < 3.0) { float a = atan (e.y, e.x), r = length (e); v = smoothstep (0.02, 0.0, abs (r - 0.29) - 0.016) * step (0.0, sin (a * 9.0)); gold = smoothstep (0.012, 0.0, abs (r - 0.235) - 0.004); }
    else { v = smoothstep (0.02, 0.0, abs (p.y - 0.135) - 0.135 * smoothstep (0.75, 0.25, x)) * 0.8; gold = smoothstep (0.012, 0.0, abs (abs (p.y - 0.135) - 0.150 * smoothstep (0.75, 0.25, x)) - 0.004); }
    return v;
}
vec3 shade (vec3 p, vec3 rd, float what, float px)
{
    float level = gM.z; vec3 n = normal (p, 0.0025), f = toFace (p), mouthAt = vec3 (0.0, -0.48, -1.02);
    if (what > 3.5) { float n1 = fbm (f.xy * 5.0 + vec2 (0.0, -time * 1.4 + gP.z * 7.0)); vec2 c = f.xy - vec2 (0.0, -0.445 - 0.055 * gM.x); float w = wide(), h = open(), r = min (w, h); float inside = clamp (-(length (slot (c, w, h)) - r) / max (r, 0.03), 0.0, 1.0), low = smoothstep (h, -h, c.y); vec3 fire = gT * gT * (0.010 + level * (0.35 + 2.2 * n1) * pow (inside, 1.3) * (0.30 + 0.9 * low)) + vec3 (1.0, 0.78, 0.46) * level * n1 * n1 * 2.2 * inside * inside * low;
        float tooth = smoothstep (0.16, 0.30, gM.x) * smoothstep (h * 0.52, h * 0.60, c.y) * smoothstep (w * 0.98, w * 0.80, abs (c.x)); float gap = smoothstep (0.0, 0.012, abs (fract (c.x / 0.062) - 0.5) * 0.062 - 0.001); return mix (fire, vec3 (0.30, 0.27, 0.22) * (0.22 + 0.9 * level * gT) * (0.45 + 0.55 * gap), tooth * 0.85); }
    float ao = 1.0; { float s = 0.05; for (int i = 0; i < 4; ++i) { ao -= (s - figure (p + n * s).x) * (1.5 / (1.0 + float (i))); s += 0.09; } ao = clamp (ao, 0.08, 1.0); }
    vec3 moon = normalize (vec3 (-0.55, 0.75, -0.62)), candle = normalize (vec3 (0.35, -0.62, -0.75)), back = normalize (vec3 (0.25 * sin (gP.z * 9.0), 0.55, 0.85)); float flick = 0.86 + 0.14 * noise (vec2 (time * 3.0, gP.z * 11.0));
    vec3 toMouth = mouthAt - f; float near2 = dot (toMouth, toMouth), lit = max (0.0, dot (normalize (toMouth), normalize (vec3 (n.x, n.y, n.z)))) / (0.12 + near2 * 1.6);
    vec3 albedo; float shine, sharp; if (what > 2.5) { albedo = mix (vec3 (0.42, 0.20, 0.10), gT * gT * 0.6, 0.55); shine = 0.55; sharp = 38.0; }
    else if (what > 1.5) { float weave = 0.9 + 0.1 * noise (p.xy * 60.0); albedo = mix (vec3 (0.030, 0.026, 0.050), gT * gT * 0.15, 0.6) * weave; shine = 0.05; sharp = 8.0; }
    else { float gold, v = paint (f, gold); albedo = mix (vec3 (0.50, 0.46, 0.41), vec3 (0.60, 0.56, 0.51), noise (f.xy * 9.0)); albedo = mix (albedo, gT * gT * 0.36, v * 0.92); albedo = mix (albedo, vec3 (0.85, 0.58, 0.20), gold); shine = 0.30 + 0.5 * gold; sharp = 48.0; float crack = abs (fbm (f.xy * 3.0 + gP.z * 13.0) - 0.5); albedo *= 1.0 - 0.35 * smoothstep (0.006, 0.0, crack) * step (0.62, hash (gP.z + 21.0)); }
    float wrap = what > 1.5 && what < 2.5 ? 0.35 : 0.12; vec3 key = vec3 (0.60, 0.72, 1.0) * 0.72, warm = vec3 (1.0, 0.52, 0.20) * 0.34 * flick;
    vec3 c = albedo * (key * max (0.0, (dot (n, moon) + wrap) / (1.0 + wrap)) + warm * max (0.0, (dot (n, candle) + 0.25) / 1.25) + vec3 (0.022, 0.020, 0.042)) * ao; c += albedo * gT * lit * level * 0.95 * mix (1.0, ao, 0.5);
    vec3 h1 = normalize (moon - rd), h2 = normalize (candle - rd); float fres = pow (1.0 - max (0.0, dot (n, -rd)), 4.0); c += shine * ao * (key * pow (max (0.0, dot (n, h1)), sharp) + warm * 0.8 * pow (max (0.0, dot (n, h2)), sharp * 0.6)); float rim = pow (1.0 - max (0.0, dot (n, -rd)), 2.5) * max (0.0, dot (n, back) + 0.25); c += (gT * (0.10 + 1.1 * level) + vec3 (0.05, 0.06, 0.12)) * rim * (what > 1.5 && what < 2.5 ? 0.55 : 0.8); c += shine * fres * vec3 (0.10, 0.12, 0.20) * ao;
    c *= 1.0 + 0.25 * gP.w; if (what > 1.5 && what < 2.5) c *= smoothstep (-3.6, -0.9, p.y) * 0.9 + 0.1; return c;
}

// ------------------------------------------------------------------ where they stand
float lancet (vec2 p, float w, float h) { p.x = abs (p.x); float R = w * 2.1; if (p.y > h) return length (p - vec2 (w - R, h)) - R; return max (p.x - w, -p.y); }
vec3 hall (vec2 p)
{
    vec3 c; float up = p.y * 0.5 + 0.5; vec2 q = vec2 (p.x, p.y);
    if (place == 5)      // nowhere: stars and slow clouds
    {
        c = mix (vec3 (0.006, 0.008, 0.022), vec3 (0.020, 0.012, 0.045), up); float n = fbm (q * 1.1 + vec2 (time * 0.012, 0.0)); vec3 mixed = vec3 (0.0); for (int i = 0; i < count; ++i) mixed += tint[i].rgb * mouth[i].z * exp (-pow (q.x - spot[i].x, 2.0) * 1.3); c += (vec3 (0.020, 0.014, 0.050) + mixed * 0.10) * pow (n, 2.6) * 2.2;
        for (int l = 0; l < 2; ++l) { vec2 g = q * (16.0 + 13.0 * float (l)) + 7.0 * float (l), i = floor (g); float r = hash2 (i); vec2 o = fract (g) - 0.5 - 0.35 * (vec2 (hash2 (i + 3.1), hash2 (i + 7.7)) - 0.5); c += vec3 (0.8, 0.85, 1.0) * step (0.90, r) * exp (-dot (o, o) * 260.0) * (0.55 + 0.45 * sin (time * (0.6 + r * 2.0) + r * 40.0)); } return c;
    }
    if (place == 0) { vec2 g = q * vec2 (3.6, 3.6); vec2 i = floor (g), f = fract (g) - 0.5; float flip = mod (i.x + i.y, 2.0); float ridge = abs (fract ((flip > 0.5 ? f.x : f.y) * 4.0) - 0.5); c = vec3 (0.040, 0.034, 0.042) * (0.35 + 1.0 * ridge) * (0.7 + 0.4 * up); c += vec3 (0.16, 0.08, 0.03) * exp (-pow (length ((q - vec2 (0.0, 1.2)) * vec2 (0.35, 0.8)), 2.0) * 1.4); }
    else if (place == 1) { float s = sin (q.x * 26.0); c = mix (vec3 (0.050, 0.030, 0.034), vec3 (0.068, 0.040, 0.040), smoothstep (-0.2, 0.2, s)); float flower = smoothstep (0.16, 0.10, length (fract (q * vec2 (4.14, 3.0) + vec2 (0.25, 0.0)) - 0.5) - 0.05 * sin (5.0 * atan (fract (q.y * 3.0) - 0.5, fract (q.x * 4.14 + 0.25) - 0.5))); c += vec3 (0.035, 0.018, 0.010) * flower; for (int k = -1; k < 2; k += 2) { vec2 d = q - vec2 (2.9 * float (k), 0.5); c += vec3 (0.55, 0.27, 0.09) * exp (-dot (d, d) * 2.2) * 0.65; } }
    else
    {
        float wet = place == 4 ? 1.0 : 0.0; c = mix (mix (vec3 (0.020, 0.018, 0.030), vec3 (0.034, 0.032, 0.055), up), mix (vec3 (0.006, 0.022, 0.026), vec3 (0.012, 0.034, 0.040), up), wet); vec2 brick = q * vec2 (5.0, 9.0); brick.x += 0.5 * mod (floor (brick.y), 2.0); vec2 bf = abs (fract (brick) - 0.5); c *= 0.80 + 0.35 * hash2 (floor (brick)) - 0.30 * smoothstep (0.44, 0.5, max (bf.x, bf.y));
        float w = place == 2 ? 0.15 : 0.20, h = place == 2 ? 0.42 : 0.66, base = place == 2 ? 0.05 : -0.25, step1 = aspect * 0.235;
        for (int i = 0; i < 8; ++i)      // a window for each singer. It lights up when they do
        {
            vec2 a = q - vec2 ((float (i) - 3.5) * step1, base); if (abs (a.x) > step1 * 0.75) continue; vec3 t = pane[i].rgb; float on = pane[i].w;
            if (wet > 0.5) { float d = length (max (abs (a - vec2 (0.0, 0.1)) - vec2 (0.0, 0.35), 0.0)) - 0.34; float inside = smoothstep (0.01, -0.01, d); float cau = pow (abs (sin (a.x * 21.0 + 3.0 * noise (a * 6.0 + time * 0.5)) * sin (a.y * 17.0 - 3.0 * noise (a * 5.0 - time * 0.4))), 3.0); c = mix (c, vec3 (0.004, 0.012, 0.016) + (vec3 (0.02, 0.10, 0.11) + t * on * 0.7) * (0.25 + cau), inside); c += vec3 (0.03, 0.07, 0.07) * smoothstep (0.05, 0.0, abs (d - 0.03)); continue; }
            float d = lancet (a, w, h); float inside = smoothstep (0.012, -0.006, d); vec2 g = vec2 (a.x / w * 2.0, a.y * 8.0); g = turn (0.785) * g * 0.75; vec2 id = floor (g), fr = abs (fract (g) - 0.5); float lead = smoothstep (0.43, 0.49, max (fr.x, fr.y)); float mid = smoothstep (0.012, 0.004, abs (a.x)); float r = hash2 (id + float (i) * 3.7); vec3 glass = mix (t, vec3 (0.25, 0.35, 0.85), 0.45 * step (0.55, r)); glass = mix (glass, vec3 (0.95, 0.75, 0.35), 0.6 * step (0.86, r)); glass *= 0.45 + 0.75 * hash2 (id * 1.7 + 2.0);
            vec3 pane = glass * (0.075 + 1.25 * on) * (1.0 - 0.9 * max (lead, mid)); c = mix (c, pane, inside); c += t * (0.010 + 0.32 * on) * exp (-max (d, 0.0) * 6.5) * (1.0 - inside); c += vec3 (0.045, 0.043, 0.065) * smoothstep (0.035, 0.015, abs (d - 0.03));
        }
        // the light falls slantwise through the dust
        for (int i = 0; i < 8; ++i) { float x0 = (float (i) - 3.5) * step1, along = (h + base) - q.y; if (along < 0.0) continue; float x = q.x - x0 - along * 0.42, wide2 = 0.12 + along * 0.20; float dust = 0.55 + 0.45 * noise (vec2 (q.x * 2.0 + time * 0.05, q.y * 2.0 - time * 0.07)); c += pane[i].rgb * pane[i].w * 0.20 * exp (-x * x / (wide2 * wide2)) * exp (-along * 0.8) * dust; }
    }
    return c;
}

void main()
{
    vec2 p = vec2 (uv.x * aspect, uv.y); vec3 c = hall (p) * (place == 5 ? 1.0 : 0.62); float mist = fbm (vec2 (p.x * 0.7 + time * 0.03, p.y * 1.6 - time * 0.02)); c += vec3 (0.012, 0.011, 0.024) * mist * smoothstep (0.7, -1.0, p.y);
    for (int i = count - 1; i >= 0; --i)      // from the back to the front
    {
        gM = mouth[i]; gP = pose[i]; gT = tint[i].rgb; vec2 l = (p - spot[i].xy) / spot[i].z; float fog = spot[i].w; if (abs (l.x) < 2.0 && l.y < 1.55)
        {
            vec3 ro = vec3 (l * 0.86, -4.0), rd = normalize (vec3 (l * 0.035, 1.0)); float t = 2.2, px = pixel / spot[i].z, least = 1e5, at = t, what = 0.0; bool hit = false;
            for (int k = 0; k < 84; ++k) { vec2 r = figure (ro + rd * t); float q = r.x; if (q < least) { least = q; at = t; what = r.y; } if (q < 0.0012 + 0.2 * px) { hit = true; at = t; what = r.y; break; } t += q * 0.78; if (t > 5.9) break; }
            float cover = hit ? 1.0 : clamp (1.0 - least / (px * 1.2), 0.0, 1.0); if (cover > 0.01) { vec3 s = shade (ro + rd * at, rd, what, px); s = mix (s, vec3 (0.012, 0.012, 0.026) + gT * gM.z * 0.025, fog * 0.5); c = mix (c, s, cover); }
        }
        vec2 m = l - vec2 (sin (gP.x) * -0.75, -0.52); float r2 = dot (m, m); c += gT * gT * gM.z * (0.075 * exp (-r2 * 3.2) + 0.022 * exp (-r2 * 0.6));      // the glow around a mouth
        float hiss = tint[i].w; if (hiss > 0.01) { vec2 b = m + vec2 (0.0, 0.05); float puff = fbm (b * 3.2 + vec2 (gP.z * 5.0, time * 2.6)) * exp (-dot (b, b) * 2.4); c += vec3 (0.55, 0.62, 0.75) * puff * puff * hiss * 1.1; }      // and the air that comes out
    }
    // candles, down in front where nobody looks
    for (int i = 0; i < 17; ++i) { float s = hash (float (i) * 3.3), x = (float (i) - 8.0) * 0.47 + 0.25 * (s - 0.5), wob = 0.02 * (noise (vec2 (time * 2.4, float (i) * 9.0)) - 0.5) * (1.0 + 2.0 * loud), y = -0.93 - 0.05 * s; vec2 d = vec2 (p.x - x - wob * smoothstep (0.0, 0.10, p.y - y), p.y - y); float flick = 0.8 + 0.2 * noise (vec2 (time * 5.0, float (i) * 4.0)); d.x *= 1.0 + 2.0 * smoothstep (0.0, 0.12, d.y); float flame = exp (-dot (d * vec2 (75.0, 26.0), d * vec2 (75.0, 26.0))); c += vec3 (1.0, 0.72, 0.36) * flame * 1.3 * flick + vec3 (1.0, 0.42, 0.12) * 0.045 * flick * exp (-dot (d, d) * 26.0); }
    c *= 1.0 - 0.32 * pow (abs (uv.x), 3.0); c = c * 1.18; c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14); c = pow (clamp (c, 0.0, 1.0), vec3 (0.4545)) + (hash2 (gl_FragCoord.xy + fract (time)) - 0.5) / 200.0; color = vec4 (c, 1.0);
}
)";
static const char* const kCopy = R"(#version 150
in vec2 uv; out vec4 color; uniform sampler2D picture; void main() { color = vec4 (texture (picture, uv * 0.5 + 0.5).rgb, 1.0); }
)";

bool Renderer::start (juce::OpenGLContext& c)
{
    stop(); wrong.clear(); if (! c.areShadersAvailable() || juce::gl::glCreateShader == nullptr || juce::gl::glGenVertexArrays == nullptr || juce::gl::glGenFramebuffers == nullptr) { wrong = "It takes OpenGL 3.2, and this computer has an older one; a newer driver for the graphics card usually helps."; return false; } gl = &c; const auto build = [&] (const juce::String& f) { auto p = std::make_unique<juce::OpenGLShaderProgram> (c); if (! p->addVertexShader (kVertex) || ! p->addFragmentShader (f) || ! p->link()) { wrong = "The graphics card wouldn't take the picture: " + p->getLastError().substring (0, 400); return std::unique_ptr<juce::OpenGLShaderProgram>(); } return p; };
    scene = build (juce::String (kFragment1) + kFragment2); if (scene) copy = build (kCopy); if (scene == nullptr || copy == nullptr) { scene.reset(); copy.reset(); return false; }
    using namespace juce::gl; glGenVertexArrays (1, &array); glBindVertexArray (array); glGenBuffers (1, &corners); glBindBuffer (GL_ARRAY_BUFFER, corners); const float quad[] = { -1, -1, 1, -1, -1, 1, 1, 1 }; glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW); glBindBuffer (GL_ARRAY_BUFFER, 0); glBindVertexArray (0); return true;
}
void Renderer::stop()
{
    using namespace juce::gl; if (gl != nullptr) { if (corners) glDeleteBuffers (1, &corners); if (array) glDeleteVertexArrays (1, &array); } corners = array = 0; small.release(); scene.reset(); copy.reset(); gl = nullptr;
}
void Renderer::quad (juce::OpenGLShaderProgram& p)
{
    using namespace juce::gl; glBindVertexArray (array); glBindBuffer (GL_ARRAY_BUFFER, corners); const auto at = (GLuint) std::max (0, (int) glGetAttribLocation (p.getProgramID(), "at")); glEnableVertexAttribArray (at); glVertexAttribPointer (at, 2, GL_FLOAT, GL_FALSE, 8, nullptr); glDrawArrays (GL_TRIANGLE_STRIP, 0, 4); glDisableVertexAttribArray (at); glBindBuffer (GL_ARRAY_BUFFER, 0); glBindVertexArray (0);
}
void Renderer::draw (const Frame& f, juce::Rectangle<int> area, bool fresh)      // area: from the bottom left, in real pixels
{
    using namespace juce::gl; if (scene == nullptr || area.isEmpty()) return; GLint before = 0; glGetIntegerv (GL_FRAMEBUFFER_BINDING, &before); glDisable (GL_BLEND); glDisable (GL_DEPTH_TEST); glDisable (GL_SCISSOR_TEST); glDisable (GL_CULL_FACE);
    // drawn a little smaller on very big windows: nobody sees it, and the card stays cool
    const double most = 1.15e6, k = std::min (1.0, std::sqrt (most / ((double) area.getWidth() * area.getHeight()))); const int w = std::max (8, (int) (area.getWidth() * k)), h = std::max (8, (int) (area.getHeight() * k)); if (small.getWidth() != w || small.getHeight() != h) { small.release(); if (! small.initialise (*gl, w, h)) { wrong = "The graphics card has no room for the picture"; return; } fresh = true; glBindTexture (GL_TEXTURE_2D, small.getTextureID()); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
    if (fresh)
    {
        glBindFramebuffer (GL_FRAMEBUFFER, small.getFrameBufferID()); glViewport (0, 0, w, h); scene->use(); float spot[32] {}, mouth[32] {}, pose[32] {}, tint[32] {}; const int n = std::min (8, f.count);
        for (int i = 0; i < n; ++i) { const auto& s = f.singer[(size_t) i]; float* a = spot + i * 4; a[0] = s.x; a[1] = s.y; a[2] = s.size; a[3] = s.far; a = mouth + i * 4; a[0] = s.jaw; a[1] = s.wide; a[2] = s.level; a[3] = s.eyes; a = pose + i * 4; a[0] = s.yaw; a[1] = s.pitch; a[2] = s.seed; a[3] = s.hot; a = tint + i * 4; a[0] = s.r; a[1] = s.g; a[2] = s.b; a[3] = s.hiss; }
        const auto id = scene->getProgramID(); const auto at = [&] (const char* name) { return glGetUniformLocation (id, name); }; glUniform1f (at ("aspect"), (float) w / (float) h); glUniform1f (at ("time"), f.time); glUniform1f (at ("loud"), f.loud); glUniform1f (at ("pixel"), 2.f / (float) h); glUniform1i (at ("place"), f.place); glUniform1i (at ("count"), n); glUniform4fv (at ("spot"), 8, spot); glUniform4fv (at ("mouth"), 8, mouth); glUniform4fv (at ("pose"), 8, pose); glUniform4fv (at ("tint"), 8, tint); float pane[32]; for (int i = 0; i < 8; ++i) { const auto& p = f.pane[(size_t) i]; pane[i * 4] = p.r; pane[i * 4 + 1] = p.g; pane[i * 4 + 2] = p.b; pane[i * 4 + 3] = p.level; } glUniform4fv (at ("pane"), 8, pane); quad (*scene);
    }
    glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) before); glViewport (area.getX(), area.getY(), area.getWidth(), area.getHeight()); copy->use(); glActiveTexture (GL_TEXTURE0); glBindTexture (GL_TEXTURE_2D, small.getTextureID()); glUniform1i (glGetUniformLocation (copy->getProgramID(), "picture"), 0); quad (*copy); glBindTexture (GL_TEXTURE_2D, 0); glUseProgram (0);
}
} // namespace ev
