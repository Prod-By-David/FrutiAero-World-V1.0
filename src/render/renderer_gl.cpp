// OpenGL 3.3 core backend. GLSL sources are loaded from shaders/glsl/ at start-up.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "platform/gl_loader.h"
#include "render/renderer.hpp"

namespace fruti {
namespace {

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

struct GLMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0;
};

struct Program {
    GLuint id = 0;
    GLint viewProj = -1, camTime = -1, sun = -1, fog = -1;
    GLint skyRight = -1, skyUp = -1, skyFwd = -1;
    GLint model = -1, tint = -1, params = -1;
    GLint tex0 = -1, tex1 = -1, mode = -1, texel = -1, dir = -1, threshold = -1, bloom = -1;
};

struct Target {
    GLuint fbo = 0, tex = 0, depth = 0;
    int w = 0, h = 0;
};

class RendererGL final : public IRenderer {
public:
    RendererGL(std::string shaderDir, int w, int h) : dir_(std::move(shaderDir)), w_(w), h_(h) {}

    ~RendererGL() override {
        for (GLMesh& m : meshes_) {
            glDeleteVertexArrays(1, &m.vao);
            glDeleteBuffers(1, &m.vbo);
            glDeleteBuffers(1, &m.ibo);
        }
        destroyTarget(scene_);
        destroyTarget(bloomA_);
        destroyTarget(bloomB_);
        for (Program* p : {&sky_, &lit_, &water_, &bubble_, &ui_, &post_})
            if (p->id) glDeleteProgram(p->id);
        glDeleteVertexArrays(1, &emptyVao_);
        glDeleteVertexArrays(1, &uiVao_);
        glDeleteBuffers(1, &uiVbo_);
    }

    bool init() {
        std::printf("[gl] %s | %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                    reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
        if (!build("sky", sky_) || !build("lit", lit_) || !build("water", water_) || !build("bubble", bubble_) ||
            !build("ui", ui_) || !build("post", post_))
            return false;
        glUseProgram(post_.id);
        glUniform1i(post_.tex0, 0);
        glUniform1i(post_.tex1, 1);

        glGenVertexArrays(1, &emptyVao_);  // core profile needs a bound VAO even for attribute-less draws

        glGenVertexArrays(1, &uiVao_);
        glGenBuffers(1, &uiVbo_);
        glBindVertexArray(uiVao_);
        glBindBuffer(GL_ARRAY_BUFFER, uiVbo_);
        setupAttribs();
        glBindVertexArray(0);
        return makeTargets();
    }

    const char* name() const override { return "OpenGL 3.3 (GLSL)"; }
    bool clipZeroToOne() const override { return false; }

    void resize(int w, int h) override {
        if (w <= 0 || h <= 0 || (w == w_ && h == h_)) return;
        w_ = w;
        h_ = h;
        makeTargets();
    }

    MeshId createMesh(const MeshData& m) override {
        if (m.empty()) return {};
        GLMesh g;
        g.count = static_cast<GLsizei>(m.i.size());
        glGenVertexArrays(1, &g.vao);
        glGenBuffers(1, &g.vbo);
        glGenBuffers(1, &g.ibo);
        glBindVertexArray(g.vao);
        glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m.v.size() * sizeof(Vertex)), m.v.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(m.i.size() * sizeof(uint32_t)), m.i.data(), GL_STATIC_DRAW);
        setupAttribs();
        glBindVertexArray(0);
        meshes_.push_back(g);
        return {static_cast<uint32_t>(meshes_.size())};
    }

    void beginFrame(const FrameParams& f) override {
        frame_ = f;
        resize(f.width, f.height);
        glBindFramebuffer(GL_FRAMEBUFFER, scene_.fbo);
        glViewport(0, 0, w_, h_);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_CULL_FACE);  // two-sided geometry everywhere; shaders flip normals as needed
        glDisable(GL_BLEND);
        glClearColor(0.80f, 0.96f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glDisable(GL_DEPTH_TEST);  // sky: fullscreen triangle behind everything
        use(sky_);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_DEPTH_TEST);
        current_ = -1;
    }

    void draw(MeshId mesh, Material material, const Mat4& model, const DrawParams& p) override {
        if (!mesh.valid() || mesh.id > meshes_.size()) return;
        Program& prog = material == Material::Lit ? lit_ : (material == Material::Water ? water_ : bubble_);
        if (current_ != static_cast<int>(material)) {
            current_ = static_cast<int>(material);
            use(prog);
            if (material == Material::Lit) {
                glDisable(GL_BLEND);
                glDepthMask(GL_TRUE);
            } else {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_FALSE);
            }
        }
        glUniformMatrix4fv(prog.model, 1, GL_FALSE, model.m);
        glUniform4f(prog.tint, p.tint.x, p.tint.y, p.tint.z, p.tint.w);
        glUniform4f(prog.params, p.gloss, p.windows, p.emissive, 0.0f);
        const GLMesh& g = meshes_[mesh.id - 1];
        glBindVertexArray(g.vao);
        glDrawElements(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr);
    }

    void renderPost() override {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glBindVertexArray(emptyVao_);

        const bool bloomOn = frame_.bloom > 0.001f;
        if (bloomOn) {
            pass(&bloomA_, bloomA_.w, bloomA_.h, scene_.tex, 0, 0, 1.0f / static_cast<float>(w_), 1.0f / static_cast<float>(h_), 0, 0);
            const float tx = 1.0f / static_cast<float>(bloomA_.w), ty = 1.0f / static_cast<float>(bloomA_.h);
            for (int i = 0; i < 2; ++i) {  // two blur iterations for a wide, dreamy glow
                pass(&bloomB_, bloomB_.w, bloomB_.h, bloomA_.tex, 0, 1, tx, ty, 1, 0);
                pass(&bloomA_, bloomA_.w, bloomA_.h, bloomB_.tex, 0, 1, tx, ty, 0, 1);
            }
        }
        pass(nullptr, w_, h_, scene_.tex, bloomOn ? bloomA_.tex : scene_.tex, 2, 0, 0, 0, 0);
    }

    void drawUi(const std::vector<Vertex>& tris) override {
        if (tris.empty()) return;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w_, h_);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(ui_.id);
        glBindVertexArray(uiVao_);
        glBindBuffer(GL_ARRAY_BUFFER, uiVbo_);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(tris.size() * sizeof(Vertex)), tris.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(tris.size()));
        glDisable(GL_BLEND);
        glBindVertexArray(0);
    }

    void endFrame() override {}  // the window layer swaps buffers

private:
    static void setupAttribs() {
        const GLsizei stride = sizeof(Vertex);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(12));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(24));
    }

    static GLuint compile(GLenum type, const std::string& src, const std::string& label) {
        GLuint s = glCreateShader(type);
        const GLchar* p = src.c_str();
        glShaderSource(s, 1, &p, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[4096];
            glGetShaderInfoLog(s, sizeof log, nullptr, log);
            std::fprintf(stderr, "[gl] %s failed to compile:\n%s\n", label.c_str(), log);
            glDeleteShader(s);
            return 0;
        }
        return s;
    }

    bool build(const std::string& name, Program& p) {
        std::string common, body;
        if (!readFile(dir_ + "/glsl/common.glsl", common) || !readFile(dir_ + "/glsl/" + name + ".glsl", body)) {
            std::fprintf(stderr, "[gl] cannot read shaders/glsl/%s.glsl (looked in %s)\n", name.c_str(), dir_.c_str());
            return false;
        }
        const std::string tail = common + "\n#line 1\n" + body;
        const GLuint vs = compile(GL_VERTEX_SHADER, "#version 330 core\n#define VERTEX\n" + tail, name + ".vert");
        const GLuint fs = compile(GL_FRAGMENT_SHADER, "#version 330 core\n#define FRAGMENT\n" + tail, name + ".frag");
        if (!vs || !fs) return false;
        p.id = glCreateProgram();
        glAttachShader(p.id, vs);
        glAttachShader(p.id, fs);
        glLinkProgram(p.id);
        glDeleteShader(vs);
        glDeleteShader(fs);
        GLint ok = 0;
        glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[4096];
            glGetProgramInfoLog(p.id, sizeof log, nullptr, log);
            std::fprintf(stderr, "[gl] %s failed to link:\n%s\n", name.c_str(), log);
            return false;
        }
        auto loc = [&](const char* n) { return glGetUniformLocation(p.id, n); };
        p.viewProj = loc("uViewProj"); p.camTime = loc("uCamTime"); p.sun = loc("uSun"); p.fog = loc("uFogParams");
        p.skyRight = loc("uSkyRight"); p.skyUp = loc("uSkyUp"); p.skyFwd = loc("uSkyFwd");
        p.model = loc("uModel"); p.tint = loc("uTint"); p.params = loc("uParams");
        p.tex0 = loc("uTex0"); p.tex1 = loc("uTex1"); p.mode = loc("uMode"); p.texel = loc("uTexel");
        p.dir = loc("uDir"); p.threshold = loc("uThreshold"); p.bloom = loc("uBloom");
        return true;
    }

    // Binds a program and uploads the per-frame uniforms (locations that the program does not use are -1 and ignored).
    void use(const Program& p) {
        glUseProgram(p.id);
        glUniformMatrix4fv(p.viewProj, 1, GL_FALSE, frame_.viewProj.m);
        glUniform4f(p.camTime, frame_.camPos.x, frame_.camPos.y, frame_.camPos.z, frame_.time);
        glUniform4f(p.sun, frame_.sunDir.x, frame_.sunDir.y, frame_.sunDir.z, frame_.sunIntensity);
        glUniform4f(p.fog, frame_.fogDensity, 0, 0, 0);
        glUniform3f(p.skyRight, frame_.skyRight.x, frame_.skyRight.y, frame_.skyRight.z);
        glUniform3f(p.skyUp, frame_.skyUp.x, frame_.skyUp.y, frame_.skyUp.z);
        glUniform3f(p.skyFwd, frame_.skyFwd.x, frame_.skyFwd.y, frame_.skyFwd.z);
    }

    void pass(const Target* dst, int vw, int vh, GLuint tex0, GLuint tex1, int mode, float tx, float ty, float dx, float dy) {
        glBindFramebuffer(GL_FRAMEBUFFER, dst ? dst->fbo : 0);
        glViewport(0, 0, vw, vh);
        glUseProgram(post_.id);
        glUniform1i(post_.mode, mode);
        glUniform2f(post_.texel, tx, ty);
        glUniform2f(post_.dir, dx, dy);
        glUniform1f(post_.threshold, 0.72f);
        glUniform1f(post_.bloom, frame_.bloom);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, tex1 ? tex1 : tex0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    static void destroyTarget(Target& t) {
        if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
        if (t.tex) glDeleteTextures(1, &t.tex);
        if (t.depth) glDeleteRenderbuffers(1, &t.depth);
        t = Target{};
    }

    static bool makeTarget(Target& t, int w, int h, bool depth) {
        destroyTarget(t);
        t.w = w;
        t.h = h;
        glGenTextures(1, &t.tex);
        glBindTexture(GL_TEXTURE_2D, t.tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &t.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
        if (depth) {
            glGenRenderbuffers(1, &t.depth);
            glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.depth);
        }
        const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!ok) std::fprintf(stderr, "[gl] framebuffer %dx%d is incomplete\n", w, h);
        return ok;
    }

    bool makeTargets() {
        const int hw = std::max(1, w_ / 2), hh = std::max(1, h_ / 2);
        return makeTarget(scene_, w_, h_, true) && makeTarget(bloomA_, hw, hh, false) && makeTarget(bloomB_, hw, hh, false);
    }

    std::string dir_;
    int w_, h_;
    FrameParams frame_;
    std::vector<GLMesh> meshes_;
    Program sky_, lit_, water_, bubble_, ui_, post_;
    Target scene_, bloomA_, bloomB_;
    GLuint emptyVao_ = 0, uiVao_ = 0, uiVbo_ = 0;
    int current_ = -1;
};

}  // namespace

std::unique_ptr<IRenderer> createGLRenderer(const std::string& shaderDir, int width, int height) {
    auto r = std::make_unique<RendererGL>(shaderDir, width, height);
    if (!r->init()) return nullptr;
    return r;
}

}  // namespace fruti
