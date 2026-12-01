#include "core/game.hpp"

#include <cstdio>

namespace fruti {
namespace {

constexpr float kFov = 72.0f * kPi / 180.0f;
constexpr float kCollectRadius = 2.3f;
constexpr float kCollectAnim = 0.30f;
constexpr float kPopAnim = 0.22f;

Vec3 fruitColor(FruitKind k) {
    switch (k) {
        case FruitKind::Orange: return {1.00f, 0.55f, 0.05f};
        case FruitKind::Lime: return {0.55f, 0.95f, 0.15f};
        case FruitKind::Strawberry: return {1.00f, 0.15f, 0.25f};
        default: return {0.25f, 0.35f, 0.95f};  // blueberry
    }
}

}  // namespace

Game::Game(IRenderer& renderer, Synth* synth, IScript* script, const GameConfig& config)
    : renderer_(renderer), synth_(synth), script_(script), config_(config) {}

bool Game::init() {
    world_ = buildWorld(config_.world);
    meshTerrain_ = renderer_.createMesh(world_->terrainMesh);
    meshWater_ = renderer_.createMesh(world_->waterMesh);
    meshRoad_ = renderer_.createMesh(world_->roadMesh);
    meshBuildings_ = renderer_.createMesh(world_->buildingMesh);
    meshFoliage_ = renderer_.createMesh(world_->foliageMesh);
    meshProps_ = renderer_.createMesh(world_->propsMesh);
    meshGrass_ = renderer_.createMesh(world_->grassMesh);
    meshSphere_ = renderer_.createMesh(world_->sphereMesh);
    if (!meshTerrain_.valid() || !meshWater_.valid() || !meshSphere_.valid()) return false;

    player_.pos = world_->spawn;
    player_.yaw = world_->spawnYaw;
    rng_ = Rng(config_.world.seed + 99u);
    spawnFruits();
    spawnBubbles();
    return true;
}

void Game::start() {
    if (script_) script_->onStart();
}

void Game::spawnFruits() {
    fruits_.clear();
    for (const FruitSpawn& s : generateFruitSpawns(*world_, config_.world.fruitCount,
                                                   config_.world.seed + static_cast<uint32_t>(round_) * 7919u)) {
        Fruit f;
        f.pos = s.pos;
        f.kind = s.kind;
        f.phase = rng_.uni() * 6.28f;
        fruits_.push_back(f);
    }
    roundCollected_ = 0;
    allFiredThisRound_ = false;
}

void Game::spawnBubbles() {
    bubbles_.assign(static_cast<size_t>(config_.world.bubbleCount), Bubble{});
    for (Bubble& b : bubbles_) {
        b.radius = rng_.range(0.4f, 1.1f);
        b.phase = rng_.uni() * 6.28f;
        const float x = rng_.range(-140.0f, 140.0f), z = rng_.range(-120.0f, 240.0f);
        b.pos = {x, std::max(0.0f, world_->terrain.height(x, z)) + rng_.range(1.0f, 14.0f), z};
    }
}

void Game::respawnBubble(Bubble& b, bool nearPlayer) {
    const Vec3 c = nearPlayer ? player_.pos : Vec3{0, 0, 60};
    const float spread = nearPlayer ? 60.0f : 140.0f;
    const float x = clampf(c.x + rng_.range(-spread, spread), -270.0f, 270.0f);
    const float z = clampf(c.z + rng_.range(-spread, spread), -270.0f, 270.0f);
    b.pos = {x, std::max(0.0f, world_->terrain.height(x, z)) + rng_.range(1.0f, 10.0f), z};
    b.radius = rng_.range(0.4f, 1.1f);
    b.popTimer = 0.0f;
}

void Game::message(const std::string& text, float seconds) {
    message_ = text;
    messageTimer_ = seconds;
}

void Game::sfx(const std::string& name) {
    if (!synth_) return;
    if (name == "pickup") synth_->trigger(Sfx::Pickup, roundCollected_);
    else if (name == "pop") synth_->trigger(Sfx::Pop);
    else if (name == "jump") synth_->trigger(Sfx::Jump);
    else if (name == "fanfare") synth_->trigger(Sfx::Fanfare);
}

void Game::updateFruits(float dt) {
    const Vec3 c = player_.chest();
    for (Fruit& f : fruits_) {
        f.phase += dt;
        if (f.anim > 0.0f) f.anim = std::max(0.0f, f.anim - dt);
        if (!f.alive) continue;
        const Vec3 p = f.pos + Vec3{0, std::sin(f.phase * 2.0f) * 0.25f, 0};
        const Vec3 d = p - c;
        if (dot(d, d) > kCollectRadius * kCollectRadius) continue;

        f.alive = false;
        f.anim = kCollectAnim;
        ++roundCollected_;
        if (synth_) synth_->trigger(Sfx::Pickup, roundCollected_);
        if (script_) script_->onFruit(static_cast<int>(f.kind), roundCollected_, fruitsTotal());
        if (roundCollected_ >= fruitsTotal() && !allFiredThisRound_) {
            allFiredThisRound_ = true;
            if (script_) script_->onAllFruits();
        }
    }
}

void Game::updateBubbles(float dt) {
    const Vec3 c = player_.chest();
    for (Bubble& b : bubbles_) {
        if (b.popTimer > 0.0f) {
            b.popTimer -= dt;
            if (b.popTimer <= 0.0f) respawnBubble(b, true);
            continue;
        }
        const float t = static_cast<float>(time_);
        b.pos.y += (0.7f + 0.3f * std::sin(t * 0.7f + b.phase)) * dt;
        b.pos.x += std::sin(t * 0.5f + b.phase) * 0.4f * dt;
        b.pos.z += std::cos(t * 0.43f + b.phase * 1.3f) * 0.4f * dt;
        if (b.pos.y > std::max(0.0f, world_->terrain.height(b.pos.x, b.pos.z)) + 30.0f) {
            respawnBubble(b, true);
            continue;
        }
        const Vec3 d = b.pos - c;
        const float r = b.radius + 0.8f;
        if (dot(d, d) < r * r) {
            b.popTimer = kPopAnim;
            ++bubblesPopped_;
            if (synth_) synth_->trigger(Sfx::Pop);
            if (script_) script_->onBubble(bubblesPopped_);
        }
    }
}

void Game::update(float dt, const FrameInput& in) {
    dt = clampf(dt, 0.0f, 0.1f);  // a huge delta (tab switch, breakpoint) must never tunnel through the ground
    time_ += static_cast<double>(dt);

    if (in.toggleMusic && synth_) synth_->setMusicEnabled(!synth_->musicEnabled());
    if (in.toggleHud) hudVisible_ = !hudVisible_;
    if (in.reload && script_) {
        const bool ok = script_->reload();
        message(ok ? "SCRIPTS RECARGADOS" : "ERROR EN EL SCRIPT - MIRA LA CONSOLA", 2.5f);
    }

    player_.look(in.lookYaw, in.lookPitch);
    PlayerInput pi;
    pi.strafe = in.strafe;
    pi.forward = in.forward;
    pi.jump = in.jump;
    pi.sprint = in.sprint;
    player_.update(dt, pi, *world_, config_.player);
    if (player_.justJumped && synth_) synth_->trigger(Sfx::Jump);

    updateFruits(dt);
    updateBubbles(dt);
    if (script_) script_->onUpdate(dt);

    if (pendingRespawn_) {
        pendingRespawn_ = false;
        ++round_;
        spawnFruits();
    }
    messageTimer_ = std::max(0.0f, messageTimer_ - dt);
    helpTimer_ = std::max(0.0f, helpTimer_ - dt);
}

void Game::render(int width, int height, float fps) {
    const float aspect = static_cast<float>(width) / static_cast<float>(std::max(1, height));
    const Mat4 proj = perspective(kFov, aspect, 0.25f, 1600.0f, renderer_.clipZeroToOne());
    const Vec3 eye = player_.eye(config_.player);
    const Mat4 view = viewFromYawPitch(eye, player_.yaw, player_.pitch);

    FrameParams f;
    f.viewProj = proj * view;
    f.camPos = eye;
    f.time = static_cast<float>(time_);
    f.sunDir = normalize({0.42f, 0.52f, -0.74f});
    f.fogDensity = config_.fogDensity;
    f.bloom = config_.bloom;
    f.width = width;
    f.height = height;
    const Vec3 fwd = player_.forward();
    const Vec3 right = normalize(cross(fwd, {0, 1, 0}));
    const Vec3 up = cross(right, fwd);
    const float th = std::tan(kFov * 0.5f);
    f.skyFwd = fwd;
    f.skyRight = right * (th * aspect);
    f.skyUp = up * th;

    renderer_.beginFrame(f);
    const Mat4 I = Mat4::identity();
    auto drawStatic = [&](MeshId m, float gloss, float windows) {
        if (!m.valid()) return;
        DrawParams p;
        p.gloss = gloss;
        p.windows = windows;
        renderer_.draw(m, Material::Lit, I, p);
    };
    drawStatic(meshTerrain_, 0.12f, 0.0f);
    drawStatic(meshRoad_, 0.55f, 0.0f);
    drawStatic(meshBuildings_, 0.85f, 1.0f);
    drawStatic(meshFoliage_, 0.35f, 0.0f);
    drawStatic(meshProps_, 1.0f, 0.0f);
    drawStatic(meshGrass_, 0.0f, 0.0f);

    // Fruits: glossy spheres with a leaf, bobbing and spinning.
    for (const Fruit& fr : fruits_) {
        if (!fr.alive && fr.anim <= 0.0f) continue;
        float s = 0.65f, lift = std::sin(fr.phase * 2.0f) * 0.25f;
        if (!fr.alive) {
            const float k = fr.anim / kCollectAnim;
            s *= k;
            lift += (1.0f - k) * 1.5f;
        }
        const Vec3 p = fr.pos + Vec3{0, lift, 0};
        DrawParams body;
        const Vec3 c = fruitColor(fr.kind);
        body.tint = {c.x, c.y, c.z, 1.0f};
        body.gloss = 1.0f;
        body.emissive = 0.08f;
        renderer_.draw(meshSphere_, Material::Lit, translate(p) * rotateY(fr.phase) * scale(s), body);
        DrawParams leaf;
        leaf.tint = {0.2f, 0.85f, 0.25f, 1.0f};
        leaf.gloss = 0.6f;
        renderer_.draw(meshSphere_, Material::Lit, translate(p + Vec3{0, s * 0.95f, 0}) * scale(s * 0.3f), leaf);
    }

    // Landmark orb inside the gateway ring (emissive -> blooms).
    {
        DrawParams orb;
        orb.tint = {0.55f, 0.95f, 1.0f, 1.0f};
        orb.gloss = 1.0f;
        orb.emissive = 0.9f;
        const float pulse = 1.0f + 0.04f * std::sin(static_cast<float>(time_) * 1.6f);
        renderer_.draw(meshSphere_, Material::Lit, translate(world_->orbPos) * scale(7.0f * pulse), orb);
    }

    // Transparent passes last.
    {
        DrawParams water;
        renderer_.draw(meshWater_, Material::Water, I, water);
    }
    for (const Bubble& b : bubbles_) {
        float s = b.radius, alpha = 1.0f;
        if (b.popTimer > 0.0f) {
            const float k = b.popTimer / kPopAnim;
            s *= 1.0f + (1.0f - k) * 0.7f;
            alpha = k;
        }
        DrawParams p;
        p.tint = {1, 1, 1, alpha};
        renderer_.draw(meshSphere_, Material::Bubble, translate(b.pos) * scale(s), p);
    }

    renderer_.renderPost();

    if (hudVisible_) {
        HudState h;
        h.width = width;
        h.height = height;
        h.fruits = roundCollected_;
        h.totalFruits = fruitsTotal();
        h.bubbles = bubblesPopped_;
        h.round = round_;
        h.message = message_;
        h.messageAlpha = clampf(messageTimer_ / 0.5f, 0.0f, 1.0f);
        h.helpAlpha = clampf(helpTimer_ / 2.0f, 0.0f, 1.0f);
        h.fps = fps;
        buildHud(hudVerts_, h);
        renderer_.drawUi(hudVerts_);
    }
    renderer_.endFrame();
}

}  // namespace fruti
