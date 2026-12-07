#include "get_credit.h"

#include "bytes.h"
#include "new_actor.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <variant>

namespace {

constexpr std::string_view CreditEntry = "KaeporaCredit";
constexpr std::string_view AddedName = "UI_MessageTargetActorName";
constexpr std::string_view ShopChoice = "Shop_SelectItemName";
constexpr std::string_view CurrentScene = "Sequence_CurrentBanc";
constexpr std::string_view SmallKey = "Item_Dungeon_SmallKey";

constexpr std::pair<std::string_view, std::string_view> DungeonActions[] = {
    { "Item_Dungeon_Map", "EventGetDungeonMap" },
    { "Item_Dungeon_Compass", "EventGetDungeonCompass" },
    { "Item_Dungeon_BossKey", "EventGetDungeonBossKey" },
    { SmallKey, "EventGetDungeonSmallKey" },
};

struct Events {
    bfevfl::Flowchart& flow;

    uint16_t Act(std::string_view actorName, std::string_view verb, std::vector<bfevfl::Param> params, uint16_t next) {
        const uint16_t actor = bfevfl::ActorNamed(flow, actorName);
        return bfevfl::Append(flow, { .type = bfevfl::EventType::Action,
                                      .next = next,
                                      .actor = actor,
                                      .verb = bfevfl::Verb(flow.actors[actor].actions, verb),
                                      .params = std::move(params) });
    }

    uint16_t AddOne(std::string_view name, uint16_t next) {
        return Act("GameDataActor", "EventTriggerAddOrSubGameDataInt",
                   { { .key = "GameDataName", .value = std::string(name) },
                     { .key = "Value", .value = int32_t(1) },
                     { .key = "Index", .value = int32_t(-1) } },
                   next);
    }

    uint16_t Set(std::string_view name, const StartValue& value, uint16_t next) {
        if (const auto* choice = std::get_if<Choice>(&value)) {
            return Act("GameDataActor", "EventTriggerSetGameDataEnum",
                       { { .key = "GameDataName", .value = std::string(name) },
                         { .key = "Value", .value = choice->name },
                         { .key = "Index", .value = int32_t(-1) } },
                       next);
        }
        return Act("GameDataActor", "EventTriggerSetGameDataFloat",
                   { { .key = "GameDataName", .value = std::string(name) },
                     { .key = "Index", .value = int32_t(-1) },
                     { .key = "Value", .value = std::get<float>(value) } },
                   next);
    }

    uint16_t IsText(std::string_view name, std::string_view value, uint16_t yes, uint16_t no) {
        const uint16_t actor = bfevfl::ActorNamed(flow, "GameDataActor");
        return bfevfl::Append(flow, { .type = bfevfl::EventType::Switch,
                                      .actor = actor,
                                      .verb = bfevfl::Verb(flow.actors[actor].queries, "EventQueryIsGameDataString64"),
                                      .params = { { .key = "GameDataName", .value = std::string(name) },
                                                  { .key = "Index", .value = int32_t(-1) },
                                                  { .key = "Value", .value = std::string(value) } },
                                      .cases = { { .value = 0, .event = yes }, { .value = 1, .event = no } } });
    }
};

uint16_t LevelCredit(Events& events, const HeldLevel& level, size_t item) {
    uint16_t next = events.Set(level.value, level.items[item].level, bfevfl::NoEvent);
    for (size_t better = item; better-- > 0;) {
        const LevelItem& held = level.items[better];
        next = bfevfl::AskFlag(events.flow, "IsGet." + held.actor, events.Set(level.value, held.level, bfevfl::NoEvent),
                               next);
    }
    return next;
}

uint16_t DungeonAction(Events& events, std::string_view item) {
    const auto action = std::ranges::find(DungeonActions, item, &std::pair<std::string_view, std::string_view>::first);
    return events.Act("GameSystemActor", action->second, { { .key = "IsWaitEnd", .value = true } }, bfevfl::NoEvent);
}

uint16_t CopyCredit(Events& events, const PlannedDungeonItemCopy& copy,
                    const std::map<uint32_t, std::vector<std::string>>& dungeonScenes) {
    const std::string place = copy.counts.substr(0, copy.counts.rfind('.'));
    const auto scenes = dungeonScenes.find(Murmur3(std::string_view(place).substr(place.find('.') + 1)));
    if (scenes == dungeonScenes.end()) {
        throw std::runtime_error(std::format("{}: no scene counts for {}", copy.name, place));
    }
    uint16_t elsewhere = bfevfl::SetFlag(events.flow, copy.counts, bfevfl::NoEvent);
    if (copy.item == SmallKey) {
        elsewhere = events.AddOne(place + ".SmallKeyTotalNum", elsewhere);
        elsewhere = events.AddOne(place + ".SmallKeyNum", elsewhere);
    }
    const uint16_t inPlace = DungeonAction(events, copy.item);
    uint16_t next = elsewhere;
    for (const std::string& scene : std::views::reverse(scenes->second)) {
        next = events.IsText(CurrentScene, scene, inPlace, next);
    }
    return next;
}

enum class Add { None, Named, Shop };

Add AddOf(const bfevfl::Flowchart& flow, const bfevfl::Event& event) {
    if (event.type != bfevfl::EventType::Action) {
        return Add::None;
    }
    const bfevfl::Actor& actor = flow.actors[event.actor];
    const std::string& verb = actor.actions[event.verb];
    if (actor.name == "Npc_EventStarter" &&
        (verb == "EventTriggerShopItemPutInPouch" || verb == "EventTriggerGetItemAtShop")) {
        return Add::Shop;
    }
    if (actor.name == "PouchContentGuestPerformer" && verb == "EventTriggerAddOwnToPouch") {
        return Add::Named;
    }
    if (actor.name != "PouchSystemActor" || verb != "EventTriggerAddOrRemovePouchContent") {
        return Add::None;
    }
    const auto* count = std::get_if<int32_t>(&bfevfl::ParamValue(event, "Num"));
    if (count == nullptr) {
        throw std::runtime_error(std::format("{}'s {} adds no number of items", flow.name, event.name));
    }
    if (*count <= 0) {
        return Add::None;
    }
    const auto* named = std::get_if<bool>(&bfevfl::ParamValue(event, "IsSetMessageTargetActorName"));
    if (named == nullptr || !*named) {
        throw std::runtime_error(std::format("{}'s {} adds an item and names nothing", flow.name, event.name));
    }
    return Add::Named;
}

} // namespace

std::vector<HeldLevel> TakeHeldLevels(GameFile& game, const std::string& packDictionary, byml::Node& pouchRows) {
    // The lift levels in the order lifting ranks them (read in the program at 0x2E8799C).
    constexpr std::string_view Grades[] = { "None", "Low", "Middle", "High" };
    const auto rank = [&](const LevelItem& item) {
        return std::ranges::find(Grades, std::get<Choice>(item.level).name) - std::begin(Grades);
    };
    HeldLevel lift{ .value = "PlayerStatus.LiftGrade" };
    HeldLevel dive{ .value = "PlayerStatus.DiveDepth" };
    std::map<std::string, std::vector<std::string>> namesOf;
    for (byml::Node& row : pouchRows.array) {
        const std::string ability = byml::Text(row, "ExpansionAvility");
        if (ability != "LiftGradeUP" && ability != "DiveDepthUP") {
            continue;
        }
        const std::string name = byml::Text(row, "__RowId");
        const std::string actor = RecordActor(game, packDictionary, name);
        namesOf[actor].push_back(name);
        if (actor == name && ability == "DiveDepthUP") {
            dive.items.push_back({ .actor = name, .level = byml::FloatOf(*byml::Find(row, "DiveDepth")) });
        } else if (actor == name) {
            lift.items.push_back({ .actor = name, .level = Choice{ byml::Text(row, "LiftableGrade") } });
        }
        std::erase_if(row.dict, [](const byml::Entry& entry) {
            return entry.key == "ExpansionAvility" || entry.key == "LiftableGrade" || entry.key == "DiveDepth";
        });
    }
    for (HeldLevel* level : { &lift, &dive }) {
        for (LevelItem& item : level->items) {
            item.names = std::move(namesOf.extract(item.actor).mapped());
        }
    }
    if (!namesOf.empty()) {
        throw std::runtime_error(std::format("{} sets a level by the records of {}, whose own row sets none",
                                             namesOf.begin()->second.front(), namesOf.begin()->first));
    }
    if (const auto unknown = std::ranges::find(lift.items, std::ssize(Grades), rank); unknown != lift.items.end()) {
        throw std::runtime_error(
            std::format("{} lifts at {}, no grade", unknown->actor, std::get<Choice>(unknown->level).name));
    }
    std::ranges::sort(lift.items, std::greater{}, rank);
    std::ranges::sort(dive.items, std::greater{}, [](const LevelItem& item) { return std::get<float>(item.level); });
    return { lift, dive };
}

std::map<uint32_t, std::vector<std::string>> DungeonScenes(GameFile& game) {
    constexpr std::string_view Folder = "Scene/Component/DungeonParam/";
    constexpr std::string_view Suffix = ".game__scene__DungeonParam.bgyml";
    std::map<uint32_t, std::vector<std::string>> scenes;
    for (auto file = game.Files().lower_bound(std::string(Folder));
         file != game.Files().end() && file->first.starts_with(Folder); ++file) {
        if (!file->first.ends_with(Suffix)) {
            continue;
        }
        byml::Document param = byml::Parse(game.Read(file->first));
        if (const byml::Node* target = byml::Find(param.root, "TargetGameData")) {
            const std::string_view path = file->first;
            scenes[uint32_t(target->scalar)].emplace_back(
                path.substr(Folder.size(), path.size() - Folder.size() - Suffix.size()));
        }
    }
    return scenes;
}

void AddCredit(bfevfl::Flowchart& getFlow, std::span<const HeldLevel> levels,
               std::span<const PlannedDungeonItemCopy> copies,
               const std::map<uint32_t, std::vector<std::string>>& dungeonScenes) {
    Events events{ getFlow };
    std::vector<std::pair<std::string_view, uint16_t>> credits;
    for (const HeldLevel& level : levels) {
        for (size_t item = 0; item < level.items.size(); ++item) {
            const uint16_t credit = LevelCredit(events, level, item);
            for (const std::string& name : level.items[item].names) {
                credits.emplace_back(name, credit);
            }
        }
    }
    for (const std::string_view item : DungeonActions | std::views::keys) {
        // The pouch add counts the game's own small key already.
        if (item != SmallKey) {
            credits.emplace_back(item, DungeonAction(events, item));
        }
    }
    for (const PlannedDungeonItemCopy& copy : copies) {
        credits.emplace_back(copy.name, CopyCredit(events, copy, dungeonScenes));
    }
    uint16_t next = bfevfl::NoEvent;
    for (const auto& [name, credit] : std::views::reverse(credits)) {
        next = events.IsText(AddedName, name, credit, next);
    }
    getFlow.entries.push_back({ .name = std::string(CreditEntry), .main = next });
}

void CallCredit(bfevfl::Flowchart& flow) {
    Events events{ flow };
    const size_t gameEvents = flow.events.size();
    bool added = false;
    for (uint16_t index = 0; index < gameEvents; ++index) {
        const Add add = AddOf(flow, flow.events[index]);
        if (add == Add::None) {
            continue;
        }
        uint16_t next = bfevfl::Append(flow, { .type = bfevfl::EventType::Subflow,
                                               .next = flow.events[index].next,
                                               .flowchart = flow.name == GetFlow ? "" : std::string(GetFlow),
                                               .entry = std::string(CreditEntry) });
        if (add == Add::Shop) {
            next = events.Act("GameDataActor", "EventTriggerCopyGameDataString64",
                              { { .key = "SrcGameDataName", .value = std::string(ShopChoice) },
                                { .key = "DstGameDataName", .value = std::string(AddedName) },
                                { .key = "Index", .value = int32_t(-1) },
                                { .key = "SrcIndex", .value = int32_t(-1) } },
                              next);
        }
        flow.events[index].next = next;
        added = true;
    }
    if (!added) {
        throw std::runtime_error(std::format("{} holds no add of an item", flow.name));
    }
}
