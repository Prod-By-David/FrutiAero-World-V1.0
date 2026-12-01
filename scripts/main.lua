-- FrutiAero World HD - gameplay script (Lua 5.4).
--
-- The engine loads this file at start-up and whenever you press R in game (hot reload).
-- It must return a table with:
--   config : optional tunables (read once, before the world is built; counts/physics only -
--            graphics detail is controlled by the "quality" setting)
--   hooks  : on_start, on_fruit, on_bubble, on_all_fruits, on_update (all optional)
--
-- Every hook receives the `game` API table as its first argument:
--   game.message(text, seconds)   show a message pill (ASCII text; letters are drawn in capitals)
--   game.sfx(name)                "pickup" | "pop" | "jump" | "fanfare"
--   game.fruits()                 fruits collected in this round
--   game.fruits_total()           fruits in this round
--   game.bubbles()                bubbles popped so far
--   game.round()                  current round number
--   game.time()                   seconds since the game started
--   game.respawn_fruits()         start a new round (applied at the end of the frame)

local M = {}

M.config = {
    seed = 2007,              -- --seed on the command line overrides this
    fruits = 48,              -- fruits per round
    bubbles = 70,             -- floating bubbles (quality presets may use more/less if omitted)
    walk_speed = 7.5,         -- metres / second
    sprint_multiplier = 1.8,
    jump_speed = 8.5,
    gravity = 24.0,
    fog_density = 0.0022,     -- Aero haze
    bloom = 0.6,              -- strength of the glow filter (0 disables it)
}

local FRUIT_NAMES = { [0] = "NARANJA", [1] = "LIMA", [2] = "FRESA", [3] = "ARANDANO" }

-- Messages shown when a given number of fruits has been collected in the round.
local MILESTONES = {
    [1]  = "PRIMERA FRUTA! SIGUE ASI",
    [10] = "10 FRUTAS! LA ISLA TE SONRIE",
    [24] = "LA MITAD! BUEN TRABAJO",
    [40] = "CASI LO TIENES!",
}

local combo = 0
local lastPickup = -100.0
local hintShown = false

function M.on_start(game)
    game.message("BIENVENIDO A FRUTIAERO WORLD HD", 5)
end

function M.on_fruit(game, kind, collected, total)
    local now = game.time()
    if now - lastPickup < 3.0 then combo = combo + 1 else combo = 1 end
    lastPickup = now

    local text = MILESTONES[collected]
    if collected == total - 1 then text = "SOLO QUEDA UNA FRUTA!" end
    if combo >= 3 then text = "COMBO X" .. combo .. "! " .. (FRUIT_NAMES[kind] or "FRUTA") end
    if text then game.message(text, 2.5) end
end

function M.on_bubble(game, total)
    if total % 10 == 0 then
        game.message(total .. " BURBUJAS REVENTADAS!", 2)
    end
end

function M.on_all_fruits(game)
    game.sfx("fanfare")
    game.message("ISLA COMPLETA! RONDA " .. game.round() .. " TERMINADA", 4)
    game.respawn_fruits()
end

function M.on_update(game, dt)
    if not hintShown and game.time() > 45 and game.fruits() == 0 then
        hintShown = true
        game.message("PISTA: LAS FRUTAS FLOTAN SOBRE EL CESPED", 4)
    end
end

return M
