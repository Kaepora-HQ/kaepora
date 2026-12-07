// What a seed can color, as SoH's cosmetics editor lists it, the colors a seed draws, and their writing into the
// seed's mod.
#pragma once

#include "effect_link.h"
#include "pictures.h"
#include "navi_lights.h"
#include "spin_swirl.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

struct Range {
    float from;
    float to;
};

// The texels of a texture whose hue, saturation and value, as HSV gives them, lie in these ranges. Hue is in degrees,
// and a range whose `to` is below its `from` wraps past 360. Saturation and value run from 0 to 1.
struct Band {
    Range hue;
    Range saturation;
    Range value;
};

// A texture that holds part of an entry's color: its texels in the band take it. Where other models draw the texture
// too, the models of `keptBy` draw it under the name `copy`, a name of the same length, which keeps the game's colors
// unless another part names the copy as its texture.
struct ColorPart {
    std::string texture;
    Band band;
    std::string copy;
    std::vector<std::string> keptBy;
};

// The calls of the effect link file by which a user plays an effect set, and the set's own color in linear light, its
// brightest channel at 1.
struct EffectPart {
    std::string user;
    std::string effectSet;
    std::array<float, 3> own;
};

// A value of four floats of a material, in the model named as its file is, "<project>.<model>", and the value's red,
// green and blue in the game, in linear light. Where the model's project draws the model for other actors too, the
// actors of `drawnBy` draw a copy of the project named `copy`, which holds the written model, and every other actor
// draws the game's.
struct MaterialPart {
    std::string model;
    std::string material;
    uint64_t parameter;
    std::array<float, 3> own;
    std::string copy;
    std::vector<std::string> drawnBy;
};

// An entry holds its color in effects, or in textures, values of materials or both. An entry of textures alone has the
// mean color of its first part's band as its color in the game. Every texel in a band of the entry's parts takes the
// color at its own brightness against the first band's mean brightness, so the parts keep the game's shading, the one
// against the other. A channel that would pass full brightness stops there, so a color whose lit texels would pass
// white comes out darker than drawn. An effect entry's color in the game is its first effect's own. An entry with
// values has its strongest value's own, the value whose brightest channel is the brightest. Every value takes the color
// at its own strength, its brightest channel against the strongest value's, so the values keep the game's strengths,
// the one against the other, and none passes full brightness. Its textures count the first band's mean as one more
// value, and their texels take the color at that strength.
struct ColorEntry {
    std::string group;
    // SoH's id of the entry.
    std::string id;
    std::string name;
    bool advanced;
    // The id of the entry whose color this one takes at Random, or none. An entry that is followed follows none.
    std::string follows;
    std::vector<ColorPart> parts;
    std::vector<EffectPart> effects;
    std::vector<MaterialPart> materials;
    // Whether the color is a light, which Random draws at full brightness: every effect entry's, and a material entry's
    // whose rows say so.
    bool light = false;
};

// The entries of remake/colors.tsv, in its order, with the effects remake/effect_colors.tsv gives them and the values
// remake/material_colors.tsv gives them.
const std::vector<ColorEntry>& ColorEntries();

// The game's texture of this name, or, for the copy a part names, that part's texture.
std::string GameTexture(const std::string& texture);

// The color of an entry in one of the seed's draws: each channel uniform, from the seed's text, the entry's id and the
// draw alone, so that a seed has the same colors each time and on every system. A light's color keeps its hue at full
// brightness, its largest channel at 255, since a dark light is a faint one.
Rgb RandomColor(std::string_view seed, const ColorEntry& entry, unsigned draw);

// Whether the texel lies in the band.
bool InBand(const Band& band, Rgb texel);

// The mean color of the picture's texels in the band, in linear light, each counted by its alpha, so that a texel that
// does not show counts for nothing. Throws when no texel in the band shows.
Rgb MeanColor(const Picture& picture, const Band& band);

// Each entry's color in the game, by the entry's id.
std::map<std::string, Rgb> GameColors(const std::filesystem::path& nup);

// The tints the effect link file's calls take for the effect entries among these colors, by the entry's id: the color
// divided by the set's own, channel by channel, in linear light.
std::vector<EffectColor> EffectColors(const std::map<std::string, Rgb>& colors);

// The color each of the spin attack's swirls ends at for these colors, from the color of its entry, Spin Attack's or
// Improved Spin's: the color at full brightness, so that no color makes the swirl dark, in linear light in steps of
// 1/4096.
SwirlColors SpinSwirlColors(const std::map<std::string, Rgb>& colors);

// A value a material entry's color writes: the model file that holds it, which is a copy's where the entry's actors
// draw one, the material, the parameter by its hash, and the red, green and blue, in linear light.
struct MaterialValue {
    std::string path;
    std::string material;
    uint64_t parameter;
    std::array<float, 3> rgb;
};

// The values the material entries among these colors write, in the list's order.
std::vector<MaterialValue> MaterialValues(const std::map<std::string, Rgb>& colors);

// Writes into the mod, the folder of a seed put in use, the textures that give each entry its color, by the entry's id.
// A copy is written with its models and its row in the size table where its texture or the copy itself takes a color. A
// model the colors change is changed in every copy of it the seed's mod holds too, from the seed's own file. An effect
// entry's color goes into the game's effect link file, written with its row in the size table raised, and a spin
// entry's into the effect bundle too, which keeps its size. A material entry's color goes into its models, which keep
// their sizes. A copy of a project gets the project's model and animation files under its name, with the size-table
// rows of the game's own, and each of its actors draws it: the actor's pack and its row in the actor table name the
// copy, written with their rows in the size table raised, the pack's model info's too. Writes nothing for no colors.
// Throws, naming the file, when the seed's mod holds one of them already; the actor table and the size table are the
// seed's where its mod holds them.
void WriteColors(const std::filesystem::path& nup, const std::map<std::string, Rgb>& colors,
                 const std::filesystem::path& mod);
