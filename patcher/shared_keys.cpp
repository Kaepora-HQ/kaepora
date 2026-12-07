#include "shared_keys.h"

#include "get_credit.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <set>
#include <stdexcept>

namespace {

// The places that hold the shared count: Ganon's last battlefield, whose count no lock reads, then the places with
// small-key locks, eight dungeons and the Gerudo Fortress's cells (read in every scene's placements).
constexpr std::string_view KeyPlaces[] = { "FinalBattleField", "ForestTemple",         "FireTemple",
                                           "WaterTemple",      "ShadowTemple",         "SpiritTemple",
                                           "BottomOfTheWell",  "GerudoTrainingGround", "InsideGanonCastle",
                                           "GerudoFortress" };
constexpr std::string_view SharedCount = KeyPlaces[0];
constexpr std::string_view Counts[] = { "SmallKeyNum", "SmallKeyTotalNum" };
constexpr std::string_view KeyCredit = "KaeporaSmallKey";
constexpr std::string_view ShareEntry = "KaeporaShareKeys";
// A door's opening unlocks its chain lock by this action, which the lock answers by spending a key of the place Link
// stands in: OneShotDungeonUseSmallKey in AI/DoorChainLock.root.ainb, the only spend any AI file or flow of the game
// runs.
constexpr std::string_view Unlock = "EventDoorUnlockChain";
// The large chest's own node, which counts the game's small key for the dungeon Link stands in.
constexpr std::string_view LargeChestKey = "EventGetDungeonSmallKey";

std::string Count(std::string_view place, std::string_view count) {
    return std::format("DungeonInfo.{}.{}", place, count);
}

bool Does(const bfevfl::Flowchart& flow, const bfevfl::Event& event, std::string_view actor, std::string_view verb) {
    return event.type == bfevfl::EventType::Action && flow.actors[event.actor].name == actor &&
           flow.actors[event.actor].actions[event.verb] == verb;
}

bool Unlocks(const bfevfl::Flowchart& flow, const bfevfl::Event& event) {
    return Does(flow, event, "DoorShutter_EventStarter", Unlock);
}

// The events that end the entry point's way: each last event of a branch outside every fork.
std::vector<uint16_t> Ends(const bfevfl::Flowchart& flow, const bfevfl::Entry& entry) {
    std::vector<uint16_t> ends;
    std::set<uint16_t> seen;
    std::vector<uint16_t> todo{ entry.main };
    while (!todo.empty()) {
        const uint16_t at = todo.back();
        todo.pop_back();
        if (at == bfevfl::NoEvent || !seen.insert(at).second) {
            continue;
        }
        const bfevfl::Event& event = flow.events[at];
        if (event.type == bfevfl::EventType::Return) {
            throw std::runtime_error(std::format("{}'s {} ends in a return", flow.name, entry.name));
        }
        if (event.type == bfevfl::EventType::Fork) {
            todo.push_back(event.join);
        } else if (!event.cases.empty()) {
            std::ranges::transform(event.cases, std::back_inserter(todo), &bfevfl::Case::event);
        } else if (event.next == bfevfl::NoEvent) {
            ends.push_back(at);
        } else {
            todo.push_back(event.next);
        }
    }
    return ends;
}

} // namespace

bool NamesKeyActions(std::string_view flowFile) {
    return flowFile.find(Unlock) != std::string_view::npos || flowFile.find(LargeChestKey) != std::string_view::npos;
}

std::vector<std::string> SmallKeyItems(byml::Node& pouchRows) {
    std::vector<std::string> names;
    for (byml::Node& row : pouchRows.array) {
        if (byml::Text(row, "PouchSpecialDeal") == "SmallKey") {
            names.push_back(byml::Text(row, "__RowId"));
        }
    }
    return names;
}

uint16_t AddSharedKeyCredit(bfevfl::Flowchart& getFlow,
                            const std::map<uint32_t, std::vector<std::string>>& dungeonScenes) {
    uint16_t counted = bfevfl::NoEvent;
    for (const std::string_view place : KeyPlaces | std::views::drop(1) | std::views::reverse) {
        uint16_t back = bfevfl::NoEvent;
        for (const std::string_view count : std::views::reverse(Counts)) {
            back = bfevfl::AddToInt(getFlow, Count(place, count), -1, back);
        }
        for (const std::string& scene : std::views::reverse(ScenesOf(dungeonScenes, place))) {
            counted = bfevfl::AskText(getFlow, "Sequence_CurrentBanc", scene, back, counted);
        }
    }
    uint16_t next = counted;
    for (const std::string_view place : std::views::reverse(KeyPlaces)) {
        for (const std::string_view count : std::views::reverse(Counts)) {
            next = bfevfl::AddToInt(getFlow, Count(place, count), 1, next);
        }
    }
    getFlow.entries.push_back({ .name = std::string(KeyCredit), .main = next });
    return next;
}

bool CallSharedKeyCredit(bfevfl::Flowchart& flow) {
    std::vector<uint16_t> counts;
    for (uint16_t index = 0; index < flow.events.size(); ++index) {
        if (Does(flow, flow.events[index], "GameSystemActor", LargeChestKey)) {
            counts.push_back(index);
        }
    }
    for (const uint16_t index : counts) {
        flow.events[index].next = bfevfl::Append(flow, { .type = bfevfl::EventType::Subflow,
                                                         .next = flow.events[index].next,
                                                         .flowchart = std::string(GetFlow),
                                                         .entry = std::string(KeyCredit) });
    }
    return !counts.empty();
}

bool ShareSpentKeys(bfevfl::Flowchart& flow, const bfevfl::Actor& gameData,
                    const std::map<uint32_t, std::vector<std::string>>& dungeonScenes) {
    std::vector<uint16_t> ends;
    for (const bfevfl::Entry& entry : flow.entries) {
        const std::vector<uint16_t> reached = bfevfl::Reached(flow, entry.main);
        if (std::ranges::any_of(reached, [&](uint16_t at) { return Unlocks(flow, flow.events[at]); })) {
            std::ranges::copy(Ends(flow, entry), std::back_inserter(ends));
        }
    }
    if (ends.empty()) {
        return false;
    }
    if (std::ranges::none_of(flow.actors, [&](const bfevfl::Actor& actor) {
            return actor.name == gameData.name && actor.subName.empty();
        })) {
        bfevfl::Actor declared = gameData;
        declared.actions.clear();
        declared.queries.clear();
        flow.actors.push_back(std::move(declared));
    }
    uint16_t next = bfevfl::NoEvent;
    for (const std::string_view place : KeyPlaces | std::views::drop(1) | std::views::reverse) {
        // The game applies a change to an Int only after the events that follow have read it, so every place copies
        // the spent place itself (seen in the game).
        uint16_t spent = bfevfl::NoEvent;
        for (const std::string_view other : KeyPlaces) {
            if (other != place) {
                spent = bfevfl::CopyInt(flow, Count(place, Counts[0]), Count(other, Counts[0]), spent);
            }
        }
        for (const std::string& scene : std::views::reverse(ScenesOf(dungeonScenes, place))) {
            next = bfevfl::AskText(flow, "Sequence_CurrentBanc", scene, spent, next);
        }
    }
    flow.entries.push_back({ .name = std::string(ShareEntry), .main = next });
    const uint16_t share =
        bfevfl::Append(flow, { .type = bfevfl::EventType::Subflow, .entry = std::string(ShareEntry) });
    for (const uint16_t end : ends) {
        flow.events[end].next = share;
    }
    return true;
}

std::map<std::string, StartValue> SharedStartKeys(const std::map<std::string, StartValue>& values) {
    std::map<std::string, StartValue> shared;
    for (const std::string_view count : Counts) {
        if (const auto start = values.find(Count(SharedCount, count)); start != values.end()) {
            for (const std::string_view place : KeyPlaces | std::views::drop(1)) {
                shared.emplace(Count(place, count), start->second);
            }
        }
    }
    return shared;
}
