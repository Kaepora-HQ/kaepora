#include "mod.h"

#include "bfevfl.h"
#include "byml.h"
#include "bytes.h"
#include "compression.h"
#include "cow_copy.h"
#include "game_file.h"
#include "gate.h"
#include "msbt.h"
#include "new_actor.h"
#include "program_patch.h"
#include "sarc.h"
#include "size_table.h"
#include "sold_count.h"
#include "song_notes.h"
#include "table.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <variant>

static uint64_t ParseHash(const nlohmann::json& json) {
    const std::string text = json.get<std::string>();
    uint64_t hash = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), hash);
    if (error != std::errc() || end != text.data() + text.size()) {
        throw std::runtime_error(std::format("hash \"{}\" is not a 64-bit decimal number", text));
    }
    return hash;
}

static PlannedChest ParseChest(const nlohmann::json& chest) {
    const PlannedChest planned{ .hash = ParseHash(chest.at("hash")),
                                .files = chest.at("files").get<std::vector<std::string>>(),
                                .dropActor = chest.at("drop_actor").get<std::string>() };
    if (planned.files.empty() || planned.dropActor.empty()) {
        throw std::runtime_error("files and drop_actor must not be empty");
    }
    return planned;
}

static PlannedPresence ParsePresence(const nlohmann::json& presence) {
    PlannedPresence planned{ .actor = { .file = presence.at("file").get<std::string>(),
                                        .hash = ParseHash(presence.at("hash")) },
                             .flag = presence.at("flag").get<std::string>() };
    if (planned.actor.file.empty() || planned.flag.empty()) {
        throw std::runtime_error("file and flag must not be empty");
    }
    if (presence.contains("replaces")) {
        planned.replaces = presence.at("replaces").get<std::string>();
    }
    planned.negated = presence.value("negated", false);
    if (planned.replaces && planned.negated) {
        throw std::runtime_error("a presence that replaces another keeps its negation");
    }
    return planned;
}

static PlannedEventText ParseEventText(const nlohmann::json& text) {
    PlannedEventText planned{ .flow = text.at("flow").get<std::string>(),
                              .event = text.at("event").get<std::string>(),
                              .param = text.at("param").get<std::string>(),
                              .text = text.at("text").get<std::string>() };
    if (planned.text.empty()) {
        throw std::runtime_error("text must not be empty");
    }
    return planned;
}

static PlannedEventNumber ParseEventNumber(const nlohmann::json& number) {
    const nlohmann::json& value = number.at("value");
    if (!value.is_number_integer() || value < std::numeric_limits<int32_t>::min() ||
        value > std::numeric_limits<int32_t>::max()) {
        throw std::runtime_error("value must be a whole number");
    }
    return { .flow = number.at("flow").get<std::string>(),
             .event = number.at("event").get<std::string>(),
             .param = number.at("param").get<std::string>(),
             .value = value.get<int32_t>() };
}

// A slot sells an item at a price, or the game's goods actor named by "goods".
static std::variant<ItemSale, GoodsSale> ParseSale(const nlohmann::json& slot) {
    if (slot.contains("goods")) {
        if (slot.contains("item") || slot.contains("price")) {
            throw std::runtime_error("a slot sells goods or an item, not both");
        }
        GoodsSale sale{ .goods = slot.at("goods").get<std::string>() };
        if (sale.goods.empty()) {
            throw std::runtime_error("goods must not be empty");
        }
        return sale;
    }
    const nlohmann::json& price = slot.at("price");
    if (!price.is_number_unsigned() || price > std::numeric_limits<int32_t>::max()) {
        throw std::runtime_error("price must be a whole number of rupees");
    }
    ItemSale sale{ .item = slot.at("item").get<std::string>(), .price = price.get<int32_t>() };
    if (sale.item.empty()) {
        throw std::runtime_error("item must not be empty");
    }
    return sale;
}

static PlannedShopSlot ParseShopSlot(const nlohmann::json& slot) {
    PlannedShopSlot planned{ .slot = slot.at("slot").get<uint32_t>(), .sale = ParseSale(slot) };
    for (const nlohmann::json& keeper : slot.at("shopkeepers")) {
        planned.shopkeepers.push_back(
            { .actor = keeper.at("actor").get<std::string>(), .goodsList = keeper.at("goods_list").get<std::string>() });
    }
    for (const nlohmann::json& shelf : slot.at("shelves")) {
        planned.shelves.push_back({ .file = shelf.at("file").get<std::string>(), .hash = ParseHash(shelf.at("hash")) });
    }
    if (planned.shopkeepers.empty() || planned.shelves.empty()) {
        throw std::runtime_error("shopkeepers and shelves must not be empty");
    }
    return planned;
}

static PlannedActorItem ParseActorItem(const nlohmann::json& entry) {
    PlannedActorItem planned{ .hash = ParseHash(entry.at("hash")),
                              .files = entry.at("files").get<std::vector<std::string>>(),
                              .item = entry.at("item").get<std::string>() };
    if (planned.files.empty() || planned.item.empty()) {
        throw std::runtime_error("files and item must not be empty");
    }
    return planned;
}

static PlannedScheduleEntry ParseScheduleEntry(const nlohmann::json& entry) {
    PlannedScheduleEntry planned{ .file = entry.at("file").get<std::string>(),
                                  .replaces = entry.at("replaces").get<std::string>(),
                                  .flag = entry.at("flag").get<std::string>(),
                                  .talk = entry.at("talk").get<std::string>() };
    if (entry.contains("copy_of")) {
        planned.copyOf = entry.at("copy_of").get<std::string>();
    }
    return planned;
}

static std::string Name(std::string_view flow, std::string_view event, std::string_view param) {
    return std::format("{} {} in {}", event, param, flow);
}

// A rumor opens with the stones' color, their smaller text and code 3:0, and sets the size and color again after a
// page break, as the game's own rumors do in every language.
constexpr std::string_view RumorOpening = "{color:1}{size:80}{3:0:0f0000}";
constexpr std::string_view RumorPageReset = "{size:80}{color:1}";

static constexpr char stoneTable[] = {
#embed "../remake/stones.tsv"
};

static std::set<std::string, std::less<>> PairedStones() {
    std::set<std::string, std::less<>> labels;
    for (const auto& row : ReadTable("remake/stones.tsv", { stoneTable, sizeof stoneTable }, "label\tlocation")) {
        labels.emplace(row[0]);
    }
    return labels;
}

static constexpr char songTable[] = {
#embed "../remake/songs.tsv"
};

// The events by which the places that teach a song hand it over, as flow and event.
static std::set<std::pair<std::string_view, std::string_view>> LessonGifts() {
    std::set<std::pair<std::string_view, std::string_view>> gifts;
    for (const auto& row : ReadTable("remake/songs.tsv", { songTable, sizeof songTable },
                                     "location\tsong\tmelody\tlesson\texamples\tfollows\tline\tgift")) {
        const size_t colon = row[7].find(':');
        gifts.emplace(row[7].substr(0, colon), row[7].substr(colon + 1));
    }
    return gifts;
}

static PlannedStoneText ParseStoneText(const nlohmann::json& stone) {
    static const std::set<std::string, std::less<>> paired = PairedStones();
    const std::string label = stone.at("label").get<std::string>();
    const std::string words = stone.at("text").get<std::string>();
    if (label.empty() || words.empty()) {
        throw std::runtime_error("label and text must not be empty");
    }
    if (!paired.contains(label)) {
        throw std::runtime_error(std::format("{} is not a stone of remake/stones.tsv", label));
    }
    std::string text = std::string(RumorOpening) + words;
    for (const size_t page : std::views::reverse(FindAll(text, msbt::PageTag))) {
        text.insert(page + msbt::PageTag.size(), RumorPageReset);
    }
    return { .label = label, .text = msbt::Encode(text) };
}

static PlannedMessageText ParseMessageText(const nlohmann::json& message) {
    PlannedMessageText planned{ .file = message.at("file").get<std::string>(),
                                .label = message.at("label").get<std::string>(),
                                .text = message.at("text").get<std::string>() };
    if (message.contains("copy_of")) {
        planned.copyOf = message.at("copy_of").get<std::string>();
    }
    planned.after = message.value("after", false);
    if (planned.file.empty() || planned.label.empty() || planned.copyOf == "" || planned.text.empty()) {
        throw std::runtime_error("file, label, copy_of and text must not be empty");
    }
    planned.text = msbt::Encode(planned.text);
    return planned;
}

// A new game starts with up to 20 hearts, as SoH's, and the game holds no more (inferred from the program).
constexpr int32_t MostHearts = 20;

// The dungeon items a copy names its dungeon for, by the kind its name starts with, and the true-or-false member of the
// dungeon's DungeonInfo that the program patch sets for it.
struct DungeonItemKind {
    std::string_view kind;
    std::string_view item;
    std::string_view member;
};
constexpr DungeonItemKind NamedDungeonItems[] = {
    { "Map", "Item_Dungeon_Map", "IsGetMap" },
    { "Compass", "Item_Dungeon_Compass", "IsGetCompass" },
    { "BossKey", "Item_Dungeon_BossKey", "IsGetBossKey" },
    { "SmallKey", "Item_Dungeon_SmallKey", "IsGetSmallKeyOnce" },
};

static PlannedDungeonItemCopy ParseDungeonItemCopy(const std::string& name) {
    const size_t end = name.find('_');
    const auto kind = std::ranges::find(NamedDungeonItems, name.substr(0, end), &DungeonItemKind::kind);
    if (end == std::string::npos || end + 1 == name.size() || kind == std::end(NamedDungeonItems)) {
        throw std::runtime_error(
            std::format("{} is no map, compass, boss key or small key followed by the place it counts for", name));
    }
    return { .name = name,
             .item = std::string(kind->item),
             .counts = std::format("DungeonInfo.{}.{}", name.substr(end + 1), kind->member) };
}

Plan ParsePlan(const nlohmann::json& json) {
    const auto chests = json.at("chests").get<std::vector<nlohmann::json>>();
    const auto texts = json.at("event_texts").get<std::vector<nlohmann::json>>();
    const auto numbers = json.at("event_numbers").get<std::vector<nlohmann::json>>();
    Plan plan;
    for (const auto& [name, value] : json.at("start_values").get<std::map<std::string, nlohmann::json>>()) {
        if (value.is_boolean()) {
            plan.startValues.emplace(name, value.get<bool>());
        } else if (value.is_number_integer() && value >= std::numeric_limits<int32_t>::min() &&
                   value <= std::numeric_limits<int32_t>::max()) {
            plan.startValues.emplace(name, value.get<int32_t>());
        } else if (value.is_object() && value.size() == 1 && value.contains("choice") &&
                   value.at("choice").is_string()) {
            plan.startValues.emplace(name, Choice{ value.at("choice").get<std::string>() });
        } else {
            throw std::runtime_error(std::format(
                "start_values: \"{}\" is not true, false, a whole number or {{\"choice\": a name}}", name));
        }
    }
    const auto stones = json.at("stone_texts").get<std::vector<nlohmann::json>>();
    for (size_t i = 0; i < chests.size(); ++i) {
        try {
            plan.chests.push_back(ParseChest(chests[i]));
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("chests[{}]: {}", i, e.what()));
        }
    }
    std::set<std::tuple<std::string, std::string, std::string>> named;
    for (size_t i = 0; i < texts.size(); ++i) {
        try {
            const PlannedEventText& text = plan.eventTexts.emplace_back(ParseEventText(texts[i]));
            if (!named.emplace(text.flow, text.event, text.param).second) {
                throw std::runtime_error(std::format("{} is listed twice", Name(text.flow, text.event, text.param)));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event_texts[{}]: {}", i, e.what()));
        }
    }
    for (size_t i = 0; i < numbers.size(); ++i) {
        try {
            const PlannedEventNumber& number = plan.eventNumbers.emplace_back(ParseEventNumber(numbers[i]));
            if (!named.emplace(number.flow, number.event, number.param).second) {
                throw std::runtime_error(
                    std::format("{} is listed twice", Name(number.flow, number.event, number.param)));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event_numbers[{}]: {}", i, e.what()));
        }
    }
    if (json.contains("event_expressions")) {
        const auto expressions = json.at("event_expressions").get<std::vector<nlohmann::json>>();
        for (size_t i = 0; i < expressions.size(); ++i) {
            try {
                const PlannedEventExpression& asked = plan.eventExpressions.emplace_back(
                    expressions[i].at("flow").get<std::string>(), expressions[i].at("event").get<std::string>(),
                    expressions[i].at("expression").get<std::string>());
                if (!named.emplace(asked.flow, asked.event, "GameDataName").second) {
                    throw std::runtime_error(
                        std::format("{} is listed twice", Name(asked.flow, asked.event, "GameDataName")));
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("event_expressions[{}]: {}", i, e.what()));
            }
        }
    }
    std::set<std::string> labels;
    for (size_t i = 0; i < stones.size(); ++i) {
        try {
            const PlannedStoneText& stone = plan.stoneTexts.emplace_back(ParseStoneText(stones[i]));
            if (!labels.insert(stone.label).second) {
                throw std::runtime_error(std::format("{} is listed twice", stone.label));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("stone_texts[{}]: {}", i, e.what()));
        }
    }
    const auto messages = json.at("message_texts").get<std::vector<nlohmann::json>>();
    // A message takes one text of its own and one box after it.
    std::set<std::tuple<std::string, std::string, bool>> messageLabels;
    for (size_t i = 0; i < messages.size(); ++i) {
        try {
            const PlannedMessageText& message = plan.messageTexts.emplace_back(ParseMessageText(messages[i]));
            if (!messageLabels.emplace(message.file, message.label, message.after).second) {
                throw std::runtime_error(std::format("{} of {} is listed twice", message.label, message.file));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("message_texts[{}]: {}", i, e.what()));
        }
    }
    const auto shops = json.at("shops").get<std::vector<nlohmann::json>>();
    for (size_t i = 0; i < shops.size(); ++i) {
        try {
            plan.shops.push_back(ParseShopSlot(shops[i]));
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("shops[{}]: {}", i, e.what()));
        }
    }
    plan.startItems = json.at("start_items").get<std::vector<std::string>>();
    const nlohmann::json& hearts = json.at("start_hearts");
    if (!hearts.is_number_integer() || hearts < 1 || hearts > MostHearts) {
        throw std::runtime_error(
            std::format("start_hearts: {} is not a number of hearts from 1 to {}", hearts.dump(), MostHearts));
    }
    plan.startHearts = hearts.get<int32_t>();
    plan.claims = json.at("claims").get<std::vector<std::string>>();
    for (const std::string& claim : plan.claims) {
        if (std::ranges::count(plan.claims, claim) > 1) {
            throw std::runtime_error(std::format("claims: {} is listed twice", claim));
        }
    }
    const auto expressions = json.at("expressions").get<std::vector<nlohmann::json>>();
    for (size_t i = 0; i < expressions.size(); ++i) {
        const PlannedExpression& expression = plan.expressions.emplace_back(
            expressions[i].at("name").get<std::string>(), expressions[i].at("all_of").get<std::vector<std::string>>(),
            expressions[i].value("none_of", std::vector<std::string>()), expressions[i].value("redefines", false));
        if (expression.allOf.empty() && expression.noneOf.empty()) {
            throw std::runtime_error(std::format("expressions[{}]: {} names nothing", i, expression.name));
        }
        if (std::ranges::count(plan.expressions, expression.name, &PlannedExpression::name) > 1) {
            throw std::runtime_error(std::format("expressions[{}]: {} is listed twice", i, expression.name));
        }
    }
    const auto copies = json.at("cow_copies").get<std::vector<nlohmann::json>>();
    for (size_t i = 0; i < copies.size(); ++i) {
        try {
            PlannedCowCopy& copy = plan.cowCopies.emplace_back(copies[i].at("name").get<std::string>());
            for (const nlohmann::json& placed : copies[i].at("placements")) {
                copy.placements.push_back(
                    { .file = placed.at("file").get<std::string>(), .hash = ParseHash(placed.at("hash")) });
            }
            if (std::ranges::count(plan.cowCopies, copy.name, &PlannedCowCopy::name) > 1) {
                throw std::runtime_error(std::format("{} is listed twice", copy.name));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("cow_copies[{}]: {}", i, e.what()));
        }
    }
    if (json.contains("dungeon_item_copies")) {
        const auto names = json.at("dungeon_item_copies").get<std::vector<std::string>>();
        for (size_t i = 0; i < names.size(); ++i) {
            try {
                plan.dungeonItemCopies.push_back(ParseDungeonItemCopy(names[i]));
                if (std::ranges::count(names, names[i]) > 1) {
                    throw std::runtime_error(std::format("{} is listed twice", names[i]));
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("dungeon_item_copies[{}]: {}", i, e.what()));
            }
        }
    }
    plan.smallKeysFitAnyLock = json.value("small_keys_fit_any_lock", false);
    if (const auto named = std::ranges::find(plan.dungeonItemCopies, "Item_Dungeon_SmallKey", &PlannedDungeonItemCopy::item);
        plan.smallKeysFitAnyLock && named != plan.dungeonItemCopies.end()) {
        throw std::runtime_error(std::format(
            "small_keys_fit_any_lock: a plan whose small keys fit any lock names none for its dungeon, as {} does",
            named->name));
    }
    const auto gates = json.at("gates").get<std::vector<nlohmann::json>>();
    std::map<std::pair<std::string, std::string>, std::set<GateAge>> gated;
    for (size_t i = 0; i < gates.size(); ++i) {
        try {
            const std::string age = gates[i].at("age").get<std::string>();
            if (age != "any" && age != "child" && age != "adult") {
                throw std::runtime_error(std::format("{} is no age of any, child or adult", age));
            }
            const PlannedGate& gate = plan.gates.emplace_back(
                gates[i].at("flow").get<std::string>(), gates[i].at("entry").get<std::string>(),
                gates[i].at("claim").get<std::string>(), gates[i].at("item").get<std::string>(),
                age == "any" ? GateAge::Any : age == "child" ? GateAge::Child : GateAge::Adult);
            std::set<GateAge>& ages = gated[{ gate.flow, gate.entry }];
            if (!ages.insert(gate.age).second || (ages.contains(GateAge::Any) && ages.size() > 1)) {
                throw std::runtime_error(std::format("{} in {} takes one gate for any age, or one for a child and "
                                                     "one for an adult",
                                                     gate.entry, gate.flow));
            }
            if (std::ranges::count(plan.claims, gate.claim) == 0) {
                throw std::runtime_error(std::format("{} is no claim of the plan", gate.claim));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("gates[{}]: {}", i, e.what()));
        }
    }
    for (const auto& [entry, ages] : gated) {
        if (ages.size() == 1 && !ages.contains(GateAge::Any)) {
            throw std::runtime_error(std::format("gates: {} in {} takes one gate for any age, or one for a child "
                                                 "and one for an adult",
                                                 entry.second, entry.first));
        }
    }
    if (json.contains("module_copies")) {
        const auto copies = json.at("module_copies").get<std::vector<nlohmann::json>>();
        for (size_t i = 0; i < copies.size(); ++i) {
            try {
                const PlannedModuleCopy& copy = plan.moduleCopies.emplace_back(
                    copies[i].at("file").get<std::string>(), copies[i].at("copy_of").get<std::string>());
                if (std::ranges::count(plan.moduleCopies, copy.file, &PlannedModuleCopy::file) > 1) {
                    throw std::runtime_error(std::format("{} is listed twice", copy.file));
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("module_copies[{}]: {}", i, e.what()));
            }
        }
    }
    const auto modules = json.at("module_texts").get<std::vector<nlohmann::json>>();
    std::set<std::pair<std::string, std::string>> swapped;
    for (size_t i = 0; i < modules.size(); ++i) {
        try {
            const PlannedModuleText& text = plan.moduleTexts.emplace_back(modules[i].at("file").get<std::string>(),
                                                                          modules[i].at("from").get<std::string>(),
                                                                          modules[i].at("to").get<std::string>());
            if (text.from.empty() || text.to.empty()) {
                throw std::runtime_error("from and to must not be empty");
            }
            if (text.to.size() > text.from.size()) {
                throw std::runtime_error(std::format("\"{}\" is longer than \"{}\"", text.to, text.from));
            }
            if (!swapped.emplace(text.file, text.from).second) {
                throw std::runtime_error(std::format("{} in {} is listed twice", text.from, text.file));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("module_texts[{}]: {}", i, e.what()));
        }
    }
    if (json.contains("pack_texts")) {
        const auto packs = json.at("pack_texts").get<std::vector<nlohmann::json>>();
        for (size_t i = 0; i < packs.size(); ++i) {
            try {
                const PlannedPackText& text = plan.packTexts.emplace_back(
                    packs[i].at("pack").get<std::string>(), packs[i].at("member").get<std::string>(),
                    packs[i].at("from").get<std::string>(), packs[i].at("to").get<std::string>());
                if (text.to.size() > text.from.size()) {
                    throw std::runtime_error(std::format("\"{}\" is longer than \"{}\"", text.to, text.from));
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("pack_texts[{}]: {}", i, e.what()));
            }
        }
    }
    const auto nexts = json.at("event_nexts").get<std::vector<nlohmann::json>>();
    std::set<std::pair<std::string, std::string>> sent;
    for (size_t i = 0; i < nexts.size(); ++i) {
        try {
            const nlohmann::json& to = nexts[i].at("next");
            const PlannedEventNext& next = plan.eventNexts.emplace_back(
                nexts[i].at("flow").get<std::string>(), nexts[i].at("event").get<std::string>(),
                to.is_null() ? std::nullopt : std::optional(to.get<std::string>()));
            if (!sent.emplace(next.flow, next.event).second) {
                throw std::runtime_error(std::format("{} in {} is listed twice", next.event, next.flow));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event_nexts[{}]: {}", i, e.what()));
        }
    }
    const auto entries = json.at("event_entries").get<std::vector<nlohmann::json>>();
    std::set<std::pair<std::string, std::string>> started;
    for (size_t i = 0; i < entries.size(); ++i) {
        try {
            const PlannedEventEntry& entry = plan.eventEntries.emplace_back(entries[i].at("flow").get<std::string>(),
                                                                            entries[i].at("entry").get<std::string>(),
                                                                            entries[i].at("event").get<std::string>());
            if (!started.emplace(entry.flow, entry.entry).second) {
                throw std::runtime_error(std::format("{} in {} is listed twice", entry.entry, entry.flow));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event_entries[{}]: {}", i, e.what()));
        }
    }
    if (json.contains("event_writes")) {
        const auto writes = json.at("event_writes").get<std::vector<nlohmann::json>>();
        for (size_t i = 0; i < writes.size(); ++i) {
            try {
                plan.eventWrites.emplace_back(writes[i].at("flow").get<std::string>(),
                                              writes[i].at("event").get<std::string>(),
                                              writes[i].at("flag").get<std::string>());
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("event_writes[{}]: {}", i, e.what()));
            }
        }
    }
    const auto casts = json.at("cast_names").get<std::vector<nlohmann::json>>();
    std::set<std::pair<std::string, std::string>> renamed;
    for (size_t i = 0; i < casts.size(); ++i) {
        try {
            const PlannedCastName& cast = plan.castNames.emplace_back(casts[i].at("flow").get<std::string>(),
                                                                      casts[i].at("actor").get<std::string>(),
                                                                      casts[i].at("name").get<std::string>());
            if (!renamed.emplace(cast.flow, cast.actor).second) {
                throw std::runtime_error(std::format("{} in {} is listed twice", cast.actor, cast.flow));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("cast_names[{}]: {}", i, e.what()));
        }
    }
    const auto castleEntries = json.at("castle_entries_removed").get<std::vector<nlohmann::json>>();
    for (size_t i = 0; i < castleEntries.size(); ++i) {
        try {
            plan.castleEntriesRemoved.push_back(castleEntries[i].at("file").get<std::string>());
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("castle_entries_removed[{}]: {}", i, e.what()));
        }
    }
    const auto scheduleEntries = json.at("schedule_entries").get<std::vector<nlohmann::json>>();
    for (size_t i = 0; i < scheduleEntries.size(); ++i) {
        try {
            plan.scheduleEntries.push_back(ParseScheduleEntry(scheduleEntries[i]));
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("schedule_entries[{}]: {}", i, e.what()));
        }
    }
    if (json.contains("forced_steps")) {
        const auto forced = json.at("forced_steps").get<std::vector<nlohmann::json>>();
        for (size_t i = 0; i < forced.size(); ++i) {
            try {
                plan.forcedSteps.emplace_back(forced[i].at("quest").get<std::string>(),
                                              forced[i].at("step").get<std::string>(),
                                              forced[i].at("flag").get<std::string>());
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("forced_steps[{}]: {}", i, e.what()));
            }
        }
    }
    plan.openingSkipped = json.at("opening_skipped").get<bool>();
    plan.cutscenesSkipped = json.at("cutscenes_skipped").get<bool>();
    for (const auto& [key, list] : { std::pair{ "skulltulas", &plan.skulltulas },
                                     std::pair{ "loose_items", &plan.looseItems } }) {
        const auto entries = json.at(key).get<std::vector<nlohmann::json>>();
        for (size_t i = 0; i < entries.size(); ++i) {
            try {
                list->push_back(ParseActorItem(entries[i]));
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("{}[{}]: {}", key, i, e.what()));
            }
        }
    }
    const auto presences = json.at("presences").get<std::vector<nlohmann::json>>();
    std::set<std::pair<std::string, uint64_t>> placed;
    for (size_t i = 0; i < presences.size(); ++i) {
        try {
            const PlannedPresence& presence = plan.presences.emplace_back(ParsePresence(presences[i]));
            if (!placed.emplace(presence.actor.file, presence.actor.hash).second) {
                throw std::runtime_error(
                    std::format("actor {} in {} is listed twice", presence.actor.hash, presence.actor.file));
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("presences[{}]: {}", i, e.what()));
        }
    }
    if (json.contains("moved_ocarinas")) {
        plan.movedOcarinas = json.at("moved_ocarinas").get<std::vector<std::string>>();
        for (size_t i = 0; i < plan.movedOcarinas.size(); ++i) {
            const std::string& ocarina = plan.movedOcarinas[i];
            if (!IsOcarina(ocarina) || std::ranges::count(plan.movedOcarinas, ocarina) > 1) {
                throw std::runtime_error(
                    std::format("moved_ocarinas[{}]: {} is no ocarina, or is listed twice", i, ocarina));
            }
        }
    }
    return plan;
}

using byml::Find;
using byml::FindOrAdd;
using byml::FloatOf;

static byml::Node* FindHash(byml::Node& array, uint64_t hash) {
    const auto found = std::ranges::find_if(array.array, [&](byml::Node& item) {
        const byml::Node* itemHash = Find(item, "Hash");
        return itemHash != nullptr && itemHash->scalar == hash;
    });
    return found == array.array.end() ? nullptr : &*found;
}

static byml::Node& Actor(byml::Node& placement, uint64_t hash) {
    byml::Node* actors = Find(placement, "Actors");
    byml::Node* actor = actors == nullptr ? nullptr : FindHash(*actors, hash);
    if (actor == nullptr) {
        throw std::runtime_error("no actor in the file has this hash");
    }
    return *actor;
}

static bool SetGyaml(byml::Node& placed, const std::string& actor) {
    byml::Node* gyaml = Find(placed, "Gyaml");
    if (gyaml == nullptr || gyaml->type != byml::Type::String) {
        throw std::runtime_error("the actor has no Gyaml");
    }
    return std::exchange(gyaml->string, actor) != actor;
}

// Items whose own actor is a pickup that the game places loose. Fire Arrows are not one: their pickup's tag makes
// taking it move the lake's Fire Arrows quest on, so it stays only at the lake, where the game places it.
constexpr std::array<std::string_view, 2> LoosePickups = { "Obj_Heart_Container", "Obj_Heart_Piece" };

static constexpr char shopGoodsTable[] = {
#embed "../remake/shop_goods.tsv"
};

// How the model of an item sold from goods of its own stands in the pose a shop plays for it, in millimeters.
struct GoodsModel {
    int32_t bottom;
    int32_t top;
    int32_t width;
    int32_t reach;
};

// A row of remake/shop_goods.tsv: the game's goods actor that sells the item, or the model of goods of its own.
using ShopGoods = std::variant<std::string, GoodsModel>;

static const ShopGoods& Goods(std::string_view item) {
    static const std::map<std::string, ShopGoods, std::less<>> rows = [] {
        std::map<std::string, ShopGoods, std::less<>> rows;
        for (const auto& row : ReadTable("remake/shop_goods.tsv", { shopGoodsTable, sizeof shopGoodsTable },
                                         "item\tgoods\tpose\tbottom\ttop\twidth\treach")) {
            if (!row[1].empty()) {
                rows.emplace(row[0], std::string(row[1]));
                continue;
            }
            std::array<int32_t, 4> millimeters{};
            for (size_t i = 0; i < millimeters.size(); ++i) {
                const std::string_view cell = row[3 + i];
                const auto [end, error] = std::from_chars(cell.data(), cell.data() + cell.size(), millimeters[i]);
                if (error != std::errc() || end != cell.data() + cell.size()) {
                    throw std::runtime_error(std::format("remake/shop_goods.tsv: {} has no model", row[0]));
                }
            }
            const auto [bottom, top, width, reach] = millimeters;
            rows.emplace(row[0], GoodsModel{ bottom, top, width, reach });
        }
        return rows;
    }();
    const auto goods = rows.find(item);
    if (goods == rows.end()) {
        throw std::runtime_error(std::format("remake/shop_goods.tsv has no row for {}", item));
    }
    return goods->second;
}

// The tallest of the game's own goods on a shop's shelf, the potions, and the farthest any reaches from the upright
// through its origin, the bombchus, in millimeters, as their shop poses stand them.
constexpr double TallestGoods = 561;
constexpr double LongestReach = 395;
// The smallest of those goods, the heart, by the larger of its height and its width, in millimeters, and the most the
// game raises any of its goods for a shelf, the masks.
constexpr double SmallestGoods = 318;
constexpr double MostRaised = 1.4;

// Moves a placed actor up by the height, in meters, or down where the height is negative.
static void MoveUp(byml::Node& placed, double height) {
    byml::Node* translate = Find(placed, "Translate");
    if (translate == nullptr || translate->array.size() != 3) {
        throw std::runtime_error("the actor has no Translate");
    }
    byml::Node& y = translate->array[1];
    y.scalar = std::bit_cast<uint32_t>(float(FloatOf(y) + height));
}

// A song's note stands on a shelf in the rupee's pose, Pose_Common, which is the rupee's bind pose: the rupee's row in
// remake/shop_goods.tsv, measured in that pose, gives its ActorInfo bounds. So the bounds in the song's row measure the
// note.
static GoodsModel NoteGoods(byml::Node& songRow) {
    const auto at = [&](std::string_view corner, std::string_view axis) {
        return FloatOf(Value(Value(songRow, corner), axis)) * 1000;
    };
    const float side = std::max(std::abs(at("ModelAabbMin", "X")), std::abs(at("ModelAabbMax", "X")));
    const float depth = std::max(std::abs(at("ModelAabbMin", "Z")), std::abs(at("ModelAabbMax", "Z")));
    return { .bottom = int32_t(std::lround(at("ModelAabbMin", "Y"))),
             .top = int32_t(std::lround(at("ModelAabbMax", "Y"))),
             .width = int32_t(std::lround(at("ModelAabbMax", "X") - at("ModelAabbMin", "X"))),
             .reach = int32_t(std::lround(std::hypot(side, depth))) };
}

// The game's goods rest the lowest point of their pose on their shelf's origin, so the shelf rises by what hangs below
// it. Every shelf stands upright.
static void StandOnShelf(byml::Node& shelf, const GoodsModel& model) {
    const double height = model.top - model.bottom;
    const double raised = std::max(1.0, std::min(MostRaised, SmallestGoods / std::max<double>(height, model.width)));
    const double scale = std::min({ TallestGoods / height, LongestReach / model.reach, raised });
    MoveUp(shelf, -scale * model.bottom / 1000);
    if (scale != 1) {
        const byml::Node size{ .type = byml::Type::Float, .scalar = std::bit_cast<uint32_t>(float(scale)) };
        FindOrAdd(shelf, "Scale", byml::Type::Array).array = { size, size, size };
    }
}

constexpr std::string_view QuantitySign = "Shop_Board_Bundle_";

// A row with no BundleActorNum gives one thing, as the token's and the Deku Seed's do. A rupee's row holds its worth
// there, which is no count of things on the shelf.
static uint32_t Quantity(byml::Node& pouchRow) {
    const byml::Node* bundle = Find(pouchRow, "BundleActorNum");
    const byml::Node* category = Find(pouchRow, "PouchCategory");
    return bundle == nullptr || (category != nullptr && category->string == "Rupee") ? 1 : uint32_t(bundle->scalar);
}

// Takes the actors out of the scene with every mention of them, wherever the file holds it: an entry of any list that
// is one of their hashes, or a dict that holds one directly, such as the actor or a link to it. A list emptied so goes
// from its dict, as the game writes no empty list of links.
static void Unplace(byml::Node& node, const std::vector<uint64_t>& hashes) {
    const auto isHash = [&](const byml::Node& value) {
        return value.type == byml::Type::UInt64 && std::ranges::find(hashes, value.scalar) != hashes.end();
    };
    if (node.type == byml::Type::Array) {
        std::erase_if(node.array, [&](const byml::Node& item) {
            return isHash(item) || std::ranges::any_of(item.dict, isHash, &byml::Entry::value);
        });
        for (byml::Node& item : node.array) {
            Unplace(item, hashes);
        }
    } else if (node.type == byml::Type::Dict) {
        std::vector<std::string> emptied;
        for (byml::Entry& entry : node.dict) {
            const bool held = !entry.value.array.empty();
            Unplace(entry.value, hashes);
            if (held && entry.value.array.empty()) {
                emptied.push_back(entry.key);
            }
        }
        std::erase_if(node.dict, [&](const byml::Entry& entry) {
            return std::ranges::find(emptied, entry.key) != emptied.end();
        });
    }
}

// The game's single goods have no quantity sign. Returns whether the scene changed.
static bool ShowQuantity(const GameFile& game, byml::Node& placement, uint64_t shelf, uint32_t quantity) {
    std::vector<uint64_t> signs;
    if (byml::Node* links = Find(Actor(placement, shelf), "Links")) {
        for (byml::Node& link : links->array) {
            const uint64_t linked = Find(link, "Dst")->scalar;
            if (Find(Actor(placement, linked), "Gyaml")->string.starts_with(QuantitySign)) {
                signs.push_back(linked);
            }
        }
    }
    if (signs.empty()) {
        return false;
    }
    if (quantity > 1) {
        const std::string sign = std::format("{}{:02}", QuantitySign, quantity);
        if (!game.Files().contains(std::format("Pack/Actor/{}.pack.zs", sign))) {
            throw std::runtime_error(std::format("the game has no quantity sign for {}", quantity));
        }
        bool changed = false;
        for (const uint64_t hash : signs) {
            std::string& gyaml = Find(Actor(placement, hash), "Gyaml")->string;
            changed |= gyaml != sign;
            gyaml = sign;
        }
        return changed;
    }
    Unplace(placement, signs);
    return true;
}

// A shop sells the game's goods at their base price in this table, the row's BuyingPrice, plus the slot's
// PriceOffset.
static int32_t BasePrice(byml::Node& pouchActorInfo, const std::string& goodsActor) {
    byml::Node* price = Find(Row(pouchActorInfo, goodsActor), "BuyingPrice");
    if (price == nullptr || price->type != byml::Type::Int) {
        throw std::runtime_error(std::format("{} has no BuyingPrice for {}", PouchActorInfoPath, goodsActor));
    }
    return int32_t(uint32_t(price->scalar));
}

// Each shopkeeper's actor pack holds its own copy of the goods list it sells from.
struct ShopPack {
    sarc::Files files;
    std::map<std::string, byml::Document> goodsLists;

    byml::Node& GoodsList(const std::string& goodsList) {
        const std::string name = std::format("Component/ShopParam/{}.game__component__ShopParam.bgyml", goodsList);
        auto list = goodsLists.find(name);
        if (list == goodsLists.end()) {
            const auto file = files.find(name);
            if (file == files.end()) {
                throw std::runtime_error(std::format("the shopkeeper's pack has no {}", name));
            }
            list = goodsLists.emplace(name, byml::Parse(file->second)).first;
        }
        return list->second.root;
    }
};

constexpr int32_t UnlimitedStock = -1;
// A slot sells its goods stock times a day from each shopkeeper, or as often as Link likes at UnlimitedStock. A gate
// on the slot's release and a discount were for the game's own goods there, so the slot takes the gate given, or none,
// and no discount.
static void SetGoods(byml::Node& goodsList, uint32_t slot, const std::string& goodsActor, int32_t priceOffset,
                     int32_t stock, const std::optional<std::string>& gate) {
    byml::Node* list = Find(goodsList, "GoodsList");
    if (list == nullptr || slot >= list->array.size()) {
        throw std::runtime_error(std::format("the goods list has no slot {}", slot));
    }
    byml::Node& goods = list->array[slot];
    FindOrAdd(goods, "Actor", byml::Type::String).string = WorkPath(goodsActor);
    FindOrAdd(goods, "PriceOffset", byml::Type::Int).scalar = uint32_t(priceOffset);
    FindOrAdd(goods, "StockNum", byml::Type::Int).scalar = uint32_t(stock);
    byml::Node* release = gate ? &FindOrAdd(goods, "Release", byml::Type::Dict) : Find(goods, "Release");
    if (release != nullptr) {
        const byml::Node checked{ .type = byml::Type::Bool, .scalar = gate.has_value() };
        const byml::Node named{ .type = byml::Type::String, .string = gate.value_or("") };
        *release = { .type = byml::Type::Dict,
                     .dict = { { .key = "IsCheckReleaseGameData", .value = checked },
                               { .key = "ReleaseGameData", .value = named } } };
    }
    if (byml::Node* discounts = Find(goods, "ConditionalPriceOffsetList")) {
        discounts->array.clear();
    }
}

// The game counts a slot's sales per shopkeeper actor, so a stock of 1 alone lets each shopkeeper sell the item once.
struct SoldOnce {
    std::string count;
    std::vector<std::string> otherCounts;
    std::optional<std::string> gate;
};

static SoldOnce SellOnce(const PlannedShopSlot& slot, const Shopkeeper& keeper) {
    SoldOnce copy{ .count = SoldCount(keeper.actor, slot.slot) };
    for (const Shopkeeper& other : slot.shopkeepers) {
        if (other.actor != keeper.actor) {
            copy.otherCounts.push_back(SoldCount(other.actor, slot.slot));
        }
    }
    if (!copy.otherCounts.empty()) {
        copy.gate = std::format("Kaepora_UnsoldByOtherShopkeepers.{}.{}_Exp", keeper.actor, slot.slot);
    }
    return copy;
}

// A chest gives its Dynamic.Drop__DropActor. One without it gives a refill of what Link is lowest on, so the item is
// added, in key order as the game's dicts are. One with a Drop__DropActor_Substitute gives that instead to Link who
// owns its Drop__CheckActor, so the substitute takes the item too. Returns whether the actor changed.
static bool SetItem(byml::Node& chest, const std::string& item) {
    byml::Node* dynamic = Find(chest, "Dynamic");
    if (dynamic == nullptr) {
        throw std::runtime_error("the chest's actor has no Dynamic values");
    }
    const std::string dropActor = "Drop__DropActor";
    FindOrAdd(*dynamic, dropActor, byml::Type::String);
    bool changed = false;
    for (const std::string& key : { dropActor, std::string("Drop__DropActor_Substitute") }) {
        byml::Node* value = Find(*dynamic, key);
        if (value == nullptr) {
            continue;
        }
        if (value->type != byml::Type::String) {
            throw std::runtime_error(std::format("the chest's Dynamic.{} is not a string", key));
        }
        changed |= value->string != item;
        value->string = item;
    }
    return changed;
}

// A Gold Skulltula drops its Dynamic.Drop__DropActor in place of the token its drop table names.
static bool SetDrop(byml::Node& skulltula, const std::string& dropActor) {
    const byml::Node* gyaml = Find(skulltula, "Gyaml");
    if (gyaml == nullptr || gyaml->string != "Enemy_Skulltula_Gold") {
        throw std::runtime_error("the actor is not a Gold Skulltula");
    }
    byml::Node& dynamic = FindOrAdd(skulltula, "Dynamic", byml::Type::Dict);
    byml::Node& drop = FindOrAdd(dynamic, "Drop__DropActor", byml::Type::String);
    if (drop.type != byml::Type::String) {
        throw std::runtime_error("the skulltula's Dynamic.Drop__DropActor is not a string");
    }
    return std::exchange(drop.string, dropActor) != dropActor;
}

constexpr std::string_view TokenItem = "Item_Token_Gold";

// Adds the row in __RowId order, the order of the game's actor tables.
static void AddRow(byml::Node& table, const byml::Node& row) {
    const auto at = std::ranges::lower_bound(table.array, RowId(row), {}, RowId);
    if (at != table.array.end() && RowId(*at) == RowId(row)) {
        throw std::runtime_error(std::format("the game already has an actor {}", RowId(row)));
    }
    table.array.insert(at, row);
}

// The Fairy Bow's and the Fairy Slingshot's rows, by the item's name and by the actor name the game counts each by,
// and the small container of each. The pouch add treats any row that lists actors to fill as a bag's: it raises the
// limit the row names and fills each listed actor to it. It asks for the list in the row of the name its caller gives
// and reads the rest from the row of the actor name. A shop asks for the container before it sells arrows or seeds.
constexpr std::array<std::pair<std::string_view, std::string_view>, 4> WeaponContainers{ {
    { "Item_Range_Bow", "Item_Quiver_Small" },
    { "Weapon_Range_Bow", "Item_Quiver_Small" },
    { "Item_Range_SlingShot", "Item_BulletBag_Small" },
    { "Weapon_Range_SlingShot", "Item_BulletBag_Small" },
} };

// The kinds of container that come in a small, a medium and a large size. A bigger one lists the small one of its kind
// too, so it brings the small one when it comes first, which shops and the rolling Goron ask for.
constexpr std::array<std::string_view, 5> ContainerKinds{ "Quiver", "BulletBag", "BombBag", "StickBag", "NutBag" };

static void BringContainers(byml::Node& pouchActorInfo) {
    for (const std::string_view kind : ContainerKinds) {
        for (const std::string_view size : { "Medium", "Large" }) {
            const std::string bigger = std::format("Item_{}_{}", kind, size);
            byml::Node* listed = Find(Row(pouchActorInfo, bigger), "ExpansionMaxNumActor");
            if (listed == nullptr) {
                throw std::runtime_error(std::format("{}: {} has no ExpansionMaxNumActor", PouchActorInfoPath, bigger));
            }
            listed->string += "," + WorkPath(std::format("Item_{}_Small", kind));
        }
    }
    for (const auto& [weapon, container] : WeaponContainers) {
        byml::Node fills = Row(pouchActorInfo, container);
        byml::Node& row = Row(pouchActorInfo, weapon);
        for (const char* key :
             { "MaxNumGameData", "AfterExpansionMaxNum", "IsItemStockMaxIfGet", "ExpansionMaxNumActor" }) {
            const byml::Node* value = Find(fills, key);
            if (value == nullptr) {
                throw std::runtime_error(std::format("{}: {} has no {}", PouchActorInfoPath, container, key));
            }
            FindOrAdd(row, key, value->type) = *value;
        }
        FindOrAdd(row, "ExpansionMaxNumActor", byml::Type::String).string += "," + WorkPath(container);
    }
}

// The Items page and the item wheel show the Ice Arrow slot when the actor of the first pouch row labeled IceArrow,
// leaving out bundles and derived equipment, is held. The game keeps rows of one label in no fixed order, so the rows a
// mod adds can bring any of them first. The game labels its row of the bow drawn with a plain arrow IceArrow, and that
// row names the Fairy Bow.
static void LabelBowRowAsBow(byml::Node& pouchActorInfo) {
    Value(Row(pouchActorInfo, "Pouch_Range_BowAndArrow_Normal"), "AssignableItem").string = "Bow";
}

// A new game starts with the defaults this list gives every saved value.
constexpr std::string_view GameDataListPath = "GameData/GameDataList.Product.110.byml.zs";

// The game data list's table and node type for each kind of start value, in the order of StartValue's types.
static constexpr std::tuple<std::string_view, byml::Type, std::string_view> startValueKinds[] = {
    { "Bool", byml::Type::Bool, "a true-or-false value" },
    { "Int", byml::Type::Int, "a whole number" },
    { "Float", byml::Type::Float, "a number with a fraction" },
    { "Enum", byml::Type::UInt, "a choice of names" },
    { "String64", byml::Type::String, "a name" },
};

// A saved value's hash: its name's, or for a value the save names only by its hash, that hash as 0x and eight hex
// digits.
static uint32_t ValueHash(std::string_view name) {
    uint32_t hash = 0;
    const char* end = name.data() + name.size();
    if (name.size() == 10 && name.starts_with("0x") && std::from_chars(name.data() + 2, end, hash, 16).ptr == end) {
        return hash;
    }
    return Murmur3(name);
}

// A whole number may also start an unsigned value of the list, if it is not below zero.
static byml::Node& StartValueEntry(byml::Node& data, const std::string& name, const StartValue& value) {
    const auto& [kind, type, words] = startValueKinds[value.index()];
    const auto entryIn = [&](std::string_view table, byml::Type expected) -> byml::Node* {
        byml::Node* values = Find(data, table);
        byml::Node* entry = values == nullptr ? nullptr : FindHash(*values, ValueHash(name));
        const byml::Node* defaultValue = entry == nullptr ? nullptr : Find(*entry, "DefaultValue");
        return defaultValue == nullptr || defaultValue->type != expected ? nullptr : entry;
    };
    if (byml::Node* entry = entryIn(kind, type)) {
        return *entry;
    }
    if (const int32_t* whole = std::get_if<int32_t>(&value)) {
        if (byml::Node* entry = entryIn("UInt", byml::Type::UInt)) {
            if (*whole < 0) {
                throw std::runtime_error(
                    std::format("start value \"{}\" is a whole number of 0 or more in the list", name));
            }
            return *entry;
        }
    }
    throw std::runtime_error(std::format("start value \"{}\" is not {} in the list", name, words));
}

static byml::Node StartedDefault(byml::Node& entry, const std::string& name, const StartValue& value) {
    byml::Node started = *Find(entry, "DefaultValue");
    std::visit(
        [&]<typename T>(const T& v) {
            if constexpr (std::is_same_v<T, std::string>) {
                started.string = v;
            } else if constexpr (std::is_same_v<T, Choice>) {
                const byml::Node* choices = Find(entry, "Values");
                started.scalar = Murmur3(v.name);
                if (choices == nullptr ||
                    std::ranges::find(choices->array, started.scalar, &byml::Node::scalar) == choices->array.end()) {
                    throw std::runtime_error(std::format("start value \"{}\" has no choice {}", name, v.name));
                }
            } else if constexpr (std::is_same_v<T, float>) {
                started.scalar = std::bit_cast<uint32_t>(v);
            } else {
                started.scalar = uint32_t(v);
            }
        },
        value);
    return started;
}

static std::string Shown(const StartValue& value) {
    return std::visit(
        []<typename T>(const T& v) {
            if constexpr (std::is_same_v<T, Choice>) {
                return v.name;
            } else if constexpr (std::is_same_v<T, std::string>) {
                return std::format("\"{}\"", v);
            } else {
                return std::format("{}", v);
            }
        },
        value);
}

static std::string Text(byml::Node& row, std::string_view key) {
    const byml::Node* value = Find(row, key);
    return value == nullptr ? "" : value->string;
}

static bool IsTrue(byml::Node& row, std::string_view key) {
    const byml::Node* value = Find(row, key);
    return value != nullptr && value->scalar != 0;
}

static std::vector<std::string> Actors(byml::Node& row, std::string_view key) {
    const std::string paths = Text(row, key);
    std::vector<std::string> actors;
    if (paths.empty()) {
        return actors;
    }
    for (const auto path : std::views::split(paths, ',')) {
        actors.push_back(WorkPathActor(std::string_view(path.begin(), path.end())));
    }
    return actors;
}

// As in the game, a container never lowers a limit.
static int32_t RaiseLimit(byml::Node& container, std::map<std::string, StartValue>& values) {
    const auto limit = values.try_emplace("PouchContentMaxNum." + Text(container, "MaxNumGameData"), 0).first;
    limit->second =
        std::max(std::get<int32_t>(limit->second), int32_t(Value(container, "AfterExpansionMaxNum").scalar));
    return std::get<int32_t>(limit->second);
}

// A container that comes with another find has no get scene of its own.
static void Bring(byml::Node& rows, const std::string& container, std::map<std::string, StartValue>& values) {
    values["IsGet." + container] = true;
    values[std::format("PouchData.{}.StockNum", container)] = 1;
    RaiseLimit(Row(rows, container), values);
}

// Adds to a count a find adds to, up to its limit.
static void AddUpTo(std::map<std::string, StartValue>& values, const std::string& count, int32_t added, int32_t limit) {
    int32_t& held = std::get<int32_t>(values.try_emplace(count, 0).first->second);
    held = std::min(held + added, limit);
}

// A rupee counts its own find and adds its worth in green rupees, the unit of its bundle, to the rupees held, up to
// the wallet's limit. The start holds at least the child's wallet, which the start sequence gives a new game anyway.
static void AddRupees(byml::Node& rows, byml::Node& row, const std::string& actor,
                      std::map<std::string, StartValue>& values) {
    values["IsGet." + actor] = true;
    values["HavePlayedGetEvent." + actor] = true;
    const byml::Node* unit = Find(row, "BundleActor");
    byml::Node& green = unit == nullptr ? row : Row(rows, WorkPathActor(unit->string));
    const int32_t limit = RaiseLimit(Row(rows, WorkPathActor(Text(green, "SmallBagActor"))), values);
    AddUpTo(values, "PlayerStatus.CurrentRupee", int32_t(Value(row, "BundleActorNum").scalar), limit);
}

// A bundle counts its own find and its ammunition's, and adds the ammunition up to what its container holds, none
// when the start holds no container. Sticks and nuts bring their small bag.
static void AddBundle(byml::Node& rows, byml::Node& row, const std::string& actor,
                      std::map<std::string, StartValue>& values) {
    values["IsGet." + actor] = true;
    const std::string ammunition = WorkPathActor(Text(row, "BundleActor"));
    byml::Node& ammunitionRow = Row(rows, ammunition);
    if (IsTrue(ammunitionRow, "IsAbleToGetBagIfGet")) {
        Bring(rows, WorkPathActor(Text(ammunitionRow, "SmallBagActor")), values);
    }
    values["IsGet." + ammunition] = true;
    values["HavePlayedGetEvent." + ammunition] = true;
    if (const auto limit = values.find("PouchContentMaxNum." + Text(ammunitionRow, "MaxNumGameData"));
        limit != values.end()) {
        AddUpTo(values, std::format("PouchData.{}.StockNum", ammunition), int32_t(Value(row, "BundleActorNum").scalar),
                std::get<int32_t>(limit->second));
    }
}

// A bottle takes the first of the five slots no bottle holds and counts one in that slot's pouch count, and a filled
// one puts its content there.
static void AddBottle(byml::Node& row, std::map<std::string, StartValue>& values) {
    for (const char slot : std::string_view("ABCDE")) {
        const std::string bottle = std::format("PlayerStatus.AssignableItem.BottleInfo.Bottle{}", slot);
        if (values.try_emplace(bottle + ".IsValid", true).second) {
            values[std::format("PouchData.Bottle{}.StockNum", slot)] = 1;
            if (const std::string content = Text(row, "BottleItem"); !content.empty()) {
                values[bottle + ".BottleItem"] = Choice{ content };
            }
            return;
        }
    }
    throw std::runtime_error("the start already holds five bottles");
}

// A whole number the save names only by its hash, to which a find of a Piece of Heart adds one (measured in two
// finds). What else it counts is not known.
constexpr std::string_view PieceOfHeartCount = "0x0e34c167";

// The life and the magic a new game's start sequence sets after the list's defaults.
struct StartLife {
    int32_t hearts = 0;
    int32_t magic = 0;
};

// The magic meter a find brings: ten times its row's MPMax. A first item whose row holds 24
// brought 240 (measured in four finds), and the gift of doubled magic, whose row holds 48, 480 (measured).
constexpr int32_t MagicPerRowPoint = 10;

// What a find of the actor leaves in the save, as the game's pouch add writes it from the actor's row in
// PouchActorInfo. A find also names a container in CurrentExpansionActor_<kind>. With those empty, a new game's rupee
// and bomb counters show their limits and a bomb comes out (seen in the game), so a start leaves them empty.
static void AddFind(byml::Node& rows, const std::string& actor, std::map<std::string, StartValue>& values,
                    StartLife& life) {
    byml::Node& row = Row(rows, actor);
    const std::string deal = Text(row, "PouchSpecialDeal");
    // A cure the pouch does not keep refills what a new game starts with full, and its find writes only its played
    // flag (measured for the Large Magic Jar).
    if (deal == "NotPushToPouch" && Text(row, "PouchCategory") == "CureItem") {
        values["HavePlayedGetEvent." + actor] = true;
        return;
    }
    if (Text(row, "PouchCategory") == "Rupee") {
        AddRupees(rows, row, actor, values);
        return;
    }
    if (Find(row, "BundleActor") != nullptr) {
        AddBundle(rows, row, actor, values);
        return;
    }
    values["IsGet." + actor] = true;
    values["HavePlayedGetEvent." + actor] = true;
    if (deal == "Bottle") {
        AddBottle(row, values);
        return;
    }
    if (deal == "HeartContainer") {
        ++life.hearts;
        return;
    }
    // A lesson writes only the song's two records (measured in eight pairs of saves around lessons), and the list holds
    // no pouch count for a song.
    if (deal == "Melody") {
        return;
    }
    if (const byml::Node* most = Find(row, "FixedMaxNum")) {
        AddUpTo(values, std::format("PouchData.{}.StockNum", actor), 1, int32_t(most->scalar));
    } else {
        values[std::format("PouchData.{}.StockNum", actor)] = 1;
    }
    if (deal == "Ocarina") {
        values["PlayerStatus.EquipOcarina"] = actor;
    } else if (deal == "Gauntlet") {
        values["PlayerStatus.EquipHandArmor"] = actor;
    } else if (deal == "HeartPiece") {
        values[std::string(PieceOfHeartCount)] = 1;
    } else if (deal != "None" && deal != "GoronGauntlet" && deal != "AgonyStone" && deal != "TokenGold" &&
               deal != "GlassTruth" && deal != "FairyBlessMP" && deal != "FairyBlessMPDouble") {
        throw std::runtime_error(std::format("its PouchSpecialDeal is {}, which a start does not write", deal));
    }
    if (const std::string ability = Text(row, "ExpansionAvility"); ability == "LiftGradeUP") {
        values["PlayerStatus.LiftGrade"] = Choice{ Text(row, "LiftableGrade") };
    } else if (ability == "DiveDepthUP") {
        values["PlayerStatus.DiveDepth"] = FloatOf(Value(row, "DiveDepth"));
    } else if (ability == "MPMaxUP") {
        life.magic = std::max(life.magic, MagicPerRowPoint * int32_t(Value(row, "MPMax").scalar));
    } else if (!ability.empty()) {
        throw std::runtime_error(std::format("its ExpansionAvility is {}, which a start does not write", ability));
    }
    const std::string kind = Text(row, "MaxNumGameData");
    if (kind.empty()) {
        return;
    }
    if (IsTrue(row, "PouchStockable")) {
        if (IsTrue(row, "IsAbleToGetBagIfGet")) {
            Bring(rows, WorkPathActor(Text(row, "SmallBagActor")), values);
        }
        const auto limit = values.find("PouchContentMaxNum." + kind);
        if (limit == values.end()) {
            throw std::runtime_error(std::format("it goes into a {} bag, which the start does not hold", kind));
        }
        values[std::format("PouchData.{}.StockNum", actor)] = limit->second;
        return;
    }
    const int32_t limit = RaiseLimit(row, values);
    if (!IsTrue(row, "IsItemStockMaxIfGet")) {
        return;
    }
    const std::vector<std::string> onlyIfHeld = Actors(row, "ActorFullOnlyIfIsGetWhenGetBag");
    for (const std::string& filled : Actors(row, "ExpansionMaxNumActor")) {
        if (!IsTrue(Row(rows, filled), "PouchStockable")) {
            Bring(rows, filled, values);
        } else if (std::ranges::find(onlyIfHeld, filled) == onlyIfHeld.end() || values.contains("IsGet." + filled)) {
            values["IsGet." + filled] = true;
            values[std::format("PouchData.{}.StockNum", filled)] = limit;
        }
    }
}

// The kinds of value a mod adds to the game data list.
enum class Added { Key, Bool };

// What a save keeps of each value it holds.
constexpr uint64_t SavedValueSize = 8;

static uint64_t HashOf(byml::Node& value) {
    return Value(value, "Hash").scalar;
}

// Adds the value where the list keeps its kind, and grows the list's save sizes by what the save keeps of it. A
// per-actor key is no record of its save's table: it lies past the table, among the keys in hash order, so it grows the
// save's size and the size of all saves, and the table's end stays. A Bool is a record of its save's table, after the
// list's Bools, so it also moves the end of the save's table and the offset of all saves. That is the layout the game's
// own two lists keep (measured on .100 and .110).
static void Add(byml::Node& list, Added kind, byml::Node value) {
    byml::Node& meta = Value(list, "MetaData");
    const uint64_t save = Value(value, "SaveFileIndex").scalar;
    std::vector<byml::Node*> grown = { &Value(meta, "SaveDataSize").array.at(save), &Value(meta, "AllDataSaveSize") };
    switch (kind) {
    case Added::Key: {
        std::vector<byml::Node>& keys = Value(Value(list, "Data"), "Bool64bitKey").array;
        keys.insert(std::ranges::lower_bound(keys, HashOf(value), {}, HashOf), std::move(value));
        break;
    }
    case Added::Bool:
        Value(Value(list, "Data"), "Bool").array.push_back(std::move(value));
        grown.push_back(&Value(meta, "SaveDataOffsetPos").array.at(save));
        grown.push_back(&Value(meta, "AllDataSaveOffset"));
        break;
    }
    for (byml::Node* size : grown) {
        size->scalar += SavedValueSize;
    }
}

// The reset type the game gives every loose spot's key.
constexpr uint64_t LooseSpotResetType = 24;

// The first of MetaData's save files, slot_NN/progress.sav, where the game keeps every per-actor key.
constexpr uint64_t ProgressSave = 0;

// The reset type the game gives its own once-only flags, which a Bool of the mod's own takes too.
constexpr uint64_t OnceOnlyResetType = 8;

// A Bool of the mod's own, as the game keeps its own once-only flags: false in a new game, kept in the progress save.
static byml::Node ClaimBool(uint32_t hash) {
    byml::Node entry{ .type = byml::Type::Dict };
    FindOrAdd(entry, "DefaultValue", byml::Type::Bool).scalar = 0;
    FindOrAdd(entry, "Hash", byml::Type::UInt).scalar = hash;
    FindOrAdd(entry, "ResetTypeValue", byml::Type::Int).scalar = OnceOnlyResetType;
    FindOrAdd(entry, "SaveFileIndex", byml::Type::Int).scalar = ProgressSave;
    return entry;
}

// The operations of a saved expression that the mod's own expressions use. The game lists them in postfix order, and
// IntAbove compares the Int it names with the Constant that follows it.
constexpr uint64_t ReadBool = 0;
constexpr uint64_t And = 3;
constexpr uint64_t Or = 4;
constexpr uint64_t Not = 5;
constexpr uint64_t ReadExpression = 10;
constexpr uint64_t Constant = 16;
constexpr uint64_t IntAbove = 19;

static byml::Node Expression(uint32_t hash, const std::vector<std::vector<uint64_t>>& operations) {
    byml::Node entry{ .type = byml::Type::Dict };
    FindOrAdd(entry, "Hash", byml::Type::UInt).scalar = hash;
    FindOrAdd(entry, "ResetTypeValue", byml::Type::Int).scalar = 0;
    FindOrAdd(entry, "SaveFileIndex", byml::Type::Int).scalar = uint32_t(-1);
    std::vector<byml::Node>& values = FindOrAdd(entry, "Values", byml::Type::Array).array;
    for (const std::vector<uint64_t>& operation : operations) {
        byml::Node& words = values.emplace_back(byml::Node{ .type = byml::Type::Array });
        for (const uint64_t word : operation) {
            words.array.push_back({ .type = byml::Type::UInt64, .scalar = word });
        }
    }
    return entry;
}

static byml::Node NoneSoldExpression(uint32_t hash, const std::vector<std::string>& counts) {
    std::vector<std::vector<uint64_t>> operations;
    for (const std::string& count : counts) {
        operations.push_back({ IntAbove, Murmur3(count) });
        operations.push_back({ Constant, 0 });
    }
    operations.insert(operations.end(), counts.size() - 1, { Or });
    operations.push_back({ Not });
    return Expression(hash, operations);
}

// A loose spot's key, as the game gives every loose spot's.
static byml::Node LooseSpotKey(uint64_t hash) {
    byml::Node key{ .type = byml::Type::Dict };
    FindOrAdd(key, "Hash", byml::Type::UInt64).scalar = hash;
    FindOrAdd(key, "ResetTypeValue", byml::Type::Int).scalar = LooseSpotResetType;
    FindOrAdd(key, "SaveFileIndex", byml::Type::Int).scalar = ProgressSave;
    return key;
}

// A new game starts with each start value as its default. Each count of a shop slot sold once takes reset type 0 in
// place of the game's 2, the type that the game's data has a day change reset. An entry's reset type and every default
// but a String64's sit inside the entry. A String64's default is a name in the list's string table, which holds none of
// the item names a start writes, so each such name grows the list. A taken pickup stays taken by the key its spot has
// in the list, so each loose spot the list has no key for gets one. Each claim is a Bool of the mod's own, under a name
// no value of the list has. Gives nothing when the list stays the game's.
static std::optional<std::string> GameDataList(GameFile& game, const std::string& dictionary,
                                               const std::map<std::string, StartValue>& values,
                                               const std::vector<SoldOnce>& soldOnce,
                                               const std::vector<PlannedActorItem>& looseItems,
                                               const std::vector<std::string>& claims,
                                               const std::vector<PlannedExpression>& expressions) {
    try {
        byml::Document list = byml::Parse(Decompress(game.Read(std::string(GameDataListPath)), dictionary));
        byml::Node* data = Find(list.root, "Data");
        if (data == nullptr) {
            throw std::runtime_error("the list has no Data");
        }
        for (const auto& [name, value] : values) {
            byml::Node& entry = StartValueEntry(*data, name, value);
            byml::Node& defaultValue = *Find(entry, "DefaultValue");
            const byml::Node started = StartedDefault(entry, name, value);
            if (started == defaultValue) {
                throw std::runtime_error(
                    std::format("start value \"{}\" is already {} by default", name, Shown(value)));
            }
            defaultValue = started;
        }
        for (const SoldOnce& copy : soldOnce) {
            byml::Node* ints = Find(*data, "Int");
            byml::Node* entry = ints == nullptr ? nullptr : FindHash(*ints, Murmur3(copy.count));
            byml::Node* reset = entry == nullptr ? nullptr : Find(*entry, "ResetTypeValue");
            if (reset == nullptr || reset->type != byml::Type::Int) {
                throw std::runtime_error(
                    std::format("\"{}\" is not a count with a reset type in the list", copy.count));
            }
            reset->scalar = 0;
            if (copy.gate) {
                Value(*data, "BoolExp").array.push_back(NoneSoldExpression(Murmur3(*copy.gate), copy.otherCounts));
            }
        }
        bool keyed = false;
        std::vector<byml::Node>& keys = Value(*data, "Bool64bitKey").array;
        for (const PlannedActorItem& loose : looseItems) {
            if (!std::ranges::binary_search(keys, loose.hash, {}, HashOf)) {
                Add(list.root, Added::Key, LooseSpotKey(loose.hash));
                keyed = true;
            }
        }
        for (const std::string& claim : claims) {
            const uint32_t hash = Murmur3(claim);
            for (byml::Entry& table : data->dict) {
                if (FindHash(table.value, hash) != nullptr) {
                    throw std::runtime_error(
                        std::format("claim \"{}\" has the hash of a value in {}", claim, table.key));
                }
            }
            Add(list.root, Added::Bool, ClaimBool(hash));
        }
        // An expression is no value of a save, so the saves keep their layout.
        for (const PlannedExpression& expression : expressions) {
            const uint32_t hash = Murmur3(expression.name);
            byml::Node* redefined = expression.redefines ? FindHash(Value(*data, "BoolExp"), hash) : nullptr;
            if (expression.redefines && redefined == nullptr) {
                throw std::runtime_error(
                    std::format("expression \"{}\" is no expression of the game", expression.name));
            }
            for (byml::Entry& table : data->dict) {
                if (!expression.redefines && FindHash(table.value, hash) != nullptr) {
                    throw std::runtime_error(
                        std::format("expression \"{}\" has the hash of a value in {}", expression.name, table.key));
                }
            }
            std::vector<std::vector<uint64_t>> operations;
            for (const auto& [names, negated] :
                 { std::pair{ &expression.allOf, false }, { &expression.noneOf, true } }) {
                for (const std::string& name : *names) {
                    const uint32_t named = Murmur3(name);
                    if (FindHash(Value(*data, "Bool"), named) != nullptr) {
                        operations.push_back({ ReadBool, named });
                    } else if (FindHash(Value(*data, "BoolExp"), named) != nullptr) {
                        operations.push_back({ ReadExpression, named });
                    } else {
                        throw std::runtime_error(
                            std::format("expression \"{}\" names \"{}\", which is no true-or-false value or expression",
                                        expression.name, name));
                    }
                    if (negated) {
                        operations.push_back({ Not });
                    }
                }
            }
            operations.insert(operations.end(), expression.allOf.size() + expression.noneOf.size() - 1, { And });
            byml::Node defined = Expression(hash, operations);
            if (redefined != nullptr) {
                Value(*redefined, "Values") = std::move(Value(defined, "Values"));
            } else {
                Value(*data, "BoolExp").array.push_back(std::move(defined));
            }
        }
        if (values.empty() && soldOnce.empty() && !keyed && claims.empty() && expressions.empty()) {
            return std::nullopt;
        }
        return byml::Write(list);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", GameDataListPath, e.what()));
    }
}

// The game data list's table, Bool or BoolExp, of each flag a presence or a query can name, by the hash of its name.
static std::map<uint32_t, std::string_view> Flags(GameFile& game, const std::string& dictionary,
                                                  const std::vector<std::string>& claims,
                                                  const std::vector<PlannedExpression>& expressions) {
    byml::Document list = byml::Parse(Decompress(game.Read(std::string(GameDataListPath)), dictionary));
    byml::Node* data = Find(list.root, "Data");
    std::map<uint32_t, std::string_view> flags;
    for (const std::string_view table : { "Bool", "BoolExp" }) {
        byml::Node* values = data == nullptr ? nullptr : Find(*data, table);
        if (values == nullptr) {
            throw std::runtime_error(std::format("{} has no {} values", GameDataListPath, table));
        }
        for (byml::Node& value : values->array) {
            if (const byml::Node* hash = Find(value, "Hash"); hash != nullptr) {
                flags.emplace(uint32_t(hash->scalar), table);
            }
        }
    }
    for (const std::string& claim : claims) {
        flags.emplace(Murmur3(claim), "Bool");
    }
    for (const PlannedExpression& expression : expressions) {
        flags.emplace(Murmur3(expression.name), "BoolExp");
    }
    return flags;
}

static void CheckFlag(const std::map<uint32_t, std::string_view>& flags, std::string_view flag) {
    if (!flags.contains(Murmur3(flag))) {
        throw std::runtime_error(
            std::format("\"{}\" is not a true-or-false value or expression in the game data list", flag));
    }
}

// The game data actor's queries whose one string parameter names a flag, each with the table it looks the name up in.
// Given a name the table lacks, the expression query gives no answer and its switch repeats the last one (read in the
// program).
constexpr std::string_view AsksValue = "EventQueryIsGameDataBool";
constexpr std::string_view AsksExpression = "EventQueryIsGameDataBoolExp";
static constexpr std::tuple<std::string_view, std::string_view, std::string_view> flagQueries[] = {
    { AsksValue, "Bool", "a true-or-false value" },
    { AsksExpression, "BoolExp", "a true-or-false expression" },
};

static void CheckFlagName(const bfevfl::Flowchart& flow, std::string_view eventName, std::string_view text,
                          const std::map<uint32_t, std::string_view>& flags) {
    const bfevfl::Event& event = flow.events[bfevfl::EventIndex(flow, eventName)];
    if (event.type != bfevfl::EventType::Switch || flow.actors[event.actor].name != "GameDataActor") {
        return;
    }
    const std::string& query = flow.actors[event.actor].queries[event.verb];
    const auto flag = flags.find(Murmur3(text));
    for (const auto& [name, table, words] : flagQueries) {
        if (query == name && (flag == flags.end() || flag->second != table)) {
            throw std::runtime_error(
                std::format("{} asks for {}, and the game data list has none named \"{}\"", name, words, text));
        }
    }
}

// The game's expression questions name no index.
static void AskExpression(bfevfl::Flowchart& flow, const PlannedEventExpression& asked) {
    bfevfl::Event& event = flow.events[bfevfl::EventIndex(flow, asked.event)];
    if (event.type != bfevfl::EventType::Switch || flow.actors[event.actor].name != "GameDataActor" ||
        flow.actors[event.actor].queries[event.verb] != AsksValue) {
        throw std::runtime_error(std::format("the event is no {}", AsksValue));
    }
    std::vector<std::string>& queries = flow.actors[event.actor].queries;
    auto query = std::ranges::find(queries, AsksExpression);
    if (query == queries.end()) {
        query = queries.emplace(queries.end(), AsksExpression);
    }
    event.verb = uint16_t(query - queries.begin());
    event.params = { { .key = "GameDataName", .value = asked.expression } };
}

constexpr std::string_view BindAction = "EventTriggerModelBind";
constexpr std::string_view PlayAction = "EventPlayAS";

// Holds up the flow's actor at the index as the game holds up an item it binds to a locator: after each bind, the actor
// plays its Rotate_GetDemo, which turns it in its hold-up pose, with the parameters of Zelda's scene in the Temple of
// Time that does so for the Light Arrows. A flow that plays an animation of its own on the actor keeps it as it is.
static void HoldUp(bfevfl::Flowchart& flow, uint16_t index) {
    std::vector<std::string>& actions = flow.actors[index].actions;
    const auto bind = std::ranges::find(actions, BindAction);
    if (bind == actions.end() || std::ranges::find(actions, PlayAction) != actions.end()) {
        return;
    }
    const auto binds = uint16_t(bind - actions.begin());
    const auto plays = uint16_t(actions.size());
    actions.emplace_back(PlayAction);
    for (uint16_t i = 0, count = uint16_t(flow.events.size()); i < count; ++i) {
        const bfevfl::Event& event = flow.events[i];
        if (event.type != bfevfl::EventType::Action || event.actor != index || event.verb != binds) {
            continue;
        }
        flow.events[i].next =
            bfevfl::Append(flow, { .type = bfevfl::EventType::Action,
                                   .next = event.next,
                                   .actor = index,
                                   .verb = plays,
                                   .params = { { .key = "Partial", .value = std::string() },
                                               { .key = "IsAllSlot", .value = false },
                                               { .key = "ForceFadeInFrame", .value = -1.0f },
                                               { .key = "IsAnimeDriven", .value = false },
                                               { .key = "IsWaitEnd", .value = false },
                                               { .key = "ASName", .value = std::string("Rotate_GetDemo") } } });
    }
}

constexpr std::string_view EventSettingPath = "RSDB/EventSetting.Product.111.rstbl.byml.zs";
// Each event's row there names the flows it may call, in SubFlowList.
constexpr std::string_view AnalyzedEventPath = "RSDB/GameAnalyzedEventInfo.Product.111.rstbl.byml.zs";

// The event flow the game loads under the name: its update's copy, numbered by version, where it has one.
static std::string FlowPath(GameFile& game, const std::string& name) {
    const std::string stem = std::format("Event/EventFlow/{}.", name);
    std::string path = stem + "bfevfl.zs";
    std::string newest;
    for (auto file = game.Files().lower_bound(stem); file != game.Files().end() && file->first.starts_with(stem);
         ++file) {
        const std::string_view rest = std::string_view(file->first).substr(stem.size());
        const std::string version(rest.substr(0, rest.find('.')));
        if (!version.empty() && std::ranges::all_of(version, [](char c) { return c >= '0' && c <= '9'; }) &&
            rest.substr(version.size()) == ".bfevfl.zs" &&
            std::pair(version.size(), version) > std::pair(newest.size(), newest)) {
            newest = version;
            path = file->first;
        }
    }
    return path;
}

static byml::Node& ScheduleEntry(byml::Node& schedule, std::string_view flag) {
    if (byml::Node* entries = Find(schedule, "ConditionalSchedule"); entries != nullptr) {
        const auto entry =
            std::ranges::find(entries->array, flag, [](byml::Node& e) { return Text(e, "ConditionFlag"); });
        if (entry != entries->array.end()) {
            return *entry;
        }
    }
    throw std::runtime_error("the schedule has no such entry");
}

static byml::Node& TalkEvent(byml::Node& entry) {
    if (byml::Node* events = Find(entry, "EventEntry"); events != nullptr) {
        const auto talk = std::ranges::find(events->array, "game__aischedule__OnPlayerTalk",
                                            [](byml::Node& e) { return Text(e, "$type"); });
        if (talk != events->array.end()) {
            return *talk;
        }
    }
    throw std::runtime_error("the entry has no talk");
}

constexpr std::string_view ParticipantSchedules = "Pack/AIScheduleParam.pack.zs";

static byml::Node ParticipantDefault(GameFile& game, const std::string& packDictionary, const std::string& path) {
    const sarc::Files pack = sarc::Parse(Decompress(game.Read(std::string(ParticipantSchedules)), packDictionary));
    const auto file = pack.find(path);
    if (file == pack.end()) {
        throw std::runtime_error(std::format("{} has no {}", ParticipantSchedules, path));
    }
    byml::Document schedule = byml::Parse(file->second);
    byml::Node* entry = Find(schedule.root, "DefaultSchedule");
    if (entry == nullptr) {
        throw std::runtime_error(std::format("{} has no default entry", path));
    }
    return std::move(*entry);
}

static std::map<std::string, std::string> EditedSchedules(GameFile& game, const std::string& packDictionary,
                                                          const std::vector<PlannedScheduleEntry>& edits,
                                                          const std::map<uint32_t, std::string_view>& flags) {
    byml::Document talks = byml::Parse(Decompress(game.Read(std::string(EventSettingPath))));
    std::map<std::string, byml::Document> schedules;
    for (const PlannedScheduleEntry& planned : edits) {
        try {
            auto schedule = schedules.find(planned.file);
            if (schedule == schedules.end()) {
                schedule = schedules.emplace(planned.file, byml::Parse(game.Read(planned.file))).first;
            }
            byml::Node& entry = ScheduleEntry(schedule->second.root, planned.replaces);
            if (planned.copyOf) {
                byml::Node copied = ParticipantDefault(game, packDictionary, *planned.copyOf);
                for (const char* key : { "ActionSchedule", "EventEntry" }) {
                    byml::Node* value = Find(copied, key);
                    if (value == nullptr) {
                        throw std::runtime_error(
                            std::format("the default entry of {} has no {}", *planned.copyOf, key));
                    }
                    FindOrAdd(entry, key, value->type) = std::move(*value);
                }
            }
            CheckFlag(flags, planned.flag);
            if (std::ranges::find(talks.root.array, planned.talk,
                                  [](byml::Node& row) { return Text(row, "__RowId"); }) == talks.root.array.end()) {
                throw std::runtime_error(std::format("\"{}\" is not a row of {}", planned.talk, EventSettingPath));
            }
            Find(entry, "ConditionFlag")->string = planned.flag;
            Find(TalkEvent(entry), "EventName")->string =
                std::format("Work/Event/EventSetting/{}.engine__event__EventSettingParam.gyml", planned.talk);
        } catch (const std::exception& e) {
            throw std::runtime_error(
                std::format("schedule entry on \"{}\" in {}: {}", planned.replaces, planned.file, e.what()));
        }
    }
    std::map<std::string, std::string> written;
    for (const auto& [path, schedule] : schedules) {
        written.emplace(path, byml::Write(schedule));
    }
    return written;
}

// Link takes a bomb out of the bag only when the bomb's lift grade is at most his, as he lifts a rock. A bomb's grade
// is Low, which a child reaches only with a strength item. At None, the bombchu's grade, a child with no strength
// takes a bomb out and breaks a wall with it. Each of these packs holds a copy of the bomb's lift file, and which copy
// the game loads is not known. In the three bomb flower packs the fruit's own lift file builds on this one and states
// Low itself, so a bomb flower still takes the bracelet's strength.
constexpr std::string_view BombLiftFile = "Component/LiftableParam/Item_Bomb.game__component__LiftableParam.bgyml";
constexpr std::array<std::string_view, 5> BombLiftPacks{
    "Pack/Actor/Item_Bomb.pack.zs",
    "Pack/Actor/Npc_Hylia_ImperialSoldier_Bomb.pack.zs",
    "Pack/Actor/Obj_BombFlower_A_01.pack.zs",
    "Pack/Actor/Obj_BombFlower_A_04.pack.zs",
    "Pack/Actor/Obj_BombFlower_Fruit_For_Break_Obj_DeathMtTrail_BrokenRock_A_01.pack.zs",
};

static void LiftAtNone(std::string& lift) {
    byml::SetRootUInt(lift, "LiftGrade", Murmur3("Low"), Murmur3("None"));
}

// Each edit keeps its file's size, so the pack keeps the size its size table entry was made for.
static std::string EditedPack(GameFile& game, const std::string& dictionary, std::string_view path,
                              std::string_view member, const std::function<void(std::string&)>& edit) {
    try {
        sarc::Files pack = sarc::Parse(Decompress(game.Read(std::string(path)), dictionary));
        const auto file = pack.find(std::string(member));
        if (file == pack.end()) {
            throw std::runtime_error(std::format("the pack has no {}", member));
        }
        edit(file->second);
        return sarc::Write(pack, sarc::ActorPackAlignment);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", path, e.what()));
    }
}

// Once the castle quest is complete, the last entry of a blocking Kokiri's schedule holds over the entry whose talk
// lets Link by, and its own talk never does, while the wall beside him stands as long as his blocker value holds.
// Without that entry, a Link who meets Zelda first finds the Kokiri with the talk that lets him by, and past him the
// other entries hold as in the game.
constexpr std::string_view CastleCondition = "Goto_HyruleCastle_IsCompleted_Exp";

// The file shrinks, so it still fits its size table entry.
static std::string ScheduleWithoutCastleEntry(GameFile& game, const std::string& path) {
    try {
        byml::Document schedule = byml::Parse(game.Read(path));
        byml::Node* entries = Find(schedule.root, "ConditionalSchedule");
        byml::Node* condition =
            entries == nullptr || entries->array.empty() ? nullptr : Find(entries->array.back(), "ConditionFlag");
        if (condition == nullptr || condition->string != CastleCondition) {
            throw std::runtime_error(std::format("the last entry is not the one for {}", CastleCondition));
        }
        entries->array.pop_back();
        return byml::Write(schedule);
    } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", path, e.what())); }
}

// Volvagia's first warp lands Link in Kakariko on an event that only this movie holds. The skip patch ends a movie
// under the loading screen, and an arrival event that nothing holds leaves the loading screen up for good.
constexpr std::string_view KakarikoArrivalMovie =
    "Event/EventSetting/EventSettingComponentList/Dm_Kakariko_0025.engine__event__EventSettingComponentList.bgyml";
constexpr std::string_view DisableSkip =
    "?Event/EventSetting/EventSettingComponent/SkipSetting/DisableSkip.engine__event__SkipSetting.bgyml";

static std::string UnskippableKakarikoArrivalMovie(GameFile& game) {
    try {
        byml::Document list = byml::Parse(game.Read(std::string(KakarikoArrivalMovie)));
        byml::Node* components = Find(list.root, "Components");
        if (components == nullptr) {
            throw std::runtime_error("the list has no components");
        }
        FindOrAdd(*components, "SkipSetting", byml::Type::String).string = DisableSkip;
        return byml::Write(list);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", KakarikoArrivalMovie, e.what()));
    }
}

// The Items tab's one trade item spot shows the first item of its list that Link holds, but an adult skips a child's
// items (main+0xa6ef20). The game lists the adult items first, so a child who holds one sees it there, gray, and cannot
// use his own. A timed delivery's spoil removes the first held item of the same list, whatever the age
// (main+0x33a8d30), so the three deliveries stay ahead of the child's items.
constexpr std::string_view PouchTable = "UI/Pouch/PouchTable/PouchTable.game__ui__PouchTable.bgyml";
constexpr std::string_view TradeItemSpot = "Pa_ItemIcon_23";
constexpr std::array<std::string_view, 6> FirstTradeItems{ "Item_OddMushroom", "Item_EyeballFrog", "Item_EyeDrop",
                                                           "Item_AlarmCucco",  "Item_ZeldaLetter", "Item_WeirdEgg" };

static std::string PouchTableWithFirstTradeItems(GameFile& game) {
    try {
        byml::Document table = byml::Parse(game.Read(std::string(PouchTable)));
        byml::Node* spots = Find(table.root, "ItemArray");
        if (spots == nullptr) {
            throw std::runtime_error("there is no ItemArray");
        }
        const auto spot =
            std::ranges::find(spots->array, TradeItemSpot, [](byml::Node& entry) { return Text(entry, "BtnName"); });
        byml::Node* items = spot == spots->array.end() ? nullptr : Find(*spot, "Actor");
        if (items == nullptr) {
            throw std::runtime_error(std::format("there is no {} with items", TradeItemSpot));
        }
        auto next = items->array.begin();
        for (const std::string_view item : FirstTradeItems) {
            const auto at = std::ranges::find(next, items->array.end(), item,
                                              [](byml::Node& entry) { return Text(entry, "ActorShort"); });
            if (at == items->array.end()) {
                throw std::runtime_error(std::format("{} does not list {}", TradeItemSpot, item));
            }
            std::rotate(next, at, at + 1);
            ++next;
        }
        return byml::Write(table);
    } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", PouchTable, e.what())); }
}

// Adult Link becomes a child by putting the Master Sword back. This logic module takes the sword's interaction away
// while the expression it names is false, and the game names the Forest Temple's quest complete. Every adult has
// AllSage past Ready: the first pull's last scene writes its Step01, and it never goes back.
constexpr std::string_view PedestalModule = "Logic/Market_Adult_Prefab_89da.logic.module.ainb";
constexpr std::string_view ForestTempleDone = "SageOfForest_IsCompleted_Exp";
constexpr std::string_view FirstPullDone = "AllSage_IsAfter_Ready_Exp";

// Kakariko's gate up Death Mountain is two shutters. The first module makes the one that slides open on the guard's
// flag, which he sets when he takes Zelda's Letter, while the Fire stone's quest is before DeathMtTrailIn. The second
// makes one that stands open while the quest is after KakarikoVillageLetter, and a child passes that step without the
// letter. Ganon's quest is Complete only after his last blow, which no save holds, and no step follows Complete, so the
// first shutter stands in every state a save can hold and the second never.
constexpr std::string_view OpenGateModule = "Logic/KakarikoVillage_Child_OpenGate_Prefab_1fcc.logic.module.ainb";
constexpr std::string_view GateCloseModule = "Logic/KakarikoVillage_Child_GateClose_Prefab_6b8b.logic.module.ainb";
constexpr struct {
    std::string_view module, from, to;
} GateSwaps[] = { { OpenGateModule, "Work/Challenge/Get_StoneOfFire.game__challenge__Challenge.gyml",
                    "Work/Challenge/Defeat_Ganon.game__challenge__Challenge.gyml" },
                  { OpenGateModule, "DeathMtTrailIn", "Complete" },
                  { GateCloseModule, "KakarikoVillageLetter", "Complete" } };

// A logic module names each string once, in its string pool, as a .bgyml file does in its BYML string table, and both
// are stored uncompressed. A shorter string ends in NUL bytes where the longer one stood, so the file keeps its size
// and its size table entry.
static void SwapString(std::string& file, std::string_view from, std::string_view to) {
    if (!file.starts_with("AIB ") && !file.starts_with("YB")) {
        throw std::runtime_error("it is not a logic module or a BYML file");
    }
    const std::string whole = std::format("{}{}{}", '\0', from, '\0');
    const size_t at = file.find(whole);
    if (at == std::string::npos || file.find(whole, at + 1) != std::string::npos) {
        throw std::runtime_error(std::format("the file does not name \"{}\" once", from));
    }
    std::string padded(to);
    padded.resize(from.size(), '\0');
    file.replace(at + 1, padded.size(), padded);
}

// A pot, grass or a crate that draws a Deku Nut gives a Green Rupee in its place while the nut's row of the drop
// rules' DropUnlockCondition names a value that is false, and a pot before a boss passes the nut over. The game's row
// waits for the Deku Tree's quest past GoInside, which the first walk into the Deku Tree writes after its scene, and
// SoH's rules count nuts from pots before that. Every seed starts the Deku Tree scene's played flag true. The rules'
// string table stays in order.
constexpr std::string_view DropRules = "GameParameter/DropGlobalParam/Default.game__drop__DropGlobalParam.bgyml";
constexpr std::string_view NutsLocked = "Get_StoneOfForest_IsAfter_GoInside_Exp";
constexpr std::string_view NutsUnlocked = "HavePlayedEvent.Dm_Deku_0000";

// The lost dog waits for the flag Kakariko's gate guard sets when he takes Zelda's Letter, and SoH's rules let a child
// bring him home at night from the start. His quest's row waits for the flag, and a row that waits on nothing starts
// Ready. The first module makes the three lost Richards only while the flag holds. The second takes away the Richard
// beside his owner, and the two areas in which she chases him, only while it holds. Both read the field's arrival value
// instead, which every seed starts true.
constexpr std::string_view QuestTable = "RSDB/Challenge.Product.111.rstbl.byml.zs";
constexpr std::string_view LostDogQuest = "Work/Challenge/SubEvent_FindRichard.game__challenge__Challenge.gyml";
constexpr std::string_view LetterShown = "Npc_Hylia_Soldier_003_GateOpen";
constexpr std::string_view FieldArrived = "HyruleField_ArriveEntrance";
constexpr std::string_view LostDogModules[] = { "Logic/HrlMarket_Child_Dog_Prefab_7574.logic.module.ainb",
                                                "Logic/Market_Child_Prefab_f3a2.logic.module.ainb" };

static std::string EditedQuestTable(GameFile& game, const std::vector<PlannedForcedStep>& forcedSteps,
                                    const std::map<uint32_t, std::string_view>& flags) {
    try {
        byml::Document table = byml::Parse(Decompress(game.Read(std::string(QuestTable))));
        const auto row = [&](std::string_view quest) {
            return std::ranges::find(table.root.array, quest, [](byml::Node& entry) { return Text(entry, "__RowId"); });
        };
        const auto dog = row(LostDogQuest);
        if (dog == table.root.array.end() || Text(*dog, "DependFlagName") != LetterShown) {
            throw std::runtime_error(std::format("{} does not wait for {}", LostDogQuest, LetterShown));
        }
        std::erase_if(dog->dict, [](const byml::Entry& entry) { return entry.key == "DependFlagName"; });
        for (const PlannedForcedStep& forced : forcedSteps) {
            try {
                const auto quest = row(std::format("Work/Challenge/{}.game__challenge__Challenge.gyml", forced.quest));
                if (quest == table.root.array.end()) {
                    throw std::runtime_error("the table has no such quest");
                }
                std::vector<byml::Node>& steps = Find(*quest, "Steps")->array;
                const auto step =
                    std::ranges::find(steps, forced.step, [](byml::Node& entry) { return Text(entry, "Name"); });
                if (step == steps.end()) {
                    throw std::runtime_error("the quest has no such step");
                }
                byml::Node* follows = Find(*step, "ForceProgressGameData");
                if (!follows->string.empty()) {
                    throw std::runtime_error(std::format("the step already moves on once {} holds", follows->string));
                }
                CheckFlag(flags, forced.flag);
                follows->string = forced.flag;
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("{} of {}: {}", forced.step, forced.quest, e.what()));
            }
        }
        return byml::Write(table);
    } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", QuestTable, e.what())); }
}

// A new game's start sequence. It sets life, its limit and the magic meter after the game data list's defaults, so a
// start of other than three hearts, or that holds a Heart Container or an item that brings magic, sets the sequence's
// own numbers.
constexpr std::string_view StartSequence = "Sequence/SetPouchAndStatusForGameStart.module.ainb";
constexpr int32_t LifePerHeart = 4;
constexpr int32_t ShippedLife = 3 * LifePerHeart;
constexpr int32_t ShippedMagic = 0;

// AINB version 0x408 lays out the nodes of 0x3C bytes each after the commands of 0x18, each node's kind first and the
// offset of its parameters at 0x14.
static std::vector<size_t> ModuleNodes(std::string_view module) {
    if (!module.starts_with("AIB ") || ReadAt<uint32_t>(module, 4) != 0x408) {
        throw std::runtime_error("it is not a module of AINB version 0x408");
    }
    const size_t first = 0x74 + 0x18 * size_t(ReadAt<uint32_t>(module, 0x0C));
    std::vector<size_t> nodes(ReadAt<uint32_t>(module, 0x10));
    std::ranges::generate(nodes, [node = first]() mutable { return std::exchange(node, node + 0x3C); });
    return nodes;
}

static std::string_view ModuleString(std::string_view module, size_t at) {
    return StringAt(module, size_t(ReadAt<uint32_t>(module, 0x24)) + ReadAt<uint32_t>(module, at));
}

// Each node's parameters name its inputs of each type, and an input of a whole number, a true-or-false value or a
// string is 16 bytes long, ending in its value or its string's offset in the string pool.
constexpr size_t Ints = 0, Bools = 1, Strings = 3;

static auto ModuleInputs(std::string_view module, size_t node, size_t type) {
    const uint32_t params = ReadAt<uint32_t>(module, node + 0x14);
    const uint32_t first = ReadAt<uint32_t>(module, params + 0x30 + 16 * type);
    const uint32_t count = ReadAt<uint32_t>(module, params + 0x34 + 16 * type);
    const uint32_t inputs = ReadAt<uint32_t>(module, ReadAt<uint32_t>(module, 0x34) + 8 * type);
    return std::views::iota(first, first + count) |
           std::views::transform([inputs](uint32_t input) { return size_t(inputs) + 16 * input; });
}

static std::map<std::string, size_t> GameDataIntInputs(std::string_view module) {
    const auto string = [&](size_t at) { return ModuleString(module, at); };
    std::map<std::string, size_t> numbers;
    for (const size_t node : ModuleNodes(module)) {
        if (string(node + 8) != "SeqOneShotSetGameDataInt") {
            continue;
        }
        std::optional<std::string> name;
        for (const size_t input : ModuleInputs(module, node, Strings)) {
            if (string(input) == "GameDataName") {
                name = string(input + 12);
            }
        }
        for (const size_t input : ModuleInputs(module, node, Ints)) {
            if (name && string(input) == "Value" && !numbers.emplace(*name, input + 12).second) {
                throw std::runtime_error(std::format("two nodes set {}", *name));
            }
        }
    }
    return numbers;
}

// Sets the start sequence's life, its limit and the magic meter to what the start's items bring, in place, so the
// module keeps its size. Throws unless each is set by one node that holds the game's own number.
static void SetStartLife(std::string& module, StartLife life) {
    const std::map<std::string, size_t> numbers = GameDataIntInputs(module);
    const int32_t raised = LifePerHeart * std::min(life.hearts, MostHearts);
    for (const auto& [name, shipped, value] :
         { std::tuple{ "Life", ShippedLife, raised }, std::tuple{ "MaxLife", ShippedLife, raised },
           std::tuple{ "MP", ShippedMagic, life.magic }, std::tuple{ "MPMax", ShippedMagic, life.magic } }) {
        const auto at = numbers.find(name);
        if (at == numbers.end()) {
            throw std::runtime_error(std::format("no node sets {}", name));
        }
        if (const int32_t held = ReadAt<int32_t>(module, at->second); held != shipped) {
            throw std::runtime_error(
                std::format("the node that sets {} holds {}, not the game's {}", name, held, shipped));
        }
        WriteAt(module, at->second, value);
    }
}

// The shared pouch add runs this module beside every add. By the name of what the find bundles, it gives a first find
// of Deku Seeds, bombs, Deku Sticks or Deku Nuts the small bag of its kind, and any other find takes its last case,
// which does nothing.
constexpr std::string_view PouchSystemPack = "Pack/Actor/PouchSystemActor.pack.zs";
constexpr std::string_view FirstFindBagModule = "AI/OneShotSettingBagOnFirstGet.module.ainb";

// A string selector's cases are its child plugs, each starting with the node it runs and ending with its condition's
// offset in the string pool. A node's plugs follow its parameters: a count and a first index for each of ten kinds,
// the children third, then the offset of each plug.
static void BombsBringNoBag(std::string& module) {
    constexpr uint16_t StringSelector = 5;
    constexpr size_t PlugKinds = 0x90, ChildPlugs = PlugKinds + 2 * 2, Plugs = PlugKinds + 2 * 10;
    std::vector<size_t> selectors;
    std::ranges::copy_if(ModuleNodes(module), std::back_inserter(selectors),
                         [&](size_t node) { return ReadAt<uint16_t>(module, node) == StringSelector; });
    if (selectors.size() != 1) {
        throw std::runtime_error(std::format("the module has {} string selectors, not one", selectors.size()));
    }
    const uint32_t params = ReadAt<uint32_t>(module, selectors.front() + 0x14);
    const auto count = ReadAt<uint8_t>(module, params + ChildPlugs);
    const auto first = ReadAt<uint8_t>(module, params + ChildPlugs + 1);
    std::vector<uint32_t> cases(count);
    std::ranges::generate(cases, [&, plug = params + Plugs + 4 * size_t(first)]() mutable {
        return ReadAt<uint32_t>(module, std::exchange(plug, plug + 4));
    });
    const auto bombs =
        std::ranges::find(cases, "Item_Bomb", [&](uint32_t plug) { return ModuleString(module, plug + 12); });
    if (bombs == cases.end()) {
        throw std::runtime_error("the selector has no case for Item_Bomb");
    }
    WriteAt(module, *bombs, ReadAt<int32_t>(module, cases.back()));
}

// Adult Goron City's module removes the Goron Shop's shutter and Darunia's once SageOfFire is past TalkDaruniaJr, and
// the crater, Sheik's lesson and the Fire Temple's first room each move it past that step. SoH asks the son's stop for
// the shop, so every mod's shop shutter is removed by nothing and opens only on SageOfFire_Step02_DoorOpen, which his
// gift's door scene writes. Darunia's shutter still goes, so a Link who comes in from the crater can walk out of his
// room.
constexpr std::string_view GoronCityAdultModule = "Logic/GoronCity_Adult_Prefab_118a.logic.module.ainb";
constexpr std::string_view GoronShopShutter = "Obj_Goron_SwitchShutter_A_02_6d61";

// A node's fixed strings are listed by a first index and a count at 0x18 of its parameters, in a table whose offset is
// in the module's table of constants, 12 bytes each with the offsets of the name and the value in the string pool.
static std::optional<std::string_view> FixedString(std::string_view module, size_t node, std::string_view name) {
    const uint32_t table = ReadAt<uint32_t>(module, ReadAt<uint32_t>(module, 0x2C) + 4 * Strings);
    const uint32_t params = ReadAt<uint32_t>(module, node + 0x14);
    const uint32_t first = ReadAt<uint32_t>(module, params + 8 * Strings);
    for (const uint32_t string : std::views::iota(first, first + ReadAt<uint32_t>(module, params + 8 * Strings + 4))) {
        if (ModuleString(module, table + 12 * string) == name) {
            return ModuleString(module, table + 12 * string + 8);
        }
    }
    return std::nullopt;
}

// A true-or-false input names the node it reads at 4, as a 16-bit index, and that node's output at 6. One that reads
// no node names node -1 and holds its own value, at 12, under the flags at 8.
static void GoronShopWaitsForTheGift(std::string& module) {
    constexpr uint32_t OwnValue = 0x01800000;
    const std::vector<size_t> nodes = ModuleNodes(module);
    std::vector<size_t> shops;
    std::ranges::copy_if(nodes, std::back_inserter(shops),
                         [&](size_t node) { return FixedString(module, node, "InstanceName") == GoronShopShutter; });
    if (shops.size() != 1) {
        throw std::runtime_error(std::format("{} nodes name {}, not one", shops.size(), GoronShopShutter));
    }
    std::vector<size_t> deletes;
    std::ranges::copy_if(ModuleInputs(module, shops.front(), Bools), std::back_inserter(deletes),
                         [&](size_t input) { return ModuleString(module, input) == "Logic_Delete"; });
    if (deletes.size() != 1) {
        throw std::runtime_error(std::format("the shop's shutter has {} Logic_Delete inputs, not one", deletes.size()));
    }
    const size_t input = deletes.front();
    const int16_t source = ReadAt<int16_t>(module, input + 4);
    if (source < 0 || ModuleString(module, nodes.at(size_t(source)) + 8) != "HoldChallengeCurrentStepCheckOrder") {
        throw std::runtime_error("the shop's shutter's Logic_Delete does not read a HoldChallengeCurrentStepCheckOrder");
    }
    WriteAt(module, input + 4, int16_t{ -1 });
    WriteAt(module, input + 6, int16_t{ 0 });
    WriteAt(module, input + 8, OwnValue);
    WriteAt(module, input + 12, uint32_t{ 0 });
}

// Before the Forest Temple, Sheik's schedule sends him to his AnchorAction1, 0.77 units in front of the Master Sword on
// its axis. The sword's "Return" prompt needs Link within 1.5 units in front of it, and after a pull adult Link appears
// 0.34 units from that spot. Sheik's own placement stands 1.39 units behind the sword. The anchor takes that x and
// keeps its height and z, so its position stays a container of its own and the file keeps its size. His lesson after
// the Forest Temple warps him to a spot of its own.
constexpr std::string_view TempleStatic = "Banc/Market/Market_Adult_Static.bcett.byml.zs";
constexpr uint64_t SheikHash = 2669233513522124871;
constexpr uint64_t SheikWaitHash = 3082534610608980032;
// The anchor's position as the game ships it, (136.871, 106.3536, -34.0), as the bits of its floats.
constexpr std::array<uint32_t, 3> SheikWaitShipped = { 0x4308DEFA, 0x42D4B50B, 0xC2080000 };

static void MoveSheikWaitBehindSword(byml::Node& placement) {
    byml::Node* wait = Find(Actor(placement, SheikWaitHash), "Translate");
    const bool shipped = wait != nullptr && wait->array.size() == SheikWaitShipped.size() &&
                         std::ranges::equal(wait->array, SheikWaitShipped, [](const byml::Node& value, uint32_t bits) {
                             return value.type == byml::Type::Float && value.scalar == bits;
                         });
    if (!shipped) {
        throw std::runtime_error("Sheik's AnchorAction1 is not where the game ships it");
    }
    const byml::Node* sheik = Find(Actor(placement, SheikHash), "Translate");
    if (sheik == nullptr || sheik->array.empty() || sheik->array[0].type != byml::Type::Float) {
        throw std::runtime_error("Sheik has no position");
    }
    wait->array[0] = sheik->array[0];
}

// Each of Dodongo's Cavern's two Lizalfos rooms places its pair waiting unseen until its front door's scene shows them,
// and its module creates them on that scene or on the room's saved value, which the plan starts true. The back door
// plays no scene, so a Link who comes in that way meets no Lizalfos and is shut in. Placed with no wait, the pair
// stands in the room from the start, whichever door Link comes in by.
constexpr std::string_view CavernStatic = "Banc/DodongoCavern/DodongoCavern_Static.bcett.byml.zs";
constexpr uint64_t CavernLizalfos[] = { 11294355317777031047u, 142426840690835842, 1539353330400110799,
                                        2541558834648863509 };

static void StandLizalfos(byml::Node& placement) {
    for (const uint64_t hash : CavernLizalfos) {
        byml::Node* dynamic = Find(Actor(placement, hash), "Dynamic");
        byml::Node* wait = dynamic == nullptr ? nullptr : Find(*dynamic, "IsIntendedForEventAppear");
        if (wait == nullptr || wait->type != byml::Type::Bool || wait->scalar != 1) {
            throw std::runtime_error(std::format("Lizalfos {} does not wait for a scene as the game ships it", hash));
        }
        wait->scalar = 0;
    }
}

// The game reads the update's text pack of the console's language. A planned text is in English, and on a console in
// another language the game's own text stays. A copied message goes into every language's pack, as the flow that shows
// it is one file for every language.
constexpr std::string_view EnglishTextPacks[] = { "Mals/USen.Product.110.sarc.zs", "Mals/EUen.Product.110.sarc.zs" };
constexpr std::string_view TextPackFolder = "Mals/";
constexpr std::string_view TextPackSuffix = ".Product.110.sarc.zs";
constexpr std::string_view StoneMessages = "EventFlowMsg/GossipStone.msbt";

// Every stone's talk runs this flow. Without the Mask of Truth held and worn, Navi talks in the stone's place. With it,
// the stone's talk opens, the stone says its lines about the mask, and then its message.
constexpr std::string_view StoneFlow = "Event/EventFlow/GossipStone.bfevfl.zs";
constexpr std::string_view MaskHeldQuery = "Event112";
constexpr std::string_view StoneTalkOpening = "Event6";
constexpr std::string_view StoneMessage = "Event18";
// The mask question goes on to the talk's opening on both answers, and the opening straight on to the message.
constexpr std::pair<std::string_view, std::string_view> StoneFlowNext[] = { { MaskHeldQuery, StoneTalkOpening },
                                                                            { StoneTalkOpening, StoneMessage } };

// Each change of age runs this flow. Going back to childhood, the weapon stored when Link last grew up goes into his
// hand. When nothing is stored, Event11 stores a Kokiri Sword first, though his pouch may hold none. Storing nothing
// there brings back a child who pulled the Master Sword with no sword in hand as he left.
constexpr std::string_view EraChangeFlow = "Event/EventFlow/ReplaceEquipmentForEraChange.bfevfl.zs";
constexpr std::string_view ChildSwordWhenNoneStored = "Event11";

// A new game runs this flow. The loading entry point plays the narrated opening, then asks whether Kokiri Forest has
// loaded. The introduction waits, plays Navi waking Link, and fades out before it shows him in his house. The Deku
// Tree's quest and the forest's first tutorial wait for Navi's scene to count as played, which a scene left out never
// does.
constexpr std::string_view OpeningFlow = "Event/EventFlow/OpeningEvent.bfevfl.zs";
constexpr std::string_view LoadingEntry = "Opening_LoadingKokiriForest";
constexpr std::string_view ForestLoadedQuery = "Event18";
constexpr std::string_view WaitBeforeNavi = "Event27";
constexpr std::string_view FadeOutAfterNavi = "Event25";
constexpr std::string_view NaviWokeLink = "HavePlayedEvent.Dm_Kokiri_0030";

// The Kokiri Sword chest's event, entry point GetSword of this flow, gives what the chest holds in Event16, plays the
// scene of Link raising the sword, and from Event152 picks Navi's line. The scene puts a Kokiri Sword in his weapon
// slot that is not in his pouch, and Mido lets him by with it.
constexpr uint64_t KokiriSwordChest = 16757992849254467386u;
constexpr std::string_view KokiriSword = "Item_Sword_Kokiri";
constexpr std::string_view SwordFlow = "Event/EventFlow/Get_StoneOfForest.bfevfl.zs";
constexpr std::string_view SwordChestGive = "Event16";
constexpr std::string_view NaviLineAfterSword = "Event152";

// The Door of Time's quest takes the stones' steps only from DoorOfTime_CheckStoneNum, which runs as each stone's
// dungeon ends. Until Zelda is met the quest refuses every step, so a child who finishes both stone dungeons first
// never brings the quest to Step03, which Zelda's escape past the moat waits for. Impa's send-off, DoorOfTime_SendOff,
// writes Step02 and ends in Event62. Going on from there to the check's first event, Event38, it gives the quest the
// stones done by then. With both, the check writes Step03 in Event37 and then raises the drawbridge to the Market in
// Event77, a saved flag that no quest state refuses and only Zelda's escape lowers. Going from Event37 straight on to
// the stone count in Event4, the check leaves the bridge down for a child who has not met her yet.
constexpr std::string_view DoorOfTimeFlow = "Event/EventFlow/DoorOfTime.bfevfl.zs";
constexpr std::string_view SendOffEnd = "Event62";
constexpr std::string_view StoneCheck = "Event38";
constexpr std::string_view BothStonesStep = "Event37";
constexpr std::string_view StoneCount = "Event4";
constexpr std::pair<std::string_view, std::string_view> DoorOfTimeNext[] = { { SendOffEnd, StoneCheck },
                                                                             { BothStonesStep, StoneCount } };

// Each Triforce mark but the summit's asks in Event8 whether Link holds Din's Fire, which the summit's Great Fairy
// gives, and only with it goes on to Event26, where its fairy appears. The summit's owl asks it in Event4, and only
// with it goes on to Event18, his offer to fly a child down to Kakariko. Sent on to those events, every fairy comes and
// the owl flies for a Link without it.
constexpr struct {
    std::string_view flow, question, next;
} DinsFireQuestions[] = { { "Event/EventFlow/TriForcePoint.bfevfl.zs", "Event8", "Event26" },
                          { "Event/EventFlow/Npc_Kaepora_DeathMountainTrail.bfevfl.zs", "Event4", "Event18" } };

// A shop's choice of goods runs this flow's Outofstock_SelectCloth. Once the goods are found by name to be a tunic, it
// asks whether Link is a child, and on a child's answer the Goron and Zora shopkeepers refuse him. Its next check finds
// by name whether the goods are Blue Fire and asks whether Link has ever had it, and on a no the potion shopkeepers say
// it is sold out. Both questions go on as for an adult and for a Link who has had Blue Fire.
constexpr std::string_view ShopFlow = "Event/EventFlow/DisplayShop.bfevfl.zs";
constexpr std::string_view ChildQuery = "Event169";
constexpr std::string_view BlueFireCheck = "Event491";
constexpr std::string_view HadBlueFireQuery = "Event108";
constexpr std::string_view NormalSale = "Event497";
constexpr std::pair<std::string_view, std::string_view> ShopFlowNext[] = { { ChildQuery, BlueFireCheck },
                                                                           { HadBlueFireQuery, NormalSale } };
// Each potion shopkeeper's goods list also shows its Blue Fire sold out until Link has had Blue Fire. SetGoods writes
// the slot with no gate.
constexpr std::string_view PotionShopkeepers[] = { "Npc_Hylia_020_Shop_Child", "Npc_Hylia_020_Shop_Adult" };
constexpr std::string_view PotionGoodsList = "Npc_Hylia_020_Shop";
constexpr uint32_t BlueFireSlot = 4;
constexpr std::string_view BlueFireGoods = "Shop_Bottle_BlueFire";

// Once the Deku Tree's quest is past Step02, until Gohma's warp or until Link meets Zelda, the Kokiri shopkeeper's talk
// calls this flow's present_DekuSheld. Its first event asks whether a Deku Shield is on Link's arm. With one it returns
// at Event82 to the shop; with none he gives Link a Deku Shield and the talk ends without the shop. Every mod starts
// the entry at Event82, so he gives no shield and opens his shop.
constexpr std::string_view KokiriShopkeeperFlow = "Event/EventFlow/Npc_Kokiri_001_Shop_Child.bfevfl.zs";
constexpr std::string_view ShieldGift = "present_DekuSheld";
constexpr std::string_view ShieldHeldReturn = "Event82";

// A Business Scrub's talk runs this flow's Unopened_Check for each row of its menu, and the menu leaves out a row whose
// flag is set. For a Deku Seed bundle the check asks in Event180 whether Link has ever had the Fairy Slingshot, and
// only a yes goes on to Event185, which clears the flag. For the Business Scrub Seed it asks in Event193 whether he has
// ever had one, and on a no whether he has ever had bombs; only a yes goes on to Event247, which clears it. For arrows
// with no Fairy Bow, Event597 and Event600 make the row a heart or a heart bundle and end the check without writing the
// flag, so the row keeps the one an earlier talk left. Every mod sends both questions on to the event that clears the
// flag on both answers, and both heart rows on to Event213, which clears it for any other goods, so the check never
// leaves out a row of seeds or arrows.
constexpr std::string_view ScrubFlow = "Event/EventFlow/Enemy_Scrub_Business_Common.bfevfl.zs";
constexpr std::string_view HadSlingshotQuery = "Event180";
constexpr std::string_view SeedBundleKept = "Event185";
constexpr std::string_view HadScrubSeedQuery = "Event193";
constexpr std::string_view ScrubSeedKept = "Event247";
constexpr std::string_view HeartForArrows = "Event597";
constexpr std::string_view HeartsForArrows = "Event600";
constexpr std::string_view OtherGoodsKept = "Event213";
constexpr std::pair<std::string_view, std::string_view> ScrubFlowNext[] = { { HadSlingshotQuery, SeedBundleKept },
                                                                            { HadScrubSeedQuery, ScrubSeedKept },
                                                                            { HeartForArrows, OtherGoodsKept },
                                                                            { HeartsForArrows, OtherGoodsKept } };

static const std::string& Page() {
    static const std::string page = msbt::Encode(msbt::PageTag);
    return page;
}

// The control codes every box of a message opens with, as each page of Dampé's diary opens every box with {1:2:}, a code
// the game also opens shouted boxes with.
// None for a message of one box, whose opening codes may be its speaker's voice and face, said once.
static std::string_view BoxOpening(std::string_view text) {
    std::vector<std::string_view> openings{ msbt::Opening(text) };
    for (const size_t at : FindAll(text, Page())) {
        openings.push_back(msbt::Opening(text.substr(at + Page().size())));
    }
    const std::string_view shortest =
        std::ranges::min(openings, {}, [](std::string_view opening) { return opening.size(); });
    const bool shared = openings.size() > 1 && std::ranges::all_of(openings, [&](std::string_view opening) {
                            return opening.starts_with(shortest);
                        });
    return shared ? shortest : std::string_view();
}

static std::string OpenEveryBox(std::string text, std::string_view codes) {
    for (const size_t at : std::views::reverse(FindAll(text, Page()))) {
        text.insert(at + Page().size(), codes);
    }
    return text;
}

// The text pack with each planned stone saying its text, and each planned message its text after the codes the game's
// message opens with. Another language's pack keeps the game's words, and a copy there says its copied message whole.
static std::string TextPack(GameFile& game, const std::string& path, const std::string& dictionary, const Plan& plan,
                            bool english) {
    try {
        sarc::Files pack = sarc::Parse(Decompress(game.Read(path), dictionary));
        std::map<std::string, std::vector<msbt::Message>> files;
        const auto message = [&](const std::string& file, const std::string& label) -> msbt::Message& {
            auto messages = files.find(file);
            if (messages == files.end()) {
                const auto data = pack.find(file);
                if (data == pack.end()) {
                    throw std::runtime_error(std::format("the pack has no {}", file));
                }
                messages = files.emplace(file, msbt::Parse(data->second)).first;
            }
            const auto found = std::ranges::find(messages->second, label, &msbt::Message::label);
            if (found == messages->second.end()) {
                throw std::runtime_error(std::format("{} has no message with the label {}", file, label));
            }
            return *found;
        };
        if (english) {
            for (const PlannedStoneText& stone : plan.stoneTexts) {
                message(std::string(StoneMessages), stone.label).text = stone.text;
            }
        }
        // A message of the pack as the plan has an English pack say it: the planned text after the message's opening
        // codes, or after the whole message in a box of its own, each box opening as every box of the message does. A
        // new box starts at the normal size and in the box's color.
        const auto said = [](const std::string& own, const PlannedMessageText& planned) {
            const std::string_view boxOpening = BoxOpening(own);
            return planned.after ? own + OpenEveryBox(Page() + planned.text, boxOpening)
                                 : std::string(msbt::Opening(own)) + OpenEveryBox(planned.text, boxOpening);
        };
        // Copies first, so that each copies the game's own message.
        for (const PlannedMessageText& planned : plan.messageTexts) {
            if (!planned.copyOf) {
                continue;
            }
            const std::string& source = message(planned.file, *planned.copyOf).text;
            const std::string copied = english ? said(source, planned) : source;
            std::vector<msbt::Message>& messages = files.at(planned.file);
            if (std::ranges::find(messages, planned.label, &msbt::Message::label) != messages.end()) {
                throw std::runtime_error(
                    std::format("{} already has a message with the label {}", planned.file, planned.label));
            }
            messages.push_back({ .label = planned.label, .text = copied });
        }
        // Then the rewrites, and after them each box that follows a message.
        for (const bool after : { false, true }) {
            for (const PlannedMessageText& planned : plan.messageTexts) {
                if (english && !planned.copyOf && planned.after == after) {
                    msbt::Message& text = message(planned.file, planned.label);
                    text.text = said(text.text, planned);
                }
            }
        }
        for (const auto& [file, messages] : files) {
            pack[file] = msbt::Write(messages);
        }
        return sarc::Write(pack, sarc::TextPackAlignment);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("{}: {}", path, e.what()));
    }
}

std::map<std::string, std::string> ModFiles(const std::filesystem::path& nup, const Plan& plan) {
    GameFile game(nup);
    // With a program of another build the game would run without the program patch.
    if (game.ProgramBuildId() != PatchedBuildId) {
        throw std::runtime_error("This game file is another version of the game. Kaepora works only with version "
                                 "1.1.1, which Lichii shows as 1.1.1 or 2.0.0.");
    }
    const std::string dictionary = Dictionary(game, "bcett.byml.zsdic");

    std::map<std::string, byml::Document> placements;
    const auto placement = [&](const std::string& path) -> byml::Node& {
        auto found = placements.find(path);
        if (found == placements.end()) {
            found = placements.emplace(path, byml::Parse(Decompress(game.Read(path), dictionary))).first;
        }
        return found->second.root;
    };
    std::set<std::string> changed;
    for (const PlannedChest& chest : plan.chests) {
        for (const std::string& path : chest.files) {
            try {
                if (SetItem(Actor(placement(path), chest.hash), chest.dropActor)) {
                    changed.insert(path);
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("chest {} in {}: {}", chest.hash, path, e.what()));
            }
        }
    }

    try {
        MoveSheikWaitBehindSword(placement(std::string(TempleStatic)));
        changed.insert(std::string(TempleStatic));
    } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", TempleStatic, e.what())); }
    try {
        StandLizalfos(placement(std::string(CavernStatic)));
        changed.insert(std::string(CavernStatic));
    } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", CavernStatic, e.what())); }

    const std::string packDictionary = Dictionary(game, "pack.zsdic");
    const std::string zsDictionary = Dictionary(game, "zs.zsdic");
    std::map<std::string, ShopPack> packs;
    std::vector<SoldOnce> soldOnce;
    ActorTables tables;
    for (const std::string_view path : ActorTablePaths) {
        tables.emplace(path, byml::Parse(Decompress(game.Read(std::string(path)))));
    }
    BringContainers(tables.find(PouchActorInfoPath)->second.root);
    LabelBowRowAsBow(tables.find(PouchActorInfoPath)->second.root);
    std::set<std::string> notes;
    const auto show = [&](const std::string& item) {
        if (IsSong(item)) {
            notes.insert(item);
        }
    };
    for (const PlannedChest& chest : plan.chests) {
        show(chest.dropActor);
    }
    for (const PlannedShopSlot& slot : plan.shops) {
        if (const ItemSale* sale = std::get_if<ItemSale>(&slot.sale)) {
            show(sale->item);
        }
    }
    for (const std::vector<PlannedActorItem>* placed : { &plan.skulltulas, &plan.looseItems }) {
        for (const PlannedActorItem& actor : *placed) {
            show(actor.item);
        }
    }
    // A gift and a cow hold up what they give from its actor's files, as a chest raises it. A place that teaches a song
    // hands it over by its lesson's gift, which shows the song's window and holds nothing up.
    static const std::set<std::pair<std::string_view, std::string_view>> lessonGifts = LessonGifts();
    for (const PlannedEventText& text : plan.eventTexts) {
        if (!lessonGifts.contains({ text.flow, text.event })) {
            show(text.text);
        }
    }
    for (const PlannedGate& gate : plan.gates) {
        show(gate.item);
    }
    // Each ocarina a seed hands over away from the game's own place is built on the item base.
    std::set<std::string> ocarinas(plan.movedOcarinas.begin(), plan.movedOcarinas.end());
    for (const std::string& ocarina : ocarinas) {
        ShowOcarina(tables, ocarina);
    }
    const std::string rupee = Decompress(game.Read(std::string(RupeeModel)), zsDictionary);
    for (const std::string& song : notes) {
        ShowNote(Row(tables.find(ActorInfoPath)->second.root, song), song, rupee);
    }
    std::map<std::string, NewActor> goodsActors;
    std::map<std::string, NewActor> tokenCopies;
    std::map<std::string, NewActor> pickupCopies;
    const auto shopPack = [&](std::string_view actor) -> ShopPack& {
        const std::string path = std::format("Pack/Actor/{}.pack.zs", actor);
        auto pack = packs.find(path);
        if (pack == packs.end()) {
            pack = packs.emplace(path, ShopPack{ sarc::Parse(Decompress(game.Read(path), packDictionary)) }).first;
        }
        return pack->second;
    };
    for (const std::string_view keeper : PotionShopkeepers) {
        SetGoods(shopPack(keeper).GoodsList(std::string(PotionGoodsList)), BlueFireSlot, std::string(BlueFireGoods), 0,
                 UnlimitedStock, std::nullopt);
    }
    for (const PlannedShopSlot& slot : plan.shops) {
        try {
            byml::Node& pouch = tables.find(PouchActorInfoPath)->second.root;
            std::string goodsActor;
            int32_t priceOffset = 0;
            int32_t stock = UnlimitedStock;
            std::optional<GoodsModel> model;
            uint32_t quantity = 0;
            if (const ItemSale* sale = std::get_if<ItemSale>(&slot.sale)) {
                if (IsSong(sale->item)) {
                    model = NoteGoods(Row(tables.find(ActorInfoPath)->second.root, sale->item));
                } else if (const auto* own = std::get_if<GoodsModel>(&Goods(sale->item))) {
                    model = *own;
                }
                priceOffset = sale->price;
                stock = 1;
                quantity = Quantity(Row(pouch, sale->item));
                if (!model) {
                    goodsActor = std::get<std::string>(Goods(sale->item));
                    priceOffset -= BasePrice(pouch, goodsActor);
                } else {
                    auto actor = goodsActors.find(sale->item);
                    if (actor == goodsActors.end()) {
                        actor =
                            goodsActors.emplace(sale->item, GoodsActor(game, packDictionary, tables, sale->item)).first;
                    }
                    goodsActor = actor->second.name;
                }
            } else {
                goodsActor = std::get<GoodsSale>(slot.sale).goods;
                quantity = Quantity(Row(pouch, goodsActor));
            }
            for (const Shopkeeper& keeper : slot.shopkeepers) {
                std::optional<std::string> gate;
                if (stock != UnlimitedStock) {
                    gate = soldOnce.emplace_back(SellOnce(slot, keeper)).gate;
                }
                SetGoods(shopPack(keeper.actor).GoodsList(keeper.goodsList), slot.slot, goodsActor, priceOffset, stock,
                         gate);
            }
            for (const PlacedActor& shelf : slot.shelves) {
                try {
                    byml::Node& shelfActor = Actor(placement(shelf.file), shelf.hash);
                    if (SetGyaml(shelfActor, goodsActor)) {
                        changed.insert(shelf.file);
                    }
                    if (model) {
                        StandOnShelf(shelfActor, *model);
                        changed.insert(shelf.file);
                    }
                    if (ShowQuantity(game, placement(shelf.file), shelf.hash, quantity)) {
                        changed.insert(shelf.file);
                    }
                } catch (const std::exception& e) {
                    throw std::runtime_error(std::format("shelf {} in {}: {}", shelf.hash, shelf.file, e.what()));
                }
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(
                std::format("shop slot {} of {}: {}", slot.slot, slot.shopkeepers.front().actor, e.what()));
        }
    }

    const std::map<uint32_t, std::string_view> flags = Flags(game, zsDictionary, plan.claims, plan.expressions);
    // Each copy counts for a place whose member the program patch sets, so the game data list holds that member.
    std::map<std::string, NewActor> dungeonItemCopies;
    for (const PlannedDungeonItemCopy& copy : plan.dungeonItemCopies) {
        try {
            CheckFlag(flags, copy.counts);
            dungeonItemCopies.emplace(copy.name, ItemCopy(game, packDictionary, tables, copy.item, copy.name));
        } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", copy.name, e.what())); }
    }
    const auto given = [&](const std::string& item) {
        const auto copy = dungeonItemCopies.find(item);
        if (copy == dungeonItemCopies.end()) {
            return GameItem(game, packDictionary, tables, item);
        }
        const NewActor& actor = copy->second;
        return ItemActor{ .name = actor.name,
                          .pack = actor.pack,
                          .actorInfo = actor.rows.at(std::string(ActorInfoPath)),
                          .pouchActorInfo = actor.rows.at(std::string(PouchActorInfoPath)) };
    };
    for (const PlannedActorItem& skulltula : plan.skulltulas) {
        if (skulltula.item == TokenItem) {
            continue;
        }
        auto copy = tokenCopies.find(skulltula.item);
        if (copy == tokenCopies.end()) {
            try {
                copy =
                    tokenCopies.emplace(skulltula.item, TokenCopy(game, packDictionary, tables, given(skulltula.item)))
                        .first;
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("skulltula {}: {}", skulltula.hash, e.what()));
            }
        }
        for (const std::string& path : skulltula.files) {
            try {
                if (SetDrop(Actor(placement(path), skulltula.hash), copy->second.name)) {
                    changed.insert(path);
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("skulltula {} in {}: {}", skulltula.hash, path, e.what()));
            }
        }
    }
    for (const PlannedActorItem& loose : plan.looseItems) {
        std::string pickup = loose.item;
        // A copy's body sinks by its model's depth under its origin, so the spot rises by as much: the body starts
        // where the template's would, and the model's lowest point stands at the spot.
        float depth = 0;
        if (std::ranges::find(LoosePickups, loose.item) == LoosePickups.end()) {
            auto copy = pickupCopies.find(loose.item);
            if (copy == pickupCopies.end()) {
                try {
                    copy = pickupCopies.emplace(loose.item, PickupCopy(game, packDictionary, tables, given(loose.item)))
                               .first;
                } catch (const std::exception& e) {
                    throw std::runtime_error(std::format("loose item {}: {}", loose.hash, e.what()));
                }
            }
            pickup = copy->second.name;
            depth = DepthUnderOrigin(copy->second.rows.find(ActorInfoPath)->second);
        }
        for (const std::string& path : loose.files) {
            try {
                byml::Node& spot = Actor(placement(path), loose.hash);
                if (SetGyaml(spot, pickup)) {
                    MoveUp(spot, depth);
                    changed.insert(path);
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::format("loose item {} in {}: {}", loose.hash, path, e.what()));
            }
        }
    }

    std::map<std::string, NewActor> cowCopies;
    for (const PlannedCowCopy& copy : plan.cowCopies) {
        try {
            cowCopies.emplace(copy.name, CowCopy(game, packDictionary, tables, copy.name));
            for (const PlacedActor& cow : copy.placements) {
                byml::Node& placed = Actor(placement(cow.file), cow.hash);
                if (Text(placed, "Gyaml") != PlainCow) {
                    throw std::runtime_error(std::format("{} in {} is no {}", cow.hash, cow.file, PlainCow));
                }
                SetGyaml(placed, copy.name);
                changed.insert(cow.file);
            }
        } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", copy.name, e.what())); }
    }

    for (const PlannedPresence& presence : plan.presences) {
        try {
            CheckFlag(flags, presence.flag);
            byml::Node& actor = Actor(placement(presence.actor.file), presence.actor.hash);
            byml::Node* own = Find(actor, "Presence");
            if (presence.replaces) {
                byml::Node* flag = own == nullptr ? nullptr : Find(*own, "FlagName");
                if (flag == nullptr || flag->string != *presence.replaces) {
                    throw std::runtime_error(std::format("the actor has no presence on \"{}\"", *presence.replaces));
                }
                flag->string = presence.flag;
            } else if (own != nullptr) {
                throw std::runtime_error("the actor already has a presence");
            } else {
                // The game's presences that wait for a quest step take this shape.
                FindOrAdd(actor, "Presence", byml::Type::Dict).dict = {
                    { .key = "FlagName", .value = { .type = byml::Type::String, .string = presence.flag } },
                    { .key = "IsCheckLazy", .value = { .type = byml::Type::Bool } },
                    { .key = "IsNegation", .value = { .type = byml::Type::Bool, .scalar = presence.negated } },
                };
            }
            changed.insert(presence.actor.file);
        } catch (const std::exception& e) {
            throw std::runtime_error(
                std::format("presence {} in {}: {}", presence.actor.hash, presence.actor.file, e.what()));
        }
    }
    std::map<std::string, bfevfl::Flowchart> flows;
    std::set<std::string> changedFlows;
    const auto flowAt = [&](const std::string& path) -> bfevfl::Flowchart& {
        auto flow = flows.find(path);
        if (flow == flows.end()) {
            flow = flows.emplace(path, bfevfl::Parse(Decompress(game.Read(path), zsDictionary))).first;
        }
        return flow->second;
    };
    for (const PlannedEventText& text : plan.eventTexts) {
        try {
            if (bfevfl::SetString(flowAt(text.flow), text.event, text.param, text.text)) {
                changedFlows.insert(text.flow);
            }
            CheckFlagName(flowAt(text.flow), text.event, text.text, flags);
        } catch (const std::exception& e) {
            throw std::runtime_error(
                std::format("event text {}: {}", Name(text.flow, text.event, text.param), e.what()));
        }
    }
    for (const PlannedEventExpression& asked : plan.eventExpressions) {
        try {
            AskExpression(flowAt(asked.flow), asked);
            changedFlows.insert(asked.flow);
            CheckFlagName(flowAt(asked.flow), asked.event, asked.expression, flags);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event expression {} in {}: {}", asked.event, asked.flow, e.what()));
        }
    }
    for (const PlannedEventNumber& number : plan.eventNumbers) {
        try {
            if (bfevfl::SetInt(flowAt(number.flow), number.event, number.param, number.value)) {
                changedFlows.insert(number.flow);
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(
                std::format("event number {}: {}", Name(number.flow, number.event, number.param), e.what()));
        }
    }
    for (const PlannedEventNext& next : plan.eventNexts) {
        try {
            if (bfevfl::SetNext(flowAt(next.flow), next.event, next.next)) {
                changedFlows.insert(next.flow);
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event next {} in {}: {}", next.event, next.flow, e.what()));
        }
    }
    for (const PlannedEventEntry& entry : plan.eventEntries) {
        try {
            if (bfevfl::SetEntry(flowAt(entry.flow), entry.entry, entry.event)) {
                changedFlows.insert(entry.flow);
            }
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event entry {} in {}: {}", entry.entry, entry.flow, e.what()));
        }
    }
    for (const PlannedEventWrite& write : plan.eventWrites) {
        try {
            CheckFlag(flags, write.flag);
            AddWrite(flowAt(write.flow), write.event, write.flag);
            changedFlows.insert(write.flow);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("event write {} in {}: {}", write.event, write.flow, e.what()));
        }
    }
    // The items a scene of the seed shows by playing clips of its own on its cast, as a Spiritual Stone's scene does.
    // Such a cast's UseEventAS names a file of the scene's animation set, which takes the place of the item's; every
    // other scene cast's names none, Zelda's in the Temple of Time among them (read).
    std::set<std::string> clipped;
    for (const PlannedCastName& cast : plan.castNames) {
        const std::vector<bfevfl::Actor>& actors = flowAt(cast.flow).actors;
        const auto actor = std::ranges::find(actors, cast.actor, &bfevfl::Actor::name);
        if (actor == actors.end()) {
            continue;
        }
        const auto animations = std::ranges::find(actor->params, "UseEventAS", &bfevfl::Param::key);
        if (animations != actor->params.end() && std::get<std::string>(animations->value).starts_with("Work/")) {
            clipped.insert(cast.name);
        }
    }
    // An item is shown by the same copy in every scene of its place: Zelda's give in the shared get flow finds her cast
    // by its name. A song's actor names no animation, so a scene's clips leave its note where the scene makes it
    // (seen); its copy is animated as the rupee its note is drawn on.
    std::map<std::string, NewActor> sceneCopies;
    for (const PlannedCastName& cast : plan.castNames) {
        try {
            // A gift may give a dungeon item named for its dungeon, whose row only the mod has.
            ItemActor item = given(cast.name);
            const bool clips = clipped.contains(cast.name);
            if (!sceneCopies.contains(cast.name)) {
                if (clips && !IsSong(cast.name) && RestsOffRoot(game, zsDictionary, item)) {
                    sceneCopies.emplace(cast.name, HeldCopy(game, packDictionary, zsDictionary, tables, item));
                } else if (HasBody(item) || (clips && IsSong(cast.name))) {
                    sceneCopies.emplace(cast.name, PropCopy(game, packDictionary, tables, item));
                }
            }
            const auto copy = sceneCopies.find(cast.name);
            const std::string shown = copy == sceneCopies.end() ? cast.name : copy->second.name;
            const uint16_t renamed = bfevfl::RenameActor(flowAt(cast.flow), cast.actor, shown);
            // An item with no hold-up pose lists no animation in its row: a stone, a medallion, a song or an ocarina. A
            // copy has its item's animations.
            if (byml::Find(item.actorInfo, "AnimationResources") != nullptr) {
                HoldUp(flowAt(cast.flow), renamed);
            }
            changedFlows.insert(cast.flow);
        } catch (const std::exception& e) {
            throw std::runtime_error(
                std::format("cast {} in {}, shown as {}: {}", cast.actor, cast.flow, cast.name, e.what()));
        }
    }
    const std::string eraChange(EraChangeFlow);
    if (bfevfl::SetString(flowAt(eraChange), ChildSwordWhenNoneStored, "Value", "")) {
        changedFlows.insert(eraChange);
    }
    if (!plan.stoneTexts.empty()) {
        const std::string path(StoneFlow);
        for (const auto& [event, next] : StoneFlowNext) {
            if (bfevfl::SetNext(flowAt(path), event, next)) {
                changedFlows.insert(path);
            }
        }
    }
    if (plan.openingSkipped) {
        const std::string path(OpeningFlow);
        if (bfevfl::SetEntry(flowAt(path), LoadingEntry, ForestLoadedQuery)) {
            changedFlows.insert(path);
        }
        if (bfevfl::SetNext(flowAt(path), WaitBeforeNavi, FadeOutAfterNavi)) {
            changedFlows.insert(path);
        }
    }
    if (std::ranges::any_of(plan.chests, [](const PlannedChest& chest) {
            return chest.hash == KokiriSwordChest && chest.dropActor != KokiriSword;
        })) {
        const std::string path(SwordFlow);
        if (bfevfl::SetNext(flowAt(path), SwordChestGive, NaviLineAfterSword)) {
            changedFlows.insert(path);
        }
    }
    const std::string doorOfTime(DoorOfTimeFlow);
    for (const auto& [event, next] : DoorOfTimeNext) {
        if (bfevfl::SetNext(flowAt(doorOfTime), event, next)) {
            changedFlows.insert(doorOfTime);
        }
    }
    for (const auto& [flow, question, next] : DinsFireQuestions) {
        const std::string path(flow);
        if (bfevfl::SetNext(flowAt(path), question, next)) {
            changedFlows.insert(path);
        }
    }
    const std::string shopFlow(ShopFlow);
    for (const auto& [event, next] : ShopFlowNext) {
        if (bfevfl::SetNext(flowAt(shopFlow), event, next)) {
            changedFlows.insert(shopFlow);
        }
    }
    const std::string kokiriShopkeeper(KokiriShopkeeperFlow);
    if (bfevfl::SetEntry(flowAt(kokiriShopkeeper), ShieldGift, ShieldHeldReturn)) {
        changedFlows.insert(kokiriShopkeeper);
    }
    const std::string scrubFlow(ScrubFlow);
    for (const auto& [event, next] : ScrubFlowNext) {
        if (bfevfl::SetNext(flowAt(scrubFlow), event, next)) {
            changedFlows.insert(scrubFlow);
        }
    }
    // The events a cow's copy adds, and the claims, each a Bool of the mod's own that the game keeps in the save.
    std::vector<std::string> saved = plan.claims;
    std::optional<byml::Document> settings;
    std::optional<byml::Document> analyzed;
    if (!plan.cowCopies.empty() || !plan.gates.empty()) {
        settings = byml::Parse(Decompress(game.Read(std::string(EventSettingPath))));
        analyzed = byml::Parse(Decompress(game.Read(std::string(AnalyzedEventPath))));
    }
    for (const PlannedCowCopy& copy : plan.cowCopies) {
        try {
            for (const std::string& event : AddCowCopyEvents(flowAt(std::string(CowFlow)), settings->root,
                                                             analyzed->root, copy.name)) {
                saved.push_back(std::format("HavePlayedEvent.{}", event));
            }
            changedFlows.insert(std::string(CowFlow));
        } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", copy.name, e.what())); }
    }
    std::set<std::pair<std::string, std::string>> gatedEntries;
    for (const PlannedGate& gate : plan.gates) {
        if (!gatedEntries.emplace(gate.flow, gate.entry).second) {
            continue;
        }
        std::vector<PlannedGate> entryGates;
        std::ranges::copy_if(plan.gates, std::back_inserter(entryGates), [&](const PlannedGate& other) {
            return other.flow == gate.flow && other.entry == gate.entry;
        });
        try {
            AddGates(flowAt(gate.flow), entryGates);
            changedFlows.insert(gate.flow);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("gate at {} in {}: {}", gate.entry, gate.flow, e.what()));
        }
    }
    if (!plan.gates.empty()) {
        CheckGatedEvents(plan.gates, settings->root, analyzed->root,
                         [&](const std::string& name) -> const bfevfl::Flowchart& {
                             return flowAt(FlowPath(game, name));
                         });
    }

    std::vector<std::string> copyNames;
    std::ranges::transform(plan.dungeonItemCopies, std::back_inserter(copyNames), &PlannedDungeonItemCopy::name);
    std::map<std::string, std::string> mod{ { std::format("exefs/{}.ips", PatchedBuildId),
                                              ProgramPatch(plan.cutscenesSkipped, copyNames,
                                                           plan.smallKeysFitAnyLock) } };
    const auto addToRomfs = [&](std::string_view path, std::string data) {
        mod.emplace(std::format("romfs/{}", path), std::move(data));
    };
    std::map<std::string, Uncompressed> compressed;
    const auto compressToRomfs = [&](std::string_view path, std::string data, std::string_view dictionary = {}) {
        compressed.emplace(std::format("romfs/{}", path), Uncompressed{ std::move(data), dictionary });
    };
    for (const std::string_view path : BombLiftPacks) {
        compressToRomfs(path, EditedPack(game, packDictionary, path, BombLiftFile, LiftAtNone), packDictionary);
    }
    compressToRomfs(PouchSystemPack,
                    EditedPack(game, packDictionary, PouchSystemPack, FirstFindBagModule, BombsBringNoBag),
                    packDictionary);
    for (const std::string& path : plan.castleEntriesRemoved) {
        addToRomfs(path, ScheduleWithoutCastleEntry(game, path));
    }
    addToRomfs(PouchTable, PouchTableWithFirstTradeItems(game));
    std::map<std::string, std::string> editedFiles;
    const auto editFile = [&](const std::string& path, const std::function<void(std::string&)>& edit) {
        auto file = editedFiles.find(path);
        if (file == editedFiles.end()) {
            file = editedFiles.emplace(path, game.Read(path)).first;
        }
        try {
            edit(file->second);
        } catch (const std::exception& e) { throw std::runtime_error(std::format("{}: {}", path, e.what())); }
    };
    const auto swap = [&](const std::string& path, std::string_view from, std::string_view to) {
        editFile(path, [&](std::string& file) { SwapString(file, from, to); });
    };
    for (const PlannedModuleCopy& copy : plan.moduleCopies) {
        try {
            std::string data = game.Read(copy.copyOf);
            if (!data.starts_with("AIB ")) {
                throw std::runtime_error(std::format("{} is not a logic module", copy.copyOf));
            }
            if (data.size() > game.Read(copy.file).size()) {
                throw std::runtime_error(std::format("{} is larger than the module it replaces", copy.copyOf));
            }
            editedFiles[copy.file] = std::move(data);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("module copy {}: {}", copy.file, e.what()));
        }
    }
    swap(std::string(PedestalModule), ForestTempleDone, FirstPullDone);
    swap(std::string(DropRules), NutsLocked, NutsUnlocked);
    for (const std::string_view module : LostDogModules) {
        swap(std::string(module), LetterShown, FieldArrived);
    }
    for (const auto& [module, from, to] : GateSwaps) {
        swap(std::string(module), from, to);
    }
    for (const PlannedModuleText& text : plan.moduleTexts) {
        swap(text.file, text.from, text.to);
    }
    std::map<std::string, sarc::Files> textPacks;
    for (const PlannedPackText& text : plan.packTexts) {
        try {
            auto pack = textPacks.find(text.pack);
            if (pack == textPacks.end()) {
                pack =
                    textPacks.emplace(text.pack, sarc::Parse(Decompress(game.Read(text.pack), packDictionary))).first;
            }
            const auto member = pack->second.find(text.member);
            if (member == pack->second.end()) {
                throw std::runtime_error("the pack has no such member");
            }
            SwapString(member->second, text.from, text.to);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("{}: {}: {}", text.pack, text.member, e.what()));
        }
    }
    for (const auto& [path, files] : textPacks) {
        compressToRomfs(path, sarc::Write(files, sarc::ActorPackAlignment), packDictionary);
    }
    editFile(std::string(GoronCityAdultModule), GoronShopWaitsForTheGift);
    const std::string gameTable = ReadSizeTable(game);
    std::string table = gameTable;
    bool tableChanged = false;
    std::string questTable = EditedQuestTable(game, plan.forcedSteps, flags);
    tableChanged |= RaiseSize(table, QuestTable, questTable.size(), RsdbTableOverhead);
    compressToRomfs(QuestTable, std::move(questTable));
    for (auto& [path, data] : EditedSchedules(game, packDictionary, plan.scheduleEntries, flags)) {
        // The game loads a schedule into a heap sized by its own entry, whose overhead over the schedule's size differs
        // from schedule to schedule.
        tableChanged |= RaiseSize(table, path, data.size(), Overhead(gameTable, path, game.Read(path).size()));
        addToRomfs(path, std::move(data));
    }
    if (plan.cutscenesSkipped) {
        // Each of the game's 109 component lists has an overhead of 5,128, plus 48 for each component.
        constexpr size_t ComponentOverhead = 48;
        const std::string path(KakarikoArrivalMovie);
        std::string data = UnskippableKakarikoArrivalMovie(game);
        tableChanged |= RaiseSize(table, path, data.size(),
                                  Overhead(gameTable, path, game.Read(path).size()) + ComponentOverhead);
        addToRomfs(path, std::move(data));
    }
    for (const std::string& path : changed) {
        const std::string data = byml::Write(placements.at(path));
        tableChanged |= RaiseSize(table, path, data.size(), PlacementOverhead);
        compressToRomfs(path, data, dictionary);
    }
    for (const std::string& path : changedFlows) {
        const std::string data = bfevfl::Write(flows.at(path));
        tableChanged |= RaiseSize(table, path, data.size(), EventFlowOverhead);
        compressToRomfs(path, data, zsDictionary);
    }
    const bool copies = std::ranges::any_of(
        plan.messageTexts, [](const PlannedMessageText& planned) { return planned.copyOf.has_value(); });
    for (const std::string& path : std::views::keys(game.Files())) {
        const bool english = std::ranges::find(EnglishTextPacks, path) != std::end(EnglishTextPacks);
        const bool written = english ? !plan.stoneTexts.empty() || !plan.messageTexts.empty() : copies;
        if (!path.starts_with(TextPackFolder) || !path.ends_with(TextPackSuffix) || !written) {
            continue;
        }
        const std::string data = TextPack(game, path, zsDictionary, plan, english);
        tableChanged |= RaiseSize(table, path, data.size(), TextPackOverhead);
        compressToRomfs(path, data, zsDictionary);
    }
    for (auto& [path, pack] : packs) {
        for (const auto& [name, list] : pack.goodsLists) {
            // The game parses a goods list in a heap sized by the list's own entry, whose overhead over the list's size
            // differs from list to list.
            std::string& file = pack.files.at(name);
            const size_t overhead = Overhead(gameTable, name, file.size());
            file = byml::Write(list);
            tableChanged |= RaiseSize(table, name, file.size(), overhead);
        }
        const std::string data = sarc::Write(pack.files, sarc::ActorPackAlignment);
        tableChanged |= RaiseSize(table, path, data.size(), ActorPackOverhead);
        compressToRomfs(path, data, packDictionary);
    }
    for (const std::set<std::string>* items : { &notes, &ocarinas }) {
        for (const std::string& item : *items) {
            const std::string path = std::format("Pack/Actor/{}.pack.zs", item);
            const std::string data = sarc::Write(ActorPack(game, packDictionary, item), sarc::ActorPackAlignment);
            tableChanged |= RaiseSize(table, path, data.size(), ActorPackOverhead);
            compressToRomfs(path, data, packDictionary);
        }
    }
    for (const std::string& song : notes) {
        // The game loads the song's model info into a heap sized by its own entry, which every pack that holds it
        // shares, and whose overhead differs from one model info to another.
        const std::string info = ModelInfoPath(song);
        const std::string path = std::format("Pack/Actor/{}.pack.zs", song);
        const size_t gameSize = sarc::Parse(Decompress(game.Read(path), packDictionary)).at(info).size();
        tableChanged |= RaiseSize(table, info, ActorPack(game, packDictionary, song).at(info).size(),
                                  Overhead(gameTable, info, gameSize));
        AddSizeOf(table, NotePath(song), RupeeModel);
        tableChanged = true;
        compressToRomfs(NotePath(song), NoteModel(rupee, song), zsDictionary);
    }
    // Each new actor's pack.
    std::vector<const NewActor*> newActors;
    for (const auto* actors :
         { &goodsActors, &tokenCopies, &pickupCopies, &cowCopies, &dungeonItemCopies, &sceneCopies }) {
        for (const NewActor& actor : std::views::values(*actors)) {
            newActors.push_back(&actor);
        }
    }
    for (const NewActor* actor : newActors) {
        const std::string path = std::format("Pack/Actor/{}.pack.zs", actor->name);
        const std::string data = sarc::Write(actor->pack, sarc::ActorPackAlignment);
        AddSize(table, path, data.size(), ActorPackOverhead);
        tableChanged = true;
        compressToRomfs(path, data, packDictionary);
        if (actor->model) {
            AddSizeOf(table, actor->model->path, actor->model->madeFrom);
            compressToRomfs(actor->model->path, actor->model->data, zsDictionary);
        }
    }
    // The game shows an item's picture and its shadow by the name its ActorNameRef gives, so each copy has its item's.
    for (const PlannedDungeonItemCopy& copy : plan.dungeonItemCopies) {
        for (const auto& [folder, end] : { std::pair{ "Icon", "" }, std::pair{ "IconSh", "_Sh" } }) {
            const std::string picture = std::format("UI/Tex/{}/{}{}.bntx.zs", folder, copy.item, end);
            const std::string path = std::format("UI/Tex/{}/{}{}.bntx.zs", folder, copy.name, end);
            AddSizeOf(table, path, picture);
            tableChanged = true;
            addToRomfs(path, game.Read(picture));
        }
    }
    for (auto& [path, rows] : tables) {
        const bool edited =
            path == PouchActorInfoPath || (path == ActorInfoPath && (!notes.empty() || !ocarinas.empty()));
        if (newActors.empty() && !edited) {
            continue;
        }
        for (const NewActor* actor : newActors) {
            if (const auto row = actor->rows.find(path); row != actor->rows.end()) {
                AddRow(rows.root, row->second);
            }
        }
        const std::string data = byml::Write(rows);
        const size_t overhead = path == ActorInfoPath ? ActorInfoOverhead : RsdbTableOverhead;
        tableChanged |= RaiseSize(table, path, data.size(), overhead);
        compressToRomfs(path, data);
    }
    if (!plan.cowCopies.empty()) {
        for (const auto& [path, events] :
             { std::pair{ EventSettingPath, &*settings }, { AnalyzedEventPath, &*analyzed } }) {
            const std::string data = byml::Write(*events);
            tableChanged |= RaiseSize(table, path, data.size(), RsdbTableOverhead);
            compressToRomfs(path, data);
        }
    }
    // Each saved value a new game starts with, named once, by its name or by its hash.
    std::map<std::string, StartValue> startValues;
    std::map<uint32_t, std::string> started;
    const auto start = [&](const std::string& name, const StartValue& value) -> const std::string* {
        const auto [at, added] = started.emplace(ValueHash(name), name);
        if (!added) {
            return &at->second;
        }
        startValues.emplace(name, value);
        return nullptr;
    };
    for (const auto& [name, value] : plan.startValues) {
        if (const std::string* other = start(name, value)) {
            throw std::runtime_error(std::format("start values \"{}\" and \"{}\" name one saved value", *other, name));
        }
    }
    if (plan.openingSkipped) {
        if (const std::string* other = start(std::string(NaviWokeLink), true)) {
            throw std::runtime_error(std::format("the plan's start value \"{}\" names {}", *other, NaviWokeLink));
        }
    }
    std::map<std::string, StartValue> found;
    StartLife life{ .hearts = plan.startHearts };
    for (const std::string& item : plan.startItems) {
        try {
            AddFind(tables.find(PouchActorInfoPath)->second.root, RecordActor(game, packDictionary, item), found, life);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::format("start item {}: {}", item, e.what()));
        }
    }
    if (LifePerHeart * life.hearts != ShippedLife || life.magic != ShippedMagic) {
        editFile(std::string(StartSequence), [&](std::string& module) { SetStartLife(module, life); });
    }
    for (auto& [path, file] : editedFiles) {
        addToRomfs(path, std::move(file));
    }
    for (const auto& [name, value] : found) {
        if (const std::string* other = start(name, value)) {
            throw std::runtime_error(
                std::format("the plan's start value \"{}\" names {}, a start item's", *other, name));
        }
    }
    if (!startValues.empty() || !soldOnce.empty() || !plan.looseItems.empty() || !saved.empty() ||
        !plan.expressions.empty()) {
        if (const auto data = GameDataList(game, zsDictionary, startValues, soldOnce, plan.looseItems, saved,
                                           plan.expressions)) {
            tableChanged |= RaiseSize(table, GameDataListPath, data->size(), GameDataListOverhead);
            compressToRomfs(GameDataListPath, *data, zsDictionary);
        }
    }
    if (tableChanged) {
        compressToRomfs(SizeTablePath, table);
    }
    mod.merge(Compress(compressed));
    return mod;
}

void WriteFile(const std::filesystem::path& path, std::string_view data) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file.write(data.data(), std::streamsize(data.size()));
    file.close();
    if (!file) {
        throw std::runtime_error(std::format("{}: cannot write", path.string()));
    }
}
