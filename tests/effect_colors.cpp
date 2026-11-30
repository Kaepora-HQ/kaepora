// Writes the game's effect link file with SetEffectColors and the size table with its row raised, for the tests.
#include "compression.h"
#include "effect_link.h"
#include "game_file.h"
#include "size_table.h"

#include <cstdio>
#include <exception>
#include <fstream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 4 || (argc - 4) % 5 != 0) {
        std::fprintf(stderr,
                     "usage: %s <game.nup> <effect link out> <size table out> [<user> <effect set> <red> <green> "
                     "<blue>]...\n",
                     argv[0]);
        return 2;
    }
    try {
        GameFile game(argv[1]);
        std::vector<EffectColor> colors;
        for (int i = 4; i < argc; i += 5) {
            colors.push_back({ .user = argv[i],
                               .effectSet = argv[i + 1],
                               .red = std::stof(argv[i + 2]),
                               .green = std::stof(argv[i + 3]),
                               .blue = std::stof(argv[i + 4]) });
        }
        const std::string link =
            SetEffectColors(Decompress(game.Read(std::string(EffectLinkPath)), Dictionary(game, "zs.zsdic")), colors);
        std::string table = ReadSizeTable(game);
        RaiseSize(table, EffectLinkPath, link.size(), EffectLinkOverhead);
        std::ofstream(argv[2], std::ios::binary) << link;
        std::ofstream(argv[3], std::ios::binary) << table;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
