// Small keys that fit any lock, kept by the game's own event flows. Every small key counts in one shared count, that of
// Ganon's last battlefield, a place whose count no lock reads. A lock reads and spends only the count of the place Link
// stands in, so each place with small-key locks holds the shared count too. The game counts a key found for the place
// Link stands in, and the get flow counts it for every other place. A lock spends a key of its own place while its
// door's opening runs, and the opening's end copies that place's count to every other. A new game starts every place
// with the shared count's start.
#pragma once

#include "bfevfl.h"
#include "byml.h"
#include "mod.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// Whether the event flow's file names an action by which a lock spends a small key, a door's unlock of its chain lock,
// or by which the game counts one for the dungeon Link stands in, the large chest's own node. A flow whose file names
// neither needs no edit.
bool NamesKeyActions(std::string_view flowFile);

// The names of the pouch table's rows whose PouchSpecialDeal counts a small key for the dungeon Link stands in, by
// which an add names the key it gives: the game's own key, the loose key, and the thieves' keys of the Gerudo Fortress.
std::vector<std::string> SmallKeyItems(byml::Node& pouchRows);

// Adds the get flow's entry point KaeporaSmallKey, which counts a key the game has counted for the place Link stands in
// for every other place: it adds one to every place's count and total and takes the one back from the place the current
// scene counts for. Returns its first event. Throws when no scene counts for a place with locks.
uint16_t AddSharedKeyCredit(bfevfl::Flowchart& getFlow,
                            const std::map<uint32_t, std::vector<std::string>>& dungeonScenes);

// Sends each run of the large chest's own key node in the flow, which counts a small key for the dungeon Link stands
// in, on to a call of the get flow's KaeporaSmallKey, which goes on where the node went. Returns whether the flow holds
// one.
bool CallSharedKeyCredit(bfevfl::Flowchart& flow);

// Ends each entry point of the flow whose own events unlock a door's chain lock, the moment the lock spends a key of
// the place Link stands in, with a call of the flow's entry point KaeporaShareKeys. It copies the count of the place
// the scene counts for to every other place; in a scene that counts for no place with locks it copies nothing. The lock
// has spent its key by the opening's end (seen in the game). The flow takes the game data actor when it declares none.
// Returns whether the flow holds such an entry point. Throws when no scene counts for a place with locks, or such an
// entry point ends in a return.
bool ShareSpentKeys(bfevfl::Flowchart& flow, const bfevfl::Actor& gameData,
                    const std::map<uint32_t, std::vector<std::string>>& dungeonScenes);

// The start values of every place with locks: the shared count's start count and total, as the values start them.
std::map<std::string, StartValue> SharedStartKeys(const std::map<std::string, StartValue>& values);
