// SetNaviLights refuses copies of the game's effect bundle with a light's bytes changed or one more such light, saying
// what a player can do.
#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "navi_lights.h"
#include "spin_swirl.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <utility>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <game.nup>\n", argv[0]);
        return 2;
    }
    int failures = 0;
    const auto refused = [&](std::string bundle, const std::string& expected) {
        try {
            SetNaviLights(std::move(bundle), { .enemy = std::array{ 1.0f, 1.0f, 1.0f } });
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
        // The color property of the light emitter of Npc_Navi_LockOn_Gimmick_00 (read).
        std::string held(32, '\0');
        WriteAt<uint64_t>(held, 0, 0xD7A7E2F196D1AE04);
        WriteAt<uint32_t>(held, 8, 0x5809);
        WriteAt<uint32_t>(held, 12, 0x0C0D);
        WriteAt(held, 16, 1.0f);
        WriteAt(held, 20, 0.6f);
        WriteAt(held, 24, 0.45f);
        const size_t first = bundle.find(held);
        if (first == std::string::npos) {
            std::printf("failed: the game's bundle holds no light of Navi's at a target\n");
            return 1;
        }

        std::string greener = bundle;
        WriteAt(greener, first + 20, 0.61f);
        refused(greener, "Navi's light at a target is in 2 places of this game file, where Kaepora knows 3. Set At a "
                         "Person or Thing and At an Enemy to Vanilla in Colors, then use the seed again.");

        std::string fourth = bundle;
        fourth.replace(64, held.size(), held);
        refused(fourth, "Navi's light at a target is in 4 places of this game file, where Kaepora knows 3. Set At a "
                        "Person or Thing and At an Enemy to Vanilla in Colors, then use the seed again.");
    } catch (const std::exception& e) {
        std::printf("failed: %s\n", e.what());
        return 1;
    }
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
