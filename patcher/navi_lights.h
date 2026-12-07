// Navi's point light at a target: an emitter of each of her lock-on effect sets in the game's effect bundle, beside her
// glow, so that her call's one tint reaches both.
#pragma once

#include <array>
#include <optional>
#include <string>

// The in-line color each of the game's three lights holds, by which they are found.
constexpr std::array NaviLockOnLight = { 1.0f, 0.6f, 0.45f };

// Each light's color, in linear light. A target with none keeps the game's.
struct NaviLights {
    // Npc_Navi_LockOn_Gimmick_00, at a person or a thing.
    std::optional<std::array<float, 3>> person;
    // Npc_Navi_LockOn_Enemy_00 and Npc_Navi_LockOn_Enemy_01, the second inside Jabu-Jabu, at an enemy.
    std::optional<std::array<float, 3>> enemy;
};

// The bundle, decompressed, with each light given its color in place. Throws, saying what a player can do, when the
// bundle does not hold the three lights as the game's own does.
std::string SetNaviLights(std::string bundle, const NaviLights& lights);
