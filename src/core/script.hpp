// Contract between the C++ engine and the gameplay scripts (implemented in Lua by platform/lua_script.cpp).
#pragma once
#include <string>

#include "core/player.hpp"
#include "core/world.hpp"

namespace fruti {

// Tunables that scripts/main.lua may override (everything has a sane default).
struct GameConfig {
    WorldConfig world;
    PlayerParams player;
    float fogDensity = 0.0022f;
    float bloom = 0.6f;
};

// Engine services exposed to scripts as the `game` table.
class ScriptHost {
public:
    virtual ~ScriptHost() = default;
    virtual void message(const std::string& text, float seconds) = 0;
    virtual void sfx(const std::string& name) = 0;  // "pickup" | "pop" | "jump" | "fanfare"
    virtual int fruitsCollected() const = 0;        // in the current round
    virtual int fruitsTotal() const = 0;
    virtual int bubblesPopped() const = 0;
    virtual int round() const = 0;
    virtual double elapsed() const = 0;
    virtual void respawnFruits() = 0;               // starts a new round (applied at the end of the frame)
};

// Gameplay hooks. The default implementation does nothing, so the game also runs without Lua.
class IScript {
public:
    virtual ~IScript() = default;
    virtual void configure(GameConfig&) {}
    virtual void onStart() {}
    virtual void onFruit(int /*kind*/, int /*collected*/, int /*total*/) {}
    virtual void onBubble(int /*totalPopped*/) {}
    virtual void onAllFruits() {}
    virtual void onUpdate(float /*dt*/) {}
    virtual bool reload() { return true; }
};

}  // namespace fruti
