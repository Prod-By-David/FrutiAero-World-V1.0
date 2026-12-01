// CPU-side procedural geometry. Every shape is assembled from maths, never loaded from a file.
#pragma once
#include <cstdint>
#include <vector>

#include "core/mathx.hpp"

namespace fruti {

// Vertex layout shared by every backend: position, normal, RGBA colour (40 bytes).
struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float r, g, b, a;
};
static_assert(sizeof(Vertex) == 40, "Vertex must stay tightly packed (GL/D3D input layouts rely on it)");

struct MeshData {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;

    bool empty() const { return v.empty() || i.empty(); }
    uint32_t addVertex(const Vec3& p, const Vec3& n, const Vec3& c, float a = 1.0f) {
        v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, a});
        return static_cast<uint32_t>(v.size() - 1);
    }
    void addTriangle(uint32_t a, uint32_t b, uint32_t c) {
        i.push_back(a);
        i.push_back(b);
        i.push_back(c);
    }
};

// Quad a-b-c-d (counter-clockwise when seen from the side the normal points to).
void addQuad(MeshData& m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& normal,
             const Vec3& color);
void addBox(MeshData& m, const Vec3& center, const Vec3& half, const Vec3& color);
// Cylinder standing on `base`, with a top cap.
void addCylinder(MeshData& m, const Vec3& base, float radius, float height, int segments, const Vec3& color);
void addSphere(MeshData& m, const Vec3& center, float radius, int segments, int rings, const Vec3& color);
// Arc of a torus lying in the XY plane (a0..a1 in radians, 0 = +X). A full ring is 0..2*pi.
void addTorusArc(MeshData& m, const Vec3& center, float majorRadius, float minorRadius, float a0, float a1,
                 int segMajor, int segMinor, const Vec3& color);

}  // namespace fruti
