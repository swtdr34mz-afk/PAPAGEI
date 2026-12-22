/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* The miniature toggle switch as a solid: washer, hex nut, threaded bushing, a bat lever leaning out of its hole towards
 * the eye. Traced as a distance field, straight from the front like the panel, chrome reflecting a dark room with one
 * lamp at the upper left; what falls on the panel is a shadow with alpha. Writes raw RGBA (make.py makes the PNG).
 *   cc -O3 -ffast-math -march=native toggle.c -o /tmp/toggle -lm && /tmp/toggle out.raw
 * The sheet: 4 columns (up, down, left, right), 4 rows (nut and lever each a little different); a cell is 52 x 52 points
 * at 4 pixels each */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct { float x, y, z; } V;
static V v(float x, float y, float z) { V r = {x, y, z}; return r; }
static V add(V a, V b) { return v(a.x + b.x, a.y + b.y, a.z + b.z); }
static V sub(V a, V b) { return v(a.x - b.x, a.y - b.y, a.z - b.z); }
static V mul(V a, float k) { return v(a.x * k, a.y * k, a.z * k); }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V norm(V a) { return mul(a, 1.0f / sqrtf(dot(a, a))); }
static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ss(float a, float b, float x) { x = cl((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
enum { PANEL, WASHER, NUT, BUSH, HOLE, BAT };
/* (points; z towards the eye) */
static float rot, cr, sr;
static V P0, P1;                                     /* the lever's axis: its ball in the bushing, its end */
static const float R0 = 1.75f, R1 = 3.35f, WR = 10.2f, WH = 0.9f, NR = 7.9f, NH = 3.6f, BR = 5.0f, BH = 6.2f, HR = 3.4f;
static float ring(float r, float z, float R, float H, float e) /* a disc of radius R, 0..H high, its edge rounded by e */
{
    const float a = r - (R - e), b = z - (H - e);
    return a > 0 && b > 0 ? sqrtf(a * a + b * b) - e : fmaxf(a, b) - e;
}
static float bat(V p)
{   /* round cone from P0 (R0) to P1 (R1), the end a little flattened */
    const V ba = sub(P1, P0), pa = sub(p, P0);
    const float l2 = dot(ba, ba), h = cl(dot(pa, ba) / l2, 0, 1), t = h * h * (3 - 2 * h);
    return (sqrtf(dot(sub(pa, mul(ba, h)), sub(pa, mul(ba, h)))) - (R0 + (R1 - R0) * (0.55f * h + 0.45f * t))) * 0.93f;
}
static float map(V p, int *id)
{
    float d = p.z, r = sqrtf(p.x * p.x + p.y * p.y), q;
    int k = PANEL;
    if ((q = ring(r, p.z, WR, WH, 0.35f)) < d) { d = q; k = WASHER; }
    {   /* the nut: hexagon, its corners turned off by a cone */
        const float x = fabsf(p.x * cr + p.y * sr), y = fabsf(-p.x * sr + p.y * cr);
        const float hex = fmaxf(x * 0.8660254f + y * 0.5f, y) - NR * 0.8660254f, top = p.z - NH, cone = (r + p.z * 1.6f - (NR * 0.90f + NH * 1.6f)) * 0.53f;
        const float a = fmaxf(hex, top), n = fmaxf(a, cone) - 0.12f;
        if (n < d) { d = n; k = NUT; }
    }
    {   /* the bushing: a tube with a thread, its mouth a cone */
        const float th = 0.13f * sinf(p.z * 6.2831853f / 0.95f), tube = ring(r, p.z, BR + th, BH, 0.45f) * 0.8f;
        const float bore = (HR + fmaxf(0, p.z - (BH - 0.9f)) * 0.9f - r) * 0.74f, floor_ = 1.0f - p.z;
        const float hole = fminf(bore, fmaxf(bore, -floor_));
        const float b = fmaxf(tube, hole);
        if (b < d) { d = b; k = BUSH; }
        if (r < HR + 0.5f && p.z < BH) { const float f = p.z - 1.0f; if (f < d) { d = f; k = HOLE; } }
    }
    if ((q = bat(p)) < d) { d = q; k = BAT; }
    if (id) *id = k;
    return d;
}
static V LAMP;
static float shade_(V p, float k)                    /* what the lamp reaches, its edge soft */
{
    float s = 1, t = 0.12f;
    for (int i = 0; i < 60 && t < 40; i++) {
        const float d = map(add(p, mul(LAMP, t)), 0);
        s = fminf(s, k * d / t);
        if (s < 0.005f) return 0;
        t += cl(d, 0.08f, 1.5f);
    }
    return s * s * (3 - 2 * s);
}
static float occ(V p, V n) { float o = 0, w = 1; for (int i = 1; i <= 5; i++) { const float h = 0.35f * i * i * 0.5f; o += (h - map(add(p, mul(n, h)), 0)) * w; w *= 0.62f; } return cl(1 - 0.42f * o, 0, 1); }
static float env(V r, float rough)                   /* the room: dark, a large lamp upper left, a dim window to the right, the black panel below */
{
    const float l = dot(r, LAMP), up = r.z;
    float e = 0.10f + 0.17f * ss(-0.1f, 1.0f, up) + 0.16f * ss(-0.2f, 1, -r.y * 0.8f + up * 0.3f);
    const float a = 0.80f - rough * 0.55f, b = 0.93f - rough * 0.10f;
    e += (1.25f - 0.75f * rough) * ss(a, b, l);
    e += 0.34f * ss(0.72f - rough * 0.4f, 0.95f, dot(r, norm(v(0.86f, 0.10f, 0.42f))));
    /* the lamp is a long one: along the flank of a lever it stands as a stripe, whichever way that leans */
    { const float h = sqrtf(r.x * r.x + r.y * r.y) + 1e-6f, q = (r.x * LAMP.x + r.y * LAMP.y) / (h * sqrtf(LAMP.x * LAMP.x + LAMP.y * LAMP.y));
      e += (0.95f - 0.6f * rough) * ss(0.30f, 0.74f, q) * ss(-0.95f, -0.25f, up) * ss(0.2f, 0.7f, h);
      e += 0.20f * ss(0.55f, 0.95f, -q) * ss(0.2f, 0.7f, h); }
    e *= 1 - 0.45f * ss(0.05f, -0.75f, up);
    return e;
}
static float hash(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
static void ray(float x, float y, float *out)        /* premultiplied: light, alpha */
{
    V p = v(x, y, 26);
    int id = PANEL;
    float d;
    for (int i = 0; i < 160; i++) { d = map(p, &id); if (d < 0.004f) break; p.z -= d; if (p.z < 0) { p.z = 0; id = PANEL; break; } }
    const float e = 0.012f;
    V n = norm(v(map(v(p.x + e, p.y, p.z), 0) - map(v(p.x - e, p.y, p.z), 0), map(v(p.x, p.y + e, p.z), 0) - map(v(p.x, p.y - e, p.z), 0), map(v(p.x, p.y, p.z + e), 0) - map(v(p.x, p.y, p.z - e), 0)));
    if (id == PANEL) {
        const float s = shade_(v(x, y, 0.02f), 5.0f), o = occ(v(x, y, 0), v(0, 0, 1)), r = sqrtf(x * x + y * y), f = 1 - ss(19.0f, 25.0f, fmaxf(r, fmaxf(fabsf(x), fabsf(y))));
        out[0] = 0;
        out[1] = cl(1 - (0.28f + 0.72f * s) * o, 0, 1) * 0.86f * f;
        return;
    }
    float rough = id == BAT ? 0.06f : id == BUSH ? 0.35f : id == NUT ? 0.42f : 0.75f, tone = id == BAT ? 1.22f : id == BUSH ? 0.58f : id == NUT ? 0.50f : 0.27f;
    if (id == WASHER || id == NUT) {                 /* turned: fine rings tilt the surface a hair */
        const float r = sqrtf(p.x * p.x + p.y * p.y), w = (hash((int)(r * 9), id) - 0.5f) * (n.z > 0.9f ? 0.16f : 0.03f);
        n = norm(add(n, v(p.x / r * w, p.y / r * w, 0)));
    }
    const float s = shade_(add(p, mul(n, 0.05f)), 9.0f), o = occ(p, n), nz = n.z;
    const V r = v(2 * nz * n.x, 2 * nz * n.y, 2 * nz * nz - 1);
    float c = env(r, rough) * ((id == BAT ? 0.62f : 0.42f) + (id == BAT ? 0.38f : 0.58f) * s) + 0.30f * rough * fmaxf(0, dot(n, LAMP)) * s;
    c *= tone * (0.30f + 0.70f * o);
    if (id == HOLE) c = 0.012f;
    if (id == BAT) {                                 /* down in its hole it is dark */
        c *= 0.18f + 0.82f * ss(BH - 1.6f, BH + 1.6f, p.z);
    }
    out[0] = c;
    out[1] = 1;
}
int main(int argc, char **argv)
{
    const int C = 208, W = C * 4, H = C * 4, SS = 5;
    unsigned char *px = calloc((size_t)(W * H), 4);
    LAMP = norm(v(-0.52f, -0.72f, 0.78f));
    for (int row = 0; row < 4; row++) for (int col = 0; col < 4; col++) {
        static const float TURN[4] = {0.16f, 0.61f, 0.93f, 0.37f}, LEAN[4] = {37, 35.5f, 38, 36.5f}, SIDE[4] = {2.2f, -2.8f, -1.0f, 3.4f};
        rot = TURN[row]; cr = cosf(rot); sr = sinf(rot);
        const float a = LEAN[row] * 0.01745329f, b = (SIDE[row] + (col & 1 ? -1.3f : 0)) * 0.01745329f, L = 24.5f;
        static const float DX[4] = {0, 0, -1, 1}, DY[4] = {-1, 1, 0, 0};
        const float dx = DX[col] * cosf(b) - DY[col] * sinf(b), dy = DX[col] * sinf(b) + DY[col] * cosf(b);
        P0 = v(-dx * 0.55f, -dy * 0.55f, 2.6f);
        P1 = add(P0, mul(v(dx * sinf(a), dy * sinf(a), cosf(a)), L));
        for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) {
            float L_ = 0, A = 0;
            for (int j = 0; j < SS; j++) for (int i = 0; i < SS; i++) {
                float o[2];
                ray(((float)x + ((float)i + 0.5f) / SS) / 4 - 26, ((float)y + ((float)j + 0.5f) / SS) / 4 - 26, o);
                const float c = o[0] / (1 + 0.18f * o[0]);          /* (a soft shoulder) */
                L_ += powf(cl(c, 0, 1), 1 / 1.55f); A += o[1];
            }
            L_ /= SS * SS; A /= SS * SS;
            unsigned char *q = px + 4 * ((row * C + y) * W + col * C + x);
            const float u = A > 0 ? cl(L_ / A, 0, 1) : 0;
            q[0] = (unsigned char)(u * 0.975f * 255 + 0.5f); q[1] = (unsigned char)(u * 0.985f * 255 + 0.5f); q[2] = (unsigned char)(u * 255 + 0.5f); q[3] = (unsigned char)(A * 255 + 0.5f);
        }
    }
    FILE *f = fopen(argc > 1 ? argv[1] : "/tmp/toggle.raw", "wb");
    fwrite(px, 4, (size_t)(W * H), f);
    fclose(f);
    free(px);
    return 0;
}
