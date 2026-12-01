#include "core/world.hpp"

namespace fruti {
namespace {

constexpr float kAvenueY = Terrain::kAvenueY;

void buildTerrainMesh(World& w) {
    const int seg = std::max(8, w.cfg.terrainSegments);
    const float size = Terrain::kHalfSize * 2.0f;
    const float step = size / static_cast<float>(seg);
    MeshData& m = w.terrainMesh;
    m.v.reserve(static_cast<size_t>(seg + 1) * static_cast<size_t>(seg + 1));
    m.i.reserve(static_cast<size_t>(seg) * static_cast<size_t>(seg) * 6);
    for (int j = 0; j <= seg; ++j)
        for (int i = 0; i <= seg; ++i) {
            const float x = -Terrain::kHalfSize + static_cast<float>(i) * step;
            const float z = -Terrain::kHalfSize + static_cast<float>(j) * step;
            const float h = w.terrain.height(x, z);
            m.addVertex({x, h, z}, w.terrain.normalAt(x, z), w.terrain.colorAt(x, z, h));
        }
    const uint32_t stride = static_cast<uint32_t>(seg) + 1;
    for (int j = 0; j < seg; ++j)
        for (int i = 0; i < seg; ++i) {
            const uint32_t a = static_cast<uint32_t>(j) * stride + static_cast<uint32_t>(i);
            m.addTriangle(a, a + stride, a + 1);
            m.addTriangle(a + 1, a + stride, a + stride + 1);
        }
}

void buildWaterMesh(World& w) {
    const int seg = std::max(8, w.cfg.waterSegments);
    const float step = Terrain::kHalfSize * 2.0f / static_cast<float>(seg);
    MeshData& m = w.waterMesh;
    for (int j = 0; j <= seg; ++j)
        for (int i = 0; i <= seg; ++i)
            m.addVertex({-Terrain::kHalfSize + static_cast<float>(i) * step, Terrain::kWaterLevel,
                         -Terrain::kHalfSize + static_cast<float>(j) * step},
                        {0, 1, 0}, {1, 1, 1});
    const uint32_t stride = static_cast<uint32_t>(seg) + 1;
    for (int j = 0; j < seg; ++j)
        for (int i = 0; i < seg; ++i) {
            const uint32_t a = static_cast<uint32_t>(j) * stride + static_cast<uint32_t>(i);
            m.addTriangle(a, a + stride, a + 1);
            m.addTriangle(a + 1, a + stride, a + stride + 1);
        }
}

void buildRoad(World& w) {
    MeshData& m = w.roadMesh;
    const float z0 = -14.0f, z1 = 250.0f;
    const Vec3 up{0, 1, 0};
    const Vec3 asphalt{0.20f, 0.30f, 0.42f}, walk{0.88f, 0.96f, 0.99f}, paint{0.96f, 0.99f, 1.0f};
    const float yRoad = kAvenueY + 0.05f, ySide = kAvenueY + 0.04f, yPaint = kAvenueY + 0.08f;
    auto flat = [&](float xa, float xb, float za, float zb, float y, const Vec3& c) {
        addQuad(m, {xa, y, zb}, {xb, y, zb}, {xb, y, za}, {xa, y, za}, up, c);
    };
    flat(-10, 10, z0, z1, yRoad, asphalt);
    flat(10, 22, z0, z1, ySide, walk);
    flat(-22, -10, z0, z1, ySide, walk);
    flat(-9.6f, -9.3f, z0, z1, yPaint, paint);  // edge lines
    flat(9.3f, 9.6f, z0, z1, yPaint, paint);
    for (float z = z0 + 2.0f; z < z1 - 4.0f; z += 8.0f) flat(-0.2f, 0.2f, z, z + 4.0f, yPaint, paint);  // dashes
}

void addTree(World& w, Rng& rng, float x, float z, float gy, float scale) {
    const float trunkH = (2.6f + rng.uni() * 1.6f) * scale;
    addCylinder(w.foliageMesh, {x, gy, z}, 0.30f * scale, trunkH, 8, {0.62f, 0.45f, 0.28f});
    static const Vec3 greens[4] = {{0.30f, 0.85f, 0.25f}, {0.55f, 0.92f, 0.22f}, {0.20f, 0.78f, 0.35f},
                                    {0.70f, 0.95f, 0.30f}};
    const Vec3 top{x, gy + trunkH, z};
    for (int k = 0; k < 3; ++k) {
        const float a = rng.uni() * 2.0f * kPi;
        const Vec3 off{std::cos(a) * 1.1f * scale, rng.range(0.6f, 1.8f) * scale, std::sin(a) * 1.1f * scale};
        addSphere(w.foliageMesh, top + off, rng.range(1.7f, 2.5f) * scale, 12, 8, greens[rng.rangei(0, 3)]);
    }
}

void buildBuildings(World& w, Rng& rng) {
    static const Vec3 glass[5] = {{0.35f, 0.80f, 0.95f}, {0.30f, 0.55f, 0.95f}, {0.35f, 0.90f, 0.65f},
                                   {0.85f, 0.93f, 0.98f}, {0.45f, 0.85f, 0.90f}};
    for (int side = -1; side <= 1; side += 2)
        for (float zc = -5.0f; zc <= 215.0f; zc += 30.0f) {
            const float cx = static_cast<float>(side) * (40.0f + rng.uni() * 4.0f);
            const float cz = zc + rng.range(-4.0f, 4.0f);
            const float wx = rng.range(8.0f, 12.0f), wz = rng.range(8.0f, 12.0f);
            const float h = rng.range(28.0f, 95.0f);
            const Vec3 col = glass[rng.rangei(0, 4)];

            addBox(w.buildingMesh, {cx, kAvenueY + 2.5f, cz}, {wx + 3.0f, 2.5f, wz + 3.0f}, {0.90f, 0.96f, 1.0f});
            addBox(w.buildingMesh, {cx, kAvenueY + h * 0.5f, cz}, {wx, h * 0.5f, wz}, col);
            addBox(w.buildingMesh, {cx, kAvenueY + h + 3.0f, cz}, {wx * 0.65f, 3.0f, wz * 0.65f}, col);

            // Antenna with a glossy bead on the rooftop.
            addCylinder(w.propsMesh, {cx, kAvenueY + h + 6.0f, cz}, 0.35f, 7.0f, 8, {0.85f, 0.95f, 1.0f});
            addSphere(w.propsMesh, {cx, kAvenueY + h + 13.4f, cz}, 1.0f, 12, 8, {0.55f, 1.0f, 0.95f});

            w.colliders.push_back({cx - wx - 3.0f, cz - wz - 3.0f, cx + wx + 3.0f, cz + wz + 3.0f, kAvenueY + h + 8.0f});
        }
}

void buildProps(World& w, Rng& rng) {
    // Glass arches over the avenue.
    for (float z : {30.0f, 90.0f, 150.0f, 205.0f})
        addTorusArc(w.propsMesh, {0, kAvenueY, z}, 13.0f, 0.8f, 0.0f, kPi, 28, 10, {0.45f, 0.92f, 1.0f});

    // Gateway ring at the end of the avenue, framing the landmark orb.
    addTorusArc(w.propsMesh, w.orbPos, 22.0f, 1.2f, 0.0f, 2.0f * kPi, 72, 14, {0.40f, 0.88f, 1.0f});

    // Palm-like trees lining the sidewalks.
    for (float z = 6.0f; z <= 226.0f; z += 18.0f)
        for (int side = -1; side <= 1; side += 2) {
            const float x = static_cast<float>(side) * 17.0f;
            addTree(w, rng, x, z, kAvenueY + 0.04f, 1.0f);
            w.colliders.push_back({x - 0.45f, z - 0.45f, x + 0.45f, z + 0.45f, kAvenueY + 4.0f});
        }

    // Trees scattered over the hills.
    int placed = 0;
    for (int tries = 0; placed < w.cfg.treeCount && tries < w.cfg.treeCount * 40; ++tries) {
        const float x = rng.range(-280.0f, 280.0f), z = rng.range(-280.0f, 280.0f);
        if (std::fabs(x) < 64.0f) continue;
        const float h = w.terrain.height(x, z);
        if (h < 2.4f || h > 15.0f) continue;
        addTree(w, rng, x, z, h - 0.1f, rng.range(0.8f, 1.5f));
        ++placed;
    }
}

void buildGrass(World& w, Rng& rng) {
    MeshData& m = w.grassMesh;
    m.v.reserve(static_cast<size_t>(w.cfg.grassBlades) * 3);
    int placed = 0;
    for (int tries = 0; placed < w.cfg.grassBlades && tries < w.cfg.grassBlades * 6; ++tries) {
        const float x = rng.range(-290.0f, 290.0f), z = rng.range(-290.0f, 290.0f);
        if (std::fabs(x) < 23.0f && z > -16.0f && z < 252.0f) continue;  // keep road + sidewalks clean
        const float h = w.terrain.height(x, z);
        if (h < 1.7f || h > 16.0f) continue;
        if (insideCollider(w, x, z, 0.5f)) continue;
        const float a = rng.uni() * 2.0f * kPi;
        const float hw = rng.range(0.07f, 0.13f), bh = rng.range(0.5f, 1.2f);
        const float dx = std::cos(a) * hw, dz = std::sin(a) * hw;
        const float lx = rng.range(-0.25f, 0.25f), lz = rng.range(-0.25f, 0.25f);
        const Vec3 up{0, 1, 0};
        const uint32_t i0 = m.addVertex({x - dx, h, z - dz}, up, {0.13f, 0.62f, 0.16f});
        const uint32_t i1 = m.addVertex({x + dx, h, z + dz}, up, {0.13f, 0.62f, 0.16f});
        const uint32_t i2 = m.addVertex({x + lx, h + bh, z + lz}, up, {0.68f, 0.96f, 0.28f});
        m.addTriangle(i0, i1, i2);
        ++placed;
    }
}

}  // namespace

bool insideCollider(const World& w, float x, float z, float margin) {
    for (const Aabb& b : w.colliders)
        if (x > b.minX - margin && x < b.maxX + margin && z > b.minZ - margin && z < b.maxZ + margin) return true;
    return false;
}

bool findLandSpot(const World& w, Rng& rng, Vec3& out, float margin, int tries) {
    for (int t = 0; t < tries; ++t) {
        const float x = rng.range(-270.0f, 270.0f), z = rng.range(-270.0f, 270.0f);
        const float h = w.terrain.height(x, z);
        if (h < 1.8f || h > 16.0f) continue;
        if (insideCollider(w, x, z, margin)) continue;
        out = {x, h, z};
        return true;
    }
    return false;
}

std::vector<FruitSpawn> generateFruitSpawns(const World& w, int count, uint32_t seed) {
    Rng rng(static_cast<uint64_t>(seed) * 977u + 13u);
    std::vector<FruitSpawn> out;
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        Vec3 p;
        if (!findLandSpot(w, rng, p, 3.0f)) continue;
        out.push_back({{p.x, p.y + 1.4f, p.z}, static_cast<FruitKind>(rng.rangei(0, static_cast<int>(FruitKind::Count) - 1))});
    }
    return out;
}

std::unique_ptr<World> buildWorld(const WorldConfig& cfg) {
    auto w = std::make_unique<World>(cfg);
    Rng rng(cfg.seed);

    buildTerrainMesh(*w);
    buildWaterMesh(*w);
    buildRoad(*w);
    buildBuildings(*w, rng);
    buildProps(*w, rng);
    buildGrass(*w, rng);
    addSphere(w->sphereMesh, {0, 0, 0}, 1.0f, 24, 16, {1, 1, 1});
    return w;
}

}  // namespace fruti
