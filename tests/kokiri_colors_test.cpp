#include "bytes.h"
#include "colors.h"
#include "compression.h"
#include "game_file.h"
#include "materials.h"
#include "pictures.h"
#include "size_table.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

static int failures = 0;

static void Check(bool ok, const std::string& what) {
    if (!ok) {
        std::printf("failed: %s\n", what.c_str());
        ++failures;
    }
}

static const std::string LinksCloth = "Angin_Tile_A_Alb";
static const std::string MidosCopy = "Angin_Tile_M_Alb";
static const std::string MidosCloth = "Mt_Cloth_Npc_Kokiri_MC_Mido_Alb";
static const std::string MidosModel = "Model/Npc_Kokiri_MC_Mido.Npc_Kokiri_MC_Mido.bfres.zs";

static constexpr Rgb KokiriBlue{ 0x3a, 0x5f, 0xcd };
static constexpr Rgb LinksRed{ 0xc8, 0x40, 0x2a };

static std::string TexturePath(std::string_view texture) {
    return std::format("Tex/{}.bntx.zs", texture);
}

static const ColorEntry& Entry(std::string_view id) {
    return *std::ranges::find(ColorEntries(), id, &ColorEntry::id);
}

static const ColorPart* PartOf(const ColorEntry& entry, std::string_view texture) {
    const auto part = std::ranges::find(entry.parts, texture, &ColorPart::texture);
    return part == entry.parts.end() ? nullptr : &*part;
}

static double Hue(Rgb color) {
    const double red = color.red, green = color.green, blue = color.blue;
    const double most = std::max({ red, green, blue });
    const double range = most - std::min({ red, green, blue });
    if (range == 0) {
        return 0;
    }
    const double sixth = most == red     ? std::fmod((green - blue) / range + 6, 6)
                         : most == green ? (blue - red) / range + 2
                                         : (red - green) / range + 4;
    return sixth * 60;
}

static bool Contains(const std::vector<std::string>& names, std::string_view name) {
    return std::ranges::find(names, name) != names.end();
}

static bool NearHue(Rgb color, Rgb expected, double within = 10) {
    const double apart = std::abs(Hue(color) - Hue(expected));
    return std::min(apart, 360 - apart) <= within;
}

static bool ShowsHue(Rgb color) {
    return std::max({ color.red, color.green, color.blue }) >= 255 / 10;
}

static std::string Hex(Rgb color) {
    return std::format("#{:02x}{:02x}{:02x}", color.red, color.green, color.blue);
}

static int Apart(Rgb one, Rgb other) {
    return std::max(
        { std::abs(one.red - other.red), std::abs(one.green - other.green), std::abs(one.blue - other.blue) });
}

static Rgb TexelAt(const Picture& picture, size_t at) {
    return { uint8_t(picture.rgba[at]), uint8_t(picture.rgba[at + 1]), uint8_t(picture.rgba[at + 2]) };
}

class Mod {
  public:
    Mod(GameFile& game, const std::string& nup, const std::map<std::string, Rgb>& colors)
        : game_(game), folder_(std::filesystem::temp_directory_path() /
                               std::format("kaepora-kokiri-colors-{}", std::random_device()())) {
        std::filesystem::create_directories(folder_ / "romfs");
        WriteColors(nup, colors, folder_);
    }
    ~Mod() {
        std::filesystem::remove_all(folder_);
    }

    bool Holds(std::string_view path) const {
        return std::filesystem::exists(folder_ / "romfs" / path);
    }

    std::string Read(std::string_view path, std::string_view dictionary = {}) const {
        std::ifstream file(folder_ / "romfs" / path, std::ios::binary);
        return Decompress(std::string{ std::istreambuf_iterator<char>(file), {} }, dictionary);
    }

    std::vector<std::string> TexturesOf(std::string_view model) const {
        std::vector<std::string> named;
        for (const Material& material : ReadMaterials(Read(model, Dictionary(game_, "zs.zsdic")))) {
            named.insert(named.end(), material.textures.begin(), material.textures.end());
        }
        return named;
    }

  private:
    GameFile& game_;
    std::filesystem::path folder_;
};

struct Written {
    Picture game;
    Picture mod;
};

static Written Read(GameFile& game, const Mod& mod, const std::string& from, const std::string& texture) {
    return { ReadLevels(Decompress(game.Read(TexturePath(from))), from).front(),
             ReadLevels(mod.Read(TexturePath(texture)), texture).front() };
}

enum class Texels { InBand, OutsideBand };

static Rgb MeanOf(const Written& written, const Band& band, Texels texels) {
    Picture shown = written.mod;
    for (size_t texel = 0; texel < shown.rgba.size(); texel += 4) {
        const bool inBand = InBand(band, TexelAt(written.game, texel));
        shown.rgba[texel + 3] = inBand == (texels == Texels::InBand) ? written.game.rgba[texel + 3] : char(0);
    }
    return MeanColor(shown, { .hue = { 0, 360 }, .saturation = { 0, 1 }, .value = { 0, 1 } });
}

// The texture's band holds the color, and the encoder writes whole blocks, so a texel outside the band moves by the
// encoder's loss, and by more only in a block that holds texels of the band: its texels keep their mean within 2 in a
// channel, and no more than 1 in 200 move by more than 16.
static void CheckColored(GameFile& game, const Mod& mod, const std::string& from, const ColorPart& part, Rgb color) {
    const Written written = Read(game, mod, from, part.texture);
    const Rgb inside = MeanOf(written, part.band, Texels::InBand);
    Check(NearHue(inside, color),
          std::format("{} holds {} in its band, not {}", part.texture, Hex(color), Hex(inside)));
    size_t outside = 0;
    size_t moved = 0;
    for (size_t texel = 0; texel < written.game.rgba.size(); texel += 4) {
        if (written.game.rgba[texel + 3] != 0 && !InBand(part.band, TexelAt(written.game, texel))) {
            ++outside;
            moved += Apart(TexelAt(written.game, texel), TexelAt(written.mod, texel)) > 16;
        }
    }
    if (outside == 0) {
        return;
    }
    const Rgb was = MeanOf({ written.game, written.game }, part.band, Texels::OutsideBand);
    const Rgb is = MeanOf(written, part.band, Texels::OutsideBand);
    Check(Apart(was, is) <= 2, std::format("{} keeps {} outside its band, not {}", part.texture, Hex(was), Hex(is)));
    Check(moved * 200 <= outside,
          std::format("{}: {} of {} texels outside its band move by more than 16", part.texture, moved, outside));
}

static void CheckMidoDrawsHisCopy(const Mod& mod) {
    const std::vector<std::string> named =
        mod.Holds(MidosModel) ? mod.TexturesOf(MidosModel) : std::vector<std::string>{};
    Check(Contains(named, MidosCopy) && !Contains(named, LinksCloth),
          "Mido's model names his copy of Link's cloth, and not Link's cloth");
    if (!mod.Holds(SizeTablePath) || !mod.Holds(TexturePath(MidosCopy))) {
        Check(false, "the mod holds Mido's copy and the size table");
        return;
    }
    const std::string table = mod.Read(SizeTablePath);
    const uint32_t key = Crc32(std::format("Tex/{}.bntx", MidosCopy));
    const size_t size = mod.Read(TexturePath(MidosCopy)).size();
    bool row = false;
    for (uint32_t entry = 0; entry < ReadAt<uint32_t>(table, 0x0E); ++entry) {
        row |= ReadAt<uint32_t>(table, 0x16 + 8 * entry) == key &&
               ReadAt<uint32_t>(table, 0x16 + 8 * entry + 4) == AlignUp(size, 32) + TextureOverhead;
    }
    Check(row, "the size table has the row of Mido's copy");
}

// What reads as green on Mido to a player, as seen in the game: the texels of his cloth from 40 to 165 degrees, his
// undershirt at 40 to 52 and the insides of his boots at 52 to 64 among them.
static void CheckNoGreenLeft(GameFile& game, const Mod& mod, Rgb color) {
    const Band green{ .hue = { 40, 165 }, .saturation = { 0.05f, 1 }, .value = { 0, 1 } };
    const Written written = Read(game, mod, MidosCloth, MidosCloth);
    size_t greens = 0;
    size_t left = 0;
    for (size_t texel = 0; texel < written.game.rgba.size(); texel += 4) {
        const Rgb is = TexelAt(written.mod, texel);
        if (written.game.rgba[texel + 3] != 0 && InBand(green, TexelAt(written.game, texel)) && ShowsHue(is)) {
            ++greens;
            left += !NearHue(is, color, 30);
        }
    }
    Check(left * 200 <= greens,
          std::format("{} of {} texels of Mido's cloth that read as green keep a hue apart from {}", left, greens,
                      Hex(color)));
}

static void CheckMidoWears(GameFile& game, const Mod& mod, Rgb color) {
    const ColorEntry& kokiri = Entry("NPC.Kokiri");
    for (const std::string& texture : { MidosCopy, MidosCloth }) {
        const ColorPart* part = PartOf(kokiri, texture);
        Check(part != nullptr && mod.Holds(TexturePath(texture)), "the Kokiri's color reaches " + texture);
        if (part != nullptr && mod.Holds(TexturePath(texture))) {
            CheckColored(game, mod, texture == MidosCopy ? LinksCloth : texture, *part, color);
        }
    }
    CheckNoGreenLeft(game, mod, color);
    CheckMidoDrawsHisCopy(mod);
}

static void KokiriAlone(GameFile& game, const std::string& nup) {
    const Mod mod(game, nup, { { "NPC.Kokiri", KokiriBlue } });
    CheckMidoWears(game, mod, KokiriBlue);
    for (const ColorPart& part : Entry("Link.KokiriTunic").parts) {
        Check(!mod.Holds(TexturePath(part.texture)), part.texture + ", Link's, keeps the game's colors");
    }
}

static void LinkAlone(GameFile& game, const std::string& nup) {
    const Mod mod(game, nup, { { "Link.KokiriTunic", LinksRed } });
    CheckColored(game, mod, LinksCloth, *PartOf(Entry("Link.KokiriTunic"), LinksCloth), LinksRed);
    Check(!mod.Holds(TexturePath(MidosCloth)), "Mido's cloth keeps the game's colors");
    Check(mod.Holds(TexturePath(MidosCopy)) &&
              mod.Read(TexturePath(MidosCopy)) ==
                  RenameTexture(Decompress(game.Read(TexturePath(LinksCloth))), LinksCloth, MidosCopy),
          "Mido's copy is the game's cloth under the copy's name");
    CheckMidoDrawsHisCopy(mod);
}

static void Both(GameFile& game, const std::string& nup) {
    const Mod mod(game, nup, { { "NPC.Kokiri", KokiriBlue }, { "Link.KokiriTunic", LinksRed } });
    CheckColored(game, mod, LinksCloth, *PartOf(Entry("Link.KokiriTunic"), LinksCloth), LinksRed);
    CheckMidoWears(game, mod, KokiriBlue);
}

static void TheKokiriRowAgainstTheGame(GameFile& game) {
    const ColorEntry& kokiri = Entry("NPC.Kokiri");
    const std::string dictionary = Dictionary(game, "zs.zsdic");
    std::map<std::string, const ColorPart*> copies;
    for (const ColorEntry& entry : ColorEntries()) {
        for (const ColorPart& part : entry.parts) {
            if (!part.copy.empty()) {
                copies[part.copy] = &part;
            }
        }
    }
    for (const std::string model :
         { "Npc_Kokiri_MC_001", "Npc_Kokiri_MC_002", "Npc_Kokiri_MC_003", "Npc_Kokiri_MC_004", "Npc_Kokiri_WC_001",
           "Npc_Kokiri_WC_002", "Npc_Kokiri_WC_Fado", "Npc_Kokiri_MC_Mido" }) {
        for (const Material& material :
             ReadMaterials(Decompress(game.Read(std::format("Model/{0}.{0}.bfres.zs", model)), dictionary))) {
            if (!material.name.starts_with("Mt_Cloth") && material.name != "Mt_Buckle" && material.name != "Mt_Angin") {
                continue;
            }
            const std::string& albedo = material.textures.front();
            const bool colored =
                PartOf(kokiri, albedo) != nullptr || std::ranges::any_of(copies, [&](const auto& copy) {
                    return copy.second->texture == albedo && Contains(copy.second->keptBy, model) &&
                           PartOf(kokiri, copy.first) != nullptr;
                });
            Check(colored,
                  std::format("{}'s {} draws {}, which the Kokiri's color reaches", model, material.name, albedo));
        }
    }
    for (const ColorEntry& entry : ColorEntries()) {
        for (const ColorPart& part : entry.parts) {
            const std::string texture = GameTexture(part.texture);
            Check(game.Files().contains(TexturePath(texture)), std::format("{}: the game has {}", entry.id, texture));
            for (const std::string& model : part.keptBy) {
                Check(game.Files().contains(std::format("Model/{0}.{0}.bfres.zs", model)),
                      std::format("{}: the game has {}", entry.id, model));
            }
        }
    }
}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::printf("usage: %s kokiri-alone|link-alone|both|the-list <game file>\n", argv[0]);
        return 2;
    }
    const std::string test = argv[1];
    GameFile game(argv[2]);
    if (test == "kokiri-alone") {
        KokiriAlone(game, argv[2]);
    } else if (test == "link-alone") {
        LinkAlone(game, argv[2]);
    } else if (test == "both") {
        Both(game, argv[2]);
    } else if (test == "the-list") {
        TheKokiriRowAgainstTheGame(game);
    } else {
        return 2;
    }
    std::printf("%s\n", failures == 0 ? "all passed" : "some failed");
    return failures == 0 ? 0 : 1;
}
