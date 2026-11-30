// What a seed can color, as SoH's cosmetics editor lists it, and the colors a seed draws.
#pragma once

#include "pictures.h"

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

// An entry's color is the mean color of its first part's band. Each texel of a band keeps its brightness against that
// mean, so the parts keep their shading.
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
