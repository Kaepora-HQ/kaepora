#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "materials.h"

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

static const Material* Find(const std::vector<Material>& materials, const std::string& name) {
    for (const Material& material : materials) {
        if (material.name == name) {
            return &material;
        }
    }
    return nullptr;
}

// Navi's body takes its color from this parameter of its material Mt_Body, seen in the game.
constexpr uint64_t NaviBodyColor = 0xe647277d46e8c1d8;
constexpr std::array<float, 4> Red = { 1.0f, 0.02f, 0.02f, 1.0f };
// Where a reader written apart from the patcher's finds Mt_Body's value of it, and the game's value there.
constexpr size_t BodyColorAt = 0x2B48;
constexpr std::array<uint32_t, 4> GameBodyColor = { 0x3F3B329C, 0x3F2D6F44, 0x3F186B48, 0x3F800000 };

static void ParameterTest(GameFile& game) {
    const std::string model = Decompress(game.Read("Model/Npc_Navi.Npc_Navi.bfres.zs"), Dictionary(game, "zs.zsdic"));
    const std::vector<Material> before = ReadMaterials(model);
    const Material* body = Find(before, "Mt_Body");
    Check(body != nullptr && body->parameters.contains(NaviBodyColor) && body->parameters.at(NaviBodyColor) != Red,
          "the game's Mt_Body has the parameter, not yet red");

    Check(ReadAt<std::array<uint32_t, 4>>(model, BodyColorAt) == GameBodyColor,
          "the game's value of the parameter lies where the reader apart finds it");

    const std::string written = SetMaterialParameter(model, "Mt_Body", NaviBodyColor, Red);
    Check(written.size() == model.size() && ReadAt<std::array<float, 4>>(written, BodyColorAt) == Red &&
              written.substr(0, BodyColorAt) == model.substr(0, BodyColorAt) &&
              written.substr(BodyColorAt + 16) == model.substr(BodyColorAt + 16),
          "the model keeps its size, and only the four floats at 0x2B48 change, to red");

    const std::vector<Material> after = ReadMaterials(written);
    Check(after.size() == before.size(), "the model has its materials");
    for (size_t i = 0; i < after.size() && i < before.size(); ++i) {
        const Material& was = before[i];
        const Material& is = after[i];
        Check(is.name == was.name && is.textures == was.textures, was.name + " keeps its name and textures");
        for (const auto& [hash, value] : was.parameters) {
            const bool asked = is.name == "Mt_Body" && hash == NaviBodyColor;
            const auto read = is.parameters.find(hash);
            Check(read != is.parameters.end() && read->second == (asked ? Red : value),
                  std::format("{} parameter {:016x} reads {}", was.name, hash, asked ? "red" : "as before"));
        }
    }

    CheckRefused([&] { SetMaterialParameter(model, "Mt_Nothing", NaviBodyColor, Red); }, "Mt_Nothing",
                 "a material the model lacks is refused");
    CheckRefused([&] { SetMaterialParameter(model, "Mt_Body", 0x1234, Red); }, "Mt_Body",
                 "a parameter the material lacks is refused");
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::printf("usage: %s <game file>\n", argv[0]);
        return 2;
    }
    GameFile game(argv[1]);
    ParameterTest(game);
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
