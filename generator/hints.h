#pragma once

#include "remake.h"

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// A hint for every stone of the tables, in their order, drawn after the fill as SoH's balanced distribution draws them.
// A hint about a location goes on a stone that Link reaches without the location's item. The items are the remake
// items the shuffled chests, shop slots, gifts and Gold Skulltulas give. No hint is about a location in named.
std::vector<StoneHint> PickHints(const RemakeHintTables& tables, const std::map<RandomizerCheck, std::string>& items,
                                 const std::set<RandomizerCheck>& named);

struct CharacterHintText {
    std::string name;
    std::vector<RandomizerCheck> places; // the places no stone names
    MessageText message;
    std::string plain;
};

// Each message of the characters' hints that a player of the seed can hear: of a hint about an item, where some place
// holds it, and of a hint about places, where the seed shuffles every one of them, naming the items it places there.
std::vector<CharacterHintText> CharacterHints(const RemakeHintTables& tables, const SeedSettings& settings,
                                              const std::map<RandomizerCheck, std::string>& items);

// The sentence in SoH's markup, laid out to fit, in the patcher's tags: # starts and ends a colored run, & starts a
// new line, ^ a new box, and @ is the player's name.
std::string Layout(std::string_view markup, const Fit& fit);

// Each prize line whose places the seed shuffles, naming the items the seed places there.
std::vector<MessageText> PrizeLines(const RemakeHintTables& tables,
                                    const std::map<RandomizerCheck, std::string>& items);
