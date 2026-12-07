#pragma once

#include "game_values.h"
#include "play.h"

#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

struct CellView {
    std::string block;
    int row;
    double column; // a half stands between two columns, as 2.5 centered over the third and the fourth
    std::string name;
    std::string picture;
    bool lit;
    std::optional<int> count;
    std::optional<int> total;
    std::string tint;
    std::string label;

    bool operator==(const CellView&) const = default;
};

enum class CellGroup {
    Counts,
    CountsRow,
    Rewards,
    Bosses,
    RewardsAndBosses,
    DungeonKeys,
    SharedKeys,
    MapsAndCompasses
};

inline const std::set<CellGroup> NoSeedGroups = { CellGroup::Counts, CellGroup::Bosses, CellGroup::DungeonKeys };

class Tracker {
public:
    Tracker();

    const std::vector<SavedValue>& values() const;
    // Every picture a cell can show, by its name, once each.
    std::vector<std::string> pictures() const;
    // Takes one read of values(), in their order. Returns whether what cells() gives changed.
    bool take(std::span<const quint32> read);
    // Whether a game is in play, as of the last read.
    bool inPlay() const;
    // Shows the cells of these groups and of no other group.
    void show(std::set<CellGroup> groups);
    std::vector<CellView> cells() const;

private:
    struct Stage {
        std::string picture;
        size_t value;
        quint32 when;
    };
    struct Count {
        size_t value;
        int per;
    };
    struct Cell {
        CellView view;
        std::vector<Stage> stages;
        std::optional<Count> count;
        std::optional<CellGroup> group;
    };

    std::vector<SavedValue> saved;
    std::vector<Cell> table;
    InPlay play;
    std::set<CellGroup> shown = NoSeedGroups;
};
