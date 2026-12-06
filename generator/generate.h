#pragma once

#include "remake.h"
#include "seed_settings.h"

#include <nlohmann/json.hpp>

#include <set>
#include <string>
#include <vector>

struct GeneratedSeed {
    std::string spoilerLog;      // the text of the spoiler log file
    nlohmann::ordered_json plan; // what the patcher reads
    std::string checks;          // the text of checks.json, the list of the places the seed shuffles
};

// Places the items for the seed and proves the seed can be finished. Starts SoH's randomizer on the first call.
// Seed text ignores case: the seed is the text in upper case, so owl and OWL are one seed, OWL. Throws when the seed
// cannot be generated. The randomizer is one global state, so calls must not overlap.
GeneratedSeed Generate(const std::string& text, const SeedSettings& settings);

// The kept places that hold junk, as SoH's excluded locations. The table's chests that the table or the settings keep in
// place, and the gifts of the groups left out, where one names a step the settings start with or a step under it: it
// gives that step again, which adds nothing, where SoH's logic would count the next step. The place of each carpenter
// free from the start, whose thief never comes, and with free carpenters the rescue's place, whose scene never plays:
// SoH's pool puts junk at each.
std::set<RandomizerCheck> ExcludedLocations(const SeedSettings& settings, const std::vector<RemakeChest>& table,
                                            const std::vector<GroupedGift>& gifts);
