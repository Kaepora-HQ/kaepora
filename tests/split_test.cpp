#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "materials.h"
#include "pictures.h"
#include "size_table.h"

#include <algorithm>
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

static bool OnlyChanged(const std::string& was, const std::string& is, size_t from, size_t size) {
    size_t changed = 0;
    for (size_t i = 0; i < was.size() && i < is.size(); ++i) {
        if (was[i] != is[i]) {
            ++changed;
            if (i < from || i >= from + size) {
                return false;
            }
        }
    }
    return changed > 0 && was.size() == is.size();
}

// The texture a BNTX container's dictionary finds by the name: its entries are a Patricia tree, each testing one bit of
// the name counted from its last byte, lowest bit first, and the search stops at the first entry that tests no later
// bit than the one before it, whose name must then be the name.
static std::string Found(std::string_view bntx, std::string_view name) {
    const uint64_t dictionary = ReadAt<uint64_t>(bntx, 0x38);
    const auto entry = [&](size_t index) { return dictionary + 8 + 16 * index; };
    int32_t previous = -1;
    size_t at = ReadAt<uint16_t>(bntx, entry(0) + 4);
    while (ReadAt<int32_t>(bntx, entry(at)) > previous) {
        const int32_t bit = ReadAt<int32_t>(bntx, entry(at));
        const size_t byte = size_t(bit) / 8;
        const bool set = byte < name.size() && (uint8_t(name[name.size() - 1 - byte]) >> (bit % 8) & 1) != 0;
        previous = bit;
        at = ReadAt<uint16_t>(bntx, entry(at) + (set ? 6 : 4));
    }
    const std::string_view found = at == 0 ? std::string_view() : NameAt(bntx, entry(at) + 8);
    return found == name ? std::string(found) : std::string();
}

// The size table's entries: the CRC-32 of a path without ".zs", then the size.
static std::vector<std::pair<uint32_t, uint32_t>> Entries(std::string_view table) {
    std::vector<std::pair<uint32_t, uint32_t>> entries;
    for (uint32_t i = 0; i < ReadAt<uint32_t>(table, 0x0E); ++i) {
        entries.emplace_back(ReadAt<uint32_t>(table, 0x16 + 8 * i), ReadAt<uint32_t>(table, 0x16 + 8 * i + 4));
    }
    return entries;
}

// Mido and the Fairy Ocarina's holder share Link's cloth tile. Seen in the game: with the tile recolored for Link,
// they keep the game's tile under a copy's name, as this split makes it.
static void SplitTest(GameFile& game) {
    const std::string tile = "Angin_Tile_A_Alb";
    const std::string copyName = "Angin_Tile_M_Alb";
    const std::string bntx = Decompress(game.Read(std::format("Tex/{}.bntx.zs", tile)));
    const std::string copy = RenameTexture(bntx, tile, copyName);
    const uint64_t name = ReadAt<uint64_t>(bntx, ReadAt<uint64_t>(bntx, ReadAt<uint64_t>(bntx, 0x28)) + 0x60);
    Check(OnlyChanged(bntx, copy, name + 2, tile.size()), "the copy differs from the tile in its name alone");
    Check(Found(copy, copyName) == copyName, "the copy's dictionary finds it by its new name");
    Check(Found(copy, tile).empty(), "the copy's dictionary does not find the old name");

    for (const std::string user : { "Npc_Kokiri_MC_Mido", "Item_OcarinaHolder_Fairy" }) {
        const std::string model =
            Decompress(game.Read(std::format("Model/{0}.{0}.bfres.zs", user)), Dictionary(game, "zs.zsdic"));
        const std::string written = RenameModelTexture(model, tile, copyName);
        size_t named = 0;
        size_t renamed = 0;
        for (const Material& material : ReadMaterials(model)) {
            named += std::ranges::count(material.textures, tile);
        }
        for (const Material& material : ReadMaterials(written)) {
            renamed += std::ranges::count(material.textures, copyName);
            Check(std::ranges::count(material.textures, tile) == 0, user + "'s " + material.name + " names the tile");
        }
        Check(named > 0 && renamed == named, std::format("{} names the copy {} times for {}", user, renamed, named));
        const size_t at = model.find('\x10' + std::string(1, '\0') + tile + '\0');
        Check(at != std::string::npos && OnlyChanged(model, written, at + 2, tile.size()),
              user + "'s model changes in the tile's name alone");
    }

    std::string table = ReadSizeTable(game);
    const auto before = Entries(table);
    const std::string path = std::format("Tex/{}.bntx.zs", copyName);
    AddSize(table, path, copy.size(), TextureOverhead);
    const auto after = Entries(table);
    const uint32_t key = Crc32(std::format("Tex/{}.bntx", copyName));
    const auto row = std::ranges::find(after, key, &std::pair<uint32_t, uint32_t>::first);
    Check(after.size() == before.size() + 1 && std::ranges::is_sorted(after) && row != after.end() &&
              row->second == AlignUp(copy.size(), 32) + 264,
          "the size table has the copy's row, in order, as large as the game's own rows for textures");

    CheckRefused([&] { RenameTexture(bntx, "Angin_Tile_X_Alb", copyName); }, "Angin_Tile_X_Alb",
                 "a texture the container lacks is refused");
    CheckRefused([&] { RenameTexture(bntx, tile, "Angin_Tile_M_Albedo"); }, tile,
                 "a name of another length is refused");
    // The dictionary tests the second-lowest bit of the last byte, which "b" has and "a" has not.
    CheckRefused([&] { RenameTexture(bntx, tile, "Angin_Tile_A_Ala"); }, tile,
                 "a name the dictionary would not find is refused");
    CheckRefused(
        [&] {
            RenameModelTexture(Decompress(game.Read("Model/Npc_Navi.Npc_Navi.bfres.zs"), Dictionary(game, "zs.zsdic")),
                               tile, copyName);
        },
        tile, "a texture no material names is refused");
    const std::string mido = Decompress(game.Read("Model/Npc_Kokiri_MC_Mido.Npc_Kokiri_MC_Mido.bfres.zs"),
                                        Dictionary(game, "zs.zsdic"));
    CheckRefused([&] { RenameModelTexture(mido, tile, "Angin_Tile_M_Albedo"); }, tile,
                 "a model's texture renamed to a name of another length is refused");
    // The Bombchu's texture is named by the string of its material's own name.
    const std::string bombchu =
        Decompress(game.Read("Model/Item_Bombchu.Item_Bombchu.bfres.zs"), Dictionary(game, "zs.zsdic"));
    CheckRefused([&] { RenameModelTexture(bombchu, "Mt_Item_Bombchu_Mtl", "Mt_Item_Bombchu_Mtx"); },
                 "Mt_Item_Bombchu_Mtl", "a texture whose name's string names something else too is refused");
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::printf("usage: %s <game file>\n", argv[0]);
        return 2;
    }
    GameFile game(argv[1]);
    SplitTest(game);
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
