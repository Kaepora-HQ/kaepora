// Places that give once: a gate at the head of an entry point of an event flow.
#pragma once

#include "bfevfl.h"
#include "byml.h"
#include "mod.h"

#include <functional>
#include <span>
#include <string>
#include <vector>

// Adds the gates of one entry point at its head: one for any age, or a child's and an adult's, as the plan's reader
// takes them. A gate is a question on its claim whose true case goes on to the entry point's own first event, then the
// claim's write and the item's hand-over, which ends the branch and is listed among the entry point's calls. A child's
// gate and an adult's stand behind a question on Link's age. Throws when the flow has no such entry point or no game
// data actor that asks and sets a Bool.
void AddGates(bfevfl::Flowchart& flow, std::span<const PlannedGate> gates);

// Each event of the game's table may call only the flows its row lists and its own: a call outside them hangs the
// game. Throws, naming the event and the flows, when an event that reaches a gated entry point through its calls
// reaches a flow its row leaves out. The rows are those of RSDB/EventSetting and RSDB/GameAnalyzedEventInfo, and a
// flow is found by its name.
void CheckGatedEvents(const std::vector<PlannedGate>& gates, byml::Node& settings, byml::Node& analyzed,
                      const std::function<const bfevfl::Flowchart&(const std::string& name)>& flowNamed);
