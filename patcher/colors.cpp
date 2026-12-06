#include "colors.h"

#include "bytes.h"
#include "compression.h"
#include "game_file.h"
#include "materials.h"
#include "mod.h"
#include "parallel.h"
#include "size_table.h"
#include "table.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <tuple>

static constexpr char colorTable[] = {
#embed "../remake/colors.tsv"
};
static constexpr char effectTable[] = {
#embed "../remake/effect_colors.tsv"
};

// Digits with a point and more digits after it, or none. The point is read by hand, as std::stof reads the decimal mark
// of the system's language.
static float Decimal(const std::string& where, std::string_view text) {
    const size_t point = text.find('.');
    if (point == std::string_view::npos) {
        return float(WholeNumber(where, text));
    }
    const std::string_view fraction = text.substr(point + 1);
    return float(WholeNumber(where, text.substr(0, point))) +
           float(WholeNumber(where, fraction)) / std::pow(10.f, float(fraction.size()));
}

// "from-to", each from 0 to most.
static Range ParseRange(const std::string& where, std::string_view text, float most, bool whole) {
    const size_t dash = text.find('-');
    if (dash == std::string_view::npos) {
        throw std::runtime_error(std::format("{}\"{}\" is not a range from-to", where, text));
    }
    const auto number = [&](std::string_view part) {
        const float value = whole ? float(WholeNumber(where, part)) : Decimal(where, part);
        if (value > most) {
            throw std::runtime_error(std::format("{}{} is past {}", where, part, most));
        }
        return value;
    };
    return { number(text.substr(0, dash)), number(text.substr(dash + 1)) };
}

static std::vector<ColorEntry> ReadEntries() {
    std::vector<ColorEntry> entries;
    size_t line = 1;
    for (const auto& fields :
         ReadTable("remake/colors.tsv", { colorTable, sizeof colorTable },
                   "group\tentry\tname\tadvanced\ttexture\thue\tsaturation\tvalue\tcopy\tkept_by")) {
        const std::string where = std::format("remake/colors.tsv line {}: ", ++line);
        const auto& [group, entry, name, advanced, texture, hue, saturation, value, copy, keptBy] =
            std::tie(fields[0], fields[1], fields[2], fields[3], fields[4], fields[5], fields[6], fields[7], fields[8],
                     fields[9]);
        if (!entry.empty()) {
            if (group.empty() || name.empty() || (advanced != "true" && advanced != "false")) {
                throw std::runtime_error(where + "an entry's first row gives its group, its name, and advanced as "
                                                 "true or false");
            }
            if (std::ranges::find(entries, entry, &ColorEntry::id) != entries.end()) {
                throw std::runtime_error(std::format("{}{} has rows apart from its first", where, entry));
            }
            entries.push_back({ .group = std::string(group),
                                .id = std::string(entry),
                                .name = std::string(name),
                                .advanced = advanced == "true" });
            if (texture.empty()) {
                if (!hue.empty() || !saturation.empty() || !value.empty() || !copy.empty() || !keptBy.empty()) {
                    throw std::runtime_error(where + "an entry with no texture names no band, copy or models");
                }
                continue;
            }
        } else if (entries.empty() || !group.empty() || !name.empty() || !advanced.empty()) {
            throw std::runtime_error(where + "a row with no entry adds a part to the entry above, and gives nothing "
                                             "else of it");
        }
        if (copy.size() != texture.size() && !copy.empty()) {
            throw std::runtime_error(std::format("{}the copy {} is not as long as {}", where, copy, texture));
        }
        if (copy.empty() != keptBy.empty()) {
            throw std::runtime_error(where + "a copy is named with the models that keep it");
        }
        ColorPart& part = entries.back().parts.emplace_back();
        part.texture = std::string(texture);
        part.band = { ParseRange(where, hue, 360, true), ParseRange(where, saturation, 1, false),
                      ParseRange(where, value, 1, false) };
        part.copy = std::string(copy);
        if (!keptBy.empty()) {
            for (const auto model : std::views::split(keptBy, ' ')) {
                part.keptBy.emplace_back(model.begin(), model.end());
            }
        }
    }
    line = 1;
    for (const auto& fields : ReadTable("remake/effect_colors.tsv", { effectTable, sizeof effectTable },
                                        "entry\tuser\teffect_set\tred\tgreen\tblue")) {
        const std::string where = std::format("remake/effect_colors.tsv line {}: ", ++line);
        const auto entry = std::ranges::find(entries, fields[0], &ColorEntry::id);
        if (entry == entries.end()) {
            throw std::runtime_error(std::format("{}remake/colors.tsv has no entry {}", where, fields[0]));
        }
        const std::array own = { Decimal(where, fields[3]), Decimal(where, fields[4]), Decimal(where, fields[5]) };
        if (std::ranges::min(own) <= 0 || std::ranges::max(own) != 1) {
            throw std::runtime_error(where + "an effect's own color has every channel above 0 and its brightest at 1");
        }
        entry->effects.push_back({ .user = std::string(fields[1]), .effectSet = std::string(fields[2]), .own = own });
    }
    for (const ColorEntry& entry : entries) {
        if (entry.parts.empty() == entry.effects.empty()) {
            throw std::runtime_error(
                std::format("{}: an entry holds its color in textures or in effects, one of the two", entry.id));
        }
    }
    return entries;
}

const std::vector<ColorEntry>& ColorEntries() {
    static const std::vector<ColorEntry> entries = ReadEntries();
    return entries;
}

Rgb RandomColor(std::string_view seed, const ColorEntry& entry) {
    const uint32_t bits = Murmur3(std::format("{}/{}", seed, entry.id));
    const Rgb color{ .red = uint8_t(bits), .green = uint8_t(bits >> 8), .blue = uint8_t(bits >> 16) };
    if (entry.effects.empty()) {
        return color;
    }
    const int most = std::max({ color.red, color.green, color.blue });
    if (most == 0) {
        return { 255, 255, 255 };
    }
    const auto full = [&](uint8_t channel) { return uint8_t((channel * 255 + most / 2) / most); };
    return { full(color.red), full(color.green), full(color.blue) };
}

namespace {

using Linear = std::array<double, 3>;

double LinearChannel(uint8_t channel) {
    const double value = channel / 255.0;
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

uint8_t SrgbChannel(double linear) {
    linear = std::clamp(linear, 0.0, 1.0);
    return uint8_t(
        std::lround(255 * (linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1 / 2.4) - 0.055)));
}

Linear ToLinear(Rgb color) {
    return { LinearChannel(color.red), LinearChannel(color.green), LinearChannel(color.blue) };
}

double Luma(const Linear& color) {
    return 0.2126 * color[0] + 0.7152 * color[1] + 0.0722 * color[2];
}

} // namespace

bool InBand(const Band& band, Rgb texel) {
    const double red = texel.red / 255.0;
    const double green = texel.green / 255.0;
    const double blue = texel.blue / 255.0;
    const double most = std::max({ red, green, blue });
    const double range = most - std::min({ red, green, blue });
    double hue = 0;
    if (range > 0) {
        hue = most == red ? std::fmod((green - blue) / range + 6, 6) : most == green ? (blue - red) / range + 2
                                                                                     : (red - green) / range + 4;
    }
    hue *= 60;
    const double saturation = most > 0 ? range / most : 0;
    const bool inHue = band.hue.from <= band.hue.to ? hue >= band.hue.from && hue <= band.hue.to
                                                    : hue >= band.hue.from || hue <= band.hue.to;
    return inHue && saturation >= band.saturation.from && saturation <= band.saturation.to &&
           most >= band.value.from && most <= band.value.to;
}

namespace {

Linear MeanLinear(const Picture& picture, const Band& band) {
    Linear sum{};
    double shown = 0;
    for (size_t texel = 0; texel < picture.rgba.size(); texel += 4) {
        const Rgb color{ uint8_t(picture.rgba[texel]), uint8_t(picture.rgba[texel + 1]),
                         uint8_t(picture.rgba[texel + 2]) };
        const double alpha = uint8_t(picture.rgba[texel + 3]) / 255.0;
        if (alpha > 0 && InBand(band, color)) {
            const Linear linear = ToLinear(color);
            for (size_t channel = 0; channel < 3; ++channel) {
                sum[channel] += linear[channel] * alpha;
            }
            shown += alpha;
        }
    }
    if (shown == 0) {
        throw std::runtime_error("no texel in the band shows");
    }
    return { sum[0] / shown, sum[1] / shown, sum[2] / shown };
}

// A band's texels take the color, each at its own brightness against the mean brightness of the entry's first band.
struct Tint {
    Band band;
    Linear color;
    double mean;
};

// What the step returns, or its error with the path of the file it wrote put first: the writers name a texture or a
// model, and not every refusal of theirs comes after the name is found.
template <typename Step>
auto Named(const std::string& path, const Step& step) {
    try {
        return step();
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", path, e.what()));
    }
}

std::string ReadWhole(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error(std::format("{}: cannot read", path.string()));
    }
    return { std::istreambuf_iterator<char>(file), {} };
}

std::string TexturePath(std::string_view texture) {
    return std::format("Tex/{}.bntx.zs", texture);
}

std::string ModelPath(std::string_view model) {
    return std::format("Model/{0}.{0}.bfres.zs", model);
}

// The files of the seed's mod, other than this one, that hold a model of this file's name: the copies the patcher made
// of it, each in a project of its own under the model's own name, `Model/<project>.<model>.bfres.zs`. No model the
// colors change shares its name with a model of another of the game's projects (read).
std::vector<std::string> SeedCopies(const std::filesystem::path& romfs, std::string_view model) {
    const std::string_view name = model.substr(model.find('.'));
    std::vector<std::string> copies;
    if (!std::filesystem::exists(romfs / "Model")) {
        return copies;
    }
    for (const auto& file : std::filesystem::directory_iterator(romfs / "Model")) {
        const std::string path = "Model/" + file.path().filename().string();
        if (path != model && path.substr(path.find('.')) == name) {
            copies.push_back(path);
        }
    }
    return copies;
}

Rgb Tinted(const std::vector<Tint>& tints, Rgb texel) {
    for (const Tint& tint : tints) {
        if (InBand(tint.band, texel)) {
            const double scale = Luma(ToLinear(texel)) / tint.mean;
            return { SrgbChannel(tint.color[0] * scale), SrgbChannel(tint.color[1] * scale),
                     SrgbChannel(tint.color[2] * scale) };
        }
    }
    return texel;
}

} // namespace

Rgb MeanColor(const Picture& picture, const Band& band) {
    const Linear mean = MeanLinear(picture, band);
    return { SrgbChannel(mean[0]), SrgbChannel(mean[1]), SrgbChannel(mean[2]) };
}

std::map<std::string, Rgb> GameColors(const std::filesystem::path& nup) {
    GameFile game(nup);
    std::map<std::string, Rgb> colors;
    for (const ColorEntry& entry : ColorEntries()) {
        if (!entry.effects.empty()) {
            const auto [red, green, blue] = entry.effects.front().own;
            colors.emplace(entry.id, Rgb{ SrgbChannel(red), SrgbChannel(green), SrgbChannel(blue) });
            continue;
        }
        const ColorPart& first = entry.parts.front();
        const std::string path = TexturePath(first.texture);
        const std::string names[] = { first.texture };
        const std::string bntx = Decompress(game.Read(path));
        colors.emplace(entry.id,
                       Named(path, [&] { return MeanColor(ReadTextures(bntx, names).at(first.texture), first.band); }));
    }
    return colors;
}

std::vector<EffectColor> EffectColors(const std::map<std::string, Rgb>& colors) {
    // A tint is written in steps of this size, far below what shows, so that the last bit of each system's pow cannot
    // change the value written.
    constexpr double TintStep = 1.0 / 4096;
    std::vector<EffectColor> tints;
    for (const ColorEntry& entry : ColorEntries()) {
        const auto color = colors.find(entry.id);
        if (color == colors.end()) {
            continue;
        }
        const Linear chosen = ToLinear(color->second);
        for (const EffectPart& part : entry.effects) {
            std::array<float, 3> tint{};
            for (size_t channel = 0; channel < tint.size(); ++channel) {
                tint[channel] = float(std::round(chosen[channel] / part.own[channel] / TintStep) * TintStep);
            }
            tints.push_back(
                { .user = part.user, .effectSet = part.effectSet, .red = tint[0], .green = tint[1], .blue = tint[2] });
        }
    }
    return tints;
}

void WriteColors(const std::filesystem::path& nup, const std::map<std::string, Rgb>& colors,
                 const std::filesystem::path& mod) {
    if (colors.empty()) {
        return;
    }
    GameFile game(nup);
    // Each texture's tints, in the list's order, and the parts whose texture other models keep.
    std::map<std::string, std::vector<Tint>> tints;
    std::vector<const ColorPart*> kept;
    for (const ColorEntry& entry : ColorEntries()) {
        const auto color = colors.find(entry.id);
        if (color == colors.end() || entry.parts.empty()) {
            continue;
        }
        const ColorPart& first = entry.parts.front();
        const std::string path = TexturePath(first.texture);
        const std::string names[] = { first.texture };
        const std::string bntx = Decompress(game.Read(path));
        const double mean =
            Named(path, [&] { return Luma(MeanLinear(ReadTextures(bntx, names).at(first.texture), first.band)); });
        for (const ColorPart& part : entry.parts) {
            tints[part.texture].push_back({ part.band, ToLinear(color->second), mean });
            if (!part.copy.empty()) {
                kept.push_back(&part);
            }
        }
    }
    std::vector<std::string> paths;
    for (const std::string& texture : std::views::keys(tints)) {
        paths.push_back(TexturePath(texture));
    }
    for (const ColorPart* part : kept) {
        paths.push_back(TexturePath(part->copy));
        for (const std::string& model : part->keptBy) {
            paths.push_back(ModelPath(model));
        }
    }
    const std::vector<EffectColor> effects = EffectColors(colors);
    if (!effects.empty()) {
        paths.emplace_back(EffectLinkPath);
    }
    const std::filesystem::path romfs = mod / "romfs";
    for (const std::string& path : paths) {
        if (std::filesystem::exists(romfs / path)) {
            throw std::runtime_error(std::format("{}: the seed's mod holds this file already", path));
        }
    }

    // The encoder takes one thread a texture, so the textures are recolored side by side, from their files read here
    // first: the game file reads on one thread.
    std::vector<const std::pair<const std::string, std::vector<Tint>>*> queue;
    std::vector<std::string> stored;
    for (const auto& texture : tints) {
        queue.push_back(&texture);
        stored.push_back(game.Read(TexturePath(texture.first)));
    }
    std::vector<std::string> recolored(queue.size());
    ForEachInParallel(queue.size(), [&](size_t i) {
        const auto& [texture, list] = *queue[i];
        recolored[i] = Named(TexturePath(texture), [&] {
            return RecolorTexture(Decompress(stored[i]), texture, [&](Rgb texel) { return Tinted(list, texel); });
        });
    });
    std::map<std::string, Uncompressed> files;
    for (size_t i = 0; i < queue.size(); ++i) {
        files[TexturePath(queue[i]->first)].data = std::move(recolored[i]);
    }
    const std::filesystem::path tablePath = romfs / SizeTablePath;
    std::string table = std::filesystem::exists(tablePath) ? Decompress(ReadWhole(tablePath)) : ReadSizeTable(game);
    const std::string dictionary = Dictionary(game, "zs.zsdic");
    std::map<std::string, std::vector<std::function<std::string(const std::string&)>>> models;
    for (const ColorPart* part : kept) {
        const std::string path = TexturePath(part->copy);
        const std::string bntx = Decompress(game.Read(TexturePath(part->texture)));
        files[path].data = Named(path, [&] {
            std::string renamed = RenameTexture(bntx, part->texture, part->copy);
            AddSize(table, path, renamed.size(), TextureOverhead);
            return renamed;
        });
        for (const std::string& model : part->keptBy) {
            models[ModelPath(model)].push_back(
                [part](const std::string& data) { return RenameModelTexture(data, part->texture, part->copy); });
        }
    }
    for (const auto& [path, changes] : models) {
        const auto changed = [&](const std::string& file, std::string data) {
            return Named(file, [&] {
                for (const auto& change : changes) {
                    data = change(data);
                }
                return data;
            });
        };
        files[path] = { changed(path, Decompress(game.Read(path), dictionary)), dictionary };
        for (const std::string& copy : SeedCopies(romfs, path)) {
            files[copy] = { changed(copy, Decompress(ReadWhole(romfs / copy), dictionary)), dictionary };
        }
    }
    if (!effects.empty()) {
        const std::string path(EffectLinkPath);
        std::string link =
            Named(path, [&] { return SetEffectColors(Decompress(game.Read(path), dictionary), effects); });
        RaiseSize(table, path, link.size(), EffectLinkOverhead);
        files[path] = { std::move(link), dictionary };
    }
    if (!kept.empty() || !effects.empty()) {
        files[std::string(SizeTablePath)].data = std::move(table);
    }
    for (const auto& [path, frame] : Compress(files)) {
        WriteFile(romfs / path, frame);
    }
}
