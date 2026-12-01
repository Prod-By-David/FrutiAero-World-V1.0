/* FrutiAero World HD - 2D simplex noise (pure C99, no dependencies). */
#ifndef FRUTI_NOISE_H
#define FRUTI_NOISE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FrutiNoise {
    uint8_t perm[512];
} FrutiNoise;

/* Builds a seeded permutation table. */
void fruti_noise_seed(FrutiNoise* n, uint32_t seed);

/* Simplex noise, result approximately in [-1, 1]. */
float fruti_simplex2(const FrutiNoise* n, float x, float y);

/* Fractal Brownian motion: sum of `octaves` simplex layers, normalised to ~[-1, 1]. */
float fruti_fbm2(const FrutiNoise* n, float x, float y, int octaves, float lacunarity, float gain);

#ifdef __cplusplus
}
#endif

#endif /* FRUTI_NOISE_H */
