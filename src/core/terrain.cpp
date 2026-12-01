#include "core/terrain.hpp"

namespace fruti {

Terrain::Terrain(uint32_t seed) { fruti_noise_seed(&noise_, seed); }

float Terrain::height(float x, float z) const {
    // Two octaves like the original web prototype: broad hills + medium irregularities.
    const float big = fruti_simplex2(&noise_, x * 0.007f, z * 0.007f);
    const float mid = fruti_simplex2(&noise_, x * 0.02f + 31.7f, z * 0.02f - 12.3f);
    const float hills = 8.0f + big * 12.0f + mid * 3.0f;

    // Flat valley that hosts the main avenue and its skyscrapers.
    float h = lerpf(kAvenueY, hills, smoothstepf(58.0f, 125.0f, std::fabs(x)));

    // Central lagoon carved at the end of the avenue.
    const float d = std::hypot(x - kLagoonX, z - kLagoonZ);
    h = lerpf(h, -7.0f, 1.0f - smoothstepf(75.0f, 150.0f, d));

    // Island rim: the land sinks into the sea near the edge of the map.
    const float edge = smoothstepf(250.0f, 310.0f, std::max(std::fabs(x), std::fabs(z)));
    return lerpf(h, -9.0f, edge);
}

float Terrain::walkHeight(float x, float z) const { return std::max(height(x, z), kSwimFloor); }

Vec3 Terrain::normalAt(float x, float z) const {
    const float e = 1.5f;
    const float dx = height(x + e, z) - height(x - e, z);
    const float dz = height(x, z + e) - height(x, z - e);
    return normalize({-dx, 2.0f * e, -dz});
}

Vec3 Terrain::colorAt(float x, float z, float h) const {
    const float n = fruti_simplex2(&noise_, x * 0.09f, z * 0.09f) * 0.5f + 0.5f;
    const Vec3 underwater{0.50f, 0.90f, 0.88f};   // cyan sand
    const Vec3 sand{0.95f, 0.96f, 0.78f};
    const Vec3 grassA{0.22f, 0.80f, 0.24f};
    const Vec3 grassB{0.30f, 0.86f, 0.28f};
    const Vec3 lime{0.62f, 0.92f, 0.22f};
    const Vec3 rock{0.55f, 0.70f, 0.90f};         // blue-ish summit rock

    Vec3 c = underwater;
    c = mix(c, sand, smoothstepf(-1.5f, 0.2f, h));
    c = mix(c, mix(grassA, grassB, n), smoothstepf(1.0f, 2.0f, h));
    c = mix(c, lime, smoothstepf(10.0f, 14.0f, h));
    c = mix(c, rock, smoothstepf(16.0f, 20.0f, h));
    return c;
}

}  // namespace fruti
