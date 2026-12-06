#include "checks.h"

#include "bytes.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cassert>
#include <charconv>
#include <format>
#include <stdexcept>

constexpr char Unreadable[] = "This seed's list of checks cannot be read. Make a new seed to follow its checks.";

// What the spoiler log says a place holds: its item, and for a shop slot its price.
static std::string Held(const nlohmann::json& placed) {
    if (placed.is_string()) {
        return placed.get<std::string>();
    }
    const int price = placed.at("price").get<int>();
    return std::format("{} for {} {}", placed.at("item").get<std::string>(), price, price == 1 ? "rupee" : "rupees");
}

Checks::Checks(std::string_view checks, std::string_view spoilerLog) {
    const auto indexOf = [&](std::string name, ValueType type) {
        const auto found = std::ranges::find_if(
            saved, [&](const SavedValue& value) { return value.name == name && value.type == type; });
        if (found != saved.end()) {
            return size_t(found - saved.begin());
        }
        saved.push_back({ std::move(name), type });
        return saved.size() - 1;
    };
    const auto taken = [&](const nlohmann::json& entry) -> Taken {
        if (entry.contains("bool")) {
            return { indexOf(entry.at("bool").get<std::string>(), ValueType::Bool), 1 };
        }
        if (entry.contains("int")) {
            return { indexOf(entry.at("int").get<std::string>(), ValueType::Int), entry.at("at_least").get<qint32>() };
        }
        if (entry.contains("enum")) {
            std::vector<quint32> choices;
            for (const nlohmann::json& choice : entry.at("none_of")) {
                choices.push_back(Murmur3(choice.get<std::string>()));
            }
            return { indexOf(entry.at("enum").get<std::string>(), ValueType::Enum), choices };
        }
        const std::string key = entry.at("key").get<std::string>();
        quint64 number = 0;
        const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), number);
        if (error != std::errc() || end != key.data() + key.size()) {
            throw std::runtime_error(Unreadable);
        }
        return { indexOf(key, ValueType::Key), 1 };
    };
    try {
        const nlohmann::json locations = nlohmann::json::parse(spoilerLog).at("locations");
        const nlohmann::json list = nlohmann::json::parse(checks);
        for (const nlohmann::json& area : list.at("areas")) {
            Area& listed = table.emplace_back();
            listed.name = area.at("name").get<std::string>();
            for (const nlohmann::json& scene : area.at("scenes")) {
                listed.scenes.push_back(Murmur3(scene.get<std::string>()));
            }
            for (const nlohmann::json& place : area.at("places")) {
                const std::string name = place.at("name").get<std::string>();
                Place& shown = listed.places.emplace_back();
                shown.name = name;
                shown.item = Held(locations.at(name));
                for (const nlohmann::json& entry : place.at("taken")) {
                    shown.taken.push_back(taken(entry));
                }
                if (shown.taken.empty()) {
                    throw std::runtime_error(Unreadable);
                }
            }
        }
    } catch (const nlohmann::json::exception&) { throw std::runtime_error(Unreadable); }
    saved.push_back(MenuState);
    saved.push_back(Scene);
}

const std::vector<SavedValue>& Checks::values() const {
    return saved;
}

bool Checks::Lists(const Area& area, quint32 scene) {
    return std::ranges::find(area.scenes, scene) != area.scenes.end();
}

bool Checks::take(std::span<const quint32> read) {
    assert(read.size() == saved.size());
    const std::vector<AreaView> shown = areas();
    play.take(read);
    if (!play.read()) {
        scene.reset();
    } else if (std::ranges::any_of(table, [&](const Area& area) { return Lists(area, play.read()->back()); })) {
        scene = play.read()->back();
    }
    return areas() != shown;
}

bool Checks::inPlay() const {
    return play.read().has_value();
}

std::vector<AreaView> Checks::areas() const {
    const auto holds = [&](const Taken& taken) {
        const quint32 value = (*play.read())[taken.value];
        if (const auto* atLeast = std::get_if<qint32>(&taken.when)) {
            return qint32(value) >= *atLeast;
        }
        const auto& noneOf = std::get<std::vector<quint32>>(taken.when);
        return std::ranges::find(noneOf, value) == noneOf.end();
    };
    std::vector<AreaView> views;
    for (const Area& area : table) {
        AreaView& view = views.emplace_back();
        view.name = area.name;
        view.current = scene && Lists(area, *scene);
        for (const Place& place : area.places) {
            const bool taken = play.read() && std::ranges::any_of(place.taken, holds);
            view.places.push_back({ .name = place.name, .item = taken ? place.item : "", .taken = taken });
            view.taken += taken;
        }
    }
    return views;
}
