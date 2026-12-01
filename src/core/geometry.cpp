#include "core/geometry.hpp"

namespace fruti {

void addQuad(MeshData& m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n,
             const Vec3& color) {
    const uint32_t i0 = m.addVertex(a, n, color);
    const uint32_t i1 = m.addVertex(b, n, color);
    const uint32_t i2 = m.addVertex(c, n, color);
    const uint32_t i3 = m.addVertex(d, n, color);
    m.addTriangle(i0, i1, i2);
    m.addTriangle(i0, i2, i3);
}

void addBox(MeshData& m, const Vec3& c, const Vec3& h, const Vec3& col) {
    const float x0 = c.x - h.x, x1 = c.x + h.x;
    const float y0 = c.y - h.y, y1 = c.y + h.y;
    const float z0 = c.z - h.z, z1 = c.z + h.z;
    addQuad(m, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1}, col);    // +Z
    addQuad(m, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1}, col);   // -Z
    addQuad(m, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1, 0, 0}, col);    // +X
    addQuad(m, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0}, col);   // -X
    addQuad(m, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0, 1, 0}, col);    // +Y
    addQuad(m, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {0, -1, 0}, col);   // -Y
}

void addCylinder(MeshData& m, const Vec3& base, float radius, float height, int seg, const Vec3& color) {
    const uint32_t first = static_cast<uint32_t>(m.v.size());
    for (int s = 0; s <= seg; ++s) {
        const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(seg);
        const Vec3 n{std::cos(a), 0.0f, std::sin(a)};
        m.addVertex(base + n * radius, n, color);
        m.addVertex(base + n * radius + Vec3{0, height, 0}, n, color);
    }
    for (int s = 0; s < seg; ++s) {
        const uint32_t i = first + static_cast<uint32_t>(s) * 2;
        m.addTriangle(i, i + 2, i + 1);
        m.addTriangle(i + 1, i + 2, i + 3);
    }
    // Top cap.
    const Vec3 top = base + Vec3{0, height, 0};
    const uint32_t c = m.addVertex(top, {0, 1, 0}, color);
    const uint32_t ring0 = static_cast<uint32_t>(m.v.size());
    for (int s = 0; s <= seg; ++s) {
        const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(seg);
        m.addVertex(top + Vec3{std::cos(a) * radius, 0, std::sin(a) * radius}, {0, 1, 0}, color);
    }
    for (int s = 0; s < seg; ++s) m.addTriangle(c, ring0 + static_cast<uint32_t>(s) + 1, ring0 + static_cast<uint32_t>(s));
}

void addSphere(MeshData& m, const Vec3& center, float radius, int seg, int rings, const Vec3& color) {
    const uint32_t first = static_cast<uint32_t>(m.v.size());
    for (int r = 0; r <= rings; ++r) {
        const float th = kPi * static_cast<float>(r) / static_cast<float>(rings);
        for (int s = 0; s <= seg; ++s) {
            const float ph = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(seg);
            const Vec3 n{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
            m.addVertex(center + n * radius, n, color);
        }
    }
    const uint32_t stride = static_cast<uint32_t>(seg) + 1;
    for (int r = 0; r < rings; ++r)
        for (int s = 0; s < seg; ++s) {
            const uint32_t a = first + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + stride;
            m.addTriangle(a, a + 1, b);
            m.addTriangle(a + 1, b + 1, b);
        }
}

void addTorusArc(MeshData& m, const Vec3& center, float R, float r, float a0, float a1, int segMajor,
                 int segMinor, const Vec3& color) {
    const uint32_t first = static_cast<uint32_t>(m.v.size());
    for (int i = 0; i <= segMajor; ++i) {
        const float a = lerpf(a0, a1, static_cast<float>(i) / static_cast<float>(segMajor));
        const Vec3 radial{std::cos(a), std::sin(a), 0.0f};
        const Vec3 c = center + radial * R;
        for (int j = 0; j <= segMinor; ++j) {
            const float b = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(segMinor);
            const Vec3 off = radial * std::cos(b) + Vec3{0, 0, 1} * std::sin(b);
            m.addVertex(c + off * r, off, color);
        }
    }
    const uint32_t stride = static_cast<uint32_t>(segMinor) + 1;
    for (int i = 0; i < segMajor; ++i)
        for (int j = 0; j < segMinor; ++j) {
            const uint32_t a = first + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + stride;
            m.addTriangle(a, b, a + 1);
            m.addTriangle(a + 1, b, b + 1);
        }
}

}  // namespace fruti
