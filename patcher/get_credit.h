// What a get counts for, written by the game's own event flows. The get flow's entry point KaeporaCredit runs right
// after each add that gives a place's item.
//
// Link's lift level and dive depth never drop. The pouch add sets the level to the grade of the strength item or scale
// it adds, so the bracelet after either pair of gauntlets, or the Silver Scale after the Golden, would lower it. The
// rows that tell it to do so lose those fields, so no add writes either level, and the credit sets each to the best of
// the item the add named and those Link held before.
//
// A dungeon item counts for its dungeon from any giver. The pouch add counts a small key only for the dungeon Link
// stands in, and the map, the compass and the boss key not at all: only a large chest's own events count them. The add
// leaves the item's name in UI_MessageTargetActorName, and the credit asks it, for the game's own items and for a
// dungeon item named for its dungeon, as Map_ForestTemple, which counts for that dungeon wherever it is found. With
// small keys that fit any lock, a small key counts in the one shared count from any giver (shared_keys.h).
#pragma once

#include "bfevfl.h"
#include "byml.h"
#include "game_file.h"
#include "mod.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The get flow, which every give but a pickup's and a shop's passes, and which holds the credit.
constexpr std::string_view GetFlow = "GetPouchContent";

// The flows whose adds give the item of a place a seed fills: the get flow's own add, the hand-over of an item by its
// name, a pickup's own add with Link and without him, the shop's puts, and Saria's and the moat's ocarinas.
constexpr std::string_view CreditedFlows[] = {
    GetFlow,       "Dm_SY_GetInEvent", "Dm_SY_Get",        "Dm_SY_Get_WithoutPlayer",
    "DisplayShop", "Dm_Kokiri_0155",   "Dm_MelodyGet_Time"
};

// An item that sets a saved level, as the lift level or the dive depth: the name its IsGet record takes, the level it
// sets, and the names of its rows in the pouch table, by which an add may name it.
struct LevelItem {
    std::string actor;
    StartValue level;
    std::vector<std::string> names;
};

// A saved level and the items that set it, the best first.
struct HeldLevel {
    std::string value;
    std::vector<LevelItem> items;
};

// Takes the lift level and the dive depth off the pouch table's rows: each row whose ExpansionAvility raises one loses
// its ExpansionAvility, LiftableGrade and DiveDepth, so the pouch add writes neither. Returns each level with the items
// that set it: the actors those rows' records name, at their own rows' grade or depth. The game's program reads the
// three fields only in the pouch add, and takes a row without them as one with no ability.
std::vector<HeldLevel> TakeHeldLevels(GameFile& game, const std::string& packDictionary, byml::Node& pouchRows);

// The scenes that count for each place of DungeonInfo, by the hash of the place's name, which each scene's DungeonParam
// gives: a dungeon's own scene, as ForestTemple, and GerudoFortress_Adult for the fortress.
std::map<uint32_t, std::vector<std::string>> DungeonScenes(GameFile& game);

// The scenes of DungeonScenes that count for the place, by its name in DungeonInfo: those Sequence_CurrentBanc names
// while Link stands in it. Throws when no scene counts for it.
const std::vector<std::string>& ScenesOf(const std::map<uint32_t, std::vector<std::string>>& dungeonScenes,
                                         std::string_view place);

// Adds the entry point KaeporaCredit to the get flow. For an item that sets a level it sets the level to that of the
// best item Link held before, or to the item's own when it is better: the add records the item it adds only after the
// credit has run (seen in the game). For the game's own map, compass and boss key it runs the large chest's action,
// which counts the item for the dungeon Link stands in. A copy found in a scene that counts for its place counts there
// the same way, so the key panel shows as for the game's own item. Found anywhere else, it sets the saved value the
// copy counts, and for a small key adds one to its place's key count and total as well. A get of an item named in
// sharedKeys counts the key for every place but the one the game counts it for (shared_keys.h). Throws when no scene
// counts for a copy's place.
void AddCredit(bfevfl::Flowchart& getFlow, std::span<const HeldLevel> levels,
               std::span<const PlannedDungeonItemCopy> copies,
               const std::map<uint32_t, std::vector<std::string>>& dungeonScenes,
               std::span<const std::string> sharedKeys);

// Sends each add of the flow on to a call of the get flow's KaeporaCredit, which goes on where the add went. An add is
// a pouch add of more than none that names its item, a pickup's own add, or a shop's put. A shop's put names nothing,
// so a copy of the shop's chosen item into the name comes first: the shop's own get window copies the same name before
// it opens. Throws when the flow holds no add, or a pouch add that names nothing.
void CallCredit(bfevfl::Flowchart& flow);
