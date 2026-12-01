// Procedural terrain: hills (simplex FBM), a flat central avenue, a lagoon and an island rim.
#pragma once
#include <cstdint>

#include "core/mathx.hpp"
#include "core/noise.h"

namespace fruti {

class Terrain {
public:
    static constexpr float kHalfSize = 320.0f;   // the world spans [-kHalfSize, kHalfSize] on X and Z
    static constexpr float kWaterLevel = 0.0f;
    static constexpr float kAvenueY = 2.0f;      // height of the flat avenue valley
    static constexpr float kLagoonX = 0.0f;
    static constexpr float kLagoonZ = -170.0f;
    static constexpr float kSwimFloor = -1.3f;   // invisible floor so the player swims instead of diving

    explicit Terrain(uint32_t seed = 2007);

    float height(float x, float z) const;
    Vec3 normalAt(float x, float z) const;
    Vec3 colorAt(float x, float z, float h) const;
    // Height the player actually stands on (terrain, but never below the swim floor).
    float walkHeight(float x, float z) const;

private:
    FrutiNoise noise_;
};

}  // namespace fruti
