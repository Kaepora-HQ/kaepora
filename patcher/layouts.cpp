#include "layouts.h"

#include "bytes.h"
#include "sarc.h"

#include <format>
#include <stdexcept>

namespace {

constexpr std::string_view LayoutMagic = "BFFH";
// A layout's palette: the 64-bit offset of its table from the layout's start, then the entry count and the stride.
constexpr size_t PaletteTable = 0x2C0;
constexpr size_t PaletteCount = 0x2C8;
constexpr size_t PaletteStride = 0x2CC;

struct Palette {
    size_t table;
    uint32_t count;
    uint32_t stride;
};

std::vector<Palette> Palettes(std::string_view archive, std::string_view layout) {
    std::vector<Palette> palettes;
    for (const auto [start, end] : sarc::FileRanges(archive, layout)) {
        const std::string_view file = archive.substr(start, end - start);
        if (!file.starts_with(LayoutMagic)) {
            throw std::runtime_error(std::format("{}: not a layout", layout));
        }
        palettes.push_back({ .table = start + ReadAt<uint64_t>(file, PaletteTable),
                             .count = ReadAt<uint32_t>(file, PaletteCount),
                             .stride = ReadAt<uint32_t>(file, PaletteStride) });
    }
    if (palettes.empty()) {
        throw std::runtime_error(std::format("{}: the archive has no layout of this name", layout));
    }
    return palettes;
}

} // namespace

std::vector<PaletteEntry> ReadPalette(std::string_view archive, std::string_view layout) {
    const Palette palette = Palettes(archive, layout).front();
    std::vector<PaletteEntry> entries;
    for (uint32_t entry = 0; entry < palette.count; ++entry) {
        entries.push_back(ReadAt<PaletteEntry>(archive, palette.table + palette.stride * entry));
    }
    return entries;
}

std::string SetPaletteEntry(std::string_view archive, std::string_view layout, size_t entry,
                            const PaletteEntry& value) {
    std::string written(archive);
    for (const Palette& palette : Palettes(archive, layout)) {
        if (entry >= palette.count) {
            throw std::runtime_error(
                std::format("{}: the palette has {} entries, and no entry {}", layout, palette.count, entry));
        }
        WriteAt(written, palette.table + palette.stride * entry, value);
    }
    return written;
}
