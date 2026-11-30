#include "pictures.h"

#include "bytes.h"
#include "compression.h"

#include <astcenc.h>

#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include <bcdec.h>

#include <algorithm>
#include <array>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

constexpr std::string_view IconFolder = "UI/Tex/Icon/";
constexpr std::string_view IconSuffix = ".bntx.zs";
constexpr std::string_view LayoutArchive = "UI/Layout2Archive/Common.Product.100.Nin_Ounce_NVN2.bntx.zs";

constexpr std::string_view BntxMagic = "BNTX";
constexpr size_t BntxTextureCount = 0x24;
constexpr size_t BntxTextureTable = 0x28;

// A BNTX container's dictionary of its textures' names: "_DIC", the entry count, then a root entry and one entry for
// each texture, of 16 bytes each: the bit of the name the entry tests, the entries to go to when that bit is clear and
// when it is set, and the name. A search starts at the root's entry for a clear bit and stops at the first entry that
// tests no later bit than the one before it; a bit counts from the name's last byte, its lowest bit first.
constexpr size_t BntxDictionary = 0x38;
constexpr size_t DictionaryEntries = 0x08;
constexpr size_t DictionaryEntrySize = 0x10;
constexpr size_t EntryClear = 0x04;
constexpr size_t EntrySet = 0x06;
constexpr size_t EntryName = 0x08;

constexpr size_t BrtiTileMode = 0x12;
constexpr size_t BrtiLevelCount = 0x16;
constexpr size_t BrtiFormat = 0x1C;
constexpr size_t BrtiWidth = 0x24;
constexpr size_t BrtiHeight = 0x28;
constexpr size_t BrtiLayers = 0x30;
constexpr size_t BrtiGobsLog2 = 0x34;
constexpr size_t BrtiChannels = 0x58;
constexpr size_t BrtiName = 0x60;
constexpr size_t BrtiLevels = 0x70;
constexpr uint16_t BlockLinear = 0;

constexpr size_t GobSize = 512;
constexpr size_t GobWidth = 64;
constexpr size_t GobRows = 8;

// ASTC's sRGB formats by their BRTI format word, with the texels a block covers.
struct AstcFormat {
    uint32_t word;
    unsigned width;
    unsigned height;
};
constexpr std::array<AstcFormat, 14> AstcFormats = { {
    { 0x2D06, 4, 4 },
    { 0x2E06, 5, 4 },
    { 0x2F06, 5, 5 },
    { 0x3006, 6, 5 },
    { 0x3106, 6, 6 },
    { 0x3206, 8, 5 },
    { 0x3306, 8, 6 },
    { 0x3406, 8, 8 },
    { 0x3506, 10, 5 },
    { 0x3606, 10, 6 },
    { 0x3706, 10, 8 },
    { 0x3806, 10, 10 },
    { 0x3906, 12, 10 },
    { 0x3A06, 12, 12 },
} };
constexpr size_t AstcBlockSize = 16;

// BC7 and ASTC 4x4 both keep 4 by 4 texels in 16-byte blocks, so a BC7 texture is written as ASTC 4x4 in its own
// blocks.
constexpr uint32_t Bc7Srgb = 0x2006;
constexpr AstcFormat Astc4x4 = AstcFormats.front();

// A decoder of one block into 4 by 4 texels of four bytes, rows the pitch apart.
using BlockDecoder = void (*)(const void* block, void* texels, int pitch);

// BC1's and BC3's sRGB formats by their BRTI format word. A block covers 4 by 4 texels, and its color part is two
// 5:6:5 endpoints and a 2-bit index for each texel.
struct BcFormat {
    uint32_t word;
    size_t blockSize;
    size_t colorAt;
    bool alwaysFourColors;
    BlockDecoder decode;
};
constexpr std::array<BcFormat, 2> BcFormats = { {
    { .word = 0x1A06, .blockSize = 8, .colorAt = 0, .alwaysFourColors = false, .decode = bcdec_bc1 },
    { .word = 0x1C06, .blockSize = 16, .colorAt = 8, .alwaysFourColors = true, .decode = bcdec_bc3 },
} };
constexpr unsigned BcBlockTexels = 4;
constexpr uint32_t IndexLowBits = 0x55555555;
constexpr uint16_t BlueBits = 0x1F;

const float Quality = ASTCENC_PRE_MEDIUM;

// What a channel selection reads: zero, one, then the stored red, green, blue and alpha.
constexpr uint8_t SelectZero = 0;
constexpr uint8_t SelectOne = 1;
constexpr uint8_t SelectRed = 2;
constexpr astcenc_swizzle Stored{ .r = ASTCENC_SWZ_R, .g = ASTCENC_SWZ_G, .b = ASTCENC_SWZ_B, .a = ASTCENC_SWZ_A };

using Context = std::unique_ptr<astcenc_context, decltype(&astcenc_context_free)>;

void Check(astcenc_error status) {
    if (status != ASTCENC_SUCCESS) {
        throw std::runtime_error(std::string("astcenc: ") + astcenc_get_error_string(status));
    }
}

Context NewContext(const AstcFormat& format, float quality, unsigned flags) {
    astcenc_config config;
    Check(astcenc_config_init(ASTCENC_PRF_LDR_SRGB, format.width, format.height, 1, quality, flags, &config));
    astcenc_context* context = nullptr;
    Check(astcenc_context_alloc(&config, 1, &context, nullptr));
    return Context(context, astcenc_context_free);
}

using Decoders = std::map<std::pair<unsigned, unsigned>, Context>;

astcenc_context* DecoderFor(Decoders& decoders, const AstcFormat& format) {
    auto [decoder, made] = decoders.try_emplace({ format.width, format.height }, nullptr, astcenc_context_free);
    if (made) {
        decoder->second = NewContext(format, ASTCENC_PRE_FASTEST, ASTCENC_FLG_DECOMPRESS_ONLY);
    }
    return decoder->second.get();
}

std::map<std::string, size_t, std::less<>> BrtiOffsets(std::string_view bntx) {
    if (!bntx.starts_with(BntxMagic)) {
        throw std::runtime_error("not a BNTX texture container");
    }
    std::map<std::string, size_t, std::less<>> textures;
    const uint64_t table = ReadAt<uint64_t>(bntx, BntxTextureTable);
    for (uint32_t i = 0; i < ReadAt<uint32_t>(bntx, BntxTextureCount); ++i) {
        const uint64_t brti = ReadAt<uint64_t>(bntx, table + 8 * i);
        textures.emplace(NameAt(bntx, brti + BrtiName), brti);
    }
    return textures;
}

size_t BrtiOf(std::string_view bntx, std::string_view name) {
    const auto textures = BrtiOffsets(bntx);
    const auto texture = textures.find(name);
    if (texture == textures.end()) {
        throw std::runtime_error(std::format("{}: the game has no texture of this name", name));
    }
    return texture->second;
}

uint32_t BlockLinearFormat(std::string_view bntx, size_t brti) {
    const uint16_t tileMode = ReadAt<uint16_t>(bntx, brti + BrtiTileMode);
    if (tileMode != BlockLinear) {
        throw std::runtime_error(std::format("its tile mode is {}, and only block-linear textures are read", tileMode));
    }
    return ReadAt<uint32_t>(bntx, brti + BrtiFormat);
}

struct Level {
    uint32_t width;
    uint32_t height;
    // Where each block lies in the container, row by row.
    std::vector<size_t> blocks;
};

// The Switch 2's order inside a GOB: the Switch 1's with offset bits 5 and 6 swapped, as NativeGobOffset in Lichii's
// src/video_core/textures/decoders.cpp swaps them. A GOB is 8 rows of 64 bytes, and a column is 16 bytes wide.
constexpr size_t InGob(size_t row, size_t column) {
    return column / 2 * 256 + row / 4 * 128 + column % 2 * 64 + row / 2 % 2 * 32 + row % 2 * 16;
}

// A level's GOBs stack in blocks of a height that halves while the level's rows of blocks fit in half of it, as
// AdjustMipBlockSize in Lichii's src/video_core/texture_cache/util.cpp has it.
Level LevelOf(std::string_view bntx, size_t brti, uint16_t index, unsigned blockWidth, unsigned blockHeight,
              size_t blockSize) {
    const uint32_t layers = ReadAt<uint32_t>(bntx, brti + BrtiLayers);
    if (layers != 1) {
        throw std::runtime_error(
            std::format("it has {} layers, and only a texture of one layer is read and written", layers));
    }
    Level level{ .width = std::max(1u, ReadAt<uint32_t>(bntx, brti + BrtiWidth) >> index),
                 .height = std::max(1u, ReadAt<uint32_t>(bntx, brti + BrtiHeight) >> index) };
    const size_t columns = (size_t(level.width) + blockWidth - 1) / blockWidth;
    const size_t rows = (size_t(level.height) + blockHeight - 1) / blockHeight;
    if (columns * blockSize > bntx.size() || rows > bntx.size() / (columns * blockSize)) {
        throw std::runtime_error("the texture's data runs past the end of the container");
    }
    size_t gobsTall = size_t(1) << ReadAt<uint32_t>(bntx, brti + BrtiGobsLog2);
    while (gobsTall > 1 && rows <= gobsTall / 2 * GobRows) {
        gobsTall /= 2;
    }
    const size_t gobsWide = (columns * blockSize + GobWidth - 1) / GobWidth;
    const size_t stackRows = gobsTall * GobRows;
    const uint64_t start = ReadAt<uint64_t>(bntx, ReadAt<uint64_t>(bntx, brti + BrtiLevels) + 8 * index);
    for (size_t row = 0; row < rows; ++row) {
        for (size_t x = 0; x < columns * blockSize; x += blockSize) {
            const size_t gob = (row / stackRows * gobsWide + x / GobWidth) * gobsTall + row % stackRows / GobRows;
            level.blocks.push_back(start + gob * GobSize + InGob(row % GobRows, x % GobWidth / 16) + x % 16);
            if (level.blocks.back() > bntx.size() || bntx.size() - level.blocks.back() < blockSize) {
                throw std::runtime_error("the texture's data runs past the end of the container");
            }
        }
    }
    return level;
}

Picture Decode(astcenc_context* context, std::string_view bntx, const Level& level) {
    std::string blocks;
    for (const size_t block : level.blocks) {
        blocks += bntx.substr(block, AstcBlockSize);
    }
    Picture picture{ .width = level.width, .height = level.height };
    picture.rgba.resize(size_t(picture.width) * picture.height * 4);
    void* pixels = picture.rgba.data();
    astcenc_image image{
        .dim_x = picture.width, .dim_y = picture.height, .dim_z = 1, .data_type = ASTCENC_TYPE_U8, .data = &pixels
    };
    Check(astcenc_decompress_image(context, reinterpret_cast<const uint8_t*>(blocks.data()), blocks.size(), &image,
                                   &Stored, 0));
    return picture;
}

Picture DecodeBlocks(std::string_view bntx, const Level& level, BlockDecoder decode) {
    const size_t columns = (level.width + BcBlockTexels - 1) / BcBlockTexels;
    const size_t pitch = columns * BcBlockTexels * 4;
    std::string texels(level.blocks.size() / columns * BcBlockTexels * pitch, '\0');
    for (size_t block = 0; block < level.blocks.size(); ++block) {
        decode(bntx.data() + level.blocks[block],
               texels.data() + block / columns * BcBlockTexels * pitch + block % columns * BcBlockTexels * 4,
               int(pitch));
    }
    Picture picture{ .width = level.width, .height = level.height };
    for (size_t row = 0; row < level.height; ++row) {
        picture.rgba += std::string_view(texels).substr(row * pitch, size_t(level.width) * 4);
    }
    return picture;
}

// A level's texels as stored. Throws when the texture is not ASTC, BC1, BC3 or BC7 sRGB.
Picture DecodeLevel(Decoders& decoders, std::string_view bntx, size_t brti, uint16_t index) {
    const uint32_t word = BlockLinearFormat(bntx, brti);
    if (word == Bc7Srgb) {
        return DecodeBlocks(bntx, LevelOf(bntx, brti, index, BcBlockTexels, BcBlockTexels, AstcBlockSize), bcdec_bc7);
    }
    if (const auto bc = std::ranges::find(BcFormats, word, &BcFormat::word); bc != BcFormats.end()) {
        return DecodeBlocks(bntx, LevelOf(bntx, brti, index, BcBlockTexels, BcBlockTexels, bc->blockSize), bc->decode);
    }
    const auto format = std::ranges::find(AstcFormats, word, &AstcFormat::word);
    if (format == AstcFormats.end()) {
        throw std::runtime_error(
            std::format("its format is {:#06x}, and only ASTC, BC1, BC3 and BC7 sRGB are read", word));
    }
    return Decode(DecoderFor(decoders, *format), bntx,
                  LevelOf(bntx, brti, index, format->width, format->height, AstcBlockSize));
}

// Each channel reads zero, one or a stored channel, as the texture's channel selection says.
void Select(std::string_view bntx, size_t brti, Picture& picture) {
    const auto selection = ReadAt<std::array<uint8_t, 4>>(bntx, brti + BrtiChannels);
    for (size_t pixel = 0; pixel < picture.rgba.size(); pixel += 4) {
        const std::array<char, 4> stored = { picture.rgba[pixel], picture.rgba[pixel + 1], picture.rgba[pixel + 2],
                                             picture.rgba[pixel + 3] };
        for (size_t channel = 0; channel < 4; ++channel) {
            char& value = picture.rgba[pixel + channel];
            if (selection[channel] == SelectZero) {
                value = char(0);
            } else if (selection[channel] == SelectOne) {
                value = char(255);
            } else {
                value = stored.at(selection[channel] - SelectRed);
            }
        }
    }
}

std::vector<Picture> Read(Decoders& decoders, std::string_view bntx, std::string_view name, bool everyLevel) {
    const size_t brti = BrtiOf(bntx, name);
    try {
        const uint16_t count = everyLevel ? ReadAt<uint16_t>(bntx, brti + BrtiLevelCount) : 1;
        std::vector<Picture> levels;
        for (uint16_t index = 0; index < count; ++index) {
            Select(bntx, brti, levels.emplace_back(DecodeLevel(decoders, bntx, brti, index)));
        }
        return levels;
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", name, e.what()));
    }
}

void ReadInto(Decoders& decoders, std::string_view bntx, std::span<const std::string> names,
              std::map<std::string, Picture>& pictures) {
    for (const std::string& name : names) {
        pictures.insert_or_assign(name, std::move(Read(decoders, bntx, name, false).front()));
    }
}

// Every sRGB texture of the game reads its red, green and blue as stored (5,407), so a level is decoded as stored. It
// is encoded as ASTC of the format into the blocks it came from, and the format word names that format.
std::string Redraw(std::string_view bntx, size_t brti, const AstcFormat& format, const Recolor& recolor) {
    Decoders decoders;
    const Context context = NewContext(format, Quality, 0);
    std::string written(bntx);
    for (uint16_t index = 0; index < ReadAt<uint16_t>(bntx, brti + BrtiLevelCount); ++index) {
        const Level level = LevelOf(bntx, brti, index, format.width, format.height, AstcBlockSize);
        Picture picture = DecodeLevel(decoders, bntx, brti, index);
        for (size_t pixel = 0; pixel < picture.rgba.size(); pixel += 4) {
            const Rgb color = recolor({ .red = uint8_t(picture.rgba[pixel]),
                                          .green = uint8_t(picture.rgba[pixel + 1]),
                                          .blue = uint8_t(picture.rgba[pixel + 2]) });
            picture.rgba[pixel] = char(color.red);
            picture.rgba[pixel + 1] = char(color.green);
            picture.rgba[pixel + 2] = char(color.blue);
        }
        void* pixels = picture.rgba.data();
        astcenc_image image{
            .dim_x = picture.width, .dim_y = picture.height, .dim_z = 1, .data_type = ASTCENC_TYPE_U8, .data = &pixels
        };
        std::string blocks(level.blocks.size() * AstcBlockSize, '\0');
        Check(astcenc_compress_image(context.get(), &image, &Stored, reinterpret_cast<uint8_t*>(blocks.data()),
                                     blocks.size(), 0));
        for (size_t block = 0; block < level.blocks.size(); ++block) {
            written.replace(level.blocks[block], AstcBlockSize, blocks, block * AstcBlockSize, AstcBlockSize);
        }
    }
    WriteAt(written, brti + BrtiFormat, format.word);
    return written;
}

Rgb Expanded(uint16_t color) {
    const unsigned red = color >> 11 & 31;
    const unsigned green = color >> 5 & 63;
    const unsigned blue = color & 31;
    return { .red = uint8_t(red << 3 | red >> 2),
             .green = uint8_t(green << 2 | green >> 4),
             .blue = uint8_t(blue << 3 | blue >> 2) };
}

uint16_t Packed(Rgb color) {
    return uint16_t((color.red * 31 + 127) / 255 << 11 | (color.green * 63 + 127) / 255 << 5 |
                    (color.blue * 31 + 127) / 255);
}

// Each block's two endpoints recolored and its indices kept, so that each texel keeps its place between them. A block
// keeps its mode: BC1 draws four colors when the first endpoint is above the second, else three and transparent
// black; BC3 draws four always, and its blocks too keep the first endpoint above the second, as all but 0.6% of the
// game's own BC3 blocks do. Recolored endpoints that come in the other order swap, with the indices that name them,
// and equal ones of four colors are moved one step of blue apart.
std::string Endpoints(std::string_view bntx, size_t brti, const BcFormat& format, const Recolor& recolor) {
    std::string written(bntx);
    for (uint16_t index = 0; index < ReadAt<uint16_t>(bntx, brti + BrtiLevelCount); ++index) {
        for (const size_t block : LevelOf(bntx, brti, index, BcBlockTexels, BcBlockTexels, format.blockSize).blocks) {
            const size_t color = block + format.colorAt;
            const uint16_t first = ReadAt<uint16_t>(bntx, color);
            const uint16_t second = ReadAt<uint16_t>(bntx, color + 2);
            uint32_t indices = ReadAt<uint32_t>(bntx, color + 4);
            uint16_t above = Packed(recolor(Expanded(first)));
            uint16_t below = Packed(recolor(Expanded(second)));
            if (format.alwaysFourColors || first > second) {
                if (above < below) {
                    std::swap(above, below);
                    indices ^= IndexLowBits;
                }
                if (above == below && (above & BlueBits) < BlueBits) {
                    ++above;
                } else if (above == below) {
                    --below;
                }
            } else if (above > below) {
                // Indices 0 and 1 trade places; 2, the middle, and 3, transparent black, stay.
                std::swap(above, below);
                indices ^= ~(indices >> 1) & IndexLowBits;
            }
            WriteAt(written, color, above);
            WriteAt(written, color + 2, below);
            WriteAt(written, color + 4, indices);
        }
    }
    return written;
}

bool DictionaryFinds(std::string_view bntx, std::string_view name) {
    const uint64_t dictionary = ReadAt<uint64_t>(bntx, BntxDictionary);
    const auto entry = [&](size_t index) { return dictionary + DictionaryEntries + DictionaryEntrySize * index; };
    int32_t tested = -1;
    size_t at = ReadAt<uint16_t>(bntx, entry(0) + EntryClear);
    while (ReadAt<int32_t>(bntx, entry(at)) > tested) {
        tested = ReadAt<int32_t>(bntx, entry(at));
        const size_t byte = size_t(tested) / 8;
        const bool set = byte < name.size() && (uint8_t(name[name.size() - 1 - byte]) >> tested % 8 & 1) != 0;
        at = ReadAt<uint16_t>(bntx, entry(at) + (set ? EntrySet : EntryClear));
    }
    return at != 0 && NameAt(bntx, entry(at) + EntryName) == name;
}

} // namespace

std::map<std::string, Picture> ReadTextures(std::string_view bntx, std::span<const std::string> names) {
    Decoders decoders;
    std::map<std::string, Picture> pictures;
    ReadInto(decoders, bntx, names, pictures);
    return pictures;
}

std::map<std::string, Picture> ReadPictures(GameFile& game, std::span<const std::string> names) {
    Decoders decoders;
    std::map<std::string, Picture> pictures;
    std::vector<std::string> menus;
    for (const std::string& name : names) {
        const std::string icon = std::format("{}{}{}", IconFolder, name, IconSuffix);
        if (game.Files().contains(icon)) {
            ReadInto(decoders, Decompress(game.Read(icon)), std::span(&name, 1), pictures);
        } else {
            menus.push_back(name);
        }
    }
    if (!menus.empty()) {
        ReadInto(decoders, Decompress(game.Read(std::string(LayoutArchive))), menus, pictures);
    }
    return pictures;
}

std::vector<Picture> ReadLevels(std::string_view bntx, std::string_view name) {
    Decoders decoders;
    return Read(decoders, bntx, name, true);
}

std::string RecolorTexture(std::string_view bntx, std::string_view name, const Recolor& recolor) {
    const size_t brti = BrtiOf(bntx, name);
    try {
        const uint32_t word = BlockLinearFormat(bntx, brti);
        if (const auto astc = std::ranges::find(AstcFormats, word, &AstcFormat::word); astc != AstcFormats.end()) {
            return Redraw(bntx, brti, *astc, recolor);
        }
        if (word == Bc7Srgb) {
            return Redraw(bntx, brti, Astc4x4, recolor);
        }
        if (const auto bc = std::ranges::find(BcFormats, word, &BcFormat::word); bc != BcFormats.end()) {
            return Endpoints(bntx, brti, *bc, recolor);
        }
        throw std::runtime_error(
            std::format("its format is {:#06x}, and only ASTC, BC1, BC3 and BC7 sRGB are written", word));
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", name, e.what()));
    }
}

std::string RenameTexture(std::string_view bntx, std::string_view from, std::string_view to) {
    const size_t brti = BrtiOf(bntx, from);
    if (to.size() != from.size()) {
        throw std::runtime_error(std::format("{}: cannot be renamed {}, a name of another length", from, to));
    }
    std::string written(bntx);
    written.replace(ReadAt<uint64_t>(bntx, brti + BrtiName) + 2, to.size(), to);
    if (!DictionaryFinds(written, to)) {
        throw std::runtime_error(std::format("{}: the container's dictionary would not find it as {}", from, to));
    }
    return written;
}
