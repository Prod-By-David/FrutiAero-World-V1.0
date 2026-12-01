// Headless tests for everything that does not need a GPU, an audio device or Lua:
// noise, terrain, world generation, player physics, synthesiser, HUD, settings and the full game loop.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "core/game.hpp"
#include "core/hud.hpp"
#include "core/noise.h"
#include "core/settings.hpp"
#include "core/synth.hpp"
#include "core/world.hpp"

using namespace fruti;

static int g_pass = 0, g_fail = 0;
#define CHECK(cond)                                                      \
    do {                                                                 \
        if (cond) ++g_pass;                                              \
        else {                                                           \
            ++g_fail;                                                    \
            std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                \
    } while (0)

static bool finite(float v) { return std::isfinite(v); }

// ----------------------------------------------------------------------------------------------
// Test doubles
// ----------------------------------------------------------------------------------------------
class NullRenderer : public IRenderer {
public:
    const char* name() const override { return "null"; }
    bool clipZeroToOne() const override { return false; }
    void resize(int, int) override {}
    MeshId createMesh(const MeshData& m) override {
        if (m.v.empty()) return {0};
        meshes.push_back(m.i.size());
        return {static_cast<uint32_t>(meshes.size())};
    }
    void beginFrame(const FrameParams& f) override {
        frames++;
        lastFrame = f;
        draws = 0;
    }
    void draw(MeshId m, Material, const Mat4&, const DrawParams&) override {
        if (m.valid() && m.id <= meshes.size()) draws++;
        else badDraws++;
    }
    void renderPost() override { posts++; }
    void drawUi(const std::vector<Vertex>& v) override { uiVerts = v.size(); }
    void endFrame() override {}

    std::vector<size_t> meshes;
    int frames = 0, draws = 0, badDraws = 0, posts = 0;
    size_t uiVerts = 0;
    FrameParams lastFrame;
};

class RecordingScript : public IScript {
public:
    ScriptHost* host = nullptr;
    int fruitEvents = 0, bubbleEvents = 0, allEvents = 0, updates = 0, started = 0;
    void onStart() override { ++started; }
    void onFruit(int, int, int) override { ++fruitEvents; }
    void onBubble(int) override { ++bubbleEvents; }
    void onAllFruits() override {
        ++allEvents;
        if (host) host->respawnFruits();
    }
    void onUpdate(float) override { ++updates; }
};

static GameConfig smallConfig() {
    GameConfig c;
    c.world.grassBlades = 1500;
    c.world.terrainSegments = 64;
    c.world.waterSegments = 32;
    c.world.treeCount = 20;
    c.world.fruitCount = 12;
    c.world.bubbleCount = 20;
    return c;
}

// ----------------------------------------------------------------------------------------------
static void testNoise() {
    std::printf("noise\n");
    FrutiNoise a, b, c;
    fruti_noise_seed(&a, 2007);
    fruti_noise_seed(&b, 2007);
    fruti_noise_seed(&c, 31337);
    double sum = 0, sum2 = 0;
    int differ = 0, n = 0;
    bool inRange = true;
    for (int i = 0; i < 200; ++i)
        for (int j = 0; j < 100; ++j) {
            const float x = static_cast<float>(i) * 0.37f, y = static_cast<float>(j) * 0.41f;
            const float va = fruti_simplex2(&a, x, y);
            if (va != fruti_simplex2(&b, x, y)) inRange = false;  // determinism
            if (std::fabs(va - fruti_simplex2(&c, x, y)) > 1e-4f) ++differ;
            if (std::fabs(va) > 1.05f || !finite(va)) inRange = false;
            sum += va;
            sum2 += static_cast<double>(va) * va;
            ++n;
        }
    CHECK(inRange);
    CHECK(differ > n / 2);                       // another seed gives another landscape
    CHECK(std::fabs(sum / n) < 0.05);            // zero-mean
    CHECK(std::sqrt(sum2 / n) > 0.15);           // but not flat
    CHECK(std::fabs(fruti_fbm2(&a, 3.3f, 7.7f, 4, 2.0f, 0.5f)) <= 1.05f);
}

static void testTerrain() {
    std::printf("terrain\n");
    Terrain t(2007);
    CHECK(std::fabs(t.height(0, 232) - Terrain::kAvenueY) < 0.01f);    // flat avenue
    CHECK(std::fabs(t.height(30, 100) - Terrain::kAvenueY) < 0.01f);   // flat up to the skyscrapers
    CHECK(t.height(Terrain::kLagoonX, Terrain::kLagoonZ) < -5.0f);     // lagoon
    CHECK(t.height(315, 0) < -3.0f && t.height(0, 315) < -3.0f);       // island rim sinks
    CHECK(t.normalAt(0, 100).y > 0.99f);
    CHECK(t.walkHeight(Terrain::kLagoonX, Terrain::kLagoonZ) == Terrain::kSwimFloor);
    const Vec3 deep = t.colorAt(0, 0, -5.0f), grass = t.colorAt(0, 0, 5.0f);
    CHECK(deep.z > deep.x);      // underwater sand is cyan-ish
    CHECK(grass.y > grass.x && grass.y > grass.z);  // grass is green
}

static bool meshValid(const MeshData& m) {
    for (uint32_t i : m.i)
        if (i >= m.v.size()) return false;
    for (const Vertex& v : m.v)
        if (!finite(v.px) || !finite(v.py) || !finite(v.pz) || !finite(v.nx) || !finite(v.ny) || !finite(v.nz)) return false;
    return m.i.size() % 3 == 0;
}

static void testWorld() {
    std::printf("world\n");
    WorldConfig cfg;
    cfg.grassBlades = 4000;
    cfg.terrainSegments = 96;
    auto w = buildWorld(cfg);
    CHECK(meshValid(w->terrainMesh) && !w->terrainMesh.empty());
    CHECK(meshValid(w->waterMesh) && meshValid(w->roadMesh) && meshValid(w->buildingMesh));
    CHECK(meshValid(w->foliageMesh) && meshValid(w->propsMesh) && meshValid(w->grassMesh) && meshValid(w->sphereMesh));
    CHECK(w->grassMesh.v.size() == 4000u * 3u);
    CHECK(w->colliders.size() >= 16);
    CHECK(!insideCollider(*w, w->spawn.x, w->spawn.z, 1.0f));
    CHECK(std::fabs(w->terrain.walkHeight(w->spawn.x, w->spawn.z) - w->spawn.y) < 0.01f);

    const auto fruits = generateFruitSpawns(*w, 48, 1);
    CHECK(fruits.size() >= 40);
    bool ok = true;
    for (const FruitSpawn& f : fruits)
        if (w->terrain.height(f.pos.x, f.pos.z) < 1.8f || insideCollider(*w, f.pos.x, f.pos.z, 2.0f)) ok = false;
    CHECK(ok);

    auto w2 = buildWorld(cfg);  // same seed -> identical world
    CHECK(w2->terrainMesh.v.size() == w->terrainMesh.v.size());
    CHECK(w2->terrainMesh.v[1234].py == w->terrainMesh.v[1234].py);
    CHECK(w2->colliders.size() == w->colliders.size());
    cfg.seed = 7;
    auto w3 = buildWorld(cfg);  // different seed -> different hills
    CHECK(w3->terrainMesh.v[1234].py != w->terrainMesh.v[1234].py);
}

static void testPlayer() {
    std::printf("player\n");
    WorldConfig cfg;
    cfg.grassBlades = 100;
    cfg.terrainSegments = 64;
    auto w = buildWorld(cfg);
    const PlayerParams P;

    Player p;
    p.pos = w->spawn;
    PlayerInput walk;
    walk.forward = 1;
    for (int i = 0; i < 60; ++i) p.update(1.0f / 60.0f, walk, *w, P);
    CHECK(p.pos.z < w->spawn.z - 4.0f && std::fabs(p.pos.x) < 0.1f);  // yaw 0 walks towards -Z
    CHECK(p.onGround);

    Player q;
    q.pos = w->spawn;
    PlayerInput run = walk;
    run.sprint = true;
    for (int i = 0; i < 60; ++i) q.update(1.0f / 60.0f, run, *w, P);
    CHECK(w->spawn.z - q.pos.z > w->spawn.z - p.pos.z + 2.0f);          // sprinting is faster

    Player j;
    j.pos = w->spawn;
    j.update(0.016f, {}, *w, P);
    PlayerInput jump;
    jump.jump = true;
    j.update(0.016f, jump, *w, P);
    CHECK(j.justJumped && !j.onGround && j.vel.y > 0);
    float top = 0;
    for (int i = 0; i < 180; ++i) {
        j.update(1.0f / 60.0f, {}, *w, P);
        top = std::max(top, j.pos.y - w->spawn.y);
    }
    CHECK(top > 1.0f && top < 2.5f && j.onGround);                       // ~1.5 m jump, then lands

    // Walls: walk straight into the first skyscraper.
    const Aabb b = w->colliders[0];
    Player c;
    c.yaw = -kPi * 0.5f;  // facing +X
    c.pos = {b.minX - 4.0f, w->terrain.height(b.minX - 4.0f, (b.minZ + b.maxZ) * 0.5f), (b.minZ + b.maxZ) * 0.5f};
    for (int i = 0; i < 240; ++i) c.update(1.0f / 60.0f, walk, *w, P);
    CHECK(c.pos.x <= b.minX - P.radius + 0.02f);

    // Swimming: dropped in the lagoon the player floats, never dives below the swim floor.
    Player s;
    s.pos = {Terrain::kLagoonX, 6.0f, Terrain::kLagoonZ};
    float minY = 1e9f;
    for (int i = 0; i < 300; ++i) {
        s.update(1.0f / 60.0f, {}, *w, P);
        minY = std::min(minY, s.pos.y);
    }
    CHECK(s.inWater && minY >= Terrain::kSwimFloor - 0.001f);

    // World limits.
    Player e;
    e.pos = w->spawn;
    e.yaw = kPi;  // facing +Z
    for (int i = 0; i < 1200; ++i) e.update(1.0f / 60.0f, run, *w, P);
    CHECK(e.pos.z <= 298.001f && finite(e.pos.y));
}

static void testSynth() {
    std::printf("synth\n");
    CHECK(std::fabs(Synth::midiToHz(69) - 440.0f) < 1e-3f);
    CHECK(std::fabs(Synth::midiToHz(81) - 880.0f) < 1e-2f);

    Synth s(48000.0f);
    std::vector<float> buf(512 * 2);
    double e = 0;
    float peak = 0;
    bool fin = true;
    for (int blk = 0; blk < 48000 * 6 / 512; ++blk) {  // 6 s of background music
        s.render(buf.data(), 512);
        for (float v : buf) {
            if (!finite(v)) fin = false;
            peak = std::max(peak, std::fabs(v));
            e += static_cast<double>(v) * v;
        }
    }
    const double rms = std::sqrt(e / (48000.0 * 6 * 2));
    CHECK(fin);
    CHECK(peak <= 1.0f);                 // soft-clipped
    CHECK(rms > 0.004 && rms < 0.4);     // audible but not blasting

    // Sound effects are audible with the music off, and the tail dies out.
    s.setMusicEnabled(false);
    for (int i = 0; i < 300; ++i) s.render(buf.data(), 512);  // let the music tails fade
    for (int i = 0; i < 1000; ++i) s.trigger(Sfx::Pickup, i);  // queue overflow must be harmless
    s.trigger(Sfx::Pop);
    s.trigger(Sfx::Fanfare);
    s.render(buf.data(), 512);
    float sfxPeak = 0;
    for (float v : buf) sfxPeak = std::max(sfxPeak, std::fabs(v));
    CHECK(sfxPeak > 0.02f);
    for (int i = 0; i < 48000 * 8 / 512; ++i) s.render(buf.data(), 512);
    float tail = 0;
    for (float v : buf) tail = std::max(tail, std::fabs(v));
    CHECK(tail < 0.002f);
}

static void testHudAndSettings() {
    std::printf("hud + settings\n");
    HudState h;
    h.fruits = 7;
    h.totalFruits = 48;
    h.bubbles = 3;
    h.message = "HOLA MUNDO!";
    h.messageAlpha = 1;
    h.helpAlpha = 1;
    h.fps = 60;
    std::vector<Vertex> v;
    buildHud(v, h);
    bool ok = v.size() > 1000 && v.size() % 3 == 0;
    for (const Vertex& x : v)
        if (!finite(x.px) || !finite(x.py) || std::fabs(x.px) > 1.2f || std::fabs(x.py) > 1.2f) ok = false;
    CHECK(ok);
    CHECK(hudTextWidth("AB", 2) == 22);
    CHECK(hudTextWidth("", 2) == 0);

    double d;
    bool b;
    const std::string json = "{ \"width\": 1920,\n \"fullscreen\" : true, \"volume\":0.25, \"music\": false }";
    CHECK(jsonNumber(json, "width", d) && d == 1920);
    CHECK(jsonNumber(json, "volume", d) && std::fabs(d - 0.25) < 1e-9);
    CHECK(jsonBool(json, "fullscreen", b) && b);
    CHECK(jsonBool(json, "music", b) && !b);
    CHECK(!jsonNumber(json, "height", d));

    const std::string path = "fruti_test_settings.json";
    {
        std::ofstream f(path);
        f << json;
    }
    Settings s;
    CHECK(loadSettingsFile(path, s) && s.width == 1920 && s.fullscreen && !s.music);
    std::remove(path.c_str());
    char a0[] = "x", a1[] = "--quality", a2[] = "2", a3[] = "--seed", a4[] = "42", a5[] = "--windowed", a6[] = "--width", a7[] = "10";
    char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7};
    applyCommandLine(8, argv, s);
    CHECK(s.quality == 2 && s.seed == 42u && !s.fullscreen && s.width == 320);  // clamped to a sane minimum
}

static void testGame() {
    std::printf("game loop\n");
    NullRenderer r;
    Synth synth(48000.0f);
    RecordingScript script;
    Game g(r, &synth, &script, smallConfig());
    script.host = &g;
    CHECK(g.init());
    g.start();
    CHECK(script.started == 1);
    CHECK(r.meshes.size() == 8);
    CHECK(g.fruits().size() >= 10);
    CHECK(g.bubbles().size() == 20);

    // Collect one fruit by standing on it.
    FrameInput idle;
    g.player().pos = g.fruits()[0].pos - Vec3{0, 1.0f, 0};
    g.update(0.016f, idle);
    CHECK(g.fruitsCollected() == 1 && script.fruitEvents == 1 && !g.fruits()[0].alive);
    g.update(0.016f, idle);
    CHECK(g.fruitsCollected() == 1 && script.fruitEvents == 1);  // no double counting

    // Collect the rest: the script is told once, asks for a new round, and the fruits come back.
    for (size_t i = 1; i < g.fruits().size(); ++i) {
        g.player().pos = g.fruits()[i].pos - Vec3{0, 1.0f, 0};
        g.update(0.016f, idle);
    }
    CHECK(script.allEvents == 1);
    CHECK(g.round() == 2 && g.fruitsCollected() == 0);
    bool alive = true;
    for (const auto& f : g.fruits()) alive = alive && f.alive;
    CHECK(alive);

    // Pop a bubble.
    const Vec3 bp = g.bubbles()[0].pos;
    g.player().pos = bp - Vec3{0, 1.0f, 0};
    g.update(0.016f, idle);
    CHECK(g.bubblesPopped() >= 1 && script.bubbleEvents >= 1);

    // Soak test: a minute of random input must never produce NaNs or leave the world.
    Rng rng(5);
    bool sane = true;
    for (int i = 0; i < 3600; ++i) {
        FrameInput in;
        in.forward = rng.range(-1, 1);
        in.strafe = rng.range(-1, 1);
        in.jump = rng.uni() < 0.03f;
        in.sprint = rng.uni() < 0.5f;
        in.lookYaw = rng.range(-0.05f, 0.05f);
        in.lookPitch = rng.range(-0.05f, 0.05f);
        g.update(1.0f / 60.0f, in);
        const Vec3 p = g.player().pos;
        if (!finite(p.x) || !finite(p.y) || !finite(p.z) || std::fabs(p.x) > 299 || std::fabs(p.z) > 299 ||
            p.y < Terrain::kSwimFloor - 0.01f || g.player().pitch > 1.51f || g.player().pitch < -1.51f)
            sane = false;
    }
    CHECK(sane);
    CHECK(script.updates > 3600);

    // A giant delta (tab switch) is clamped: gravity must not tunnel through the ground.
    g.update(5.0f, idle);
    CHECK(g.player().pos.y >= Terrain::kSwimFloor - 0.01f);

    // Rendering produces draws, a valid frame description and a HUD.
    g.render(1280, 720, 60.0f);
    CHECK(r.frames == 1 && r.draws > 20 && r.badDraws == 0 && r.posts == 1 && r.uiVerts > 1000);
    CHECK(finite(r.lastFrame.viewProj.m[0]) && finite(r.lastFrame.camPos.y));
    FrameInput toggle;
    toggle.toggleHud = true;
    g.update(0.016f, toggle);
    g.render(1280, 720, 60.0f);
    CHECK(!g.hudVisible() && r.uiVerts > 0);  // (NullRenderer keeps the last UI size; the call is skipped)
}

int main() {
    testNoise();
    testTerrain();
    testWorld();
    testPlayer();
    testSynth();
    testHudAndSettings();
    testGame();
    std::printf("\n%d checks passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
