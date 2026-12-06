// SetSwirlColors refuses copies of the game's effect bundle with a few bytes changed, saying what a player can do.
#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "spin_swirl.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <string_view>
#include <utility>

constexpr std::string_view Remedy =
    " Set Spin Attack and Improved Spin to Vanilla in Colors, then use the seed again.";

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <game.nup>\n", argv[0]);
        return 2;
    }
    int failures = 0;
    const auto refused = [&](std::string bundle, const std::string& expected) {
        try {
            SetSwirlColors(std::move(bundle), { .improvedSpin = std::array{ 1.0, 1.0, 1.0 } });
            std::printf("failed: no refusal, where expected: %s\n", expected.c_str());
            ++failures;
        } catch (const std::exception& e) {
            if (e.what() != expected) {
                std::printf("failed: %s\nexpected: %s\n", e.what(), expected.c_str());
                ++failures;
            }
        }
    };
    try {
        GameFile game(argv[1]);
        const std::string bundle = Decompress(game.Read(std::string(EffectBundlePath)), Dictionary(game, "zs.zsdic"));
        // The immediate of the first pass's move of 1.0392, which starts the gradient in each of the four passes, and
        // the green key at 0 that the pass adds 0x60 bytes later (read with nvdisasm in program 551).
        const size_t anchor = bundle.find("\x03\x05\x85\x3f");
        const size_t green = anchor + 0x60;
        if (ReadAt<uint32_t>(bundle, green) != 0x40A00000) {
            std::printf("failed: the game's bundle has no green key of 5 at %#zx\n", green);
            return 1;
        }

        std::string noAnchor = bundle;
        WriteAt<uint32_t>(noAnchor, anchor, 0x3F850504);
        refused(noAnchor,
                std::string("the spin attack's swirl is in 3 places of this game file, where Kaepora knows 4.") +
                    std::string(Remedy));

        std::string noGreenKey = bundle;
        WriteAt<uint32_t>(noGreenKey, green, 0x40A00001);
        refused(noGreenKey,
                std::string("the spin attack's swirl in this game file is not the one Kaepora knows.") +
                    std::string(Remedy));
    } catch (const std::exception& e) {
        std::printf("failed: %s\n", e.what());
        return 1;
    }
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
