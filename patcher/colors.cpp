#include "colors.h"

#include "bytes.h"
#include "table.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <ranges>
#include <stdexcept>
#include <tuple>

static constexpr char colorTable[] = {
#embed "../remake/colors.tsv"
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
    return entries;
}

const std::vector<ColorEntry>& ColorEntries() {
    static const std::vector<ColorEntry> entries = ReadEntries();
    return entries;
}

Rgb RandomColor(std::string_view seed, std::string_view entry) {
    const uint32_t bits = Murmur3(std::format("{}/{}", seed, entry));
    return { .red = uint8_t(bits), .green = uint8_t(bits >> 8), .blue = uint8_t(bits >> 16) };
}
