#include "gate.h"

#include <algorithm>
#include <format>
#include <map>
#include <ranges>
#include <set>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::string_view DataActor = "GameDataActor";
constexpr std::string_view AsksBool = "EventQueryIsGameDataBool";
constexpr std::string_view SetsBool = "EventTriggerSetGameDataBool";

// The hand-over of an item by its name, with the item's window and no look at an object.
constexpr std::string_view GiveFlow = "Dm_SY_GetInEvent";
constexpr std::string_view GiveEntry = "GetInEvent_NotLookatObjectTurnOff";

constexpr std::string_view Childhood = "Sequence_IsChildhood";

uint16_t Verb(const std::vector<std::string>& verbs, std::string_view name) {
    const auto verb = std::ranges::find(verbs, name);
    if (verb == verbs.end()) {
        throw std::runtime_error(std::format("the flow's {} has no {}", DataActor, name));
    }
    return uint16_t(verb - verbs.begin());
}

uint16_t DataActorOf(const bfevfl::Flowchart& flow) {
    const auto data = std::ranges::find_if(
        flow.actors, [](const bfevfl::Actor& actor) { return actor.name == DataActor && actor.subName.empty(); });
    if (data == flow.actors.end()) {
        throw std::runtime_error(std::format("the flow has no {}", DataActor));
    }
    return uint16_t(data - flow.actors.begin());
}

bfevfl::Event SetsTrue(const bfevfl::Flowchart& flow, std::string_view flag, uint16_t next) {
    const uint16_t actor = DataActorOf(flow);
    return { .type = bfevfl::EventType::Action,
             .next = next,
             .actor = actor,
             .verb = Verb(flow.actors[actor].actions, SetsBool),
             .params = { { .key = "Value", .value = true },
                         { .key = "Index", .value = int32_t(-1) },
                         { .key = "GameDataName", .value = std::string(flag) } } };
}

const std::string& Text(byml::Node& row, std::string_view key) {
    static const std::string none;
    const byml::Node* value = byml::Find(row, key);
    return value == nullptr ? none : value->string;
}

// The name a flow's calls and the tables give it, from its RomFS path.
std::string FlowName(std::string_view path) {
    const std::string_view file = path.substr(path.rfind('/') + 1);
    return std::string(file.substr(0, file.find('.')));
}

} // namespace

void AddGates(bfevfl::Flowchart& flow, std::span<const PlannedGate> gates) {
    const uint16_t actor = DataActorOf(flow);
    const uint16_t asks = Verb(flow.actors[actor].queries, AsksBool);
    const std::string& entry = gates.front().entry;
    const uint16_t first = bfevfl::EntryNamed(flow, entry).main;
    // A Bool question's case 0 is true.
    const auto asked = [&](std::string_view flag, uint16_t yes, uint16_t no) {
        return bfevfl::Event{ .type = bfevfl::EventType::Switch,
                              .actor = actor,
                              .verb = asks,
                              .params = { { .key = "Index", .value = int32_t(-1) },
                                          { .key = "GameDataName", .value = std::string(flag) } },
                              .cases = { { .value = 0, .event = yes }, { .value = 1, .event = no } } };
    };
    // The question on the gate's claim, the claim's write and the item's hand-over. Answers the question.
    const auto gated = [&](const PlannedGate& gate) {
        const auto question = uint16_t(flow.events.size());
        const auto write = uint16_t(question + 1);
        const auto give = uint16_t(question + 2);
        bfevfl::Append(flow, asked(gate.claim, first, write));
        bfevfl::Append(flow, SetsTrue(flow, gate.claim, give));
        bfevfl::Append(flow, { .type = bfevfl::EventType::Subflow,
                               .params = { { .key = "ActorName", .value = gate.item } },
                               .flowchart = std::string(GiveFlow),
                               .entry = std::string(GiveEntry) });
        return question;
    };
    auto head = uint16_t(flow.events.size());
    if (gates.size() == 1) {
        gated(gates.front());
    } else {
        const PlannedGate& child = gates[0].age == GateAge::Child ? gates[0] : gates[1];
        const PlannedGate& adult = gates[0].age == GateAge::Child ? gates[1] : gates[0];
        bfevfl::Append(flow, asked(Childhood, bfevfl::NoEvent, bfevfl::NoEvent));
        const uint16_t forChild = gated(child);
        const uint16_t forAdult = gated(adult);
        flow.events[head].cases = { { .value = 0, .event = forChild }, { .value = 1, .event = forAdult } };
    }
    bfevfl::SetEntry(flow, entry, flow.events[head].name);
}

void AddWrite(bfevfl::Flowchart& flow, std::string_view event, std::string_view flag) {
    const uint16_t index = bfevfl::EventIndex(flow, event);
    const bfevfl::EventType type = flow.events[index].type;
    if (type != bfevfl::EventType::Action && type != bfevfl::EventType::Join && type != bfevfl::EventType::Subflow) {
        throw std::runtime_error(std::format("{} is no action, join or sub-flow call", event));
    }
    const uint16_t write = bfevfl::Append(flow, SetsTrue(flow, flag, flow.events[index].next));
    flow.events[index].next = write;
}

void CheckGatedEvents(const std::vector<PlannedGate>& gates, byml::Node& settings, byml::Node& analyzed,
                      const std::function<const bfevfl::Flowchart&(const std::string& name)>& flowNamed) {
    std::set<std::pair<std::string, std::string>> gated;
    std::set<std::string> gatedFlows;
    for (const PlannedGate& gate : gates) {
        gated.emplace(FlowName(gate.flow), gate.entry);
        gatedFlows.insert(FlowName(gate.flow));
    }
    std::map<std::string, std::set<std::string>, std::less<>> listed;
    for (byml::Node& row : analyzed.array) {
        std::set<std::string>& calls = listed[Text(row, "__RowId")];
        if (byml::Node* list = byml::Find(row, "SubFlowList"); list != nullptr) {
            std::ranges::transform(list->array, std::inserter(calls, calls.end()), &byml::Node::string);
        }
    }
    for (byml::Node& row : settings.array) {
        const std::string& event = Text(row, "__RowId");
        const std::string flow = FlowName(Text(row, "FlowchartFileName"));
        const std::set<std::string>& calls = listed[event];
        if (Text(row, "FlowchartFileName").empty() ||
            (!gatedFlows.contains(flow) && std::ranges::none_of(gatedFlows, [&](const std::string& gatedFlow) {
                return calls.contains(gatedFlow);
            }))) {
            continue;
        }
        std::string entry = Text(row, "EntryPointName");
        if (entry.empty()) {
            entry = flowNamed(flow).entries.front().name;
        }
        std::set<std::pair<std::string, std::string>> seen;
        std::vector<std::pair<std::string, std::string>> next{ { flow, entry } };
        std::set<std::string> outside;
        while (!next.empty()) {
            const auto at = next.back();
            next.pop_back();
            if (!seen.insert(at).second) {
                continue;
            }
            const bfevfl::Flowchart& chart = flowNamed(at.first);
            for (const uint16_t reached : bfevfl::Reached(chart, bfevfl::EntryNamed(chart, at.second).main)) {
                const bfevfl::Event& called = chart.events[reached];
                if (called.type != bfevfl::EventType::Subflow && called.type != bfevfl::EventType::SubflowSwitch) {
                    continue;
                }
                const std::string target = called.flowchart.empty() ? at.first : called.flowchart;
                if (target != flow && !calls.contains(target)) {
                    outside.insert(target);
                }
                next.emplace_back(target, called.entry);
            }
        }
        const auto reached = std::ranges::find_if(gated, [&](const auto& entered) { return seen.contains(entered); });
        if (reached != gated.end() && !outside.empty()) {
            std::string named;
            for (const std::string& target : outside) {
                named += (named.empty() ? "" : ", ") + target;
            }
            throw std::runtime_error(
                std::format("the event {} reaches the gate at {} in {} and calls {}, which its row "
                            "in RSDB/GameAnalyzedEventInfo does not let it call",
                            event, reached->second, reached->first, named));
        }
    }
}
