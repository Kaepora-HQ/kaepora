// Writes colors into a seed's mod with WriteColors, as the window does when the seed is put in use, for the tests.
#include "colors.h"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3 || argc % 2 == 0) {
        std::fprintf(stderr, "usage: %s <game.nup> <mod> [<entry> <rrggbb>]...\n", argv[0]);
        return 2;
    }
    try {
        std::map<std::string, Rgb> colors;
        for (int i = 3; i < argc; i += 2) {
            const unsigned long rgb = std::stoul(argv[i + 1], nullptr, 16);
            colors[argv[i]] = { uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb) };
        }
        WriteColors(argv[1], colors, argv[2]);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
