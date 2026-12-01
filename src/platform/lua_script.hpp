// Lua 5.4 binding for IScript. scripts/main.lua returns a table with `config` and optional hooks.
#pragma once
#include <set>
#include <string>

#include "core/script.hpp"

struct lua_State;

namespace fruti {

class LuaScript final : public IScript {
public:
    explicit LuaScript(std::string path);
    ~LuaScript() override;
    LuaScript(const LuaScript&) = delete;
    LuaScript& operator=(const LuaScript&) = delete;

    bool load();                              // (re)loads the file; false = syntax/runtime error (logged)
    void attach(ScriptHost* host) { host_ = host; }

    void configure(GameConfig& cfg) override;
    void onStart() override;
    void onFruit(int kind, int collected, int total) override;
    void onBubble(int totalPopped) override;
    void onAllFruits() override;
    void onUpdate(float dt) override;
    bool reload() override { return load(); }

private:
    bool beginCall(const char* hook);         // pushes hook + game table; false if the hook does not exist
    void endCall(const char* hook, int extraArgs);
    void registerApi();
    void closeState();

    static int l_message(lua_State* L);
    static int l_sfx(lua_State* L);
    static int l_fruits(lua_State* L);
    static int l_fruits_total(lua_State* L);
    static int l_bubbles(lua_State* L);
    static int l_round(lua_State* L);
    static int l_time(lua_State* L);
    static int l_respawn_fruits(lua_State* L);
    static LuaScript* self(lua_State* L);

    std::string path_;
    lua_State* L_ = nullptr;
    int module_ = -2;      // registry reference to the table returned by main.lua (LUA_NOREF == -2)
    int gameTable_ = -2;   // registry reference to the `game` API table
    ScriptHost* host_ = nullptr;
    std::set<std::string> reported_;  // hooks whose errors were already printed (avoids per-frame spam)
};

}  // namespace fruti
