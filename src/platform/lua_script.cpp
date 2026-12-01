#include "platform/lua_script.hpp"

#include <cstdio>

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

namespace fruti {

LuaScript::LuaScript(std::string path) : path_(std::move(path)) {}
LuaScript::~LuaScript() { closeState(); }

void LuaScript::closeState() {
    if (L_) lua_close(L_);
    L_ = nullptr;
    module_ = gameTable_ = LUA_NOREF;
}

LuaScript* LuaScript::self(lua_State* L) { return static_cast<LuaScript*>(lua_touserdata(L, lua_upvalueindex(1))); }

bool LuaScript::load() {
    closeState();
    reported_.clear();
    L_ = luaL_newstate();
    if (!L_) return false;

    // Gameplay scripts get a sandbox: no io, os, package or debug libraries, and no file loading.
    static const luaL_Reg libs[] = {{"_G", luaopen_base},         {"table", luaopen_table}, {"string", luaopen_string},
                                    {"math", luaopen_math},       {"utf8", luaopen_utf8},   {"coroutine", luaopen_coroutine},
                                    {nullptr, nullptr}};
    for (const luaL_Reg* l = libs; l->func; ++l) {
        luaL_requiref(L_, l->name, l->func, 1);
        lua_pop(L_, 1);
    }
    for (const char* banned : {"dofile", "loadfile"}) {
        lua_pushnil(L_);
        lua_setglobal(L_, banned);
    }

    if (luaL_loadfile(L_, path_.c_str()) != LUA_OK || lua_pcall(L_, 0, 1, 0) != LUA_OK) {
        std::fprintf(stderr, "[lua] %s\n", lua_tostring(L_, -1));
        closeState();
        return false;
    }
    if (!lua_istable(L_, -1)) {
        std::fprintf(stderr, "[lua] %s must return a table\n", path_.c_str());
        closeState();
        return false;
    }
    module_ = luaL_ref(L_, LUA_REGISTRYINDEX);
    registerApi();
    std::printf("[lua] %s loaded (%s)\n", path_.c_str(), LUA_VERSION);
    return true;
}

void LuaScript::registerApi() {
    static const luaL_Reg fns[] = {{"message", l_message},        {"sfx", l_sfx},       {"fruits", l_fruits},
                                   {"fruits_total", l_fruits_total}, {"bubbles", l_bubbles}, {"round", l_round},
                                   {"time", l_time},              {"respawn_fruits", l_respawn_fruits}, {nullptr, nullptr}};
    lua_newtable(L_);
    for (const luaL_Reg* f = fns; f->func; ++f) {
        lua_pushlightuserdata(L_, this);   // upvalue 1: the LuaScript instance
        lua_pushcclosure(L_, f->func, 1);
        lua_setfield(L_, -2, f->name);
    }
    gameTable_ = luaL_ref(L_, LUA_REGISTRYINDEX);
}

// ---- game.* API exposed to Lua -------------------------------------------------------------

int LuaScript::l_message(lua_State* L) {
    LuaScript* s = self(L);
    const char* text = luaL_checkstring(L, 1);
    const double secs = luaL_optnumber(L, 2, 3.0);
    if (s->host_) s->host_->message(text, static_cast<float>(secs));
    return 0;
}
int LuaScript::l_sfx(lua_State* L) {
    LuaScript* s = self(L);
    const char* name = luaL_checkstring(L, 1);
    if (s->host_) s->host_->sfx(name);
    return 0;
}
int LuaScript::l_fruits(lua_State* L) {
    LuaScript* s = self(L);
    lua_pushinteger(L, s->host_ ? s->host_->fruitsCollected() : 0);
    return 1;
}
int LuaScript::l_fruits_total(lua_State* L) {
    LuaScript* s = self(L);
    lua_pushinteger(L, s->host_ ? s->host_->fruitsTotal() : 0);
    return 1;
}
int LuaScript::l_bubbles(lua_State* L) {
    LuaScript* s = self(L);
    lua_pushinteger(L, s->host_ ? s->host_->bubblesPopped() : 0);
    return 1;
}
int LuaScript::l_round(lua_State* L) {
    LuaScript* s = self(L);
    lua_pushinteger(L, s->host_ ? s->host_->round() : 1);
    return 1;
}
int LuaScript::l_time(lua_State* L) {
    LuaScript* s = self(L);
    lua_pushnumber(L, s->host_ ? s->host_->elapsed() : 0.0);
    return 1;
}
int LuaScript::l_respawn_fruits(lua_State* L) {
    LuaScript* s = self(L);
    if (s->host_) s->host_->respawnFruits();
    return 0;
}

// ---- engine -> Lua hooks -------------------------------------------------------------------

bool LuaScript::beginCall(const char* hook) {
    if (!L_) return false;
    lua_rawgeti(L_, LUA_REGISTRYINDEX, module_);
    lua_getfield(L_, -1, hook);
    if (!lua_isfunction(L_, -1)) {
        lua_pop(L_, 2);
        return false;
    }
    lua_remove(L_, -2);                           // stack: fn
    lua_rawgeti(L_, LUA_REGISTRYINDEX, gameTable_);  // stack: fn, game
    return true;
}

void LuaScript::endCall(const char* hook, int extraArgs) {
    if (lua_pcall(L_, 1 + extraArgs, 0, 0) != LUA_OK) {
        if (reported_.insert(hook).second) std::fprintf(stderr, "[lua] error in %s: %s\n", hook, lua_tostring(L_, -1));
        lua_pop(L_, 1);
    }
}

void LuaScript::configure(GameConfig& c) {
    if (!L_) return;
    lua_rawgeti(L_, LUA_REGISTRYINDEX, module_);
    lua_getfield(L_, -1, "config");
    if (lua_istable(L_, -1)) {
        auto num = [&](const char* key, double& out) {
            lua_getfield(L_, -1, key);
            const bool ok = lua_isnumber(L_, -1) != 0;
            if (ok) out = lua_tonumber(L_, -1);
            lua_pop(L_, 1);
            return ok;
        };
        double v;
        if (num("seed", v)) c.world.seed = static_cast<uint32_t>(v);
        if (num("fruits", v)) c.world.fruitCount = static_cast<int>(clampf(static_cast<float>(v), 1.0f, 500.0f));
        if (num("bubbles", v)) c.world.bubbleCount = static_cast<int>(clampf(static_cast<float>(v), 0.0f, 500.0f));
        if (num("walk_speed", v)) c.player.walkSpeed = clampf(static_cast<float>(v), 1.0f, 40.0f);
        if (num("sprint_multiplier", v)) c.player.sprintMultiplier = clampf(static_cast<float>(v), 1.0f, 5.0f);
        if (num("jump_speed", v)) c.player.jumpSpeed = clampf(static_cast<float>(v), 1.0f, 30.0f);
        if (num("gravity", v)) c.player.gravity = clampf(static_cast<float>(v), 2.0f, 80.0f);
        if (num("fog_density", v)) c.fogDensity = clampf(static_cast<float>(v), 0.0f, 0.02f);
        if (num("bloom", v)) c.bloom = clampf(static_cast<float>(v), 0.0f, 2.0f);
    }
    lua_pop(L_, 2);  // config (or nil) + module
}

void LuaScript::onStart() {
    if (beginCall("on_start")) endCall("on_start", 0);
}
void LuaScript::onFruit(int kind, int collected, int total) {
    if (!beginCall("on_fruit")) return;
    lua_pushinteger(L_, kind);
    lua_pushinteger(L_, collected);
    lua_pushinteger(L_, total);
    endCall("on_fruit", 3);
}
void LuaScript::onBubble(int totalPopped) {
    if (!beginCall("on_bubble")) return;
    lua_pushinteger(L_, totalPopped);
    endCall("on_bubble", 1);
}
void LuaScript::onAllFruits() {
    if (beginCall("on_all_fruits")) endCall("on_all_fruits", 0);
}
void LuaScript::onUpdate(float dt) {
    if (!beginCall("on_update")) return;
    lua_pushnumber(L_, static_cast<double>(dt));
    endCall("on_update", 1);
}

}  // namespace fruti
