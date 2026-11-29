// Copies of the plain cow, Animal_Cow, which five of the game's cows share. A gate on a copy's milk asks a claim of its
// own, as the game's own named cows, the house cow and the Gerudo cows, each run entry points of their own.
#pragma once

#include "bfevfl.h"
#include "byml.h"
#include "game_file.h"
#include "new_actor.h"

#include <array>
#include <string>
#include <string_view>

constexpr std::string_view PlainCow = "Animal_Cow";
constexpr std::string_view CowFlow = "Event/EventFlow/Animal_Cow.bfevfl.zs";

// The copy's pack and its rows in ActorInfo and GameActorInfo. The pack is the plain cow's with three members of the
// copy's own, laid out as the game lays out its named cows': its actor, which takes the Gerudo Valley cow's schedule
// and its own table, its table, which names its own song parameter, and the song parameter, which names its song
// event. Its rows are the house cow's. Throws when the name is not Animal_Cow_ and a name of its own.
NewActor CowCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& name);

// The copy's song event and milk event in the cow flow and in the event tables, as the plain cow's two: in the flow,
// the copy declared as the plain cow is, an entry point for its song, a copy of the plain one's call naming the copy
// and its milk event, and an entry point for its milk, a copy of the plain one's events with the copy's own lines.
// Their rows are the plain cow's events' rows, with the copy's entry points, and its song's row names its milk event
// where the plain one names the plain milk event. Returns the two events' names.
std::array<std::string, 2> AddCowCopyEvents(bfevfl::Flowchart& flow, byml::Node& settings, byml::Node& analyzed,
                                            const std::string& name);
