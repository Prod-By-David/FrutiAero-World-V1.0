// Backend-agnostic rendering interface. Two implementations exist:
//   renderer_gl.cpp    - OpenGL 3.3 core + GLSL (cross-platform, default)
//   renderer_d3d11.cpp - Direct3D 11 + HLSL (Windows, the API of the real Frutiger Aero era: Vista / 7)
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/geometry.hpp"
#include "core/mathx.hpp"

namespace fruti {

enum class Material {
    Lit,     // opaque glossy surface: hemispheric light, sun, sky reflection, window pattern, fog
    Water,   // animated waves, Fresnel, sun glint (alpha blended)
    Bubble,  // iridescent soap bubble (alpha blended)
};

struct MeshId {
    uint32_t id = 0;
    bool valid() const { return id != 0; }
};

struct FrameParams {
    Mat4 viewProj = Mat4::identity();
    Vec3 camPos{0, 0, 0};
    float time = 0.0f;
    Vec3 sunDir{0.42f, 0.52f, -0.74f};   // direction towards the sun (normalised)
    float sunIntensity = 1.0f;
    float fogDensity = 0.0022f;
    Vec3 skyRight{1, 0, 0}, skyUp{0, 1, 0}, skyFwd{0, 0, -1};  // camera basis (right/up pre-scaled by tan(fov/2))
    float bloom = 0.6f;
    int width = 1280, height = 720;
};

struct DrawParams {
    Vec4 tint{1, 1, 1, 1};
    float gloss = 0.0f;      // 0 = matte, 1 = glass/plastic
    float windows = 0.0f;    // > 0 draws the procedural skyscraper window pattern
    float emissive = 0.0f;   // adds base colour as light (feeds the bloom)
};

class IRenderer {
public:
    virtual ~IRenderer() = default;

    virtual const char* name() const = 0;
    virtual bool clipZeroToOne() const = 0;  // true for Direct3D clip space
    virtual void resize(int width, int height) = 0;
    virtual void setVSync(bool /*enabled*/) {}  // Direct3D presents here; with OpenGL the window layer owns it

    virtual MeshId createMesh(const MeshData& mesh) = 0;

    // Frame: beginFrame (clears + draws the sky) -> draw()* -> renderPost (bloom) -> drawUi -> endFrame.
    virtual void beginFrame(const FrameParams& frame) = 0;
    virtual void draw(MeshId mesh, Material material, const Mat4& model, const DrawParams& params) = 0;
    virtual void renderPost() = 0;
    // Triangle list in normalised device coordinates (x, y in [-1, 1]); colour in Vertex::r..a.
    virtual void drawUi(const std::vector<Vertex>& triangles) = 0;
    virtual void endFrame() = 0;
};

// Factories (each is defined by exactly one backend source file, selected in CMake).
// `shaderDir` is the folder that contains the glsl/ and hlsl/ shader directories.
std::unique_ptr<IRenderer> createGLRenderer(const std::string& shaderDir, int width, int height);
std::unique_ptr<IRenderer> createD3D11Renderer(const std::string& shaderDir, void* nativeWindow, int width, int height);

}  // namespace fruti
