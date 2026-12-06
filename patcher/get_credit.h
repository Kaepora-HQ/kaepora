// What a get counts for, written by the game's own event flows. The pouch add counts a small key only for the dungeon
// Link stands in, and the map, the compass and the boss key only from a large chest, whose own events count them. The
// get flow's entry point KaeporaCredit counts each of them from any giver, and a dungeon item named for its dungeon, as
// Map_ForestTemple, for that dungeon wherever it is found. It runs right after each add that gives a place's item,
// which leaves the item's name in UI_MessageTargetActorName, and asks that name.
#pragma once

#include "bfevfl.h"
#include "game_file.h"
#include "mod.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The get flow, which every give but a pickup's and a shop's passes, and which holds the credit.
constexpr std::string_view GetFlow = "GetPouchContent";

// The flows whose adds give the item of a place a seed fills: the get flow's own add, the hand-over of an item by its
// name, a pickup's own add with Link and without him, the shop's puts, and Saria's and the moat's ocarinas.
constexpr std::string_view CreditedFlows[] = {
    GetFlow,       "Dm_SY_GetInEvent", "Dm_SY_Get",        "Dm_SY_Get_WithoutPlayer",
    "DisplayShop", "Dm_Kokiri_0155",   "Dm_MelodyGet_Time"
};

// The scenes that count for each place of DungeonInfo, by the hash of the place's name, which each scene's DungeonParam
// gives: a dungeon's own scene, as ForestTemple, and GerudoFortress_Adult for the fortress.
std::map<uint32_t, std::vector<std::string>> DungeonScenes(GameFile& game);

// Adds the entry point KaeporaCredit to the get flow. For the game's own map, compass and boss key it runs the large
// chest's action, which counts the item for the dungeon Link stands in. A copy found in a scene that counts for its
// place counts there the same way, so the key panel shows as for the game's own item. Found anywhere else, it sets the
// saved value the copy counts, and for a small key adds one to its place's key count and total as well. Throws when no
// scene counts for a copy's place.
void AddCredit(bfevfl::Flowchart& getFlow, std::span<const PlannedDungeonItemCopy> copies,
               const std::map<uint32_t, std::vector<std::string>>& dungeonScenes);

// Sends each add of the flow on to a call of the get flow's KaeporaCredit, which goes on where the add went. An add is
// a pouch add of more than none that names its item, a pickup's own add, or a shop's put. A shop's put names nothing,
// so a copy of the shop's chosen item into the name comes first: the shop's own get window copies the same name before
// it opens. Throws when the flow holds no add, or a pouch add that names nothing.
void CallCredit(bfevfl::Flowchart& flow);
