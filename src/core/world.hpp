// Procedural world: everything (terrain, avenue, skyscrapers, trees, grass, props) is generated from a seed.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "core/geometry.hpp"
#include "core/rng.hpp"
#include "core/terrain.hpp"

namespace fruti {

// Axis-aligned footprint used for player collisions (infinite below maxY).
struct Aabb {
    float minX, minZ, maxX, maxZ, maxY;
};

enum class FruitKind : int { Orange = 0, Lime = 1, Strawberry = 2, Blueberry = 3, Count = 4 };

struct FruitSpawn {
    Vec3 pos;
    FruitKind kind;
};

struct WorldConfig {
    uint32_t seed = 2007;
    int fruitCount = 48;
    int bubbleCount = 70;
    int grassBlades = 24000;
    int treeCount = 160;
    int terrainSegments = 256;
    int waterSegments = 160;
};

struct World {
    explicit World(const WorldConfig& c) : cfg(c), terrain(c.seed) {}

    WorldConfig cfg;
    Terrain terrain;

    MeshData terrainMesh, waterMesh, roadMesh, buildingMesh, foliageMesh, propsMesh, grassMesh, sphereMesh;
    std::vector<Aabb> colliders;

    Vec3 spawn{0, 2, 232};  // where the player starts (facing -Z, towards the landmark ring)
    float spawnYaw = 0.0f;
    Vec3 orbPos{0, 24, -6}; // glowing landmark orb inside the gateway ring
};

std::unique_ptr<World> buildWorld(const WorldConfig& cfg);

bool insideCollider(const World& w, float x, float z, float margin);
// Random point on dry, gentle land away from buildings. Returns false if none was found.
bool findLandSpot(const World& w, Rng& rng, Vec3& out, float margin = 3.0f, int tries = 96);
std::vector<FruitSpawn> generateFruitSpawns(const World& w, int count, uint32_t seed);

}  // namespace fruti
