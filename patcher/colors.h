// What a seed can color, as SoH's cosmetics editor lists it, the colors a seed draws, and their writing into the
// seed's mod.
#pragma once

#include "pictures.h"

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

// A texture of the game that holds part of an entry's color: its texels in the band take it. Where other models draw
// the texture too, the models of `keptBy` draw the game's texture under the name `copy`, a name of the same length.
struct ColorPart {
    std::string texture;
    Band band;
    std::string copy;
    std::vector<std::string> keptBy;
};

// An entry's color is the mean color of its first part's band. Every texel in a band of the entry's parts takes the
// color at its own brightness against the first band's mean brightness, so the parts keep the game's shading, the one
// against the other. A channel that would pass full brightness stops there, so a color whose lit texels would pass
// white comes out darker than drawn.
struct ColorEntry {
    std::string group;
    // SoH's id of the entry.
    std::string id;
    std::string name;
    bool advanced;
    std::vector<ColorPart> parts;
};

// The entries of remake/colors.tsv, in its order.
const std::vector<ColorEntry>& ColorEntries();

// The color of an entry in the seed: each channel uniform, from the seed's text and the entry's id alone, so that a
// seed has the same colors each time and on every system.
Rgb RandomColor(std::string_view seed, std::string_view entry);

// Whether the texel lies in the band.
bool InBand(const Band& band, Rgb texel);

// The mean color of the picture's texels in the band, in linear light, each counted by its alpha, so that a texel that
// does not show counts for nothing. Throws when no texel in the band shows.
Rgb MeanColor(const Picture& picture, const Band& band);

// Each entry's color in the game, by the entry's id: the mean color of its first part's band in the game's texture.
std::map<std::string, Rgb> GameColors(const std::filesystem::path& nup);

// Writes into the mod, the folder of a seed put in use, the game's textures that give each entry its color, by the
// entry's id, and for a texture that other models keep, its copy, those models and the copy's row in the size table.
// Writes nothing for no colors. Throws, naming the file, when the seed's mod holds one of them already.
void WriteColors(const std::filesystem::path& nup, const std::map<std::string, Rgb>& colors,
                 const std::filesystem::path& mod);
