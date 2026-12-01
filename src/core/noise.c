#include "core/noise.h"

#include <math.h>

static const float F2 = 0.36602540378f; /* 0.5 * (sqrt(3) - 1) */
static const float G2 = 0.21132486540f; /* (3 - sqrt(3)) / 6   */

static const signed char kGrad[12][2] = {
    {1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0},
    {1, 0}, {-1, 0}, {0, 1},  {0, -1},  {0, 1}, {0, -1}};

static uint32_t next_u32(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

void fruti_noise_seed(FrutiNoise* n, uint32_t seed) {
    uint32_t s = seed * 2654435761u ^ 0x9E3779B9u;
    uint8_t p[256];
    int i;
    if (s == 0) s = 0xA341316Cu;
    for (i = 0; i < 256; ++i) p[i] = (uint8_t)i;
    for (i = 255; i > 0; --i) {
        int j = (int)(next_u32(&s) % (uint32_t)(i + 1));
        uint8_t t = p[i];
        p[i] = p[j];
        p[j] = t;
    }
    for (i = 0; i < 512; ++i) n->perm[i] = p[i & 255];
}

static float corner(int gi, float x, float y) {
    float t = 0.5f - x * x - y * y;
    if (t < 0.0f) return 0.0f;
    t *= t;
    return t * t * ((float)kGrad[gi][0] * x + (float)kGrad[gi][1] * y);
}

float fruti_simplex2(const FrutiNoise* n, float xin, float yin) {
    const float s = (xin + yin) * F2;
    const int i = (int)floorf(xin + s);
    const int j = (int)floorf(yin + s);
    const float t = (float)(i + j) * G2;
    const float x0 = xin - ((float)i - t);
    const float y0 = yin - ((float)j - t);
    const int i1 = x0 > y0 ? 1 : 0;
    const int j1 = x0 > y0 ? 0 : 1;
    const float x1 = x0 - (float)i1 + G2, y1 = y0 - (float)j1 + G2;
    const float x2 = x0 - 1.0f + 2.0f * G2, y2 = y0 - 1.0f + 2.0f * G2;
    const int ii = i & 255, jj = j & 255;
    const int g0 = n->perm[ii + n->perm[jj]] % 12;
    const int g1 = n->perm[ii + i1 + n->perm[jj + j1]] % 12;
    const int g2 = n->perm[ii + 1 + n->perm[jj + 1]] % 12;
    return 70.0f * (corner(g0, x0, y0) + corner(g1, x1, y1) + corner(g2, x2, y2));
}

float fruti_fbm2(const FrutiNoise* n, float x, float y, int octaves, float lacunarity, float gain) {
    float sum = 0.0f, amp = 1.0f, norm = 0.0f, freq = 1.0f;
    int o;
    for (o = 0; o < octaves; ++o) {
        sum += amp * fruti_simplex2(n, x * freq, y * freq);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}
