// The swirl of the spin attack, whose color is a gradient compiled into the pixel shaders of the game's effect bundle.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

constexpr std::string_view EffectBundlePath = "Effect/static.Nin_Ounce_NVN2.vsetb.byml.zs";

// The color each swirl ends at, where it is brightest, in linear light. A swirl with none keeps the game's.
struct SwirlColors {
    // Ply_Attack_Rotation_00, the spin without magic.
    std::optional<std::array<double, 3>> spin;
    // Ply_Attack_Rotation_01, the spin with magic.
    std::optional<std::array<double, 3>> improvedSpin;
};

// The bundle, decompressed, with each swirl's gradient scaled channel by channel to end at its color, so that it keeps
// its shape and its fade. Only the gradient's immediates change, in place. Throws, saying what a player can do, when
// the bundle does not hold the gradient in the four passes of the two swirls as the game's own does.
std::string SetSwirlColors(std::string bundle, const SwirlColors& colors);
