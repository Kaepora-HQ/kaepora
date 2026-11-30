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

    bool operator==(const EntryColor&) const = default;
};

// Each listed entry's choice, by the entry's id.
using ColorChoices = std::map<std::string, EntryColor>;

// The choices the window keeps, with Random for each entry it keeps none for.
ColorChoices RememberedColors();

void RememberColors(const ColorChoices& choices);

// The colors a seed is put in use with, by entry id: each Random entry's color in the seed and each Custom entry's
// color picked. A Vanilla entry has none.
std::map<std::string, Rgb> SeedColors(const ColorChoices& choices, std::string_view seed);
