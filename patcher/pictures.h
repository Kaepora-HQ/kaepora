#pragma once

#include "game_file.h"

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A picture of the game's: rows from the top, four bytes a pixel as red, green, blue and alpha, in sRGB.
struct Picture {
    uint32_t width;
    uint32_t height;
    std::string rgba;
};

// The textures of these names in a BNTX container, with each texture's own channel selection applied. Throws, naming
// the texture, when the container has none of that name or holds it other than as block-linear ASTC, BC1, BC3 or BC7
// sRGB.
std::map<std::string, Picture> ReadTextures(std::string_view bntx, std::span<const std::string> names);

// Every level of the texture of this name, from the largest, each read as ReadTextures reads one.
std::vector<Picture> ReadLevels(std::string_view bntx, std::string_view name);

struct Rgb {
    uint8_t red;
    uint8_t green;
    uint8_t blue;

    bool operator==(const Rgb&) const = default;
};

// What each color of a texture becomes, in sRGB.
using Recolor = std::function<Rgb(Rgb)>;

// The container with every level of the texture of this name recolored in the texture's own format, so that only the
// texture's blocks change: block-linear ASTC sRGB of any block size is decoded, recolored and encoded again, its alpha
// kept, and BC1 and BC3 sRGB have each block's two endpoints recolored, each texel keeping its place between them. BC7
// sRGB is decoded and recolored as ASTC is, and encoded as ASTC 4x4 sRGB in its own blocks, its format word changed.
// Throws, naming the texture, when the container has none of that name or holds it in another format.
std::string RecolorTexture(std::string_view bntx, std::string_view name, const Recolor& recolor);

// The game's pictures of these names. An item's icon is the texture of UI/Tex/Icon/<name>.bntx.zs, and a picture of
// the menus is a texture of the common layout archive. Throws, naming the picture, as ReadTextures does.
std::map<std::string, Picture> ReadPictures(GameFile& game, std::span<const std::string> names);

// The container with the texture `from` named `to`, a name of the same length, in place of its name's one string.
// Throws, naming the texture, when the container has none of that name, the lengths differ, or the container's
// dictionary would not find the texture by its new name.
std::string RenameTexture(std::string_view bntx, std::string_view from, std::string_view to);
