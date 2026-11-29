#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "layouts.h"

#include <array>
#include <cstdint>
#include <cstdio>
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

static void CheckRefused(const auto& write, const std::string& name, const std::string& what) {
    try {
        write();
        Check(false, what);
    } catch (const std::exception& e) {
        Check(std::string(e.what()).find(name) != std::string::npos, std::format("{} by name: {}", what, e.what()));
    }
}

// Where each copy of the layout starts in the archive, read from the SARC's nodes: each node holds its name's offset in
// 4-byte steps under a flag byte, then its data's start and end from the archive's data offset.
static std::vector<size_t> Copies(std::string_view archive, std::string_view layout) {
    const size_t count = ReadAt<uint16_t>(archive, 0x1A);
    const size_t names = 0x20 + 16 * count + 8;
    std::vector<size_t> copies;
    for (size_t node = 0x20; node < 0x20 + 16 * count; node += 16) {
        if (StringAt(archive, names + (ReadAt<uint32_t>(archive, node + 4) & 0xFFFFFF) * 4) == layout) {
            copies.push_back(ReadAt<uint32_t>(archive, 0x0C) + ReadAt<uint32_t>(archive, node + 8));
        }
    }
    return copies;
}

// Where an entry of a layout's palette lies: in the table that the 64-bit offset at 0x2C0 of the layout points at, with
// its entry count and stride after the offset.
static size_t EntryAt(std::string_view archive, size_t layout, size_t entry) {
    const uint64_t table = ReadAt<uint64_t>(archive, layout + 0x2C0);
    return layout + table + ReadAt<uint32_t>(archive, layout + 0x2CC) * entry;
}

// The low-health hearts' border, seen in the game drawn by entry 5 of this layout.
static void PaletteTest(GameFile& game) {
    const std::string archive = Decompress(game.Read("UI/Layout2Archive/Common.Product.100.Nin_Ounce_NVN2.blarc.zs"),
                                           Dictionary(game, "zs.zsdic"));
    const std::string layout = "PaHeartGaugeChildGauge_00.buil";
    constexpr size_t entry = 5;
    constexpr PaletteEntry green = { 0.1f, 1.0f, 0.1f, 1.0f };

    const std::vector<PaletteEntry> before = ReadPalette(archive, layout);
    Check(before.size() == 6 && before[entry] != green, "the game's palette has six entries, entry 5 not green");
    const std::string written = SetPaletteEntry(archive, layout, entry, green);
    Check(written.size() == archive.size(), "the archive keeps its size");

    const std::vector<size_t> copies = Copies(archive, layout);
    Check(copies.size() == 4, std::format("the archive holds the layout four times: {}", copies.size()));
    std::string asked = archive;
    for (const size_t copy : copies) {
        WriteAt(asked, EntryAt(archive, copy, entry), green);
    }
    Check(written == asked, "the entry is green in every copy, and every other byte is as it was");
    const std::vector<PaletteEntry> after = ReadPalette(written, layout);
    Check(after.size() == before.size() && after[entry] == green, "the palette reads the entry back green");

    CheckRefused([&] { SetPaletteEntry(archive, "PaNothing_00.buil", entry, green); }, "PaNothing_00.buil",
                 "a layout the archive lacks is refused");
    CheckRefused([&] { SetPaletteEntry(archive, layout, before.size(), green); }, layout,
                 "an entry the palette lacks is refused");
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::printf("usage: %s <game file>\n", argv[0]);
        return 2;
    }
    GameFile game(argv[1]);
    PaletteTest(game);
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
