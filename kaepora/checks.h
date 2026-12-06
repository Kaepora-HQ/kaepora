#pragma once

#include "game_values.h"
#include "play.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct PlaceView {
    std::string name;
    std::string item; // what it held, with a shop slot's price; empty until taken
    bool taken;

    bool operator==(const PlaceView&) const = default;
};

struct AreaView {
    std::string name;
    std::vector<PlaceView> places;
    int taken;
    bool current; // Link stands in it, or in a scene it shares

    bool operator==(const AreaView&) const = default;
};

// Every place a seed shuffles, by area, and which of them the running game holds taken.
class Checks {
public:
    // A seed's checks.json and spoiler.json, as their text. Throws, with a sentence a player can read, when either is
    // not as a seed writes it.
    Checks(std::string_view checks, std::string_view spoilerLog);

    const std::vector<SavedValue>& values() const;
    // Takes one read of values(), in their order. Returns whether what areas() gives changed.
    bool take(std::span<const quint32> read);
    // Whether a game is in play, as of the last read.
    bool inPlay() const;
    std::vector<AreaView> areas() const;

private:
    // A saved value, by its place in values(), and what it holds once the place is taken: at least a number, or none
    // of some choices, by their hashes.
    struct Taken {
        size_t value;
        std::variant<qint32, std::vector<quint32>> when;
    };
    struct Place {
        std::string name;
        std::string item;
        std::vector<Taken> taken;
    };
    struct Area {
        std::string name;
        std::vector<quint32> scenes; // by their hashes, as the reader gives a scene
        std::vector<Place> places;
    };
    static bool Lists(const Area& area, quint32 scene);

    std::vector<SavedValue> saved;
    std::vector<Area> table;
    InPlay play;
    // The last scene in play that an area lists.
    std::optional<quint32> scene;
};
