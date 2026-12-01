// Game logic: simulation (player, fruits, bubbles), scripting hooks, audio events and frame composition.
// Platform independent: it only talks to IRenderer, Synth and IScript, so it also runs headless in the tests.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/hud.hpp"
#include "core/player.hpp"
#include "core/script.hpp"
#include "core/synth.hpp"
#include "core/world.hpp"
#include "render/renderer.hpp"

namespace fruti {

struct FrameInput {
    float strafe = 0.0f, forward = 0.0f;
    bool jump = false, sprint = false;
    float lookYaw = 0.0f, lookPitch = 0.0f;  // radians for this frame
    bool toggleMusic = false, toggleHud = false, reload = false;
};

class Game : public ScriptHost {
public:
    struct Fruit {
        Vec3 pos;
        FruitKind kind = FruitKind::Orange;
        bool alive = true;
        float phase = 0.0f;
        float anim = 0.0f;  // collect animation countdown
    };
    struct Bubble {
        Vec3 pos;
        float radius = 0.5f;
        float phase = 0.0f;
        float popTimer = 0.0f;  // > 0 while popping
    };

    Game(IRenderer& renderer, Synth* synth, IScript* script, const GameConfig& config);

    bool init();    // builds the world and uploads it to the renderer
    void start();   // fires the script's on_start

    void update(float dt, const FrameInput& input);
    void render(int width, int height, float fps);

    // Accessors (used by the tests).
    const World& world() const { return *world_; }
    Player& player() { return player_; }
    const PlayerParams& playerParams() const { return config_.player; }
    const std::vector<Fruit>& fruits() const { return fruits_; }
    const std::vector<Bubble>& bubbles() const { return bubbles_; }
    bool hudVisible() const { return hudVisible_; }

    // ScriptHost
    void message(const std::string& text, float seconds) override;
    void sfx(const std::string& name) override;
    int fruitsCollected() const override { return roundCollected_; }
    int fruitsTotal() const override { return static_cast<int>(fruits_.size()); }
    int bubblesPopped() const override { return bubblesPopped_; }
    int round() const override { return round_; }
    double elapsed() const override { return time_; }
    void respawnFruits() override { pendingRespawn_ = true; }

private:
    void spawnFruits();
    void spawnBubbles();
    void respawnBubble(Bubble& b, bool nearPlayer);
    void updateFruits(float dt);
    void updateBubbles(float dt);

    IRenderer& renderer_;
    Synth* synth_;
    IScript* script_;
    GameConfig config_;
    std::unique_ptr<World> world_;
    Player player_;

    MeshId meshTerrain_, meshWater_, meshRoad_, meshBuildings_, meshFoliage_, meshProps_, meshGrass_, meshSphere_;

    std::vector<Fruit> fruits_;
    std::vector<Bubble> bubbles_;
    Rng rng_{99};

    double time_ = 0.0;
    int roundCollected_ = 0, bubblesPopped_ = 0, round_ = 1;
    bool pendingRespawn_ = false, allFiredThisRound_ = false;
    bool hudVisible_ = true;

    std::string message_;
    float messageTimer_ = 0.0f, helpTimer_ = 14.0f;
    std::vector<Vertex> hudVerts_;
};

}  // namespace fruti
