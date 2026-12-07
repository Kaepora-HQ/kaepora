// The player's choice for each entry of the list of colors, which the window keeps beside the seeds.
#pragma once

#include "colors.h"

#include <map>
#include <string>
#include <string_view>

enum class ColorChoice { Vanilla, Random, Custom };

struct EntryColor {
    ColorChoice choice = ColorChoice::Random;
    Rgb picked{};
    bool locked = false;
    unsigned draw = 0;

    bool operator==(const EntryColor&) const = default;
};

// Each listed entry's choice, by the entry's id.
using ColorChoices = std::map<std::string, EntryColor>;

// The choices the window keeps, with Random for each entry it keeps none for.
ColorChoices RememberedColors();

void RememberColors(const ColorChoices& choices);

// The entry whose choice gives this one its color: the entry it follows when it is at Random and follows one, and
// otherwise itself.
const ColorEntry& ColorSource(const ColorChoices& choices, const ColorEntry& entry);

// The colors a seed is put in use with, by entry id, each from the entry's color source: the source's draw of the seed
// at Random, its color picked at Custom, and none at Vanilla.
std::map<std::string, Rgb> SeedColors(const ColorChoices& choices, std::string_view seed);
