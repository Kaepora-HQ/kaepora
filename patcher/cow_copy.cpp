#include "cow_copy.h"

#include "compression.h"
#include "sarc.h"

#include <algorithm>
#include <format>
#include <map>
#include <stdexcept>

namespace {

constexpr std::string_view Prefix = "Animal_Cow_";
// The cow of Link's house, whose rows a copy takes: its own actor of the plain cow's pack.
constexpr std::string_view House = "Animal_Cow_LinkHouse";
// The Gerudo Valley cow's schedule, whose talk passes the cow that starts it on to the plain cow's talk, where the
// plain one passes the actor named Animal_Cow.
constexpr std::string_view Schedule = "Animal_Cow_GerudoValley";
constexpr std::string_view PlainSongEvent = "Animal_Cow_GiveMilk";
constexpr std::string_view PlainMilkEvent = "Animal_Cow_PushToBottleMilk";
constexpr std::string_view PlainSong = "GiveMilk";
constexpr std::string_view PlainMilk = "PushToBottleMilk";

std::string Suffix(std::string_view name) {
    if (!name.starts_with(Prefix) || name.size() == Prefix.size()) {
        throw std::runtime_error(std::format("\"{}\" is not {} and a name of its own", name, Prefix));
    }
    return std::string(name.substr(Prefix.size()));
}

std::string SongEvent(std::string_view name) {
    return std::format("{}_GiveMilk", name);
}

std::string MilkEvent(std::string_view name) {
    return std::format("{}_{}", PlainMilkEvent, Suffix(name));
}

byml::Node Text(std::string text) {
    return { .type = byml::Type::String, .string = std::move(text) };
}

void Set(byml::Node& dict, const std::string& key, byml::Node value) {
    byml::FindOrAdd(dict, key, value.type) = std::move(value);
}

std::string WorkRef(std::string_view member) {
    return std::format("Work/{}.gyml", member.substr(0, member.size() - std::string_view(".bgyml").size()));
}

// A copy of the table's row under another __RowId, in __RowId order.
byml::Node& CopyRow(byml::Node& table, std::string_view from, const std::string& to) {
    byml::Node row = Row(table, from);
    Value(row, "__RowId").string = to;
    const auto at = std::ranges::lower_bound(table.array, to, {}, RowId);
    if (at != table.array.end() && RowId(*at) == to) {
        throw std::runtime_error(std::format("the game already has an event {}", to));
    }
    return *table.array.insert(at, std::move(row));
}

uint16_t ActorIndex(const bfevfl::Flowchart& flow, std::string_view name) {
    const auto actor =
        std::ranges::find_if(flow.actors, [&](const bfevfl::Actor& a) { return a.name == name && a.subName.empty(); });
    if (actor == flow.actors.end()) {
        throw std::runtime_error(std::format("the cow flow declares no {}", name));
    }
    return uint16_t(actor - flow.actors.begin());
}

// Copies the entry point and every event it reaches in its flow, in the order they are reached, under the new name.
// Returns the index each copied event takes.
std::map<uint16_t, uint16_t> CopyEntry(bfevfl::Flowchart& flow, std::string_view entry, const std::string& name) {
    const bfevfl::Entry source = bfevfl::EntryNamed(flow, entry);
    const std::vector<uint16_t> order = bfevfl::Reached(flow, source.main);
    std::map<uint16_t, uint16_t> copied;
    for (size_t i = 0; i < order.size(); ++i) {
        copied.emplace(order[i], uint16_t(flow.events.size() + i));
    }
    const auto moved = [&](uint16_t index) { return index == bfevfl::NoEvent ? index : copied.at(index); };
    for (const uint16_t old : order) {
        bfevfl::Event event = flow.events[old];
        event.next = moved(event.next);
        event.join = moved(event.join);
        for (bfevfl::Case& c : event.cases) {
            c.event = moved(c.event);
        }
        for (uint16_t& fork : event.forks) {
            fork = moved(fork);
        }
        bfevfl::Append(flow, std::move(event));
    }
    bfevfl::Entry copy{ .name = name, .main = copied.at(source.main), .variables = source.variables };
    std::ranges::transform(source.calls, std::back_inserter(copy.calls), moved);
    flow.entries.push_back(std::move(copy));
    return copied;
}

bfevfl::Value& ParamValue(bfevfl::Event& event, std::string_view key) {
    const auto param = std::ranges::find(event.params, key, &bfevfl::Param::key);
    if (param == event.params.end()) {
        throw std::runtime_error(std::format("the plain cow's song call has no {}", key));
    }
    return param->value;
}

} // namespace

NewActor CowCopy(GameFile& game, const std::string& packDictionary, ActorTables& tables, const std::string& name) {
    Suffix(name);
    NewActor actor{ .name = name };
    if (game.Files().contains(std::format("Pack/Actor/{}.pack.zs", name))) {
        throw std::runtime_error(std::format("the game already has an actor {}", name));
    }
    actor.pack = sarc::Parse(Decompress(game.Read(std::format("Pack/Actor/{}.pack.zs", PlainCow)), packDictionary));
    const std::string table =
        std::format("GameParameter/GameParameterTable/{}.engine__actor__GameParameterTable.bgyml", name);
    const std::string song =
        std::format("GameParameter/ReplaceEventParam/{}.game__ocarina__ReplaceEventParam.bgyml", name);
    const std::endian order =
        byml::Parse(actor.pack.at(std::format(
                        "GameParameter/ReplaceEventParam/{}.game__ocarina__ReplaceEventParam.bgyml", PlainCow)))
            .order;

    byml::Document param{ .order = order, .root = { .type = byml::Type::Dict } };
    Set(param.root, "$parent", Text(WorkPath(PlainCow)));
    byml::Node components{ .type = byml::Type::Dict };
    Set(components, "AIScheduleRef",
        Text(std::format("?Component/AIScheduleParam/{}.game__component__AIScheduleParam.bgyml", Schedule)));
    Set(components, "GameParameterTableRef", Text("?" + table));
    Set(param.root, "Components", std::move(components));

    byml::Document own{ .order = order, .root = { .type = byml::Type::Dict } };
    Set(own.root, "$parent",
        Text(WorkRef(
            std::format("GameParameter/GameParameterTable/{}.engine__actor__GameParameterTable.bgyml", PlainCow))));
    Set(own.root, "Category", Text("GameParameterTableDefault"));
    byml::Node tableComponents{ .type = byml::Type::Dict };
    Set(tableComponents, "ReplaceEventParam", Text("?" + song));
    Set(own.root, "Components", std::move(tableComponents));

    byml::Document event{ .order = order, .root = { .type = byml::Type::Dict } };
    Set(event.root, "EventName",
        Text(std::format("Work/Event/EventSetting/{}.engine__event__EventSettingParam.gyml", SongEvent(name))));

    for (const auto& [member, document] :
         { std::pair{ std::format("Actor/{}.engine__actor__ActorParam.bgyml", name), &param }, std::pair{ table, &own },
           std::pair{ song, &event } }) {
        if (!actor.pack.emplace(member, byml::Write(*document)).second) {
            throw std::runtime_error(std::format("the plain cow's pack already holds {}", member));
        }
    }
    for (const std::string_view path : { ActorInfoPath, GameActorInfoPath }) {
        byml::Node row = Row(tables.find(path)->second.root, House);
        Value(row, "__RowId").string = name;
        actor.rows.emplace(path, std::move(row));
    }
    return actor;
}

std::array<std::string, 2> AddCowCopyEvents(bfevfl::Flowchart& flow, byml::Node& settings, byml::Node& analyzed,
                                            const std::string& name) {
    const std::string suffix = Suffix(name);
    const std::string song = std::format("{}_{}", PlainSong, suffix);
    const std::string milk = std::format("{}_{}", PlainMilk, suffix);
    const uint16_t plain = ActorIndex(flow, PlainCow);
    bfevfl::Actor declared = flow.actors[plain];
    declared.name = name;
    flow.actors.push_back(std::move(declared));
    const auto copy = uint16_t(flow.actors.size() - 1);

    // The song: the plain one's call of the shared song, naming the copy as the cow, the camera's target and the event
    // its song moves to.
    for (const auto& [old, call] : CopyEntry(flow, PlainSong, song)) {
        bfevfl::Event& event = flow.events[call];
        if (event.type != bfevfl::EventType::Subflow) {
            continue;
        }
        ParamValue(event, "Cow") = name;
        ParamValue(event, "EventName") = MilkEvent(name);
        ParamValue(event, "Actor") = bfevfl::ActorName{ .name = name };
    }
    // The milk: the plain one's events, with the plain cow's lines spoken by the copy, as the house cow's copy of them
    // is the plain one's with its own actor.
    for (const auto& [old, copied] : CopyEntry(flow, PlainMilk, milk)) {
        if (bfevfl::Event& event = flow.events[copied];
            (event.type == bfevfl::EventType::Action || event.type == bfevfl::EventType::Switch) &&
            event.actor == plain) {
            event.actor = copy;
        }
    }

    Value(CopyRow(settings, PlainSongEvent, SongEvent(name)), "EntryPointName").string = song;
    Value(CopyRow(settings, PlainMilkEvent, MilkEvent(name)), "EntryPointName").string = milk;
    std::vector<byml::Node>& children =
        Value(CopyRow(analyzed, PlainSongEvent, SongEvent(name)), "ChildEventList").array;
    const auto child = std::ranges::find(children, PlainMilkEvent, &byml::Node::string);
    if (child == children.end()) {
        throw std::runtime_error(std::format("{}'s row names no {}", PlainSongEvent, PlainMilkEvent));
    }
    child->string = MilkEvent(name);
    std::ranges::sort(children, {}, &byml::Node::string);
    CopyRow(analyzed, PlainMilkEvent, MilkEvent(name));
    return { SongEvent(name), MilkEvent(name) };
}
