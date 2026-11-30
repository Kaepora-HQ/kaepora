#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "pictures.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <format>
#include <string>
#include <vector>

static int failures = 0;

static void Check(bool ok, const std::string& what) {
    if (!ok) {
        std::printf("failed: %s\n", what.c_str());
        ++failures;
    }
}

constexpr size_t GobWidth = 64;
constexpr size_t GobRows = 8;
constexpr size_t GobSize = 512;

// Inside a GOB this is the Switch 1's order with offset bits 5 and 6 swapped wherever they differ, as Lichii's
// NativeGobOffset swaps them for the Switch 2.
static size_t Tiled(size_t byte, size_t row, size_t rowBytes, size_t blockHeight) {
    const size_t gobsWide = (rowBytes + GobWidth - 1) / GobWidth;
    const size_t blockRows = GobRows * blockHeight;
    const size_t gob = (row / blockRows * gobsWide + byte / GobWidth) * blockHeight + row % blockRows / GobRows;
    size_t inside = byte % 64 / 32 * 256 + row % 8 / 2 * 64 + byte % 32 / 16 * 32 + row % 2 * 16 + byte % 16;
    if ((inside >> 5 & 1) != (inside >> 6 & 1)) {
        inside ^= 0x60;
    }
    return gob * GobSize + inside;
}

struct Texture {
    std::string name;
    uint32_t format;
    uint32_t width;
    uint32_t height;
    uint32_t gobsLog2;
    std::array<uint8_t, 4> channels;
};

constexpr uint32_t Astc4x4Srgb = 0x2D06;
constexpr uint32_t Bc4 = 0x1D01;
// What a channel reads, as a BRTI header's channel selection gives it.
enum Selector : uint8_t { Zero, One, Red, Green, Blue, Alpha };
constexpr std::array<uint8_t, 4> Plain = { Red, Green, Blue, Alpha };

static std::array<uint8_t, 4> BlockColor(size_t column, size_t row) {
    return { uint8_t(column * 6), uint8_t(row * 13), 77, 200 };
}

// An ASTC block of one color is the void-extent block: a fixed header, then the color as four 16-bit values.
static std::string Container(const std::vector<Texture>& textures) {
    std::string file(0x40 + 8 * textures.size(), '\0');
    file.replace(0, 4, "BNTX");
    WriteAt<uint32_t>(file, 0x24, uint32_t(textures.size()));
    WriteAt<uint64_t>(file, 0x28, 0x40);
    for (size_t i = 0; i < textures.size(); ++i) {
        const Texture& texture = textures[i];
        const size_t columns = (texture.width + 3) / 4;
        const size_t rows = (texture.height + 3) / 4;
        const size_t blockHeight = size_t(1) << texture.gobsLog2;
        const size_t blocksTall = (rows + GobRows * blockHeight - 1) / (GobRows * blockHeight);
        std::string data((columns * 16 + GobWidth - 1) / GobWidth * blocksTall * blockHeight * GobSize, '\0');
        for (size_t row = 0; row < rows; ++row) {
            for (size_t column = 0; column < columns; ++column) {
                std::string block = "\xFC\xFD\xFF\xFF\xFF\xFF\xFF\xFF";
                for (const uint8_t value : BlockColor(column, row)) {
                    block += std::string(2, char(value));
                }
                for (size_t byte = 0; byte < 16; ++byte) {
                    data[Tiled(column * 16 + byte, row, columns * 16, blockHeight)] = block[byte];
                }
            }
        }

        const size_t brti = file.size();
        WriteAt<uint64_t>(file, 0x40 + 8 * i, brti);
        file.append(0x78, '\0');
        file.replace(brti, 4, "BRTI");
        WriteAt<uint16_t>(file, brti + 0x16, 1);
        WriteAt<uint32_t>(file, brti + 0x1C, texture.format);
        WriteAt<uint32_t>(file, brti + 0x24, texture.width);
        WriteAt<uint32_t>(file, brti + 0x28, texture.height);
        WriteAt<uint32_t>(file, brti + 0x30, 1);
        WriteAt<uint32_t>(file, brti + 0x34, texture.gobsLog2);
        WriteAt<uint32_t>(file, brti + 0x50, uint32_t(data.size()));
        for (size_t channel = 0; channel < 4; ++channel) {
            WriteAt<uint8_t>(file, brti + 0x58 + channel, texture.channels[channel]);
        }
        WriteAt<uint64_t>(file, brti + 0x60, file.size());
        file += std::string(1, char(texture.name.size())) + '\0' + texture.name;
        WriteAt<uint64_t>(file, brti + 0x70, file.size());
        file.append(8, '\0');
        WriteAt<uint64_t>(file, file.size() - 8, file.size());
        file += data;
    }
    return file;
}

static void ContainerTest() {
    // Neither size of "Tiled" is a multiple of 4. It is 10 GOBs wide, the last one half used, and two blocks of GOBs
    // tall, the second one partly used.
    const std::string file = Container({
        { .name = "Tiled", .format = Astc4x4Srgb, .width = 150, .height = 70, .gobsLog2 = 1, .channels = Plain },
        { .name = "Selected",
          .format = Astc4x4Srgb,
          .width = 9,
          .height = 5,
          .gobsLog2 = 0,
          .channels = { Alpha, Zero, One, Red } },
        { .name = "Other", .format = Bc4, .width = 4, .height = 4, .gobsLog2 = 0, .channels = Plain },
    });

    const std::vector<std::string> names = { "Tiled", "Selected" };
    const std::map<std::string, Picture> pictures = ReadTextures(file, names);
    for (const std::string& name : names) {
        const auto picture = pictures.find(name);
        if (picture == pictures.end()) {
            Check(false, name + " comes back");
            continue;
        }
        const Picture& read = picture->second;
        const bool selected = name == "Selected";
        Check(read.width == (selected ? 9 : 150) && read.height == (selected ? 5 : 70), name + " has its size");
        Check(read.rgba.size() == size_t(read.width) * read.height * 4, name + " has four bytes a pixel");
        if (read.rgba.size() != size_t(read.width) * read.height * 4) {
            continue;
        }
        size_t wrong = 0;
        for (size_t y = 0; y < read.height; ++y) {
            for (size_t x = 0; x < read.width; ++x) {
                const std::array<uint8_t, 4> color = BlockColor(x / 4, y / 4);
                const std::array<uint8_t, 4> expected =
                    selected ? std::array<uint8_t, 4>{ color[3], 0, 255, color[0] } : color;
                for (size_t channel = 0; channel < 4; ++channel) {
                    wrong += uint8_t(read.rgba[(y * read.width + x) * 4 + channel]) != expected[channel];
                }
            }
        }
        Check(wrong == 0,
              name + " has each block's color where the block belongs, " + std::to_string(wrong) + " channels differ");
    }

    // A width too large for the container's data, which a width near 2^32 must not wrap past.
    std::string wide = file;
    WriteAt<uint32_t>(wide, ReadAt<uint64_t>(wide, 0x40) + 0x24, 0xFFFFFFFF);
    try {
        ReadTextures(wide, std::vector<std::string>{ "Tiled" });
        Check(false, "a texture wider than its data is refused");
    } catch (const std::exception& e) {
        Check(std::string(e.what()).starts_with("Tiled: the texture's data runs past the end"),
              std::string("a texture wider than its data is refused by name: ") + e.what());
    }

    for (const std::string name : { "Other", "Missing" }) {
        try {
            ReadTextures(file, std::vector{ name });
            Check(false, name + " is refused");
        } catch (const std::exception& e) {
            Check(std::string(e.what()).find(name) != std::string::npos, name + " is refused by name: " + e.what());
        }
    }
}

struct Expected {
    std::string name;
    uint32_t width;
    uint32_t height;
    uint32_t crc;
};

static void GameTest(const char* nup) {
    const std::vector<Expected> expected = {
        { "Item_Hookshot", 341, 341, 0xfdbeb457 },
        { "Item_DekuStick", 683, 683, 0x5f05f88d },
        { "Item_Hammer", 1440, 1440, 0xf09ce1b6 },
        { "Item_Dungeon_Map", 171, 171, 0xad7b8b31 },
        // A song's symbol, whose channels are red, red, red and alpha.
        { "OcarinaMelodyIcon_00", 107, 107, 0xfae53267 },
        // The Forest Medallion.
        { "DataFileImportantIcon_04", 133, 133, 0x84dc3ed3 },
        { "CollectHeartPiece_00", 300, 267, 0x943c4a88 },
    };
    std::vector<std::string> names;
    for (const Expected& picture : expected) {
        names.push_back(picture.name);
    }
    GameFile game(nup);
    const std::map<std::string, Picture> pictures = ReadPictures(game, names);
    for (const Expected& picture : expected) {
        const auto read = pictures.find(picture.name);
        if (read == pictures.end()) {
            Check(false, picture.name + " comes back");
            continue;
        }
        Check(read->second.width == picture.width && read->second.height == picture.height,
              picture.name + " has its size");
        Check(Crc32(read->second.rgba) == picture.crc, picture.name + " has its pixels");
    }

    try {
        ReadPictures(game, std::vector<std::string>{ "Item_Hookshot", "Item_NoSuchThing" });
        Check(false, "a name the game does not have is refused");
    } catch (const std::exception& e) {
        Check(std::string(e.what()).find("Item_NoSuchThing") != std::string::npos,
              std::string("a name the game does not have is refused by name: ") + e.what());
    }
}

static void CheckRefused(const auto& write, const std::string& name, const std::string& what) {
    try {
        write();
        Check(false, what);
    } catch (const std::exception& e) {
        Check(std::string(e.what()).find(name) != std::string::npos, std::format("{} by name: {}", what, e.what()));
    }
}

static std::string GameTexture(GameFile& game, const std::string& name) {
    return Decompress(game.Read(std::format("Tex/{}.bntx.zs", name)));
}

// Where each block of a container's one texture starts, level by level and row by row. A level's blocks sit in the
// block-linear layout with a block height in GOBs that halves while the level's rows of blocks fit in half of it, as
// Lichii's AdjustMipBlockSize has it.
static std::vector<size_t> BlockStarts(std::string_view bntx, uint32_t blockWidth, uint32_t blockHeight,
                                       size_t blockSize) {
    const uint64_t brti = ReadAt<uint64_t>(bntx, ReadAt<uint64_t>(bntx, 0x28));
    const uint32_t width = ReadAt<uint32_t>(bntx, brti + 0x24);
    const uint32_t height = ReadAt<uint32_t>(bntx, brti + 0x28);
    std::vector<size_t> starts;
    for (uint16_t level = 0; level < ReadAt<uint16_t>(bntx, brti + 0x16); ++level) {
        const size_t columns = (std::max(1u, width >> level) + blockWidth - 1) / blockWidth;
        const size_t rows = (std::max(1u, height >> level) + blockHeight - 1) / blockHeight;
        size_t gobs = size_t(1) << ReadAt<uint32_t>(bntx, brti + 0x34);
        while (gobs > 1 && rows <= gobs / 2 * GobRows) {
            gobs /= 2;
        }
        const uint64_t start = ReadAt<uint64_t>(bntx, ReadAt<uint64_t>(bntx, brti + 0x70) + 8 * level);
        for (size_t row = 0; row < rows; ++row) {
            for (size_t column = 0; column < columns; ++column) {
                starts.push_back(start + Tiled(column * blockSize, row, columns * blockSize, gobs));
            }
        }
    }
    return starts;
}

static std::vector<bool> BlockBytes(std::string_view bntx, const std::vector<size_t>& starts, size_t blockSize) {
    std::vector<bool> inside(bntx.size());
    for (const size_t start : starts) {
        std::fill_n(inside.begin() + std::ptrdiff_t(start), blockSize, true);
    }
    return inside;
}

struct Changed {
    size_t inside;
    size_t outside;
};

static Changed Changes(const std::string& was, const std::string& is, const std::vector<bool>& blocks) {
    Changed changes{};
    for (size_t i = 0; i < was.size() && i < is.size(); ++i) {
        (blocks[i] ? changes.inside : changes.outside) += was[i] != is[i];
    }
    return changes;
}

static Rgb Rotated(Rgb color) {
    return { .red = color.blue, .green = color.red, .blue = color.green };
}

// The encoder's error: measured on the trousers and the hair, a mean of at most 0.26 and 1.88 a channel at a level.
constexpr double MaxMeanError = 2.5;

static double MeanError(const Picture& asked, const Picture& read) {
    double sum = 0;
    for (size_t i = 0; i < asked.rgba.size() && i < read.rgba.size(); ++i) {
        sum += std::abs(int(uint8_t(asked.rgba[i])) - int(uint8_t(read.rgba[i])));
    }
    return sum / double(asked.rgba.size());
}

// Every read-back level is within the encoder's error of the read level rotated.
static void CheckLevelsRecolored(const std::string& name, const std::vector<Picture>& was,
                                  const std::vector<Picture>& is) {
    Check(was.size() == 10 && is.size() == was.size(), name + " has its ten levels");
    for (size_t level = 0; level < was.size() && level < is.size(); ++level) {
        Picture asked = was[level];
        for (size_t i = 0; i < asked.rgba.size(); i += 4) {
            const Rgb color =
                Rotated({ uint8_t(asked.rgba[i]), uint8_t(asked.rgba[i + 1]), uint8_t(asked.rgba[i + 2]) });
            asked.rgba[i] = char(color.red);
            asked.rgba[i + 1] = char(color.green);
            asked.rgba[i + 2] = char(color.blue);
        }
        const double error = MeanError(asked, is[level]);
        Check(is[level].width == asked.width && is[level].height == asked.height && error < MaxMeanError,
              std::format("{} level {} reads the asked colors: a mean error of {:.2f} a channel", name, level, error));
    }
}

// The trousers of child Link: ASTC 5x4, ten levels, with a block height that halves level by level.
static void RedrawTest(GameFile& game) {
    const std::string name = "Angin_Tile_A_Dark_Alb";
    const std::string bntx = GameTexture(game, name);
    const std::string written = RecolorTexture(bntx, name, Rotated);
    Check(written.size() == bntx.size(), name + " keeps its size");
    const auto [inside, outside] = Changes(bntx, written, BlockBytes(bntx, BlockStarts(bntx, 5, 4, 16), 16));
    Check(inside > 0 && outside == 0,
          std::format("{} changes only its blocks: {} bytes inside them, {} outside", name, inside, outside));

    CheckLevelsRecolored(name, ReadLevels(bntx, name), ReadLevels(written, name));

    CheckRefused([&] { RecolorTexture(bntx, "Missing", Rotated); }, "Missing",
                 "a texture the container lacks is refused");
    const std::string bc4 = "Apple_Graveyard_Assets_A_Rgh";
    CheckRefused([&] { RecolorTexture(GameTexture(game, bc4), bc4, Rotated); }, bc4,
                 "a texture in a format the writer cannot write is refused");
}

static std::array<int, 4> Expanded(uint16_t color) {
    const int red = color >> 11 & 31;
    const int green = color >> 5 & 63;
    const int blue = color & 31;
    return { red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2, 255 };
}

static uint16_t Packed(Rgb color) {
    return uint16_t((color.red * 31 + 127) / 255 << 11 | (color.green * 63 + 127) / 255 << 5 |
                    (color.blue * 31 + 127) / 255);
}

// The color of each of a block's 16 texels as BC1 decodes a color block: the two endpoints and the two colors a
// third and two thirds of the way between them, or, when the first endpoint is not above the second, the middle and
// transparent black. A BC3 block's color part has four colors always.
static std::array<std::array<int, 4>, 16> Texels(uint16_t first, uint16_t second, uint32_t indices, bool fourColors) {
    const std::array<int, 4> a = Expanded(first);
    const std::array<int, 4> b = Expanded(second);
    std::array<std::array<int, 4>, 4> palette{ a, b, {}, {} };
    for (size_t channel = 0; channel < 3; ++channel) {
        palette[2][channel] = fourColors ? (2 * a[channel] + b[channel]) / 3 : (a[channel] + b[channel]) / 2;
        palette[3][channel] = fourColors ? (a[channel] + 2 * b[channel]) / 3 : 0;
    }
    palette[2][3] = 255;
    palette[3][3] = fourColors ? 255 : 0;
    std::array<std::array<int, 4>, 16> texels;
    for (size_t texel = 0; texel < 16; ++texel) {
        texels[texel] = palette[indices >> 2 * texel & 3];
    }
    return texels;
}

constexpr int FiveBitStep = (255 + 30) / 31;

// The largest level the reader gives is the blocks as the texels above decode them, to a rounding: BC1's red, green,
// blue and alpha, and BC3's red, green and blue.
static void CheckRead(const std::string& bntx, const std::string& name, const std::vector<size_t>& starts, bool bc3) {
    Picture read;
    try {
        read = ReadLevels(bntx, name).front();
    } catch (const std::exception& e) {
        Check(false, std::format("{} is read: {}", name, e.what()));
        return;
    }
    const size_t columns = (read.width + 3) / 4;
    size_t off = 0;
    for (size_t block = 0; block < columns * ((read.height + 3) / 4); ++block) {
        const size_t color = starts[block] + (bc3 ? 8 : 0);
        const uint16_t first = ReadAt<uint16_t>(bntx, color);
        const uint16_t second = ReadAt<uint16_t>(bntx, color + 2);
        const auto texels = Texels(first, second, ReadAt<uint32_t>(bntx, color + 4), bc3 || first > second);
        for (size_t texel = 0; texel < 16; ++texel) {
            const size_t x = block % columns * 4 + texel % 4;
            const size_t y = block / columns * 4 + texel / 4;
            for (size_t channel = 0; x < read.width && y < read.height && channel < (bc3 ? 3u : 4u); ++channel) {
                off += std::abs(uint8_t(read.rgba[(y * read.width + x) * 4 + channel]) - texels[texel][channel]) > 2;
            }
        }
    }
    Check(off == 0, std::format("{} reads as its blocks decode: {} texel channels off", name, off));
}

static void EndpointsTest(GameFile& game, const std::string& name, bool bc3) {
    const size_t blockSize = bc3 ? 16 : 8;
    const size_t colorAt = bc3 ? 8 : 0;
    const std::string bntx = GameTexture(game, name);
    const std::string written = RecolorTexture(bntx, name, Rotated);
    Check(written.size() == bntx.size(), name + " keeps its size");
    const std::vector<size_t> starts = BlockStarts(bntx, 4, 4, blockSize);
    const auto [inside, outside] = Changes(bntx, written, BlockBytes(bntx, starts, blockSize));
    Check(inside > 0 && outside == 0,
          std::format("{} changes only its blocks: {} bytes inside them, {} outside", name, inside, outside));
    CheckRead(bntx, name, starts, bc3);

    size_t wrongTexels = 0;
    size_t changedAlpha = 0;
    for (const size_t start : starts) {
        const size_t color = start + colorAt;
        const uint16_t first = ReadAt<uint16_t>(bntx, color);
        const uint16_t second = ReadAt<uint16_t>(bntx, color + 2);
        const auto recolored = [](uint16_t endpoint) {
            const std::array<int, 4> expanded = Expanded(endpoint);
            return Packed(Rotated({ uint8_t(expanded[0]), uint8_t(expanded[1]), uint8_t(expanded[2]) }));
        };
        const auto asked =
            Texels(recolored(first), recolored(second), ReadAt<uint32_t>(bntx, color + 4), bc3 || first > second);
        const uint16_t newFirst = ReadAt<uint16_t>(written, color);
        const uint16_t newSecond = ReadAt<uint16_t>(written, color + 2);
        const auto read =
            Texels(newFirst, newSecond, ReadAt<uint32_t>(written, color + 4), bc3 || newFirst > newSecond);
        for (size_t texel = 0; texel < 16; ++texel) {
            for (size_t channel = 0; channel < 4; ++channel) {
                wrongTexels += std::abs(asked[texel][channel] - read[texel][channel]) > FiveBitStep;
            }
        }
        changedAlpha += bntx.substr(start, colorAt) != written.substr(start, colorAt);
    }
    Check(wrongTexels == 0, std::format("{}: {} texel channels off their recolored place", name, wrongTexels));
    Check(changedAlpha == 0, std::format("{}: {} blocks changed their alpha", name, changedAlpha));
}

// Link's hair: BC7, written back as ASTC 4x4 in its own blocks, with the format word changed.
static void Bc7Test(GameFile& game) {
    const std::string name = "Mt_Hairs_Player_Adult_Alb";
    const std::string bntx = GameTexture(game, name);
    const std::string written = RecolorTexture(bntx, name, Rotated);
    Check(written.size() == bntx.size(), name + " keeps its size");
    const size_t format = ReadAt<uint64_t>(bntx, ReadAt<uint64_t>(bntx, 0x28)) + 0x1C;
    Check(ReadAt<uint32_t>(bntx, format) == 0x2006 && ReadAt<uint32_t>(written, format) == 0x2D06,
          std::format("{} turns from BC7 sRGB into ASTC 4x4 sRGB: {:#06x} to {:#06x}", name,
                      ReadAt<uint32_t>(bntx, format), ReadAt<uint32_t>(written, format)));
    std::vector<bool> asked = BlockBytes(bntx, BlockStarts(bntx, 4, 4, 16), 16);
    std::fill_n(asked.begin() + std::ptrdiff_t(format), 4, true);
    const auto [inside, outside] = Changes(bntx, written, asked);
    Check(
        inside > 0 && outside == 0,
        std::format("{} changes only its blocks and format: {} bytes inside them, {} outside", name, inside, outside));
    CheckLevelsRecolored(name, ReadLevels(bntx, name), ReadLevels(written, name));

    // A cloud of the game's: BC7 in two layers.
    const std::string layers = "Cloud_Demo_Merge_00_Fca";
    const std::string layered = GameTexture(game, layers);
    CheckRefused([&] { RecolorTexture(layered, layers, Rotated); }, layers,
                 "a texture of two layers is refused by the writer");
    CheckRefused([&] { ReadLevels(layered, layers); }, layers, "a texture of two layers is refused by the reader");
}

int main(int argc, char** argv) {
    if (argc > 1) {
        GameTest(argv[1]);
        GameFile game(argv[1]);
        RedrawTest(game);
        // The cloth tile of Link's cap and sleeves, which Mido shares.
        EndpointsTest(game, "Angin_Tile_A_Alb", true);
        // The Hylian Shield's face, seen recolored this way; 2,106 of its blocks draw three colors and black.
        EndpointsTest(game, "Mt_Weapon_Shield_Hylian_Alb", false);
        Bc7Test(game);
    } else {
        ContainerTest();
    }
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
