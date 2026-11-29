// The palettes of the game's interface layouts. A layout archive, UI/Layout2Archive/*.blarc.zs decompressed, holds each
// layout file (.buil) several times under one name, and a layout's palette is a table of colors its parts draw with.
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

// Red, green, blue and alpha, as the layout keeps them: from 0 to 1.
using PaletteEntry = std::array<float, 4>;

// The palette of the layout of this name in the archive. Throws, naming the layout, when the archive has none of the
// name.
std::vector<PaletteEntry> ReadPalette(std::string_view archive, std::string_view layout);

// The archive with the entry of the layout's palette set to the value, in every copy of the layout. Only those 16 bytes
// of each copy change. Throws, naming the layout, when the archive has none of the name or its palette has no such
// entry.
std::string SetPaletteEntry(std::string_view archive, std::string_view layout, size_t entry, const PaletteEntry& value);
