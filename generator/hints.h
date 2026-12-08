#pragma once

#include "remake.h"

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// A hint for every stone of the tables, in their order, drawn after the fill as SoH's balanced distribution draws them.
// A hint about a location goes on a stone that Link reaches without the location's item. The items are the remake
// items the shuffled chests, shop slots, gifts and Gold Skulltulas give. No hint is about a location in named, or in an
// adult start about Rauru's place.
std::vector<StoneHint> PickHints(const RemakeHintTables& tables, const std::map<RandomizerCheck, std::string>& items,
                                 const std::set<RandomizerCheck>& named, bool adultStart);

struct CharacterHintText {
    std::string name;
    std::vector<RandomizerCheck> places; // the places no stone names
    MessageText message;
    std::string plain;
};

// Each message of the characters' hints that a player of the seed can hear: of a hint about items, where a place holds
// each, and of a hint about places, where the seed shuffles one of them, naming what each gives. In an adult start Link
// holds what Rauru's place holds.
std::vector<CharacterHintText> CharacterHints(const RemakeHintTables& tables, const SeedSettings& settings,
                                              const std::map<RandomizerCheck, std::string>& items, bool adultStart);

// The sentence in SoH's markup, laid out to fit, in the patcher's tags: # starts and ends a colored run, & starts a
// new line, ^ a new box, and @ is the player's name.
std::string Layout(std::string_view markup, const Fit& fit);

// Each prize line one of whose places the seed shuffles, naming what each of its places gives.
std::vector<MessageText> PrizeLines(const RemakeHintTables& tables,
                                    const std::map<RandomizerCheck, std::string>& items);
