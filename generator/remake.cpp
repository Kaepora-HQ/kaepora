#include "remake.h"
#include "setup.h"

#include "patcher/sold_count.h"

#include "soh/Enhancements/randomizer/3drando/fill.hpp"
#include "soh/Enhancements/randomizer/3drando/shops.hpp"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/dungeon.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/util.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <deque>
#include <format>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <stdexcept>
#include <string_view>

static constexpr unsigned char chestTable[] = {
#embed "../remake/chests.tsv"
};
static constexpr unsigned char itemTable[] = {
#embed "../remake/items.tsv"
};
static constexpr unsigned char stoneTable[] = {
#embed "../remake/stones.tsv"
};
static constexpr unsigned char placeTable[] = {
#embed "../remake/places.tsv"
};
static constexpr unsigned char itemNameTable[] = {
#embed "../remake/item_names.tsv"
};
static constexpr unsigned char chestHintTable[] = {
#embed "../remake/chest_hints.tsv"
};
static constexpr unsigned char junkTable[] = {
#embed "../remake/junk_hints.tsv"
};
static constexpr unsigned char prizeLineTable[] = {
#embed "../remake/prize_lines.tsv"
};
static constexpr unsigned char characterHintTable[] = {
#embed "../remake/character_hints.tsv"
};
static constexpr unsigned char ruleLineTable[] = {
#embed "../remake/rule_lines.tsv"
};
static constexpr unsigned char shopTable[] = {
#embed "../remake/shops.tsv"
};
static constexpr unsigned char keptGoodsTable[] = {
#embed "../remake/kept_goods.tsv"
};
static constexpr unsigned char shopGoodsTable[] = {
#embed "../remake/shop_goods.tsv"
};
static constexpr unsigned char giftTable[] = {
#embed "../remake/gifts.tsv"
};
static constexpr unsigned char rewardTable[] = {
#embed "../remake/rewards.tsv"
};
static constexpr unsigned char fountainClaimTable[] = {
#embed "../remake/fountain_claims.tsv"
};
static constexpr unsigned char cowTable[] = {
#embed "../remake/cows.tsv"
};
static constexpr unsigned char skulltulaTable[] = {
#embed "../remake/skulltulas.tsv"
};
static constexpr unsigned char looseItemTable[] = {
#embed "../remake/loose_items.tsv"
};
static constexpr unsigned char songTable[] = {
#embed "../remake/songs.tsv"
};
static constexpr unsigned char lessonCutTable[] = {
#embed "../remake/lesson_cuts.tsv"
};
static constexpr unsigned char tutorialTable[] = {
#embed "../remake/tutorials.tsv"
};

[[noreturn]] static void Fail(const std::string& message) {
    throw std::runtime_error(message);
}

static std::vector<std::vector<std::string>> ReadTable(const std::string& name, std::span<const unsigned char> table,
                                                       const std::string& header) {
    std::vector<std::string> lines = SohUtils::StringSplit({ table.begin(), table.end() }, "\n");
    if (lines.front() != header || !lines.back().empty()) {
        Fail(name + ": the header is not \"" + header + "\", or the last line has no newline");
    }
    lines.pop_back();
    std::vector<std::vector<std::string>> rows;
    for (size_t line = 1; line < lines.size(); ++line) {
        rows.push_back(SohUtils::StringSplit(lines[line], "\t"));
        if (rows.back().size() != SohUtils::StringSplit(header, "\t").size()) {
            Fail(name + " line " + std::to_string(line + 1) + ": wrong number of fields");
        }
    }
    return rows;
}

// A table's record of a place taken: a Bool's name; an Int's name, " >= " and a whole number; or an Enum's name,
// " not in " and the choices that leave the place untaken, comma separated.
static Record ParseRecord(const std::string& where, const std::string& text) {
    constexpr std::string_view atLeast = ">= ";
    constexpr std::string_view notIn = "not in ";
    const size_t space = text.find(' ');
    const std::string name = text.substr(0, space);
    const std::string reading = space == std::string::npos ? "" : text.substr(space + 1);
    if (!name.empty() && reading.empty()) {
        return TakenBool{ name };
    }
    if (!name.empty() && reading.starts_with(atLeast)) {
        int number = 0;
        const char* last = reading.data() + reading.size();
        const auto [end, error] = std::from_chars(reading.data() + atLeast.size(), last, number);
        if (error == std::errc() && end == last) {
            return TakenInt{ name, number };
        }
    }
    if (!name.empty() && reading.starts_with(notIn)) {
        const std::vector<std::string> choices = SohUtils::StringSplit(reading.substr(notIn.size()), ",");
        if (std::ranges::none_of(choices, &std::string::empty)) {
            return TakenEnum{ name, choices };
        }
    }
    Fail(where + "the record \"" + text +
         "\" is not a Bool's name, an Int's name >= a number, or an Enum's name not in its choices");
}

// The record that a flow's scene played: HavePlayedEvent and the event setting the flow's file is named for, the file's
// name up to its first dot.
static TakenBool Played(std::string_view flow) {
    const std::string_view file = flow.substr(flow.rfind('/') + 1);
    return { std::format("HavePlayedEvent.{}", file.substr(0, file.find('.'))) };
}

std::string RemakeChest::Actor::Folder() const {
    const std::string& file = files.front();
    size_t start = file.find('/') + 1;
    return file.substr(start, file.find('/', start) - start);
}

std::string RemakeChest::Folder() const {
    return actors.front().Folder();
}

static constexpr std::string_view ItemsHeader = "remake_item\tsoh_item\tspoiler_name";

static std::map<std::string, std::vector<RandomizerGet>> LoadItems() {
    std::map<std::string, std::vector<RandomizerGet>> items;
    size_t line = 1;
    for (const auto& row : ReadTable("remake/items.tsv", itemTable, std::string(ItemsHeader))) {
        const std::string where = "remake/items.tsv line " + std::to_string(++line) + ": ";
        const std::string& name = row[0];
        const std::string& sohName = row[1];
        if (name.empty()) {
            Fail(where + "no remake item");
        }
        auto found = Rando::StaticData::itemNameToEnum.find(sohName);
        if (found == Rando::StaticData::itemNameToEnum.end() || found->second == RG_NONE) {
            Fail(where + "unknown SoH item \"" + sohName + "\"");
        }
        std::vector<RandomizerGet>& candidates = items[name];
        if (std::ranges::find(candidates, found->second) != candidates.end()) {
            Fail(where + "repeats a row");
        }
        candidates.push_back(found->second);
    }
    return items;
}

const std::map<RandomizerGet, std::string>& SpoilerNames() {
    static const std::map<RandomizerGet, std::string> names = [] {
        const auto rows = ReadTable("remake/items.tsv", itemTable, std::string(ItemsHeader));
        std::map<RandomizerGet, std::string> names;
        for (const auto& row : rows) {
            if (row[2].empty()) {
                continue;
            }
            if (std::ranges::count(rows, row[1], [](const std::vector<std::string>& other) { return other[1]; }) > 1) {
                Fail("remake/items.tsv: \"" + row[1] + "\" has a name for the spoiler log and more than one row");
            }
            names.emplace(Rando::StaticData::itemNameToEnum.at(row[1]), row[2]);
        }
        return names;
    }();
    return names;
}

// A remake key, map or compass names no dungeon: the chest gives the one of the dungeon it stands in.
static RandomizerGet ResolveItem(const std::vector<RandomizerGet>& candidates, RandomizerCheck rc) {
    if (candidates.size() == 1) {
        return candidates.front();
    }
    const Rando::Location* location = Rando::StaticData::GetLocation(rc);
    if (!location->IsDungeon()) {
        return RG_NONE;
    }
    const Rando::DungeonInfo* dungeon =
        Rando::Context::GetInstance()->GetDungeon(location->GetArea() - RCAREA_DEKU_TREE);
    for (RandomizerGet item : candidates) {
        if (item == dungeon->GetSmallKey() || item == dungeon->GetBossKey() || item == dungeon->GetMap() ||
            item == dungeon->GetCompass()) {
            return item;
        }
    }
    return RG_NONE;
}

static void CheckSceneFiles(const std::string& where, const RemakeChest::Actor& actor) {
    for (const std::string& file : actor.files) {
        if (!file.starts_with("Banc/" + actor.Folder() + "/") || !file.ends_with(".bcett.byml.zs")) {
            Fail(where + "\"" + file + "\" is not a scene file in the Banc folder of the row's first file");
        }
    }
}

std::vector<RemakeChest> LoadRemakeChests() {
    const std::map<std::string, std::vector<RandomizerGet>> items = LoadItems();
    std::vector<RemakeChest> chests;
    std::map<RandomizerCheck, size_t> locations;
    std::map<RandomizerCheck, std::string> records;
    std::set<std::string> hashes;
    size_t line = 1;
    for (const auto& row :
         ReadTable("remake/chests.tsv", chestTable, "location\thash\tfiles\titem\tshuffled\tnote\trecord")) {
        const std::string where = "remake/chests.tsv line " + std::to_string(++line) + ": ";
        const std::string& name = row[0];
        const std::string& hash = row[1];
        const std::string& files = row[2];
        const std::string& item = row[3];
        const std::string& shuffled = row[4];
        const std::string& note = row[5];
        const std::string& record = row[6];

        if (hash.empty() != files.empty() || (hash.empty() && !item.empty())) {
            Fail(where + "a row with no remake chest leaves hash, files and item empty");
        }
        if (!hash.empty() &&
            (hash.find_first_not_of("0123456789") != std::string::npos || !hashes.insert(hash).second)) {
            Fail(where + "the hash \"" + hash + "\" is not a decimal number or repeats");
        }
        if (shuffled != "yes" && shuffled != "no") {
            Fail(where + "shuffled is neither yes nor no");
        }
        if (shuffled == "no" && note.empty()) {
            Fail(where + "a row that is not shuffled needs a note");
        }
        const RemakeChest::Actor actor{ hash, SohUtils::StringSplit(files, ",") };
        if (!hash.empty()) {
            CheckSceneFiles(where, actor);
        }
        if (name.empty()) {
            if (hash.empty() || shuffled == "yes" || !record.empty()) {
                Fail(where + "a row with no location is a remake chest that is not shuffled, with no record");
            }
            continue;
        }
        auto location = Rando::StaticData::locationNameToEnum.find(name);
        if (location == Rando::StaticData::locationNameToEnum.end()) {
            Fail(where + "\"" + name + "\" is not a SoH location");
        }
        if (records.try_emplace(location->second, record).first->second != record) {
            Fail(where + "\"" + record + "\" is not the record of the location's other rows");
        }

        auto candidates = items.find(item);
        if (!item.empty() && candidates == items.end()) {
            Fail(where + "unknown remake item \"" + item + "\"");
        }
        auto [index, added] = locations.try_emplace(location->second, chests.size());
        if (added) {
            RemakeChest chest{ location->second, {}, item, RG_NONE, shuffled == "yes" };
            if (!item.empty()) {
                chest.sohItem = ResolveItem(candidates->second, chest.location);
                if (chest.sohItem == RG_NONE) {
                    Fail(where + "no SoH item for \"" + item + "\" in this location's dungeon");
                }
            }
            if (chest.shuffled && chest.sohItem == RG_NONE) {
                Fail(where + "a shuffled chest needs a remake chest whose item stands for a SoH item");
            }
            chests.push_back(std::move(chest));
        } else if (hash.empty() || chests[index->second].actors.empty() ||
                   (shuffled == "yes") != chests[index->second].shuffled) {
            Fail(where + "repeats the location \"" + name + "\" for anything but another copy of its chest");
        }
        if (!hash.empty()) {
            chests[index->second].actors.push_back(actor);
        }
    }
    for (RemakeChest& chest : chests) {
        if (const std::string& record = records.at(chest.location); !record.empty()) {
            chest.records = { ParseRecord("remake/chests.tsv: ", record) };
            continue;
        }
        for (const RemakeChest::Actor& actor : chest.actors) {
            chest.records.push_back(TakenBool{ "IsTreasureBoxOpen." + actor.hash });
        }
    }

    for (const Rando::Location& location : Rando::StaticData::GetLocationTable()) {
        if (location.GetActorID() == ACTOR_EN_BOX && location.GetQuest() != RCQUEST_MQ &&
            !locations.contains(location.GetRandomizerCheck())) {
            Fail("remake/chests.tsv: no row for the SoH chest location \"" + location.GetName() + "\"");
        }
    }
    return chests;
}

std::vector<RemakeChest> LoadRemakeLooseItems() {
    const std::map<std::string, std::vector<RandomizerGet>> items = LoadItems();
    std::vector<RemakeChest> looseItems;
    std::set<RandomizerCheck> locations;
    std::set<std::string> hashes;
    size_t line = 1;
    for (const auto& row : ReadTable("remake/loose_items.tsv", looseItemTable, "location\thash\tfiles\titem\trecord")) {
        const std::string where = std::format("remake/loose_items.tsv line {}: ", ++line);
        const auto location = Rando::StaticData::locationNameToEnum.find(row[0]);
        if (location == Rando::StaticData::locationNameToEnum.end() ||
            Rando::StaticData::GetLocation(location->second)->GetQuest() == RCQUEST_MQ ||
            !locations.insert(location->second).second) {
            Fail(where + "\"" + row[0] + "\" is not a location of SoH's vanilla layouts, or repeats");
        }
        const std::string& hash = row[1];
        if (hash.empty() || hash.find_first_not_of("0123456789") != std::string::npos || !hashes.insert(hash).second) {
            Fail(where + "the hash \"" + hash + "\" is not a decimal number or repeats");
        }
        const RemakeChest::Actor actor{ hash, SohUtils::StringSplit(row[2], ",") };
        CheckSceneFiles(where, actor);
        const auto candidates = items.find(row[3]);
        const RandomizerGet sohItem =
            candidates == items.end() ? RG_NONE : ResolveItem(candidates->second, location->second);
        if (sohItem != Rando::StaticData::GetLocation(location->second)->GetVanillaItem()) {
            Fail(where + "\"" + row[3] + "\" is not the remake item for what the location gives in SoH");
        }
        looseItems.push_back({ .location = location->second,
                               .actors = { actor },
                               .item = row[3],
                               .sohItem = sohItem,
                               .shuffled = true,
                               .records = { row[4].empty() ? Record(TakenKey{ hash }) : ParseRecord(where, row[4]) } });
    }
    return looseItems;
}

static RandomizerCheck LocationNamed(const std::string& where, const std::string& name) {
    auto location = Rando::StaticData::locationNameToEnum.find(name);
    if (location == Rando::StaticData::locationNameToEnum.end()) {
        Fail(where + "\"" + name + "\" is not a SoH location");
    }
    return location->second;
}

static size_t Count(const std::string& where, const std::string& text) {
    size_t count = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
    if (error != std::errc() || end != text.data() + text.size() || count == 0) {
        Fail(where + "\"" + text + "\" is not a whole number above 0");
    }
    return count;
}

static Fit ReadFit(const std::string& where, const std::string& lineLength, const std::string& boxLines) {
    return { .lineLength = Count(where, lineLength), .boxLines = Count(where, boxLines) };
}

// The numbered slots of the sentence, [[1]] to [[count]] in any order. A slot may name a setting of the rule lines
// instead, as [[Door of Time]]. Throws on any other slot or a numbered one there twice.
static size_t Slots(const std::string& where, std::string_view sentence, size_t count, const RemakeHintTables& tables) {
    std::set<size_t> slots;
    for (size_t open = sentence.find("[["); open != std::string_view::npos; open = sentence.find("[[", open + 1)) {
        const size_t close = sentence.find("]]", open);
        const std::string named(sentence.substr(open + 2, close - open - 2));
        if (close != std::string_view::npos && tables.ruleLines.contains(named)) {
            continue;
        }
        const size_t slot = Count(where, named);
        if (close == std::string_view::npos || slot > count || !slots.insert(slot).second) {
            Fail(where + std::format("a slot that is not one of [[1]] to [[{}]] or a ruled setting, or one there twice",
                                     count));
        }
    }
    return slots.size();
}

// Throws unless the sentence has every slot from [[1]] to [[count]], each once.
static void CheckEverySlot(const std::string& where, std::string_view sentence, size_t count,
                           const RemakeHintTables& tables) {
    if (Slots(where, sentence, count, tables) != count) {
        Fail(where + std::format("a sentence without every slot from [[1]] to [[{}]]", count));
    }
}

// The copy a table row asks for, if it names one: the label it copies and the flow:event:parameter that shows it.
static std::optional<MessageCopy> Copy(const std::string& where, const std::string& file, const std::string& of,
                                       const std::string& shownAt) {
    if (of.empty() && shownAt.empty()) {
        return std::nullopt;
    }
    const std::vector<std::string> shown = SohUtils::StringSplit(shownAt, ":");
    if (of.empty() || shown.size() != 3 || !file.ends_with(".msbt")) {
        Fail(where + "a copy names the label it copies and flow:event:parameter that shows it");
    }
    return MessageCopy{ .of = of, .flow = shown[0], .event = shown[1], .param = shown[2] };
}

static std::vector<RandomizerCheck> LocationsNamed(const std::string& where, const std::string& names) {
    std::vector<RandomizerCheck> locations;
    for (const std::string& name : SohUtils::StringSplit(names, ",")) {
        locations.push_back(LocationNamed(where, name));
    }
    return locations;
}

// The SoH area whose locations' names start with the prefix.
static RandomizerCheckArea AreaNamed(const std::string& where, const std::string& prefix) {
    for (int area = RCAREA_KOKIRI_FOREST; area < RCAREA_INVALID; ++area) {
        if (SohUtils::GetRandomizerCheckAreaPrefix(area) == prefix) {
            return RandomizerCheckArea(area);
        }
    }
    Fail(where + "\"" + prefix + "\" is not the prefix of a SoH area");
}

// The game's dungeon items are Item_Dungeon_ and their kind, and a copy's name keeps only the kind.
constexpr std::string_view DungeonItemPrefix = "Item_Dungeon_";

// A gift or a cow holds up its item by at most this many characters of the item's name; a longer name holds up
// nothing, and the item's window waits (read in the game's main at 0x26AA854, and seen in the game).
constexpr size_t HeldUpNameLength = 31;

std::string NamedForItsDungeon(std::string_view item, std::string_view folder) {
    return std::format("{}_{}", item.substr(DungeonItemPrefix.size()), folder);
}

// The Gerudo Proving Grounds and Ganondorf's Castle have no map and no compass.
static bool HasMapAndCompass(const Dungeon& dungeon) {
    return dungeon.folder != "GerudoTrainingGround" && dungeon.folder != "InsideGanonCastle";
}

// The five temples and Ganondorf's Castle have a boss key.
static bool HasBossKey(const Dungeon& dungeon) {
    return dungeon.folder.ends_with("Temple") || dungeon.folder == "InsideGanonCastle";
}

// The dungeons with a boss key, the Bottom of the Well and the Gerudo Proving Grounds have small keys.
static bool HasSmallKey(const Dungeon& dungeon) {
    return HasBossKey(dungeon) || dungeon.folder == "BottomOfTheWell" || dungeon.folder == "GerudoTrainingGround";
}

// The words of a dungeon item named for its dungeon, for each dungeon that has the item: what its get line and a hint
// call it ({2}), and the game's name, get line and caption of the item, with the dungeon named where the game's own
// words are true only inside it, by the name its items take ({0}) or as a sentence names it ({1}). The game picks each
// message by the item's name and a suffix of its own.
struct NamedItemWords {
    std::string_view item;
    bool (*has)(const Dungeon&);
    std::string_view phrase;
    std::array<std::pair<std::string_view, std::string_view>, 3> words; // the suffix of a message's label, and its text
};
constexpr NamedItemWords NamedItems[] = {
    { "Item_Dungeon_Map",
      HasMapAndCompass,
      "the dungeon map for {1}",
      { { { "_Name", "{0} Map" },
          { "_GetMessage", "You found {2}!" },
          { "_GetCaption", "Now you have a detailed map of {1}.\nYour location is marked with an arrow." } } } },
    { "Item_Dungeon_Compass",
      HasMapAndCompass,
      "the compass for {1}",
      { { { "_Name", "{0} Compass" },
          { "_GetMessage", "You found {2}!" },
          { "_GetCaption", "You can use this to find the treasure chests\nand hidden secrets in {1}!" } } } },
    { "Item_Dungeon_BossKey",
      HasBossKey,
      "the boss key for {1}",
      { { { "_Name", "{0} Boss Key" },
          { "_GetMessage", "You found {2}!" },
          { "_GetCaption", "With this, you'll be able to enter the chamber\nwhere the boss of {1} lurks!" } } } },
    { "Item_Dungeon_SmallKey",
      HasSmallKey,
      "a small key for {1}",
      { { { "_Name", "{0} Small Key" },
          { "_GetMessage", "You found {2}!" },
          { "_GetCaption", "You can use it to unlock doors in {1},\nbut it won't fit locks you find elsewhere." } } } },
};

static_assert(std::ranges::all_of(NamedItems, [](const NamedItemWords& named) {
    return std::ranges::all_of(Dungeons, [&](const Dungeon& dungeon) {
        return named.item.size() - DungeonItemPrefix.size() + 1 + dungeon.folder.size() <= HeldUpNameLength;
    });
}));

// The name a dungeon's items take: the dungeon's own, but for Ganondorf's Castle the name its sentences give it, as
// its own, Inside Ganondorf's Castle, names where its banner shows.
static std::string_view ItemsName(const Dungeon& dungeon) {
    return dungeon.folder == "InsideGanonCastle" ? Says(dungeon) : Name(dungeon);
}

struct NamedItemMessage {
    std::string label;
    std::string copyOf;
    std::string text;
};

// A dungeon item named for its dungeon: what a hint calls it, and its messages.
struct NamedCopy {
    std::string phrase;
    std::vector<NamedItemMessage> messages;
};

static const std::map<std::string, NamedCopy>& NamedCopies() {
    static const std::map<std::string, NamedCopy> copies = [] {
        std::map<std::string, NamedCopy> named;
        for (const auto& [item, has, phrase, words] : NamedItems) {
            for (const Dungeon& dungeon : Dungeons | std::views::filter(has)) {
                NamedCopy& copy = named[NamedForItsDungeon(item, dungeon.folder)];
                const std::string_view name = ItemsName(dungeon);
                const std::string_view says = Says(dungeon);
                copy.phrase = std::vformat(phrase, std::make_format_args(name, says));
                for (const auto& [suffix, text] : words) {
                    copy.messages.push_back(
                        { .label = NamedForItsDungeon(item, dungeon.folder) + std::string(suffix),
                          .copyOf = std::string(item) + std::string(suffix),
                          .text = std::vformat(text, std::make_format_args(name, says, copy.phrase)) });
                }
            }
        }
        return named;
    }();
    return copies;
}

constexpr std::string_view ItemMessages = "ActorMsg/PouchContent.msbt";

static std::string ItemPhrase(const std::string& where, const std::vector<std::string>& row) {
    const std::string& name = row[2];
    const std::string& article = row[3];
    if (name.empty() || (article != "" && article != "a" && article != "an" && article != "the")) {
        Fail(where + "no name, or an article other than a, an or the");
    }
    return article.empty() ? name : article + " " + name;
}

static const std::vector<std::vector<std::string>>& PlaceRows() {
    static const std::vector<std::vector<std::string>> rows =
        ReadTable("remake/places.tsv", placeTable, "area\tlabel\tname\tsays\tscenes");
    return rows;
}

static const std::vector<std::string>& PlaceRow(const Dungeon& dungeon) {
    const auto& rows = PlaceRows();
    const auto row =
        std::ranges::find(rows, dungeon.folder, [](const std::vector<std::string>& row) { return row[1]; });
    if (row == rows.end()) {
        Fail("remake/places.tsv has no place labeled " + std::string(dungeon.folder));
    }
    return *row;
}

std::string_view Name(const Dungeon& dungeon) {
    return PlaceRow(dungeon)[2];
}

std::string_view Says(const Dungeon& dungeon) {
    return PlaceRow(dungeon)[3];
}

std::vector<RemakeArea> LoadRemakeAreas() {
    std::vector<RemakeArea> areas;
    size_t line = 1;
    for (const auto& row : PlaceRows()) {
        RemakeArea& area = areas.emplace_back();
        area.area = AreaNamed(std::format("remake/places.tsv line {}: ", ++line), row[0]);
        area.name = row[2];
        if (!row[4].empty()) {
            area.scenes = SohUtils::StringSplit(row[4], ",");
        }
    }
    return areas;
}

RemakeHintTables LoadRemakeHintTables(const std::vector<RemakeChest>& chests, const std::vector<RemakeShopSlot>& shops,
                                      const std::vector<RemakeGift>& gifts,
                                      const std::vector<RemakeSkulltula>& skulltulas,
                                      const std::vector<RemakeSongPlace>& songs) {
    RemakeHintTables tables;
    size_t line = 1;
    for (const auto& row : ReadTable("remake/stones.tsv", stoneTable, "label\tlocation")) {
        const std::string where = std::format("remake/stones.tsv line {}: ", ++line);
        const RandomizerCheck location = LocationNamed(where, row[1]);
        if (row[0].empty() || Rando::StaticData::GetLocation(location)->GetRCType() != RCTYPE_GOSSIP_STONE ||
            std::ranges::find(tables.stones, row[0], &RemakeStone::label) != tables.stones.end() ||
            std::ranges::find(tables.stones, location, &RemakeStone::location) != tables.stones.end()) {
            Fail(where + "no label, a location that is not a gossip stone, or a stone listed twice");
        }
        tables.stones.push_back({ row[0], location });
    }

    line = 1;
    for (const auto& row : PlaceRows()) {
        const std::string where = std::format("remake/places.tsv line {}: ", ++line);
        if (row[3].empty() || !tables.places.emplace(AreaNamed(where, row[0]), row[3]).second) {
            Fail(where + "\"" + row[0] + "\" repeats an area, or says nothing");
        }
    }

    const std::map<std::string, std::vector<RandomizerGet>> items = LoadItems();
    line = 1;
    for (const auto& row : ReadTable("remake/item_names.tsv", itemNameTable, "remake_item\tlabel\tname\tarticle")) {
        const std::string where = std::format("remake/item_names.tsv line {}: ", ++line);
        if (!items.contains(row[0]) || !tables.itemsByRemakeName.emplace(row[0], ItemPhrase(where, row)).second) {
            Fail(where + "\"" + row[0] + "\" is not an item of remake/items.tsv, or repeats one");
        }
    }
    // A hint names a dungeon item named for its dungeon as its get line does.
    for (const auto& [copy, named] : NamedCopies()) {
        tables.itemsByRemakeName.emplace(copy, named.phrase);
    }

    line = 1;
    for (const auto& row : ReadTable("remake/chest_hints.tsv", chestHintTable, "location\tsentence")) {
        const std::string where = std::format("remake/chest_hints.tsv line {}: ", ++line);
        CheckEverySlot(where, row[1], 1, tables);
        if (!tables.chestSentences.emplace(LocationNamed(where, row[0]), row[1]).second) {
            Fail(where + "a location listed twice");
        }
    }

    for (const auto& row : ReadTable("remake/junk_hints.tsv", junkTable, "hint")) {
        tables.junk.push_back(row[0]);
    }

    // Records what each place a line names gives in the game, which a line names where the seed keeps the place.
    const auto keepOwnItems = [&](const std::string& where, const std::vector<RandomizerCheck>& places) {
        for (RandomizerCheck place : places) {
            if (const auto chest = std::ranges::find(chests, place, &RemakeChest::location); chest != chests.end()) {
                tables.ownItems.emplace(place, chest->item);
            } else if (const auto gift = std::ranges::find(gifts, place, &RemakeGift::location); gift != gifts.end()) {
                tables.ownItems.emplace(place, gift->item);
            } else if (const auto song = std::ranges::find(songs, place, &RemakeSongPlace::location);
                       song != songs.end()) {
                tables.ownItems.emplace(place, song->item);
            } else {
                Fail(where + "\"" + Rando::StaticData::GetLocation(place)->GetName() +
                     "\" is no chest of remake/chests.tsv, no gift and no song place");
            }
        }
    };
    // The rule lines: one for every choice of each setting the altar tells the rule of.
    std::map<std::string, std::set<std::string>> ruled;
    const auto rules = [&](std::string_view setting, const auto& choices) {
        for (const auto& [value, word] : choices) {
            ruled[std::string(setting)].emplace(word);
        }
    };
    rules(DoorOfTimeSetting, DoorOfTimeChoices);
    rules(BridgeSetting, BridgeChoices);
    rules(GanonsBossKeySetting, GanonsBossKeyChoices);
    line = 1;
    for (const auto& row : ReadTable("remake/rule_lines.tsv", ruleLineTable, "setting\tchoice\tline")) {
        const std::string where = std::format("remake/rule_lines.tsv line {}: ", ++line);
        if (!ruled.contains(row[0]) || !ruled.at(row[0]).contains(row[1]) || row[2].empty() ||
            !tables.ruleLines[row[0]].emplace(row[1], row[2]).second) {
            Fail(where + "no choice of a ruled setting, no line, or a choice listed twice");
        }
    }
    for (const auto& [setting, choices] : ruled) {
        if (tables.ruleLines[setting].size() != choices.size()) {
            Fail("remake/rule_lines.tsv has no line for a choice of " + setting);
        }
    }

    line = 1;
    for (const auto& row : ReadTable("remake/prize_lines.tsv", prizeLineTable,
                                     "places\tfile\tlabel\tcopy_of\tshown_at\tsentence\tline_length\tbox_lines")) {
        const std::string where = std::format("remake/prize_lines.tsv line {}: ", ++line);
        const std::vector<RandomizerCheck> places = LocationsNamed(where, row[0]);
        keepOwnItems(where, places);
        if (row[1].empty() || row[2].empty() || row[5].empty()) {
            Fail(where + "no file, label or sentence");
        }
        Slots(where, row[5], places.size(), tables);
        tables.prizeLines.push_back({ .places = places,
                                      .file = row[1],
                                      .label = row[2],
                                      .copy = Copy(where, row[1], row[3], row[4]),
                                      .sentence = row[5],
                                      .fit = ReadFit(where, row[6], row[7]) });
    }

    line = 1;
    for (const auto& row :
         ReadTable("remake/character_hints.tsv", characterHintTable,
                   "hint\titems\tplaces\tshuffled\tfile\tlabel\tcopy_of\tshown_at\tafter\tsentence\tline_length\t"
                   "box_lines")) {
        const std::string where = std::format("remake/character_hints.tsv line {}: ", ++line);
        if (row[0].empty() || row[1].empty() == row[2].empty() || row[4].empty() || row[5].empty() ||
            (row[3] != "" && (row[3] != "yes" || row[1].empty())) || (row[8] != "" && row[8] != "yes")) {
            Fail(where + "no name, file or label, both items and places or neither, a shuffled other than yes or on "
                         "places, or an after other than yes");
        }
        std::variant<std::vector<RandomizerGet>, std::vector<RandomizerCheck>> subject;
        if (!row[1].empty()) {
            std::vector<RandomizerGet> items;
            for (const std::string& name : SohUtils::StringSplit(row[1], ",")) {
                const auto item = Rando::StaticData::itemNameToEnum.find(name);
                if (item == Rando::StaticData::itemNameToEnum.end() || item->second == RG_NONE) {
                    Fail(where + "\"" + name + "\" is not a SoH item");
                }
                items.push_back(item->second);
            }
            CheckEverySlot(where, row[9], items.size(), tables);
            subject = items;
        } else {
            const std::vector<RandomizerCheck> places = LocationsNamed(where, row[2]);
            keepOwnItems(where, places);
            subject = places;
            CheckEverySlot(where, row[9], places.size(), tables);
        }
        tables.characterHints.push_back({ .name = row[0],
                                          .subject = subject,
                                          .shuffled = row[3] == "yes",
                                          .file = row[4],
                                          .label = row[5],
                                          .copy = Copy(where, row[4], row[6], row[7]),
                                          .after = row[8] == "yes",
                                          .sentence = row[9],
                                          .fit = ReadFit(where, row[10], row[11]) });
    }

    std::set<RandomizerCheck> shuffled;
    const auto addShuffled = [&](RandomizerCheck rc, const std::string& item) {
        shuffled.insert(rc);
        const Rando::Location* location = Rando::StaticData::GetLocation(rc);
        if (!tables.chestSentences.contains(rc) || !tables.itemsByRemakeName.contains(item) ||
            !tables.places.contains(location->GetArea())) {
            Fail("\"" + location->GetName() + "\" has no sentence in remake/chest_hints.tsv, its item no name in " +
                 "remake/item_names.tsv, or its area no name in remake/places.tsv");
        }
    };
    for (const RemakeChest& chest : chests) {
        if (chest.shuffled) {
            addShuffled(chest.location, chest.item);
        }
    }
    for (const RemakeShopSlot& slot : shops) {
        addShuffled(slot.location, std::string(FillerName));
    }
    for (const RemakeGift& gift : gifts) {
        addShuffled(gift.location, gift.item);
    }
    for (const RemakeSkulltula& skulltula : skulltulas) {
        addShuffled(skulltula.location, std::string(TokenName));
    }
    for (const RemakeSongPlace& place : songs) {
        addShuffled(place.location, place.item);
    }
    for (const auto& [location, sentence] : tables.chestSentences) {
        if (!shuffled.contains(location)) {
            Fail("remake/chest_hints.tsv: \"" + Rando::StaticData::GetLocation(location)->GetName() +
                 "\" is not a shuffled chest, or a shop slot, gift, skulltula or song place that can be shuffled");
        }
    }
    return tables;
}

std::map<RandomizerCheck, std::string> PlacedRemakeItems(const std::vector<RemakeChest>& chests,
                                                         const std::vector<RemakeShopSlot>& shops,
                                                         const std::vector<RemakeGift>& gifts,
                                                         const std::vector<RemakeSkulltula>& skulltulas,
                                                         const std::vector<RemakeSongPlace>& songs) {
    std::map<RandomizerGet, std::deque<std::string>> names;
    for (const RemakeChest& chest : chests) {
        if (chest.shuffled) {
            names[chest.sohItem].push_back(chest.item);
        }
    }
    names[Filler].insert(names[Filler].end(), shops.size(), std::string(FillerName));
    if (CardPooledWithoutAPlace()) {
        names[RG_GERUDO_MEMBERSHIP_CARD].emplace_back(PassName);
    }
    for (const RemakeGift& gift : gifts) {
        names[gift.sohItem].push_back(gift.item);
    }
    for (const RemakeSkulltula& skulltula : skulltulas) {
        names[skulltula.sohItem].push_back(skulltula.item);
    }
    for (const RemakeSongPlace& place : songs) {
        names[place.sohItem].push_back(place.item);
    }
    std::map<RandomizerCheck, std::string> placed;
    const auto place = [&](RandomizerCheck location) {
        RandomizerGet item = Rando::Context::GetInstance()->GetItemLocation(location)->GetPlacedRandomizerGet();
        std::deque<std::string>& candidates = names.at(item);
        placed.emplace(location, candidates.front());
        candidates.pop_front();
    };
    for (const RemakeChest& chest : chests) {
        if (chest.shuffled) {
            place(chest.location);
        }
    }
    for (const RemakeShopSlot& slot : shops) {
        place(slot.location);
    }
    for (const RemakeGift& gift : gifts) {
        place(gift.location);
    }
    for (const RemakeSkulltula& skulltula : skulltulas) {
        place(skulltula.location);
    }
    for (const RemakeSongPlace& song : songs) {
        place(song.location);
    }
    return placed;
}

std::vector<RemakeShopSlot> LoadRemakeShops() {
    std::vector<RemakeShopSlot> slots;
    std::set<RandomizerCheck> locations;
    size_t line = 1;
    for (const auto& row :
         ReadTable("remake/shops.tsv", shopTable, "location\tnumber\tslot\tshopkeepers\tshelves\tgoods")) {
        const std::string where = "remake/shops.tsv line " + std::to_string(++line) + ": ";
        const auto location = Rando::StaticData::locationNameToEnum.find(row[0]);
        if (location == Rando::StaticData::locationNameToEnum.end() ||
            Rando::StaticData::GetLocation(location->second)->GetRCType() != RCTYPE_SHOP ||
            !locations.insert(location->second).second) {
            Fail(where + "\"" + row[0] + "\" is not a SoH shop location, or repeats");
        }
        const std::string next = std::to_string(slots.size() % 8 + 1);
        if (row[1] != next) {
            Fail(where + "the number is not " + next + ", as each shop's rows come together, items 1 to 8 in turn");
        }
        if (row[2].size() != 1 || row[2][0] < '0' || row[2][0] > '7') {
            Fail(where + "the slot is not 0 to 7");
        }
        RemakeShopSlot slot{ .location = location->second, .number = row[1][0] - '0', .slot = row[2][0] - '0' };
        for (const std::string& cell : SohUtils::StringSplit(row[3], ",")) {
            const size_t colon = cell.find(':');
            slot.shopkeepers.push_back({ .actor = cell.substr(0, colon), .goodsList = cell.substr(colon + 1) });
            slot.records.push_back(TakenInt{ SoldCount(slot.shopkeepers.back().actor, slot.slot), 1 });
        }
        for (const std::string& cell : SohUtils::StringSplit(row[4], ",")) {
            const size_t colon = cell.rfind(':');
            slot.shelves.push_back({ .file = cell.substr(0, colon), .hash = cell.substr(colon + 1) });
        }
        slots.push_back(std::move(slot));
    }
    for (const Rando::Location& location : Rando::StaticData::GetLocationTable()) {
        if (location.GetRCType() == RCTYPE_SHOP && !locations.contains(location.GetRandomizerCheck())) {
            Fail("remake/shops.tsv: no row for the SoH shop location \"" + location.GetName() + "\"");
        }
    }
    return slots;
}

std::map<RandomizerGet, KeptGoods> LoadKeptGoods() {
    std::map<RandomizerGet, KeptGoods> kept;
    size_t line = 1;
    for (const auto& row : ReadTable("remake/kept_goods.tsv", keptGoodsTable, "item\tgoods\tprice")) {
        const std::string where = "remake/kept_goods.tsv line " + std::to_string(++line) + ": ";
        const auto item = Rando::StaticData::itemNameToEnum.find(row[0]);
        if (item == Rando::StaticData::itemNameToEnum.end() ||
            Rando::StaticData::RetrieveItem(item->second).GetItemType() != ITEMTYPE_SHOP) {
            Fail(where + "\"" + row[0] + "\" is no SoH item a shop sells");
        }
        int price = 0;
        const auto [end, error] = std::from_chars(row[2].data(), row[2].data() + row[2].size(), price);
        if (row[1].empty() || error != std::errc() || end != row[2].data() + row[2].size() ||
            !kept.emplace(item->second, KeptGoods{ .goods = row[1], .price = price }).second) {
            Fail(where + "no goods actor, a price that is no number, or a repeated item");
        }
    }
    for (const RandomizerGet item : GetMinVanillaShopItems(0)) {
        if (!kept.contains(item)) {
            Fail("remake/kept_goods.tsv: no row for \"" + Rando::StaticData::RetrieveItem(item).GetName().GetEnglish() +
                 "\", which SoH keeps on a shop's shelf");
        }
    }
    return kept;
}

std::string KeptGoodsName(RandomizerGet item) {
    const std::string name = Rando::StaticData::RetrieveItem(item).GetName().GetEnglish();
    return name.substr(0, name.find(" ["));
}

void CheckShopGoods(const std::vector<RemakeChest>& chests, const std::vector<RemakeGift>& gifts) {
    std::set<std::string> holdable{ std::string(FillerName), std::string(TokenName) };
    for (const RemakeChest& chest : chests) {
        if (chest.shuffled && !KeptFromShops(chest.sohItem) && !KeptInChests(chest.sohItem)) {
            holdable.insert(chest.item);
        }
    }
    for (const RemakeGift& gift : gifts) {
        if (!KeptFromShops(gift.sohItem) && !KeptInChestsAndCalls(gift.sohItem) && !KeptInChests(gift.sohItem)) {
            holdable.insert(gift.item);
        }
    }
    std::set<std::string> rows;
    size_t line = 1;
    for (const auto& row :
         ReadTable("remake/shop_goods.tsv", shopGoodsTable, "item\tgoods\tpose\tbottom\ttop\twidth\treach")) {
        const std::string where = std::format("remake/shop_goods.tsv line {}: ", ++line);
        if (!holdable.contains(row[0]) || !rows.insert(row[0]).second) {
            Fail(where + "\"" + row[0] + "\" is no item a shop slot can hold, or repeats one");
        }
    }
    for (const std::string& item : holdable) {
        if (!rows.contains(item)) {
            Fail("remake/shop_goods.tsv: no row for " + item + ", which a shop slot can hold");
        }
    }
}

static constexpr std::string_view GivesHeader = "location\tflow\tevent\tparam\tgives\titem";

static std::vector<RemakeGift> LoadGives(const std::string& file, const std::vector<std::vector<std::string>>& rows,
                                         const std::vector<RemakeChest>& chests) {
    const std::map<std::string, std::vector<RandomizerGet>> items = LoadItems();
    std::vector<RemakeGift> gifts;
    size_t line = 1;
    for (const auto& row : rows) {
        const std::string where = std::format("{} line {}: ", file, ++line);
        const std::string& name = row[0];
        const std::string& flow = row[1];
        const std::string& item = row[5];
        const RandomizerCheck location = LocationNamed(where, name);
        if (std::ranges::find(chests, location, &RemakeChest::location) != chests.end()) {
            Fail(where + "\"" + name + "\" is a location of remake/chests.tsv");
        }
        if (!flow.starts_with("Event/EventFlow/") || !flow.ends_with(".bfevfl.zs")) {
            Fail(where + "\"" + flow + "\" is not an event flow under Event/EventFlow/");
        }
        const auto candidates = items.find(item);
        if (candidates == items.end() || candidates->second.size() != 1) {
            Fail(where + "\"" + item + "\" is not an item of remake/items.tsv that stands for one SoH item");
        }
        // With the place left out of the shuffle, the logic counts what SoH's location list says it gives.
        if (candidates->second.front() != Rando::StaticData::GetLocation(location)->GetVanillaItem()) {
            Fail(where + "\"" + item + "\" is not the remake item for what the location gives in SoH");
        }
        auto gift = std::ranges::find(gifts, location, &RemakeGift::location);
        if (gift == gifts.end()) {
            gift = gifts.insert(
                gifts.end(), RemakeGift{ .location = location, .item = item, .sohItem = candidates->second.front() });
        } else if (gift->item != item) {
            Fail(where + "\"" + name + "\" gives another item at another site");
        }
        gift->sites.push_back({ .flow = flow, .event = row[2], .param = row[3] });
    }
    return gifts;
}

// The claim of the mod's own on which Biggoron gives once with his place shuffled: Kaepora_Once_ and the hash of his
// placement.
static constexpr std::string_view biggoronClaim = "Kaepora_Once_14299450766367161284";

std::vector<GroupedGift> LoadRemakeGifts(const std::vector<RemakeChest>& chests) {
    const std::string file = "remake/gifts.tsv";
    const auto rows = ReadTable(file, giftTable, std::string(GivesHeader) + "\tgroup\tplace\tcast\trecord");
    std::map<RandomizerCheck, GiftGroup> groups;
    std::map<RandomizerCheck, std::string> places;
    std::map<RandomizerCheck, std::string> casts;
    std::map<RandomizerCheck, std::string> records;
    size_t line = 1;
    for (const auto& row : rows) {
        const std::string where = std::format("{} line {}: ", file, ++line);
        const RandomizerCheck location = LocationNamed(where, row[0]);
        const auto group = std::ranges::find(GiftGroups, row[6], &GiftGroup::name);
        if (group == std::end(GiftGroups) || groups.try_emplace(location, *group).first->second != *group) {
            Fail(where + "\"" + row[6] + "\" is no group of \"Gifts\", or not the group of the location's other rows");
        }
        if (places.try_emplace(location, row[7]).first->second != row[7]) {
            Fail(where + "\"" + row[7] + "\" is not the place of the location's other rows");
        }
        if (casts.try_emplace(location, row[8]).first->second != row[8]) {
            Fail(where + "\"" + row[8] + "\" is not the cast of the location's other rows");
        }
        if (records.try_emplace(location, row[9]).first->second != row[9]) {
            Fail(where + "\"" + row[9] + "\" is not the record of the location's other rows");
        }
    }
    // A gift that stands outside its location's SoH area moves the location into the area of its place, as a skulltula
    // does, so hints and the barren areas name where it is.
    for (const auto& [location, place] : places) {
        if (!place.empty()) {
            Rando::Location* soh = Rando::StaticData::GetLocation(location);
            const RandomizerCheckArea area = AreaNamed(file + ": ", place);
            if (area == soh->GetArea()) {
                Fail(file + ": the place \"" + place + "\" is SoH's own area for " + soh->GetName());
            }
            soh->SetArea(area);
        }
    }
    std::vector<GroupedGift> gifts;
    for (RemakeGift& gift : LoadGives(file, rows, chests)) {
        if (const std::string& cast = casts.at(gift.location); !cast.empty()) {
            gift.cast = cast;
        }
        if (const std::string& record = records.at(gift.location); !record.empty()) {
            gift.records = { ParseRecord(file + ": ", record) };
        }
        gifts.push_back({ groups.at(gift.location), std::move(gift) });
    }
    line = 1;
    for (const auto& row :
         ReadTable("remake/cows.tsv", cowTable, "location\tactor\tplacements\tflow\tentry\tcopy\tage")) {
        const std::string where = std::format("remake/cows.tsv line {}: ", ++line);
        const RandomizerCheck location = LocationNamed(where, row[0]);
        RemakeGift::Gate gate{ .flow = row[3], .entry = row[4], .age = row[6] };
        if (!row[5].empty()) {
            gate.copy = row[5];
        }
        uint64_t lowest = std::numeric_limits<uint64_t>::max();
        for (const std::string& placed : SohUtils::StringSplit(row[2], ",")) {
            const size_t mark = placed.find('#');
            const std::string hash = mark == std::string::npos ? "" : placed.substr(mark + 1);
            if (mark == 0 || hash.empty() || hash.find_first_not_of("0123456789") != std::string::npos) {
                Fail(where + "\"" + placed + "\" is not a scene file, # and a decimal hash");
            }
            gate.placements.push_back({ placed.substr(0, mark), hash });
            lowest = std::min<uint64_t>(lowest, std::stoull(hash));
        }
        gate.claim = std::format("Kaepora_Once_{}", lowest);
        if (gate.flow.empty() || gate.entry.empty() ||
            (gate.age != "any" && gate.age != "child" && gate.age != "adult") ||
            std::ranges::find(gifts, location, [](const GroupedGift& g) { return g.gift.location; }) != gifts.end()) {
            Fail(where + "\"" + row[0] + "\" is a gift already, names no flow or entry, or no age of any, child or "
                         "adult");
        }
        gifts.push_back({ *std::ranges::find(GiftGroups, CowsGroup, &GiftGroup::name),
                          RemakeGift{ .location = location,
                                      .item = std::string(FillerName),
                                      .sohItem = Filler,
                                      .gate = gate,
                                      .records = { TakenBool{ gate.claim } } } });
    }
    for (const GiftGroup& group : GiftGroups) {
        if (std::ranges::count(gifts, group, &GroupedGift::group) == 0) {
            Fail(file + ": no row of the group \"" + std::string(group.name) + "\"");
        }
    }
    line = 1;
    for (const auto& row :
         ReadTable("remake/fountain_claims.tsv", fountainClaimTable, "location\tflow\tpaid\tquestion\tclaim")) {
        const std::string where = std::format("remake/fountain_claims.tsv line {}: ", ++line);
        const RandomizerCheck location = LocationNamed(where, row[0]);
        const auto grouped = std::ranges::find(gifts, location, [](const GroupedGift& g) { return g.gift.location; });
        constexpr std::string_view prefix = "Kaepora_Once_";
        if (grouped == gifts.end() || grouped->gift.claim || grouped->gift.sites.front().flow != row[1] ||
            !row[4].starts_with(prefix) || row[4].size() == prefix.size() ||
            !std::ranges::all_of(row[4].substr(prefix.size()), [](char c) { return c >= '0' && c <= '9'; })) {
            Fail(where + "\"" + row[0] +
                 "\" is no gift of remake/gifts.tsv, has a claim already or another flow, or \"" + row[4] +
                 "\" is not Kaepora_Once_ and a number");
        }
        grouped->gift.records.push_back(TakenBool{ row[4] });
        grouped->gift.claim =
            RemakeGift::Claim{ .name = row[4],
                               .paid = { .flow = row[1], .event = row[2], .param = "GameDataName" },
                               .question = { .flow = row[1], .event = row[3], .param = "GameDataName" } };
    }
    for (auto& [group, gift] : gifts) {
        if (gift.location == RC_DMT_TRADE_CLAIM_CHECK) {
            gift.records.push_back(TakenBool{ std::string(biggoronClaim) });
        }
        if (gift.records.size() != 1) {
            Fail(file + ": \"" + Rando::StaticData::GetLocation(gift.location)->GetName() +
                 "\" has no record, or both a record and a claim");
        }
    }
    return gifts;
}

std::vector<RemakeGift> LoadRemakeRewards(const std::vector<RemakeChest>& chests) {
    const std::string file = "remake/rewards.tsv";
    const auto rows = ReadTable(file, rewardTable, std::string(GivesHeader) + "\tcast");
    std::vector<RemakeGift> rewards = LoadGives(file, rows, chests);
    for (RemakeGift& reward : rewards) {
        reward.records = { Played(reward.sites.front().flow) };
    }
    for (const auto& row : rows) {
        if (!row[6].empty()) {
            std::ranges::find(rewards, LocationNamed(file + ": ", row[0]), &RemakeGift::location)->cast = row[6];
        }
    }
    return rewards;
}

std::vector<RemakeSkulltula> LoadRemakeSkulltulas() {
    std::vector<RemakeSkulltula> skulltulas;
    std::set<RandomizerCheck> locations;
    std::set<std::string> hashes;
    size_t line = 1;
    for (const auto& row :
         ReadTable("remake/skulltulas.tsv", skulltulaTable, "location\thash\tfiles\tplace\tpairing\tnote")) {
        const std::string where = std::format("remake/skulltulas.tsv line {}: ", ++line);
        const auto location = Rando::StaticData::locationNameToEnum.find(row[0]);
        if (location == Rando::StaticData::locationNameToEnum.end() ||
            Rando::StaticData::GetLocation(location->second)->GetRCType() != RCTYPE_SKULL_TOKEN ||
            Rando::StaticData::GetLocation(location->second)->GetQuest() == RCQUEST_MQ ||
            !locations.insert(location->second).second) {
            Fail(where + "\"" + row[0] + "\" is not a Gold Skulltula of SoH's vanilla layouts, or repeats");
        }
        const std::string& hash = row[1];
        if (hash.empty() || hash.find_first_not_of("0123456789") != std::string::npos || !hashes.insert(hash).second) {
            Fail(where + "the hash \"" + hash + "\" is not a decimal number or repeats");
        }
        const RemakeChest::Actor actor{ hash, SohUtils::StringSplit(row[2], ",") };
        CheckSceneFiles(where, actor);
        Rando::Location* soh = Rando::StaticData::GetLocation(location->second);
        if (const std::string& place = row[3]; !place.empty()) {
            const RandomizerCheckArea area = AreaNamed(where, place);
            if (area == soh->GetArea()) {
                Fail(where + "the place \"" + place + "\" is SoH's own area for this location");
            }
            soh->SetArea(area);
        }
        if (const std::string& pairing = row[4]; pairing != "certain" && (pairing != "likely" || row[5].empty())) {
            Fail(where + "the pairing is neither certain nor likely, or a likely row has no note");
        }
        skulltulas.push_back({ .location = location->second, .actor = actor, .records = { TakenKey{ hash } } });
    }
    for (const Rando::Location& location : Rando::StaticData::GetLocationTable()) {
        if (location.GetRCType() == RCTYPE_SKULL_TOKEN && location.GetQuest() != RCQUEST_MQ &&
            !locations.contains(location.GetRandomizerCheck())) {
            Fail("remake/skulltulas.tsv: no row for the SoH Gold Skulltula \"" + location.GetName() + "\"");
        }
    }
    return skulltulas;
}

std::vector<RemakeSongPlace> LoadRemakeSongs() {
    const std::map<std::string, std::vector<RandomizerGet>> items = LoadItems();
    std::vector<RemakeSongPlace> places;
    std::set<RandomizerCheck> locations;
    std::set<int> melodies;
    size_t line = 1;
    for (const auto& row :
         ReadTable("remake/songs.tsv", songTable, "location\tsong\tmelody\tlesson\texamples\tfollows\tline\tgift")) {
        const std::string where = "remake/songs.tsv line " + std::to_string(++line) + ": ";
        const RandomizerCheck location = LocationNamed(where, row[0]);
        const auto song = items.find(row[1]);
        if (Rando::StaticData::GetLocation(location)->GetRCType() != RCTYPE_SONG_LOCATION ||
            !locations.insert(location).second || song == items.end() || song->second.size() != 1 ||
            song->second.front() != Rando::StaticData::GetLocation(location)->GetVanillaItem()) {
            Fail(where + "not a SoH song location, a repeated one, or a song that is not the location's");
        }
        int melody = 0;
        const auto [end, error] = std::from_chars(row[2].data(), row[2].data() + row[2].size(), melody);
        const size_t colon = row[7].find(':');
        RemakeSongPlace place{ .location = location,
                               .item = row[1],
                               .sohItem = song->second.front(),
                               .melody = melody,
                               .lesson = row[3],
                               .examples = SohUtils::StringSplit(row[4], ","),
                               .follows = SohUtils::StringSplit(row[5], ","),
                               .line = row[6],
                               .giftFlow = row[7].substr(0, colon),
                               .giftEvent = colon == std::string::npos ? "" : row[7].substr(colon + 1) };
        const auto isFlow = [](const std::string& path) {
            return path.starts_with("Event/EventFlow/") && path.ends_with(".bfevfl.zs");
        };
        if (error != std::errc() || end != row[2].data() + row[2].size() || !melodies.insert(melody).second ||
            !isFlow(place.lesson) || !isFlow(place.giftFlow) || place.giftEvent.empty() ||
            !place.line.starts_with("EventFlowMsg/")) {
            Fail(where + "a melody that is not a whole number or repeats, or a flow, gift or line out of place");
        }
        place.records = { Played(place.giftFlow) };
        places.push_back(std::move(place));
    }
    for (const Rando::Location& location : Rando::StaticData::GetLocationTable()) {
        if (location.GetRCType() == RCTYPE_SONG_LOCATION && !locations.contains(location.GetRandomizerCheck())) {
            Fail("remake/songs.tsv: no row for the SoH song location \"" + location.GetName() + "\"");
        }
    }
    return places;
}

// The place that teaches the song in the game, with the song's melody type and line, or none for an item that is no
// song.
static const RemakeSongPlace* LessonOf(std::string_view item) {
    static const std::vector<RemakeSongPlace> lessons = LoadRemakeSongs();
    const auto lesson = std::ranges::find(lessons, item, &RemakeSongPlace::item);
    return lesson == lessons.end() ? nullptr : &*lesson;
}

// Saved values a new game starts with set, each with its reason beside it. The first two open locked doors that SoH
// itself opens when it creates a save.
static constexpr const char* startFlags[] = {
    // The Fire Temple's lowest locked door, to the boss key loop, starts open. Logic::IsFireLoopLocked is false, so
    // fire_temple.cpp asks no key there, and Logic::Reset counts one Fire Temple small key for it.
    "IsChainLockDoorOpen.4189300454150217955",
    // The Water Temple's west middle-floor door, to the jet lift, starts open. water_temple.cpp asks no key there.
    "IsChainLockDoorOpen.2202807660383340401",
    // The west door of the Forest Temple's bow chest room stays locked from the room's side until an arrow hits its
    // eye, and refuses a warp to a Link who came in through it while it is locked, so one with no bow is shut in when
    // the chest holds another item. Set from the start, this value lifts the door's only lock, and the door opens from
    // both sides. forest_temple.cpp lets Link back west once the Stalfos are dead.
    "Gimmick_DefeatEnemy_Open_ForestTemple_03",
    // The Spirit Temple's door between the statue room and the child climb room stays shut from both sides until the
    // cracked wall in the climb room breaks. spirit_temple.cpp lets Link through both ways with nothing, and SoH's key
    // counts for the temple expect an adult to walk from the statue room into the climb room. Set from the start, this
    // value lifts both of the door's locks, and the wall stays standing.
    "SpiritTemple_Room07_Unlocked",
    // A Fire Temple chest in a Goron's cell stays locked until the Goron's talk sets its value, and the game takes him
    // away once the Fire quest is complete. Set from the start, the values unlock the chests and take no Goron away.
    // fire_temple.cpp asks only the way into the cell.
    "Npc_Goron_001_Delete",
    "Npc_Goron_002_Delete",
    "Npc_Goron_003_Delete",
    "Npc_Goron_004_Delete",
    "Npc_Goron_005_Delete",
    "Npc_Goron_007_Delete",
    "Npc_Goron_008_Delete",
    "Npc_Goron_009_Delete",
    "Npc_Goron_010_Delete",
    // The world's time stands still until the owl's scene on the child's first walk into Hyrule Field sets
    // HyruleField_ArriveEntrance, and the afternoon stops at 15:00 until Impa's send-off film has played. SoH's logic
    // gives a child day and night from the start, so with both set the time runs from the first frame and through the
    // night.
    "HyruleField_ArriveEntrance",
    "HavePlayedEvent.Dm_HrlField_0020",
    // The quest log stays shut until the owl's talk on the child's first walk out of Kokiri Forest sets this value, and
    // every seed starts that talk played.
    "UI_IsFinishChallengeMenuOpenEvent",
    // Each of Dodongo's Cavern's Lizalfos rooms creates its pair only on its front door's scene or on this value, and
    // the back door plays no scene. Set from the start, the value creates the pair, and every mod places it with no
    // wait for the scene, so it stands in the room whichever door Link comes in by.
    "DodongoCavern_AppearLizalfos_1F",
    "DodongoCavern_AppearLizalfos_2F",
    // Pierre stands at a place while its value holds, and the place's call area and sparkle are gone. The Scarecrow's
    // Song sets one place's value and clears the other fifteen. Logic::ScarecrowsSong is true, so SoH's rules ask only
    // the Hookshot or the Longshot to reach him.
    "Appear_SCARECROW_LAKE_HYLIA_01",
    "Appear_SCARECROW_LAKE_HYLIA_02",
    "Appear_SCARECROW_LAKE_HYLIA_03",
    "Appear_SCARECROW_ZORA_FOUNTAIN_01",
    "Appear_SCARECROW_SACRED_FOREST_MEADOW_01",
    "Appear_SCARECROW_DEATH_MOUNTAIN_CRATER_01",
    "Appear_SCARECROW_DEATH_MOUNTAIN_CRATER_02",
    "Appear_SCARECROW_GERUDO_FORTRESS_01",
    "Appear_SCARECROW_DODONGO_CAVERN_01",
    "Appear_SCARECROW_FOREST_TEMPLE_01",
    "Appear_SCARECROW_FIRE_TEMPLE_01",
    "Appear_SCARECROW_WATER_TEMPLE_01",
    "Appear_SCARECROW_SHADOW_TEMPLE_01",
    "Appear_SCARECROW_SHADOW_TEMPLE_02",
    "Appear_SCARECROW_GERUDO_TRAINING_GROUND_01",
    "Appear_SCARECROW_SPIRIT_TEMPLE_01",
    // The Map tab, the world map and a neighbor's exits show an area only once it is visited, and for most areas only
    // the banner of the scene the game plays on a first arrival marks the visit. Every area of RSDB/Location starts
    // visited.
    "IsVisitLocation.BottomOfTheWell",
    "IsVisitLocation.DeathMountainCrater",
    "IsVisitLocation.DeathMountainTrail",
    "IsVisitLocation.DesertColossus",
    "IsVisitLocation.DodongoCavern",
    "IsVisitLocation.DreamWorld",
    "IsVisitLocation.FireTemple",
    "IsVisitLocation.ForestTemple",
    "IsVisitLocation.GanonCastle",
    "IsVisitLocation.GerudoFortress",
    "IsVisitLocation.GerudoTrainingGround",
    "IsVisitLocation.GerudoValley",
    "IsVisitLocation.GoronCity",
    "IsVisitLocation.Graveyard",
    "IsVisitLocation.HountedWasteland",
    "IsVisitLocation.HyruleCastle",
    "IsVisitLocation.HyruleField",
    "IsVisitLocation.IceCavern",
    "IsVisitLocation.IngoRanch",
    "IsVisitLocation.InsideGanonCastle",
    "IsVisitLocation.InsideJabuJabuBelly",
    "IsVisitLocation.InsideTheDekuTree",
    "IsVisitLocation.KakarikoVillage",
    "IsVisitLocation.KokiriForest",
    "IsVisitLocation.LakeHylia",
    "IsVisitLocation.LonLonRanch",
    "IsVisitLocation.LostWood",
    "IsVisitLocation.Market",
    "IsVisitLocation.SacredForestMeadow",
    "IsVisitLocation.ShadowTemple",
    "IsVisitLocation.SpiritTemple",
    "IsVisitLocation.TimeTemple",
    "IsVisitLocation.WaterTemple",
    "IsVisitLocation.ZoraDomain",
    "IsVisitLocation.ZoraFountain",
    "IsVisitLocation.ZoraRiver",
    // The scenes the game plays the first time Link arrives in a place, the camera's first look over it, by their
    // played flags. Kokiri Forest's waits for Link's house door, which "Saria's greeting" decides, and every plan edits
    // Dodongo's Cavern's and Jabu-Jabu's Belly's instead.
    "HavePlayedEvent.Dm_HrlField_0000",
    // While the owl's talk has not played, the field starts his entry on the child's first walk into it, which plays
    // the field's scene and the sunrise before the talk with no test of their flags.
    "HavePlayedEvent.Dm_HrlField_0010",
    "HavePlayedEvent.Dm_HrlCastle_0005",
    "HavePlayedEvent.Dm_TimeTemple_0000",
    "HavePlayedEvent.Dm_HrlCastle_0000",
    "HavePlayedEvent.Dm_LonLon_0010",
    // The field starts this arrival at the ranch only while the ranch's scene has not played, and Malon's module at the
    // ranch reads its flag.
    "HavePlayedEvent.Entry_LonLonRanch",
    "HavePlayedEvent.Dm_Kakariko_0000",
    "HavePlayedEvent.Dm_Graveyard_0000",
    "HavePlayedEvent.Dm_DeathMtTrail_0000",
    "HavePlayedEvent.Dm_Goron_0000",
    // Goron City's adult arrival scene alone sets the flag that creates Darunia's rolling son.
    "HavePlayedEvent.SageOfFire_CityIn",
    "SageOfFire_GenerateDaruniaJr",
    "HavePlayedEvent.Dm_DeathMtCrater_0000_FromTop",
    "HavePlayedEvent.Dm_DeathMtCrater_0000",
    "HavePlayedEvent.Goto_ZoraRiver",
    "HavePlayedEvent.Dm_Zora_0000",
    "HavePlayedEvent.Dm_ZoraFountain_0000",
    "HavePlayedEvent.Dm_LakeHrl_0000",
    "HavePlayedEvent.Dm_LakeHrl_0003",
    "HavePlayedEvent.Dm_LakeHrl_0005",
    "HavePlayedEvent.Dm_GerudoValley_0000",
    "HavePlayedEvent.Dm_Gerudo_0000",
    "HavePlayedEvent.Goto_GerudoTrainingGround",
    "HavePlayedEvent.Dm_DesertColossus_0000",
    "HavePlayedEvent.Goto_SpritTemple",
    "HavePlayedEvent.Goto_SacredForest",
    "HavePlayedEvent.Dm_Deku_0000",
    // Navi's guide after the Deku Tree's scene is the only writer of this value, and her call waits for it all game.
    "ActionGuide_IsEnd.Navi",
    "HavePlayedEvent.Dm_ForestTemple_0000",
    "HavePlayedEvent.Goto_FireTemple",
    "HavePlayedEvent.Goto_WaterTemple",
    "HavePlayedEvent.Goto_IceCave",
    "HavePlayedEvent.Goto_KakarikoWells",
    "HavePlayedEvent.Goto_ShadowTemple",
    "HavePlayedEvent.Dm_GanonCastle_0000",
    "HavePlayedEvent.Dm_InsideGanonCastle_0003",
    // The lobby's shutter plays the lobby's scene, with no test of its flag, while this value is false, and sets it
    // after.
    "HavePlayedEvent.GanonCastle_Dungeon_SeeTowerBarrier",
    "HavePlayedEvent.Dm_TimeTemple_0065",
};

// Jabu-Jabu swallows Link in this flow's entry StoneOfWater_ArriveJabuJabuBelly, which goes from its music on to the
// belly's first scene with no test of a played flag.
static const EventNext pastJabusScene = { "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "Event147", "Event197" };
// Saria's farewell on the forest's bridge goes from its last scene (Event44) to a write of HyruleField_ChangeENV, which
// gives Hyrule Field the palette MainField_Bluesky_First, and on to the scene change (Event42). Only the owl's talk in
// the field clears the value, and every seed starts that talk played.
static const EventNext pastTheFieldsFirstLight = { "Event/EventFlow/Goto_HyruleCastle.bfevfl.zs", "Event44",
                                                   "Event42" };
// Dodongo's Cavern's first scene plays as Link walks past its first cracked wall once the wall is broken, and its
// played flag also keeps that wall gone (Logic/Gimmick_DodongoCavern_FirstDemo_5e49), so it does not start played. Its
// first part calls its part C01, whose Event11 opens the name banner.
static const EventNext dodongosBannerAlone = { "Event/EventFlow/Dm_DodongoCave_0000.bfevfl.zs", "Event11",
                                               std::nullopt };

struct EventText {
    std::string_view flow;
    std::string_view event;
    std::string_view param;
    std::string_view text;
};

// Darunia dances at each Saria's Song from his first meeting on, and his switch after the dance (Event39 of the Fire
// quest's flow) starts his gift's scene while the quest is not past SariaMelodyPlay. Opening Dodongo's Cavern first
// takes the quest past it, and five writes after the dance take it back and give again. So the switch asks this
// expression of the mod's own, true once the gift's scene has played. An expression query reads no Bool.
static constexpr std::string_view danceGiven = "Kaepora_HavePlayedEvent_Dm_Goron_0030_Exp";
static constexpr std::string_view danceGiftPlayed = "HavePlayedEvent.Dm_Goron_0030";

static constexpr std::string_view stonesAfterStep01 = "Kaepora_BothStones_AND_DoorOfTime_IsAfter_Step01_Exp";
static constexpr std::string_view fireAfterTalon =
    "Kaepora_Get_StoneOfFire_IsCompleted_AND_Goto_HyruleCastle_IsAfter_Step03_02_Exp";

static constexpr std::string_view midoSchedule =
    "Component/AIScheduleParam/Npc_Kokiri_Mido_Child.game__component__AIScheduleParam.bgyml";
static constexpr std::string_view exitKokiriSchedule =
    "Component/AIScheduleParam/Npc_Kokiri_007_Child.game__component__AIScheduleParam.bgyml";

// Darunia's son's own schedule, and the flag his gift talk sets as it opens the door. Its entries [1] to [5] apply once
// the Fire quest is complete: [1] holds on the quest complete, and [2] to [5] on four unsaved flags that arrivals and
// areas of Goron City set only then. All five start the same talk, and it gives nothing. Which of two entries that hold
// the game takes is not known, so each of the five holds only once the door's flag is set as well, and until then the
// entry that rolls him to his gift is the only one that holds.
static constexpr std::string_view daruniaJrSchedule =
    "Component/AIScheduleParam/Npc_Goron_DaruniaJr_Adult.game__component__AIScheduleParam.bgyml";
static constexpr std::string_view daruniaJrDoorOpen = "SageOfFire_Step02_DoorOpen";
static constexpr std::string_view daruniaJrAfterTempleTalk = "Npc_Goron_DaruniaJr_Adult_C1C2C3C4C5_TTTTT";
// Each of the five by the flag it holds on in the game, with the expression of the mod's own it holds on instead.
static constexpr std::pair<std::string_view, std::string_view> daruniaJrAfterTemple[] = {
    { "SageOfFire_IsCompleted_Exp", "Kaepora_SageOfFire_IsCompleted_AND_DoorOpen_Exp" },
    { "SageOfFire_FromCrater", "Kaepora_SageOfFire_FromCrater_AND_DoorOpen_Exp" },
    { "SageOfFire_FromCrater_FarJr", "Kaepora_SageOfFire_FromCrater_FarJr_AND_DoorOpen_Exp" },
    { "SageOfFire_FromDeathMt", "Kaepora_SageOfFire_FromDeathMt_AND_DoorOpen_Exp" },
    { "SageOfFire_FromDeathMt2", "Kaepora_SageOfFire_FromDeathMt2_AND_DoorOpen_Exp" },
};

// The Great Deku Tree's farewell opens the Key Items screen (Event52, reached only from Event156 through the wait
// Event56), which says "Kokiri Emerald added to Key Items" whatever the scene gave: seen over the Fire Medallion. When
// the scene gives anything else, its branch ends before the screen.
static const EventNext emeraldScreenLeftOut = { "Event/EventFlow/Dm_Kokiri_0130.bfevfl.zs", "Event156", std::nullopt };

// The Lost Woods target's scene shows a bullet bag from Event38: the medium one (Event35's branch) to a Link without
// it, and the large one (Event18's branch) to a Link who holds it, each an actor of its own under the sub-name
// LostWood. The shuffled place gives one item to every Link, so both cases go to the large bag's branch when it gives
// the large bag, and to the medium bag's, the actor the place's cast cell names, when it gives anything else.
static constexpr std::string_view targetLargeBag = "Item_BulletBag_Large";
static const EventNext targetMediumBagBranch = { "Event/EventFlow/Dm_LostWood_0040.bfevfl.zs", "Event38", "Event35" };
static const EventNext targetLargeBagBranch = { "Event/EventFlow/Dm_LostWood_0040.bfevfl.zs", "Event38", "Event18" };

// Zelda's courtyard scene gives through the get flow's entry for her letter, whose Event335 takes her cast offstage as
// Link's own item is shown, by finding the actor of the letter's name. So when her place gives another item, that
// actor of the get flow takes the item's name with her cast, and finds her renamed cast.
static constexpr std::string_view GetInEventFlow = "Event/EventFlow/Dm_SY_GetInEvent.bfevfl.zs";

// Dampé's race picks the chest at its goal by the count of its races won (Result, Event275): none gives the first
// chest, one the heart piece's chest for a finish within a minute, and more a rupee chest. A finish counts only for a
// Link with the Hookshot in his pouch (Event442), so an item in the first chest would be lost to a Link who found a
// hookshot first. The goal room's only way out is a ledge above a step, under the scene's only hookshot target.
static constexpr std::string_view dampesRaceFlow = "Event/EventFlow/MiniGame_DampeRace.bfevfl.zs";
static const EventNext dampesRaceNexts[] = {
    // Opening the first chest or the heart piece's counts in place of the finish. So the first chest is the goal until
    // it is opened, whatever Link owns. The count goes on to the step RetryCheck (Event20), as every other chest's
    // opening does, at which Dampé's talk asks whether Link will race again.
    { std::string(dampesRaceFlow), "Event442", "Event33" },
    { std::string(dampesRaceFlow), "Event201", "Event35" },
    { std::string(dampesRaceFlow), "Event200", "Event35" },
    { std::string(dampesRaceFlow), "Event112", "Event20" },
    // After a chest's get, Navi says what the Hookshot is for while the count is 0 (Event121), which with the count
    // raised after the get is at the first chest, whatever it held.
    { std::string(dampesRaceFlow), "Event121", "Event198" },
    // The first chest is told of and appears at every finish until it is opened, as the other chests are, and Dampé's
    // lines that tell of the Hookshot, at the finish and in his talk before a race, are left out.
    { std::string(dampesRaceFlow), "Event277", "Event276" },
    { std::string(dampesRaceFlow), "Event276", "Event353" },
    { std::string(dampesRaceFlow), "Event86", "Event56" },
    // Every race is the one a Link with the Hookshot runs, timed on the screen, so the heart piece asks only for the
    // time. The timer leaves the screen for every Link at the goal and at a lost race's end, where the game asks for
    // the Hookshot first: at the goal by a switch of two cases, and at the end by one with only its true case
    // (Event157), so the stop before it goes on past it.
    { std::string(dampesRaceFlow), "Event129", "Event131" },
    { std::string(dampesRaceFlow), "Event98", "Event99" },
    { std::string(dampesRaceFlow), "Event226", "Event158" },
    // His first talk at the step FinishAfterTalk with the first chest open, and his talk when Link will race no more,
    // go on to the talk that shows the way out and ends with Link on the ledge.
    { std::string(dampesRaceFlow), "Event415", "Event221" },
    { std::string(dampesRaceFlow), "Event207", "Event221" },
};

static constexpr EventText eventTexts[] = {
    // The warp after Gohma completes the Forest quest in its Event1. Its Event4 sets the castle quest to Step01 even when
    // the quest is further on, and a Link who woke Talon before Gohma can then not meet Zelda. These texts make Event4 a
    // second copy of Event1.
    { "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "Event4", "ChallengeName", "Get_StoneOfForest" },
    { "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "Event4", "StepName", "Complete" },
    // The Forest Temple's exit completes the Forest Sage's quest in its Event199. Its Event208 then sets AllSage to
    // Step01_00 even when the quest is further on. Once the Shadow and the Spirit sages have woken, AllSage stands at
    // Step02, the one step at which Zelda's scene starts as Link walks into the Temple of Time, and nothing sets Step02
    // again. These texts give Event208 the quest and step of Event199, and Event208 keeps its own flags. The game drops
    // a write to a completed quest whatever its flags say.
    { "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "Event208", "ChallengeName", "SageOfForest" },
    { "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs", "Event208", "StepName", "Complete" },
    // Kaepora Gaebora waits at the foot of Zora's River once the Dodongo's Cavern Bomb Bag Chest is open. His Event80
    // sets the Water quest to Step02 even when the quest is further on, and a Link who has shown King Zora Ruto's
    // letter is then barred from Zora's Fountain. Event80 runs only after Impa's talk, which comes only once the Fire
    // quest is complete, so these texts make it complete the Fire quest, a write the game ignores on a completed quest.
    { "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "Event80", "ChallengeName", "Get_StoneOfFire" },
    { "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "Event80", "StepName", "Complete" },
    // The diving game's first win, from Event293 on, sets the Water quest to Step05 whenever the quest is past
    // Step03_Impa. Once King Zora has taken Ruto's letter the quest is at Step07, so a first win then sets it back, and
    // King Zora sits in the way to Zora's Fountain again with the letter gone. Asking whether the domain is the adult's
    // after Morpha, which it never is for the child who plays the game, the win writes no step. In the usual order
    // (arrive, talk, win, letter) the quest then stays at Step04 until the lake's letter writes Step05_01, and nothing
    // tells Step04 from Step05.
    { "Event/EventFlow/Get_StoneOfWater.bfevfl.zs", "Event293", "GameDataName",
      "Sequence_IsAlternative_ZoraDomainAdult" },
    // Impa teaches her song only from her talk while the Door of Time's quest is at Step01, and stands in the courtyard
    // only until the quest is past Step01. Zelda's talk after her scene (Event42) and Saria's Song on the ocarina
    // (Event172) set the quest to Srep2_1_1, so a Link who took the Ruby before he met Zelda can lose Impa's lesson to
    // either. Both write only once the Fire quest is complete, so these texts make them complete the Fire quest, a
    // write the game ignores on a completed quest.
    { "Event/EventFlow/Npc_Hylia_Zelda_Child.bfevfl.zs", "Event42", "ChallengeName", "Get_StoneOfFire" },
    { "Event/EventFlow/Npc_Hylia_Zelda_Child.bfevfl.zs", "Event42", "StepName", "Complete" },
    { "Event/EventFlow/Dm_SY_Ocarina_SariaSong.bfevfl.zs", "Event172", "ChallengeName", "Get_StoneOfFire" },
    { "Event/EventFlow/Dm_SY_Ocarina_SariaSong.bfevfl.zs", "Event172", "StepName", "Complete" },
    // A warp song takes a child out of the courtyard after Zelda's scene and before Impa's lesson. The stone check,
    // DoorOfTime_CheckStoneNum, runs as each stone dungeon ends and writes Step2_1 (Event147), Step2_2 (Event148) or
    // Step03 (Event37) whatever step the quest stands at, so a stone dungeon finished after that warp sends Impa
    // away. These texts make Event38 ask for both stones and the quest past Step01 at once, so Step03 waits for both
    // and for Impa's send-off, which writes Step02 and then runs the check. Event147 then runs no more. Event148 runs
    // only with the Water quest complete, so they make it complete the Water quest, a write the game ignores on a
    // completed quest. The quest stays at Step01 until the send-off, and at Step02 until both stones are done.
    { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event38", "GameDataName", stonesAfterStep01 },
    { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event148", "ChallengeName", "Get_StoneOfWater" },
    { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event148", "StepName", "Complete" },
    // After Link loses Ingo's bet race on a horse that is not Epona, adult Malon's talk sets Epona's quest to
    // GuideToLonLonRanchAdult in Event177 whenever Event179 finds the quest not past ReadyForGetEponaSong. A Link who
    // met child Malon at the ranch and has not learned her song is set back, and she then never teaches it. This text
    // makes Event179 ask whether the quest is past Ready, so the write moves only a quest still at Ready.
    { "Event/EventFlow/Npc_Hylia_Malon_Adult.bfevfl.zs", "Event179", "GameDataName", "Get_Epona_IsAfter_Ready_Exp" },
    // Child Malon refuses her lesson while Forbid_MelodyGet_Epona is set. The ranch sets it as Link arrives while
    // Epona's quest is not at ReadyForGetEponaSong, and her ranch talk clears it in Event72 only while Event79 finds
    // her second talk unplayed. A Link who talked to her with no ocarina and then freed Epona never took the lesson.
    // This text makes Event79 ask whether the lesson has played, which Event74 has just found it has not, so every talk
    // before the lesson ends in her line asking for an instrument and clears the flag.
    { "Event/EventFlow/Npc_Hylia_Malon_Child.bfevfl.zs", "Event79", "GameDataName",
      "HavePlayedEvent.Dm_MelodyGet_Epona" },
    // Each stone's escape scene runs Epona's step check, which with the Fire quest complete (Event37) sets the flag of
    // Malon's second visit to the castle, or with the Water quest complete as well that of her visit to the Market. The
    // castle's own Malon stands and gives her egg talk until Talon wakes, and the visit puts a second Malon on her seat
    // whose talk replaces the egg talk.
    { "Event/EventFlow/SubEvent_GetEponaSong.bfevfl.zs", "Event37", "GameDataName", fireAfterTalon },
    { "Event/EventFlow/Get_StoneOfFire.bfevfl.zs", "Event39", "GameDataName", danceGiven },
    // Dampé's talk after his race shows Link the way out and then sets him back in front of him (dampesRaceNexts).
    // This text sets Link on the ledge by the exit instead, at an anchor of Dampé's there.
    { dampesRaceFlow, "Event295", "InstanceName", "ExitLookPos" },
};

// Each of these Great Fairies gives through an entry of the get flow of her own, which shows the hearts in the middle
// of her scene. When her gift adds a heart to a hurt Link, her scene never ends.
static constexpr std::pair<RandomizerCheck, std::string_view> ownHandOvers[] = {
    { RC_DMT_GREAT_FAIRY_DINS_FIRE, "GetInEvent_GreatFairyDin" },
    { RC_DMC_GREAT_FAIRY_REWARD, "GetInEvent_GreatFairyWisdom" },
    { RC_OGC_GREAT_FAIRY_REWARD, "GetInEvent_GreatFairyCourge" },
};
// The first event of the castle's Great Fairy's entry of the get flow, GetInEvent_Demo_NotLookatObjectEntry.
static constexpr std::string_view castleHandOver = "Event118";

// After the 20-token reward, Event371 of the House of Skulltula's flow opens the Stone of Agony's guide once the
// reward's flag is set, whatever the reward gave. Reading the flag the guide sets once shown, it ends the talk on
// either answer.
static constexpr EventText agonyGuideShut = { "Event/EventFlow/GatheringTokenGold.bfevfl.zs", "Event371",
                                              "GameDataName",
                                              "KakarikoVillage_GatheringTokenGold_ActionGuide_AgonyStone_True" };

// Event texts every seed that shuffles the songs carries.
static constexpr EventText songFixes[] = {
    // The windmill man starts his lesson only while Link does not know the Song of Storms. A Link who learns it
    // elsewhere would never get the windmill's song, and one who learns another song there would get the lesson again
    // at every ocarina. He asks whether the lesson has played instead.
    { "Event/EventFlow/Npc_Hylia_009_Adult.bfevfl.zs", "Event17", "GameDataName",
      "HavePlayedEvent.Dm_MelodyGet_Storm" },
    { "Event/EventFlow/Npc_Hylia_009_Adult.bfevfl.zs", "Event69", "GameDataName",
      "HavePlayedEvent.Dm_MelodyGet_Storm" },
    // The Bolero's scene marks the Bolero known itself, whatever song it teaches. It marks its own lesson played
    // instead, which the game also does as the scene plays.
    { "Event/EventFlow/Dm_MelodyGet_Fire.bfevfl.zs", "Event1", "GameDataName", "HavePlayedEvent.Dm_MelodyGet_Fire" },
};

struct Presence {
    std::string_view file;
    std::string_view hash;
    std::string_view flag;
    std::optional<std::string_view> replaces;
    bool negated = false;
};

// The gate from the Gerudo Fortress into the Wasteland. The gatekeeper's first talk plays the gate's scene and sets
// this flag (Event63), on which the fortress's module (GerudoFortress_Common_305a) opens the gate for an adult.
static constexpr std::string_view gatekeeperFlow = "Event/EventFlow/Npc_Gerudo_006.bfevfl.zs";
static constexpr std::string_view gateOpen = "Gerudo_phantomdesert_gate";

// Presences of every seed in which Link can reach the Desert Colossus before the carpenters are free: he warps there
// before the Gerudo Fortress, or the Gerudo Pass takes him through the gate and the desert. The Spirit Temple moves the
// Spirit quest on with no test of its step, and past Step01 the carpenters no longer call for help and no thief comes.
// So the temple's front entrance stands, for both ages, only once the carpenters are free. A walk in from the Wasteland
// lands at the Colossus's way into the Wasteland, so that way stands once the fortress's gate is open, and the way back
// through the Wasteland never ends outside a shut gate.
static constexpr std::string_view colossusAdult = "Banc/DesertColossus/DesertColossus_Adult_Static.bcett.byml.zs";
static constexpr std::string_view colossusChild = "Banc/DesertColossus/DesertColossus_Child_Static.bcett.byml.zs";
static constexpr std::string_view pastSpiritStep01 = "SageOfSpirit_IsAfter_Step01_Exp";
static constexpr Presence colossusGates[] = {
    { colossusAdult, "12141577802165947392", gateOpen },         // the way into the Wasteland
    { colossusAdult, "13187812046230253833", pastSpiritStep01 }, // the Spirit Temple's front entrance
    { colossusChild, "18409754566529742762", gateOpen },
    { colossusChild, "15448624735210695325", pastSpiritStep01 },
};
// Her talked flag (Event6) goes on past her write of Step02 (Event61), which tests no step. After the rescue it writes
// Step02 onto Step02, and before it or after the temple, which a pass found first or an early temple brings, it would
// move the quest the wrong way.
static const EventNext gatekeeperKeepsTheStep = { std::string(gatekeeperFlow), "Event6", "Event59" };

// Where Link can hold the Gerudo Pass apart from the rescue, the gatekeeper talks only to a Link who holds it, as every
// Gerudo there follows the pass. Her talk's first question (Event22) asks for the pass in place of her talked flag, and
// her question whether the quest is past the walk into the Wasteland (Event106) asks the talked flag instead, through
// an expression of the mod's own. A Link she has not talked to goes on (Event0) to her first talk past its question
// about Link's mask. Once she has opened the gate, her later talk goes on (Event3) past "You've mastered the desert,
// you say?", which a Link who has not crossed it now reaches.
static constexpr std::string_view gatekeeperTalked = "Kaepora_HaveTalked_Special_Npc_Gerudo_006_Talk_Event8_Exp";
static constexpr std::string_view gatekeeperTalkedFlag = "HaveTalked_Special.Npc_Gerudo_006_Talk_Event8";
static constexpr EventText gatekeeperTexts[] = {
    { gatekeeperFlow, "Event22", "GameDataName", "IsGet.Item_Token_Gerudo" },
    { gatekeeperFlow, "Event106", "GameDataName", gatekeeperTalked },
};
static const EventNext gatekeeperNexts[] = {
    { std::string(gatekeeperFlow), "Event0", "Event60" },
    { std::string(gatekeeperFlow), "Event3", "Event45" },
};

// Each Gerudo asks whether she accepts Link by whether the Spirit quest is past Step01, which the scene after the last
// carpenter writes (read). Where Link can hold the Gerudo Pass apart from the rescue, each asks the pass, as SoH's
// guards ask for the card. The Light sage's quest stands at Ready in a new game, and nothing in the game reads it
// (measured), so it can follow the pass. The cells, the thieves and their keys, the valley's bridge, the tent, the
// carpenters' boss, the running man and the rescue's item read the step alone, and keep it.
static constexpr std::string_view spiritQuest = "Work/Challenge/SageOfSpirit.game__challenge__Challenge.gyml";
static constexpr std::string_view lightQuest = "Work/Challenge/SageOfLight.game__challenge__Challenge.gyml";
static constexpr std::string_view passRecord = "IsGet.Item_Token_Gerudo";
static constexpr std::string_view passHeld = "Kaepora_GerudoPass_Exp";
// The guards outside, in rooms 2, 5 and 6, the archery attendant, and the gatekeeper and her partner on the wall.
static constexpr std::string_view gerudoStepModules[] = {
    "Logic/GerudoFortress_Level_Exterior_01_a401.logic.module.ainb",
    "Logic/GerudoFortress_Level_Room_02_5d06.logic.module.ainb",
    "Logic/GerudoFortress_Level_Room_05_ee1c.logic.module.ainb",
    "Logic/GerudoFortress_Level_Room_06_ade9.logic.module.ainb",
    "Logic/MiniGame_HorsebackArchery_8380.logic.module.ainb",
    "Logic/GerudoFortress_Common_1d80.logic.module.ainb",
    "Logic/GerudoFortress_Common_178b.logic.module.ainb",
};
// Room 6's jail door and the Gerudo who stands there once Link is accepted, and the schedules of the Gerudo who guard
// with no talk until then or talk once he is.
static constexpr std::string_view gerudoExpressionFiles[] = {
    "Logic/GerudoFortress_Level_Room_06_ade9.logic.module.ainb",
    "Logic/GerudoFortress_Level_Room_06_1561.logic.module.ainb",
    "Component/AIScheduleParam/Npc_Gerudo_003_Adult.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_004.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_006.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_007.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_009.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_010.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_011.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_012.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_013.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_014.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_015.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_016.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_017.game__component__AIScheduleParam.bgyml",
    "Component/AIScheduleParam/Npc_Gerudo_018.game__component__AIScheduleParam.bgyml",
};
// The archery attendant's schedule at the archery's Ready step has no talk until Link is accepted.
static constexpr std::string_view participantSchedules = "Pack/AIScheduleParam.pack.zs";
static constexpr std::string_view archeryAttendantReady =
    "Component/AIScheduleParam/Minigame_HorsebackArchery_Ready_Npc_Gerudo_008.game__component__AIScheduleParam.bgyml";
// The catch's lines and where it takes Link, the jail scene's jailer, and a room 2 guard's balloon.
static constexpr EventText gerudoQuestions[] = {
    { "Event/EventFlow/SageOfSpirit.bfevfl.zs", "Event99", "GameDataName", passHeld },
    { "Event/EventFlow/SageOfSpirit.bfevfl.zs", "Event123", "GameDataName", passHeld },
    { "Event/EventFlow/SageOfSpirit.bfevfl.zs", "Event389", "GameDataName", passHeld },
    { "Event/EventFlow/Dm_Gerudo_0010.bfevfl.zs", "Event40", "GameDataName", passHeld },
    { "Event/EventFlow/Dm_Gerudo_0010.bfevfl.zs", "Event93", "GameDataName", passHeld },
    { "Event/EventFlow/Npc_Gerudo_013.bfevfl.zs", "Event20", "GameDataName", passHeld },
};
// The game's expressions that join the rescue with another value: room 6's guards on a Link being taken to the prison,
// the Gerudo who greets Link outside once, and room 6's guard who watches the prison.
struct GerudoExpression {
    std::string_view name;
    std::vector<std::string_view> allOf;
    std::vector<std::string_view> noneOf;
};
static const GerudoExpression gerudoExpressions[] = {
    { "GerudoFortress_GoToPrison_AND_Step01_Exp", { "GerudoFortress_GoToPrison" }, { passRecord } },
    { "NPC_Gerudo_005_HaveNotFirstTalk", { passRecord }, { "GerudoFortress_IsAfterFirstTalk_Npc_Gerudo_005" } },
    { "GerudoFortress_Npc_Gerudo_018_LookPrison_After_Step01",
      { "GerudoFortress_NPCGerudo018_LookPrison", passRecord },
      {} },
};

// In the domain an adult sees once the Water Sage's quest is complete, King Zora's ice stands only while that quest is
// not complete, so it never stands. Only that ice starts his thaw, which gives what his place holds.
static constexpr Presence kingZoraIce = { .file = "Banc/ZoraDomain/ZoraDomain_Adult_Alternative_Static.bcett.byml.zs",
                                          .hash = "3341274640047764997",
                                          .flag = "HavePlayedEvent.SageOfWater_KingZora_IsMelted_Ice",
                                          .replaces = "SageOfWater_IsCompleted_Exp" };

// Zora's River keeps seven invisible walls at its two boulders while both are whole and the Water quest is below
// Step03 (ZoraRiver_Common_08f0), and each age's river places them. SoH lets an adult by with nothing, and with the
// Door of Time open he can come before the Water quest. It lets a child leave down the river with the Bronze Scale,
// and the boulders alone keep out a child with nothing that breaks them. So each river's walls stand only for the
// other age, which is never.
static constexpr std::string_view adultRiver = "Banc/ZoraRiver/ZoraRiver_Adult_Static.bcett.byml.zs";
static constexpr std::string_view childRiver = "Banc/ZoraRiver/ZoraRiver_Child_Static.bcett.byml.zs";
static constexpr Presence riverWalls[] = {
    { adultRiver, "7850395794748438732", "Sequence_IsChildhood" },
    { adultRiver, "13781426553798151043", "Sequence_IsChildhood" },
    { adultRiver, "7982339630050931435", "Sequence_IsChildhood" },
    { adultRiver, "14077907143773739344", "Sequence_IsChildhood" },
    { adultRiver, "9371429508151251838", "Sequence_IsChildhood" },
    { adultRiver, "11266001672277786960", "Sequence_IsChildhood" },
    { adultRiver, "4565321854739336115", "Sequence_IsChildhood" },
    { .file = childRiver, .hash = "8855423962460166888", .flag = "Sequence_IsChildhood", .negated = true },
    { .file = childRiver, .hash = "2863011381430310501", .flag = "Sequence_IsChildhood", .negated = true },
    { .file = childRiver, .hash = "4942866467657729468", .flag = "Sequence_IsChildhood", .negated = true },
    { .file = childRiver, .hash = "12374977777450469396", .flag = "Sequence_IsChildhood", .negated = true },
    { .file = childRiver, .hash = "15623121253783701078", .flag = "Sequence_IsChildhood", .negated = true },
    { .file = childRiver, .hash = "14519305071033520687", .flag = "Sequence_IsChildhood", .negated = true },
    { .file = childRiver, .hash = "1671256346243721333", .flag = "Sequence_IsChildhood", .negated = true },
};
// Lake Hylia keeps an invisible wall around the Hookshot target above the Water Temple's gate while the Water quest is
// not past Step03, and from outside the temple only Sheik's lesson in the Ice Cavern takes the quest past it. SoH's
// lock waits for the Hookshot alone, and a seed can put what the lesson needs behind the temple. So the wall stands
// only while AllSage is not past Ready, which is never for an adult.
static constexpr Presence waterTempleLockWall = { .file = "Banc/HyruleField/HyruleField_Adult_Dynamic.bcett.byml.zs",
                                                  .hash = "2935529029587700987",
                                                  .flag = "AllSage_IsAfter_Ready_Exp",
                                                  .replaces = "SageOfWater_IsAfter_Step03_Exp" };
// Lake Hylia's big tree keeps an invisible wall that only the hook hits in front of the vines over its hollow, where its
// Gold Skulltula sits, until the Water Temple Longshot Chest is opened, whatever the chest holds. SoH gives the
// skulltula to an adult with the Longshot, and a seed can put what the chest needs at the tree. So the wall stands only
// while AllSage is not past Ready, which is never for an adult.
static constexpr Presence hyliaTreeWall = { .file = "Banc/HyruleField/HyruleField_Adult_Dynamic.bcett.byml.zs",
                                            .hash = "9829790505452123995",
                                            .flag = "AllSage_IsAfter_Ready_Exp",
                                            .replaces = "WaterTemple_Room07_00" };

// The presence every seed that shuffles Malon's place carries. The area at the top of the vine climb in the castle
// grounds hatches the Chicken for any Link while the castle quest is at Step03, the step her talk writes
// (HyruleCastle_Prefab_ee1b). So it stands only for a Link whose save says he got the Weird Egg, as the egg's own timer
// asks, and the game gives an area of Hyrule Field a presence of that kind on the Hookshot's record.
static constexpr Presence weirdEggHatch = { .file = "Banc/HyruleCastle/HyruleCastle_Static.bcett.byml.zs",
                                            .hash = "4190489777303842820",
                                            .flag = "IsGet.Item_WeirdEgg" };

// Biggoron's place. His hand-over (Event123) writes the trade quest complete at its end (Event89), and with the quest
// complete adult Anju offers nothing and the game drops every later step of the chain. So with his place shuffled he
// gives once on a claim of the mod's own, as SoH's Biggoron gives once on a flag of its own, and the quest never
// completes.
static constexpr std::string_view biggoronFlow = "Event/EventFlow/Npc_Goron_Biggoron_Adult.bfevfl.zs";
// His question at the hand-over whether the quest is complete asks an expression, and an expression query reads no
// Bool, so it asks this expression of the mod's own, which reads the claim.
static constexpr std::string_view biggoronGiven = "Kaepora_Once_14299450766367161284_Exp";
static constexpr EventText biggoronTexts[] = {
    // His talk after the quest (AfterCompleted) writes his talk flag here, and only the question at the hand-over
    // calls that talk. The write records the claim instead.
    { biggoronFlow, "Event21", "GameDataName", biggoronClaim },
    { biggoronFlow, "Event49", "GameDataName", biggoronGiven },
    // His plain talk first asks whether the trade is past the broken sword (Event30), which no seed that shuffles his
    // place reaches. It asks for his claim instead, so once he has given he talks as after the quest (below).
    { biggoronFlow, "Event30", "GameDataName", biggoronGiven },
};

struct ModuleText {
    std::string_view file;
    std::string_view from;
    std::string_view to;
};

// The Door of Time, in both ages' Temple of Time, opens once its quest is at Step06, which the Song of Time at the
// altar writes after Zelda, the stones and her scene at the moat. The child's pedestal starts the first pull at that step
// exactly, and later pulls once AllSage is past Ready. AllSage waits on nothing, stands at Ready in a new game, and
// only the first pull's last scene writes its first step. So the door opens on AllSage at Ready or after, and the first
// pull waits for AllSage at Ready exactly.
static constexpr std::string_view doorOfTimeQuest = "Work/Challenge/DoorOfTime.game__challenge__Challenge.gyml";
static constexpr std::string_view allSageQuest = "Work/Challenge/AllSage.game__challenge__Challenge.gyml";
static constexpr ModuleText doorOpen[] = {
    { "Logic/Market_Common_f252.logic.module.ainb", doorOfTimeQuest, allSageQuest },
    { "Logic/Market_Common_f252.logic.module.ainb", "Step06", "Ready" },
};
static constexpr ModuleText firstPullAtReady[] = {
    { "Logic/Market_Child_Prefab_e700.logic.module.ainb", doorOfTimeQuest, allSageQuest },
    { "Logic/Market_Child_Prefab_e700.logic.module.ainb", "Step06", "Ready" },
};
// With "Song only" the Song of Time at the altar opens the door at any step of the Door of Time's quest, and the quest
// keeps its step. The altar takes the song unless altarIgnoresTheSong holds, which in the game is at every step but
// Step05 or once the door's scene has played. The scene asks for the quest past Step04 (Event60) before it plays and
// writes Step06 (Event57) after, so it goes on past the question and ends before the write. Nothing else writes Step06,
// which the door's module and the child's pedestal wait for, so the door stands in each temple only until the scene
// has played and the first pull is "Open"'s.
static constexpr std::string_view doorOfTimeFlow = "Event/EventFlow/DoorOfTime.bfevfl.zs";
static constexpr std::string_view doorScenePlayed = "Market_Child_TimeTempleDoor_Opened";
static constexpr std::string_view altarIgnoresTheSong = "Market_Child_TimeTempleDoor_OcarinaReacts";
static const EventNext sceneAsksNoStep[] = {
    { std::string(doorOfTimeFlow), "Event92", "Event69" },
    { std::string(doorOfTimeFlow), "Event145", std::nullopt },
};
// The altar shows one sign to both ages (Check_SpiritStoneBase): after its camera (Event172) it asks the door's quest
// and scene and whether Navi has spoken of it (Event41), whose two cases show the sign alone (Event36) or the sign and
// then Navi's one-time line (Event35). With hints from characters the camera goes on to that question, which asks the
// age instead, so a child (case 0) reads the sign and an adult (case 1) a copy of it that names the medallions and ends
// the talk.
static const EventNext altarNexts[] = {
    { std::string(doorOfTimeFlow), "Event172", "Event41" },
    { std::string(doorOfTimeFlow), "Event35", std::nullopt },
};
static constexpr EventText altarAsksTheAge = { doorOfTimeFlow, "Event41", "GameDataName", "Sequence_IsChildhood" };
static constexpr Presence doorsUntilTheScene[] = {
    { .file = "Banc/Market/Market_Child_Static.bcett.byml.zs",
      .hash = "6160701382657199989",
      .flag = doorScenePlayed,
      .negated = true },
    { .file = "Banc/Market/Market_Adult_Static.bcett.byml.zs",
      .hash = "1938092608882373604",
      .flag = doorScenePlayed,
      .negated = true },
};
// With "All dungeons" Zelda's scene in the Temple of Time waits for all eight bosses, and with "Medallions" or "Stones
// and medallions" for the rewards the bridge waits for, held. The game requests it from her module while AllSage stands
// exactly at Step02, which only the game's check for the last sage writes. The Prelude lesson's module has the same
// shape and reads an expression, so her module becomes a copy of it that names her own area and request and reads an
// expression of the mod's own, true once the eight bosses' quests are complete or Link holds the rewards. Its area asks
// as Link walks into it. The area stands only until AllSage is complete, which her scene writes, so she comes once.
static constexpr std::string_view zeldasModule = "Logic/Market_Adult_Prefab_c668.logic.module.ainb";
static constexpr std::string_view preludeModule = "Logic/Market_Adult_Prefab_edc2.logic.module.ainb";
static constexpr std::string_view preludesExpression = "SageOfForest_IsCompleted_Exp";
static constexpr std::string_view eightBosses = "Kaepora_EightBosses_Exp";
static constexpr std::string_view templeRewardsHeld = "Kaepora_TempleRewards_Exp";
static constexpr std::string_view eightBossesDone[] = {
    "Get_StoneOfForest_IsCompleted_Exp", "Get_StoneOfFire_IsCompleted_Exp", "Get_StoneOfWater_IsCompleted_Exp",
    "SageOfForest_IsCompleted_Exp",      "SageOfFire_IsCompleted_Exp",      "SageOfWater_IsCompleted_Exp",
    "SageOfShadow_IsCompleted_Exp",      "SageOfSpirit_IsCompleted_Exp",
};
static constexpr ModuleText zeldasOwnModule[] = {
    { zeldasModule, "Market_Adult_Prefab_edc2.logic.module", "Market_Adult_Prefab_c668.logic.module" },
    { zeldasModule, "Area_4729", "Area_a3ca" },
    { zeldasModule, "EventRequestActor_8fbc", "EventRequestActor_1b60" },
};
static constexpr Presence zeldasArea = { .file = "Banc/Market/Market_Adult_Static.bcett.byml.zs",
                                         .hash = "11085071794120779663",
                                         .flag = "AllSage_IsCompleted_Exp",
                                         .negated = true };
// The Prelude's warp lands inside her area, which then does not ask, and starts her scene itself when Rauru's scene
// after the last sage has played and hers has not. It asks the same expression as her area in place of his scene.
static constexpr std::pair<std::string_view, std::string_view> preludeArrival = {
    "Event/EventFlow/Dm_SY_Ocarina.bfevfl.zs", "Event290"
};
// The Shadow and the Spirit sages' scenes in the Chamber of Sages end in the game's check for the last sage, which
// plays Rauru's scene, where he says an ally awaits Link in the Temple of Time, and moves AllSage to Step02, whose
// quest log sends him there. Both follow those two sages alone, so the scenes go on past the check.
static constexpr std::string_view escapeFlow = "Event/EventFlow/Dm_SY_BancChange_EscapeDungeon.bfevfl.zs";
static constexpr std::string_view raurusScenePlayed = "HavePlayedEvent.Dm_SageRoom_0010";
static const EventNext pastTheLastSageCheck[] = {
    { std::string(escapeFlow), "Event126", "Event110" },
    { std::string(escapeFlow), "Event177", "Event267" },
};

static std::optional<std::string_view> ZeldasExpression(Bridge bridge) {
    if (bridge == Bridge::AllDungeons) {
        return eightBosses;
    }
    return RewardsAwaited(bridge).empty() ? std::nullopt : std::optional(templeRewardsHeld);
}

// With "Medallions" or "Stones and medallions" Zelda can come before a temple's sage is awakened, while her scene and
// the quest log's page on it say that the sages were awakened.
static const MessageText medallionsLines[] = {
    { .file = "EventFlowMsg/Dm_TimeTemple_0090.msbt",
      .label = "Dm_TimeTemple_0090_Text_001_b",
      .tagged = "Link... You've overcome many trials to get here,\nand now all six medallions are in your hands." },
    { .file = "ChallengeMsg/Info_AllSage.msbt",
      .label = "Complete",
      .tagged = "Link gathered the medallions and returned to the\nTemple of Time. Sheik, who had been waiting there, "
                "\nrevealed his true identity: Zelda, princess of Hyrule.\n\nZelda said, \"We must put an end to the "
                "Demon King's\nreign—to this dark era that he has ushered forth. I must\nask for your help once more. "
                "It is the only way.\"\n\nJust as Link received the light arrows from Zelda,\nGanondorf's voice rang "
                "out, and he abducted her." },
};

// The Prelude lesson's module reads the Forest quest complete, which about a hundred other readers share, so it reads
// an expression of the mod's own. Kakariko burns, and Sheik teaches the Nocturne after it, on the first adult arrival
// while SageOfShadow_Kakariko_Burning holds, the Forest, Fire and Water quests complete. Its other readers follow it:
// adult Kakariko's scene after the fire, which holds the same places, Navi's talk and the smoke and fire outside the
// village, the graveyard's weather, and Saria's talk through her song.
static constexpr std::string_view forestMedallionHeld = "Kaepora_ForestMedallion_Exp";
static constexpr RandomizerGet forestMedallion[] = { RG_FOREST_MEDALLION };
static constexpr ModuleText preludeReadsTheMedallion[] = { { preludeModule, preludesExpression, forestMedallionHeld } };
static constexpr std::string_view kakarikoBurning = "SageOfShadow_Kakariko_Burning";
static constexpr RandomizerGet kakarikosMedallions[] = { RG_FOREST_MEDALLION, RG_FIRE_MEDALLION, RG_WATER_MEDALLION };
// The Prelude lesson can come before any sage is awakened, and Phantom Ganon's blue warp does not bring Sheik to the
// temple. These are Navi's and Sheik's words in the lesson, and Navi's at the Forest Temple's exit.
static constexpr char preludeLesson[] = "EventFlowMsg/Dm_MelodyGet_Shine.msbt";
static const MessageText lessonLines[] = {
    { .file = preludeLesson,
      .label = "Dm_MelodyGet_Shine_0025",
      .tagged = "Sheik!{5:1:} We found the Forest Medallion!{page}We tried to tell you the other day, but you "
                "always\ndisappear so quickly..." },
    { .file = preludeLesson,
      .label = "Dm_MelodyGet_Shine_0026",
      .tagged = "Sheik!{5:1:} It's working—we found a medallion!" },
    { .file = preludeLesson,
      .label = "Dm_MelodyGet_Shine_0000",
      .tagged = "Indeed.{5:1:} You are making steady progress toward\ngathering the medallions of the sages." },
    { .file = "EventFlowMsg/SageOfForest.msbt",
      .label = "NaviRepeat_00_01",
      .tagged = "Wow...that was a lot to process, huh?{page}Hmmm.{5:1:} If we find the Forest Medallion,\nSheik will want "
                "to see it at the Temple of Time.{page}I have a feeling we should tell him about Saria,{5:0:}\ner, the "
                "Sage of the Forest." },
};

// With "Stones" Zelda's escape past the moat waits for the stones held, not for King Dodongo and Barinade. Her escape's
// module makes its area while the Door of Time's quest stands at Step03 exactly, which the stone check writes once both
// stone quests are complete. It makes the area at Step02 instead, which Impa's send-off writes, and the area stands
// only while Link holds the stones. The check goes on from its first question to the stone count, so it writes no step
// that would leave the area for good.
static constexpr std::string_view moatRewardsHeld = "Kaepora_MoatRewards_Exp";
static constexpr ModuleText escapeAtTheSendOff[] = {
    { "Logic/HyruleField_Child_Prefab_0ce5.logic.module.ainb", "Step03", "Step02" },
};
static constexpr Presence escapeArea = { "Banc/HyruleField/HyruleField_Child_Static.bcett.byml.zs",
                                         "5374506228817442823", moatRewardsHeld };
static const EventNext stoneCheckWritesNoStep = { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event38", "Event4" };

// With "Stones" these lines would send Link to the Gorons or the Zora for a stone that may lie elsewhere, or tell him
// how many stones he holds, which the game counts by the bosses beaten: Impa's send-off, Saria's talk on her song,
// Zelda's in the courtyard, Impa's and Navi's as he leaves Kakariko, Navi's after King Dodongo, and the last page of
// the Goron Ruby's and the Zora Sapphire's get windows.
static constexpr char impasSendOff[] = "EventFlowMsg/Dm_HrlField_0020.msbt";
static constexpr char zeldaInTheCourtyard[] = "EventFlowMsg/Npc_Hylia_Zelda_Child.msbt";
static constexpr char waterStoneQuest[] = "EventFlowMsg/Get_StoneOfWater.msbt";
static constexpr char fireStoneQuest[] = "EventFlowMsg/Get_StoneOfFire.msbt";
static constexpr char noOneGuardsThem[] =
    "The three {color:0}Spiritual Stones{color:65535} are all you need...{5:1:}\nWho guards them, I cannot say.";
static constexpr char anyCorner[] = "They may lie in any corner of the kingdom.";
static constexpr char highOrLow[] = "They may lie high or low,{5:0:} near or far.";
static constexpr char askAround[] = "I suggest you try asking around for\nmore information about any you lack.";
static constexpr char backToZelda[] =
    "Once you've gathered all three Spiritual Stones,\nit's time to go back to Princess Zelda!";
static constexpr char returnToZelda[] =
    "Once you've gathered all three Spiritual Stones,\nreturn to Princess Zelda at the castle!";
static const MessageText stonesLines[] = {
    { .file = impasSendOff,
      .label = "Dm_HrlField_0020_0001",
      .tagged = "The mountain you see in the distance is called\nDeath Mountain.{5:1:} It is home to the Gorons." },
    { .file = impasSendOff,
      .label = "Dm_HrlField_0020_0003",
      .tagged = "Wherever your search takes you, you should\nspeak with the villagers.{5:1:} I imagine they'll "
                "have\nuseful things to share with you." },
    { .file = impasSendOff,
      .label = "Dm_HrlField_0020_0010",
      .tagged = "Well then, be careful as you make your way\nout there.{5:1:} The Spiritual Stones may lie{5:0:}\n"
                "anywhere in Hyrule." },
    { .file = impasSendOff, .label = "Dm_HrlField_0020_0011", .tagged = "Hmmm... Anywhere in Hyrule..." },
    { .file = impasSendOff,
      .label = "Dm_HrlField_0020_0013",
      .tagged = "Alright, Link!{5:1:} Let's go find those stones!" },
    { .file = "EventFlowMsg/Dm_SY_Ocarina.msbt",
      .label = "Talk_16",
      .tagged = "I'd really love to hear about your adventures.{page}{4:0:05005468696e6b00}So,{5:1:} you're looking "
                "for something called a\nSpiritual Stone?{page}I know I've heard about it before... From the\nGreat "
                "Deku Tree, actually.{page}He said they may lie {color:0}anywhere in Hyrule{color:65535}.\n{color:0}No "
                "one can say {color:65535}who keeps them now.{page}I hope that information helps you!" },
    { .file = zeldaInTheCourtyard,
      .label = "Talk_18",
      .tagged = "Oh!{5:1:} You look like\nyou've been through a lot!" },
    { .file = zeldaInTheCourtyard,
      .label = "Talk_22",
      .tagged =
          "You will need all three {color:0}Spiritual Stones{color:65535}.{5:1:}\nThey could be anywhere in Hyrule." },
    { .file = zeldaInTheCourtyard, .label = "Talk_23", .tagged = anyCorner },
    { .file = zeldaInTheCourtyard, .label = "Talk_25", .tagged = noOneGuardsThem },
    { .file = zeldaInTheCourtyard, .label = "Talk_26", .tagged = highOrLow },
    { .file = zeldaInTheCourtyard, .label = "Talk_27", .tagged = askAround },
    { .file = zeldaInTheCourtyard,
      .label = "Talk_28",
      .tagged =
          "You will need all three {color:0}Spiritual Stones{color:65535}.{5:0:}\nThey could be anywhere in Hyrule." },
    { .file = zeldaInTheCourtyard, .label = "Talk_29", .tagged = anyCorner },
    { .file = zeldaInTheCourtyard, .label = "Talk_31", .tagged = noOneGuardsThem },
    { .file = zeldaInTheCourtyard, .label = "Talk_32", .tagged = highOrLow },
    { .file = zeldaInTheCourtyard, .label = "Talk_33", .tagged = askAround },
    { .file = waterStoneQuest,
      .label = "StoneOfWater_Talk_9904",
      .tagged =
          "Gather the Spiritual Stones you have yet to find.{page}No one can say who keeps them now. They may\nlie "
          "anywhere in Hyrule.{page}Search every corner of the land, boy, and do\nnot give up." },
    { .file = waterStoneQuest,
      .label = "StoneOfWater_Talk_9907",
      .tagged = "Many roads lead out from {color:0}Hyrule Field{color:65535}.{page}Follow them all,{5:0:} and in due "
                "course\nyou'll find what you seek." },
    { .file = waterStoneQuest,
      .label = "StoneOfWater_Talk_9909",
      .tagged = "Let's make sure we have all three\n{color:0}Spiritual Stones{color:65535}!{page}I wonder what kind "
                "of place we'll find next!" },
    { .file = fireStoneQuest,
      .label = "NaviRepeat_00_01",
      .tagged = "Phew...{5:0:} That was close...{page}Ganondorf was after the Spiritual Stone too...{page}{3:0:140100}"
                "{4:0:0f004469736170706f696e7465645f303100}Let's make sure we find all three!{5:2:}\nWhere do you "
                "think they could be?{page}{3:0:0f0100}I wonder if Princess Zelda might know?" },
    { .file = fireStoneQuest,
      .label = "NaviRepeat_00_02",
      .tagged = "The Gorons seem to be alright now.{page}But Ganondorf was causing trouble here too...{page}"
                "{4:0:120054616c6b456e64506f7369746976655f303100}We need all three Spiritual Stones! Let's make\nsure "
                "to find them before he does!" },
    { .file = fireStoneQuest,
      .label = "NaviRepeat_01_01",
      .tagged = "Phew... {5:0:}That was a close one.{page}{3:0:100100}Once we have all the Spiritual Stones,{5:1:} "
                "let's go\nshow them to Princess Zelda!" },
    { .file = "EventFlowMsg/Dm_DeathMtTrail_0025.msbt", .label = "Dm_DeathMtTrail_0025_0013", .tagged = backToZelda },
    { .file = "EventFlowMsg/Dm_DeathMtTrail_0025.msbt", .label = "Dm_DeathMtTrail_0025_0014", .tagged = backToZelda },
    { .file = "EventFlowMsg/Dm_ZoraFountain_0030.msbt", .label = "Dm_ZoraFountain_0030_0009", .tagged = returnToZelda },
    { .file = "EventFlowMsg/Dm_ZoraFountain_0030.msbt", .label = "Dm_ZoraFountain_0030_0010", .tagged = returnToZelda },
};

// With "Song only" these lines would say the door needs the three stones and the Ocarina of Time, or that it is shut
// when Link may have opened it.
static constexpr char zeldasFirstTalk[] = "EventFlowMsg/Dm_HrlCastle_0050.msbt";
static const MessageText songOnlyLines[] = {
    { .file = zeldasFirstTalk, .label = "Dm_HrlCastle_0050_0006", .tagged = "Only one song opens the Door of Time." },
    { .file = zeldasFirstTalk,
      .label = "Dm_HrlCastle_0050_0007",
      .tagged =
          "The {color:0}three\nSpiritual Stones{color:65535} are treasures of this land.{page}The Spiritual Stone "
          "of the Forest—the Kokiri\nEmerald you hold—is one of them.{page}"
          "{4:0:0f0054616c6b506f7369746976655f303200}The other two are the {color:0}Spiritual Stone\nof Fire "
          "{color:65535}and the {color:0}Spiritual Stone of Water{color:65535}. Certain\npeoples in each region "
          "keep watch over them." },
    { .file = zeldasFirstTalk,
      .label = "Dm_HrlCastle_0050_0008",
      .tagged = "There is also a secret treasure bestowed\nupon the royal family of Hyrule by the sage." },
    { .file = zeldasFirstTalk,
      .label = "Dm_HrlCastle_0050_0010",
      .tagged = "If you want to open the Door of Time, you\nmust play the Song of Time at its altar." },
    { .file = zeldasFirstTalk,
      .label = "Dm_HrlCastle_0050_0016",
      .tagged = "The Door of Time is in the Temple of Time.{page}It was made to protect the\nSacred Realm and the "
                "Triforce.{page}The Song of Time, played at its altar, is the\nonly means of opening the door." },
    { .file = zeldaInTheCourtyard,
      .label = "Talk_06",
      .tagged = "There is much to tell about the Door of Time...{5:0:}\nWhich part are you wondering about?" },
    { .file = zeldaInTheCourtyard,
      .label = "Talk_09",
      .tagged = "The Door of Time stands in the Temple of Time.{page}The door protects the Triforce\nwithin the Sacred "
                "Realm.{page}{4:0:0f0054616c6b506f7369746976655f303300}To open the Door of Time, one must play the\n"
                "Song of Time at its altar.{page}We must ensure that Ganondorf doesn't lay\nclaim to any of the "
                "stones." },
    { .file = "ChallengeMsg/Info_Goto_HyruleCastle.msbt",
      .label = "Complete",
      .tagged = "Heeding the Deku Tree's last words, Link carefully made\nhis way to Hyrule Castle to find \"the "
                "princess chosen by\ndivine powers.\" \n\nHe avoided the guards and finally met Princess Zelda. "
                "She\ntold him that Ganondorf seeks the Triforce because it grants\nthe wish of whoever touches it. "
                "The Triforce lies in the\nSacred Realm. One can access the Sacred Realm through\nthe Temple of Time, "
                "but only by playing the Song\nof Time at its altar.\n\nTo stop Ganondorf from getting the "
                "Triforce, Link would\nneed to find the two remaining Spiritual Stones." },
};

static nlohmann::ordered_json AllHeld(std::string_view name, std::span<const RandomizerGet> rewards) {
    const std::map<std::string, std::vector<RandomizerGet>> items = LoadItems();
    nlohmann::ordered_json records = nlohmann::ordered_json::array();
    for (const RandomizerGet reward : rewards) {
        const auto item =
            std::ranges::find_if(items, [&](const auto& row) { return row.second == std::vector{ reward }; });
        records.push_back("IsGet." + item->first);
    }
    return { { "name", name }, { "all_of", records } };
}

// Rauru's scene after the first pull writes the Door of Time's quest complete, with no test. The engine drops the write
// before Zelda's courtyard, where the quest is at NotReady. After Zelda and before the altar's Song of Time, it would
// take what is left of Impa's lesson, the escape, the moat's Ocarina of Time and the Song of Time from the child, so it
// names the Light sage's quest, which the next scene completes.
static constexpr EventText rauruCompletesTheDoor = { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event93", "ChallengeName",
                                                     "SageOfLight" };
// Where the Gerudo follow the pass, two writes would complete the Light sage's quest without it: Rauru's above, and the
// first pull's last scene's (Event1), which every first pull and an adult start play.
static constexpr EventText rauruLeavesTheLightQuest = { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event93", "StepName",
                                                        "Ready" };
static const EventNext firstPullLeavesTheLightQuest = { "Event/EventFlow/AllSage.bfevfl.zs", "Event153", "Event18" };

// An adult start. A new game's first scene is the Chamber of Sages, named once in each sequence module that names
// Kokiri Forest's, and its first event Rauru's scene in place of Navi waking Link.
static constexpr std::string_view firstScene =
    "Work/Banc/GameBancParam/KokiriForest_Child.game__banc__GameBancParam.gyml";
static constexpr std::string_view sageRoom = "Work/Banc/GameBancParam/SageRoom.game__banc__GameBancParam.gyml";
static constexpr ModuleText adultFirstScene[] = {
    { "Sequence/FormalSequence.root.ainb", firstScene, sageRoom },
    { "Sequence/Title.module.ainb", firstScene, sageRoom },
    { "Sequence/NormalTitle.module.ainb", firstScene, sageRoom },
    { "Sequence/Opening.module.ainb", firstScene, sageRoom },
    { "Sequence/Opening.module.ainb", "Opening_Introduction", "SageRoom_MeetRauru" },
};
// Rauru's scene goes on from its preload of the Temple of Time to the move there, past his two films. The second gives
// his gift, which the start gives instead. The move starts the first pull's last scene, which then starts at standing
// Link by the pedestal, past Sheik's two films, and writes what every first pull leaves.
static const EventNext pastRaurusFilms = { "Event/EventFlow/DoorOfTime.bfevfl.zs", "Event142", "Event96" };
static constexpr std::string_view sheiksFlow = "Event/EventFlow/AllSage.bfevfl.zs";
static constexpr std::string_view pullsLastScene = "Market_Adult_AllSage_Start";
static constexpr std::string_view byThePedestal = "Event2";
// What the first pull and the films the start passes would have written: an adult, and the pull's two films played,
// which the child's pedestal reads to start a later pull.
static constexpr std::pair<std::string_view, bool> adultStartValues[] = {
    { "Sequence_IsChildhood", false },
    { "HavePlayedEvent.Dm_TimeTemple_0030", true },
    { "HavePlayedEvent.Dm_TimeTemple_0040", true },
};
static constexpr std::string_view masterSword = "Weapon_Sword_Master";

static const EventNext biggoronNexts[] = {
    // The hand-over's last line goes on to that write and his talk about the receipt, past the write of Complete.
    { std::string(biggoronFlow), "Event112", "Event21" },
    // Link hands over the Giant's Knife or the broken knife with the receipt if he holds one (Event53, Event54). The
    // hand-over takes neither and goes on to the wait's question.
    { std::string(biggoronFlow), "Event53", "Event71" },
    // With his claim, his plain talk goes on from the trade's next question (Event31) to his talk after the quest
    // (Event16), which asks how Link likes what he made.
    { std::string(biggoronFlow), "Event31", "Event16" },
    // The get flow's entry for his sword waits after the give (Event636) until the Biggoron Sword is equipped, unless
    // the Master Sword is, so with another item it can wait for ever. Only his hand-over calls that entry.
    { "Event/EventFlow/Dm_SY_GetInEvent.bfevfl.zs", "Event334", "Event392" },
};

// Biggoron's wait asks for 72 game hours since the eye-drops scene wrote this record, and is false while it is 0 (read
// in the program). Started at 1, a receipt found before that scene gives after three game days from a new game, SoH's
// forge time.
static constexpr std::string_view swordOrderedAt = "GetSwordBigGoron_ElapsedTime";

// Malon offers her obstacle course only while this is true. Only Talon's talk after the Pocket Cucco wakes him sets it,
// and only once Epona's quest is Complete. With Biggoron's place shuffled no trade starts and no cucco comes, so the
// escape from the ranch sets it as it writes her quest Complete.
static constexpr std::string_view talonHome = "KakarikoVillage_LeaveKakariko_Npc_Hylia_Talon_Adult";
static constexpr std::string_view eponaFlow = "Event/EventFlow/Get_Epona.bfevfl.zs";
static constexpr std::string_view eponaFreed = "Event200";

static constexpr std::string_view smallKeyDoors[] = {
    "1163369963105284964",  "2293725469462648563",  "3225055400115517869",  "5481916789431949409",
    "17124821462463640959", "530640766699404174",   "8886594954069367001",  "8924322743887267313",
    "17520323088057735070", "17586687124735290487", "17649976694470179290", "18033163985131850496",
    "8936252369722474095",  "14915175233807466033", "15319553007255647544", "3785621893886752067",
    "7859741725793759796",  "14964409186081456860", "15639855627873906140", "17286348970163505298",
    "1239725692126790626",  "1598277279179137240",  "5866554311248263901",  "8208400900970984454",
    "14562151304140999752", "3180753716225647997",  "15964434394101837654", "1782957447756991766",
    "4054769999674403462",  "4861722785202029276",  "9161635131903213609",  "11215020957634035781",
    "11279749999185960905", "13610050855796186379", "13961115460808423078", "16099041652987252990",
    "2559901135200913892",
};

// Opening a boss door with the key plays its own scene, and the Spirit Temple's starts the Iron Knuckle fight, so a new
// game holds the key and the door stays locked.
static constexpr std::string_view bossKeyDungeons[] = {
    "ForestTemple", "FireTemple", "WaterTemple", "ShadowTemple", "SpiritTemple",
};

// With one kind of small key the program patch keeps every key in one shared count, that of Ganon's last battlefield,
// a saved place no lock or key of the game counts. A new game holds two spare keys there, which the logic does not
// count, and marks each place with locks as having had a key, as the patch does at a key found, so its map page shows
// the count from the start: the dungeons with small keys and the Gerudo Fortress, whose cells are locks too. The total
// counts every key taken, and a carpenter free from the start counts as his thief's key taken.
constexpr std::string_view SharedSmallKeys = "FinalBattleField";
constexpr int32_t SpareSmallKeys = 2;
constexpr std::string_view FortressKeys = "GerudoFortress";

static bool StartsWith(const SeedSettings& settings, std::string_view actor) {
    return std::ranges::find(settings.startWith, actor, &StartStep::actor) != settings.startWith.end();
}

// Link can warp to the Desert Colossus before the Gerudo Fortress: with the songs shuffled any place may hold the
// Requiem, or the seed starts with it.
static bool EarlyColossus(const SeedSettings& settings) {
    return settings.songs != Songs::Vanilla || StartsWith(settings, "Item_Melody_SpiritRequiem");
}

// Link can hold the Gerudo Pass apart from the rescue. A free fortress with the pass unshuffled starts both together.
static bool GerudoFollowThePass(const SeedSettings& settings) {
    return std::ranges::find(settings.gifts, GerudoPassGroup, &GiftGroup::name) != settings.gifts.end() ||
           StartsWith(settings, PassName);
}

// The four carpenters the Gerudo hold, in the order "Fast" frees them. SoH's Fast leaves its 1 Torch carpenter, nearest
// the outskirts: here 016, Shiro, whose cell is the westmost.
struct Carpenter {
    std::string_view number;
    std::string_view shutter;
    int thiefKey;
};
static constexpr Carpenter carpenters[] = {
    { "013", "3863558049542520938", 1 },
    { "014", "12201947902126135747", 2 },
    { "015", "13654920463841843247", 3 },
    { "016", "13796324535605592497", 4 },
};

static size_t CarpentersFreed(GerudoFortress choice) {
    switch (choice) {
        case GerudoFortress::Vanilla:
            return 0;
        case GerudoFortress::Fast:
            return std::size(carpenters) - 1;
        case GerudoFortress::Free:
            return std::size(carpenters);
    }
    return 0;
}

static nlohmann::ordered_json StartValues(const SeedSettings& settings, bool adultStart) {
    nlohmann::ordered_json values = nlohmann::ordered_json::object();
    for (const char* flag : startFlags) {
        values[flag] = true;
    }
    // The owl's talk in Hyrule Field, which every seed starts played, gives the amiibo item. The Items tab shows it
    // only while one is held, and a shop offers Zelda Notes only once it is.
    values["IsGet.Pouch_Amiibo"] = true;
    values["PouchData.Pouch_Amiibo.StockNum"] = 1;
    if (adultStart) {
        for (const auto& [name, value] : adultStartValues) {
            values[name] = value;
        }
    }
    if (ZeldasExpression(settings.bridge)) {
        // Rauru's scene never plays (pastTheLastSageCheck). The Chamber of Sages makes child Saria for it while the
        // Shadow and the Spirit sages' gets have played and it has not.
        values[raurusScenePlayed] = true;
    }
    if (settings.forest == Forest::Open) {
        // Mido no longer blocks the way to the Deku Tree, and the invisible wall beside him is gone.
        values["KokiriForest_Npc_Kokiri_Mido_Child_Blocker"] = false;
    }
    if (settings.forest != Forest::Closed) {
        // The Kokiri at the exit no longer blocks the way out, and the invisible wall beside him is gone.
        values["KokiriForest_Npc_Kokiri_007_Child_Blocker_00"] = false;
    }
    if (StartsWith(settings, "Weapon_Sword_Kokiri")) {
        // Link's house swaps in the plain door for a Link who holds the sword, so the forest's first scene never plays.
        // The forest's banner area and the close of its first guide wait for Saria's run-up, which follows that scene.
        // Her talk still waits for Link.
        values["HavePlayedEvent.Dm_Kokiri_0050"] = true;
    }
    if (adultStart || settings.skips.contains(Skip::SariasGreeting)) {
        // With Saria's run-up played, the house has the plain door from the first frame, so the forest's first scene
        // and the run-up after it never play. With her talk played, her stop at the ladder and the talk's entry in her
        // schedule are gone. An adult start has no greeting: the child it brings back never walks out of the house, and
        // Saria does not wait by it for him.
        for (const char* played : { "Dm_Kokiri_0045", "Dm_Kokiri_0050", "Dm_Kokiri_0060" }) {
            values[std::format("HavePlayedEvent.{}", played)] = true;
        }
    }
    if (StartsWith(settings, "Item_ZeldaLetter")) {
        // As SoH's game, a started letter counts as shown to Kakariko's gate guard: the gate stands open, and the Happy
        // Mask Shop follows it.
        values["Npc_Hylia_Soldier_003_GateOpen"] = true;
    }
    if (StartsWith(settings, "Item_MagicBean")) {
        // As SoH's game, the seller has sold the started pack: he counts his sales to ten.
        values["Get_MagicBeans"] = int(MagicBeansPack);
    }
    // What each carpenter's rescue writes that the game reads: the carpenter waits at the tent and not in the cell, his
    // thief neither comes nor leaves her key, he calls for help no more, and his cell stands open. The cells' and the
    // carpenters' boss's talks count the carpenters helped and left, and a cell plays the scene after the last carpenter
    // once its count of those helped reaches 4.
    const std::span freed = std::span(carpenters).first(CarpentersFreed(settings.gerudoFortress));
    for (const auto& [number, shutter, thiefKey] : freed) {
        values[std::format("GerudoFortress_Saved_Npc_Hylia_{}_Adult", number)] = true;
        values[std::format("GerudoFortress_DestroyGerudoThief_Npc_Hylia_{}_Adult", number)] = true;
        values[std::format("GerudoFortress_Npc_Hylia_{}_Adult_IsCallingHelp", number)] = false;
        values[std::format("IsGet_SmallKey_GerudoFortress.SmallKey{:02}", thiefKey)] = true;
        values[std::format("IsChainLockDoorOpen.{}", shutter)] = true;
    }
    if (!freed.empty()) {
        values["GerudoFortress_Meet_FourCarpenter_NumOfCarpenterHelped"] = int(freed.size());
        values["GerudoFortress_Meet_FourCarpenter_NumOfCarpenterHelped_02"] = int(std::size(carpenters) - freed.size());
    }
    if (settings.gerudoFortress == GerudoFortress::Free) {
        // As after the last carpenter's scene, which the guards, the gate, the archery range, the Training Ground and
        // the valley's bridge follow. The carpenters' boss's introduction writes Step01 with no test, so it starts
        // played. The map marks the last cell by its scene.
        values["Step_SageOfSpirit"] = { { "choice", "Step02" } };
        values["GerudoValley_Npc_Hylia_012_Adult_GarudoIntroduce"] = true;
        values["HavePlayedEvent.Dm_Gerudo_0023"] = true;
    }
    if (settings.bridge == Bridge::AlwaysOpen) {
        // The bridge's logic module builds it once its event has played, whatever the Ganon quest's step.
        values["HavePlayedEvent.GanonCastle_Adult_Field_Rainbow"] = true;
    }
    if (settings.trials == Trials::None) {
        // Each trial counts done and none is left. Nothing in the game lowers the tower's barrier when no trial is left
        // to finish, so it starts down. The elevator in the barrier comes only once Rauru's scene has played.
        values["InsideGanonCastle_Dungeon_Barrier_Count"] = 0;
        values["InsideGanonCastle_IsAllBarrierClear"] = true;
        values["HavePlayedEvent.Dm_InsideGanonCastle_0090"] = true;
        values["InsideGanonCastle_Dungeon_SeeBarrierGuide"] = true;
        for (std::string_view trial : { "Forest", "Water", "Shadow", "Fire", "Light", "Spirit" }) {
            values[std::format("InsideGanonCastle_Dungeon_BarrierRemove_{}", trial)] = true;
            values[std::format("HavePlayedEvent.InsideGanonCastle_Dungeon_BarrierRemove_{}", trial)] = true;
        }
    }
    if (settings.smallKeys == DungeonItems::GivenAtTheStart) {
        for (std::string_view door : smallKeyDoors) {
            values[std::format("IsChainLockDoorOpen.{}", door)] = true;
        }
    }
    if (settings.smallKeys == DungeonItems::AnyKeyFitsAnyLock) {
        values[std::format("DungeonInfo.{}.SmallKeyNum", SharedSmallKeys)] = SpareSmallKeys;
        values[std::format("DungeonInfo.{}.SmallKeyTotalNum", SharedSmallKeys)] =
            SpareSmallKeys + int32_t(CarpentersFreed(settings.gerudoFortress));
        for (const Dungeon& dungeon : Dungeons | std::views::filter(HasSmallKey)) {
            values[std::format("DungeonInfo.{}.IsGetSmallKeyOnce", dungeon.folder)] = true;
        }
        values[std::format("DungeonInfo.{}.IsGetSmallKeyOnce", FortressKeys)] = true;
    }
    if (settings.bossKeys == DungeonItems::GivenAtTheStart) {
        for (std::string_view dungeon : bossKeyDungeons) {
            values[std::format("DungeonInfo.{}.IsGetBossKey", dungeon)] = true;
        }
    }
    if (settings.ganonsBossKey == DungeonItems::GivenAtTheStart) {
        values["DungeonInfo.InsideGanonCastle.IsGetBossKey"] = true;
    }
    if (settings.mapsAndCompasses == DungeonItems::GivenAtTheStart) {
        for (const Dungeon& dungeon : Dungeons | std::views::filter(HasMapAndCompass)) {
            const std::string info = std::format("DungeonInfo.{}.", dungeon.folder);
            values[info + "IsGetMap"] = true;
            values[info + "IsGetCompass"] = true;
        }
    }
    return values;
}

struct SceneCut {
    std::string place;
    std::string list;
    nlohmann::ordered_json edit;
};

static std::vector<SceneCut> ReadSceneCuts(const std::string& name, std::span<const unsigned char> table,
                                           const std::string& placeColumn) {
    std::vector<SceneCut> cuts;
    size_t line = 1;
    for (const auto& row : ReadTable(name, table, placeColumn + "\tflow\tkind\tfrom\tto")) {
        const std::string where = std::format("{} line {}: ", name, ++line);
        const std::string& flow = row[1];
        const std::string& kind = row[2];
        const std::string& from = row[3];
        const std::string& to = row[4];
        if (!flow.starts_with("Event/EventFlow/") || !flow.ends_with(".bfevfl.zs") || from.empty() ||
            (kind == "entry" ? to.empty() : kind != "next")) {
            Fail(where + "not a flow's entry point starting at an event, or an event going on to another or none");
        }
        if (kind == "entry") {
            cuts.push_back({ row[0], "event_entries", { { "flow", flow }, { "entry", from }, { "event", to } } });
        } else {
            cuts.push_back({ row[0],
                             "event_nexts",
                             { { "flow", flow },
                               { "event", from },
                               { "next", to.empty() ? nlohmann::ordered_json() : nlohmann::ordered_json(to) } } });
        }
    }
    return cuts;
}

static const std::map<RandomizerCheck, std::vector<SceneCut>>& LessonCuts() {
    static const std::map<RandomizerCheck, std::vector<SceneCut>> cuts = [] {
        std::map<RandomizerCheck, std::vector<SceneCut>> read;
        for (const SceneCut& cut : ReadSceneCuts("remake/lesson_cuts.tsv", lessonCutTable, "location")) {
            const RandomizerCheck location = LocationNamed("remake/lesson_cuts.tsv: ", cut.place);
            if (Rando::StaticData::GetLocation(location)->GetRCType() != RCTYPE_SONG_LOCATION) {
                Fail("remake/lesson_cuts.tsv: \"" + cut.place + "\" is not a SoH song location");
            }
            read[location].push_back(cut);
        }
        for (const Rando::Location& location : Rando::StaticData::GetLocationTable()) {
            if (location.GetRCType() == RCTYPE_SONG_LOCATION && !read.contains(location.GetRandomizerCheck())) {
                Fail("remake/lesson_cuts.tsv: no cut for the SoH song location \"" + location.GetName() + "\"");
            }
        }
        return read;
    }();
    return cuts;
}

static const std::vector<std::pair<std::string, bool>>& TutorialValues() {
    static const std::vector<std::pair<std::string, bool>> values = [] {
        std::vector<std::pair<std::string, bool>> read;
        size_t line = 1;
        for (const auto& row : ReadTable("remake/tutorials.tsv", tutorialTable, "tutorial\tvalue\tstart")) {
            const std::string where = std::format("remake/tutorials.tsv line {}: ", ++line);
            if (row[1].empty() || (row[2] != "true" && row[2] != "false")) {
                Fail(where + "not a value and true or false");
            }
            read.emplace_back(row[1], row[2] == "true");
        }
        return read;
    }();
    return values;
}

// The one lesson no start value stops, as the event that goes on past it. The castle Great Fairy's gift ends its cut at
// the get, past the spin attack's guide, which opens with no check that it has opened before and is the cut's last
// event in the game.
static const EventNext spinAttackGuideLeftOut = { "Event/EventFlow/Dm_FairyFountain_Power.bfevfl.zs", "Event141",
                                                  std::nullopt };

nlohmann::ordered_json RemakePlan(const std::string& seed, const std::vector<RemakeChest>& chests,
                                  const std::vector<RemakeChest>& looseItems, const RemakeShops& shops,
                                  const std::vector<RemakeGift>& gifts,
                                  const std::vector<RemakeSkulltula>& skulltulas,
                                  const std::vector<RemakeSongPlace>& songs, const SeedSettings& settings,
                                  const std::map<RandomizerCheck, std::string>& items,
                                  const std::vector<StoneHint>& hints, const std::vector<MessageText>& messages,
                                  const std::optional<AdultStart>& adultStart) {
    nlohmann::ordered_json plan = { { "seed", seed }, { "chests", nlohmann::ordered_json::array() } };
    for (const RemakeChest& chest : chests) {
        if (!chest.shuffled) {
            continue;
        }
        for (const RemakeChest::Actor& actor : chest.actors) {
            plan["chests"].push_back(
                { { "hash", actor.hash }, { "files", actor.files }, { "drop_actor", items.at(chest.location) } });
        }
    }
    plan["presences"] = nlohmann::ordered_json::array();
    const auto addPresence = [&](const Presence& presence) {
        nlohmann::ordered_json added = { { "file", presence.file },
                                         { "hash", presence.hash },
                                         { "flag", presence.flag } };
        if (presence.replaces) {
            added["replaces"] = *presence.replaces;
        }
        if (presence.negated) {
            added["negated"] = true;
        }
        plan["presences"].push_back(std::move(added));
    };
    addPresence(kingZoraIce);
    for (const Presence& wall : riverWalls) {
        addPresence(wall);
    }
    addPresence(waterTempleLockWall);
    addPresence(hyliaTreeWall);
    const bool followThePass = GerudoFollowThePass(settings);
    if (EarlyColossus(settings) || followThePass) {
        for (const Presence& gate : colossusGates) {
            addPresence(gate);
        }
    }
    const std::span<const RandomizerGet> moatRewards = RewardsAwaited(settings.doorOfTime);
    const std::span<const RandomizerGet> templeRewards = RewardsAwaited(settings.bridge);
    if (!moatRewards.empty()) {
        addPresence(escapeArea);
    }
    const bool songOnly = settings.doorOfTime == DoorOfTime::SongOnly;
    if (songOnly) {
        for (const Presence& door : doorsUntilTheScene) {
            addPresence(door);
        }
    }
    const std::optional<std::string_view> zeldasExpression = ZeldasExpression(settings.bridge);
    if (zeldasExpression) {
        addPresence(zeldasArea);
    }
    const bool biggoron = std::ranges::find(gifts, RC_DMT_TRADE_CLAIM_CHECK, &RemakeGift::location) != gifts.end();
    if (std::ranges::find(gifts, RC_HC_MALON_EGG, &RemakeGift::location) != gifts.end()) {
        addPresence(weirdEggHatch);
    }
    const auto addText = [&](std::string_view flow, std::string_view event, std::string_view param,
                             std::string_view text) {
        plan["event_texts"].push_back({ { "flow", flow }, { "event", event }, { "param", param }, { "text", text } });
    };
    for (const auto& [flow, event, param, text] : eventTexts) {
        addText(flow, event, param, text);
    }
    for (const RemakeGift& gift : gifts) {
        for (const RemakeGift::Site& site : gift.sites) {
            addText(site.flow, site.event, site.param, items.at(gift.location));
        }
        if (gift.claim) {
            for (const RemakeGift::Site& site : { gift.claim->paid, gift.claim->question }) {
                addText(site.flow, site.event, site.param, gift.claim->name);
            }
        }
        if (gift.location == RC_KAK_20_GOLD_SKULLTULA_REWARD) {
            addText(agonyGuideShut.flow, agonyGuideShut.event, agonyGuideShut.param, agonyGuideShut.text);
        }
    }
    if (biggoron) {
        for (const auto& [flow, event, param, text] : biggoronTexts) {
            addText(flow, event, param, text);
        }
    }
    if (followThePass) {
        for (const auto& [flow, event, param, text] : gatekeeperTexts) {
            addText(flow, event, param, text);
        }
        for (const auto& [flow, event, param, text] : gerudoQuestions) {
            addText(flow, event, param, text);
        }
    }
    if (!songs.empty()) {
        for (const auto& [flow, event, param, text] : songFixes) {
            addText(flow, event, param, text);
        }
    }
    const bool doorOpened = settings.doorOfTime == DoorOfTime::Open;
    if (doorOpened || songOnly) {
        addText(rauruCompletesTheDoor.flow, rauruCompletesTheDoor.event, rauruCompletesTheDoor.param,
                rauruCompletesTheDoor.text);
        if (followThePass) {
            addText(rauruLeavesTheLightQuest.flow, rauruLeavesTheLightQuest.event, rauruLeavesTheLightQuest.param,
                    rauruLeavesTheLightQuest.text);
        }
    }
    if (zeldasExpression) {
        const auto& [flow, event] = preludeArrival;
        plan["event_expressions"] = nlohmann::ordered_json::array(
            { { { "flow", flow }, { "event", event }, { "expression", *zeldasExpression } } });
    }
    plan["event_numbers"] = nlohmann::ordered_json::array();
    std::vector<SceneCut> lessonCuts;
    for (const RemakeSongPlace& place : songs) {
        const std::string& item = items.at(place.location);
        // With the songs on dungeon rewards or anywhere no place teaches, and a place that holds a song hands it over
        // as an item.
        const RemakeSongPlace* taught = settings.songs == Songs::ShuffledAmongThemselves ? LessonOf(item) : nullptr;
        if (taught == nullptr) {
            addText(place.giftFlow, place.giftEvent, "ActorName", item);
            std::ranges::copy(LessonCuts().at(place.location), std::back_inserter(lessonCuts));
            continue;
        }
        for (const std::string& event : place.examples) {
            addText(place.lesson, event, "MessageId", taught->line);
        }
        addText(place.giftFlow, place.giftEvent, "ActorName", item);
        for (const std::vector<std::string>* events : { &place.examples, &place.follows }) {
            for (const std::string& event : *events) {
                plan["event_numbers"].push_back({ { "flow", place.lesson },
                                                  { "event", event },
                                                  { "param", "MelodyType" },
                                                  { "value", taught->melody } });
            }
        }
    }
    plan["event_nexts"] = nlohmann::ordered_json::array();
    const auto addNext = [&](const EventNext& next) {
        plan["event_nexts"].push_back(
            { { "flow", next.flow },
              { "event", next.event },
              { "next", next.next ? nlohmann::ordered_json(*next.next) : nlohmann::ordered_json() } });
    };
    for (const EventNext& next : dampesRaceNexts) {
        addNext(next);
    }
    if (const auto gohma = std::ranges::find(gifts, RC_QUEEN_GOHMA, &RemakeGift::location);
        gohma != gifts.end() && items.at(gohma->location) != gohma->item) {
        addNext(emeraldScreenLeftOut);
    }
    if (const auto target = std::ranges::find(gifts, RC_LW_TARGET_IN_WOODS, &RemakeGift::location);
        target != gifts.end()) {
        addNext(items.at(target->location) == targetLargeBag ? targetLargeBagBranch : targetMediumBagBranch);
    }
    if (followThePass) {
        for (const EventNext& next : gatekeeperNexts) {
            addNext(next);
        }
    }
    if (followThePass || EarlyColossus(settings)) {
        addNext(gatekeeperKeepsTheStep);
    }
    if (followThePass) {
        addNext(firstPullLeavesTheLightQuest);
    }
    if (zeldasExpression) {
        for (const EventNext& next : pastTheLastSageCheck) {
            addNext(next);
        }
    }
    if (!moatRewards.empty()) {
        addNext(stoneCheckWritesNoStep);
    }
    if (songOnly) {
        for (const EventNext& next : sceneAsksNoStep) {
            addNext(next);
        }
    }
    if (settings.hintsFromCharacters == HintsFromCharacters::GiveHints) {
        std::ranges::for_each(altarNexts, addNext);
        addText(altarAsksTheAge.flow, altarAsksTheAge.event, altarAsksTheAge.param, altarAsksTheAge.text);
    }
    plan["module_texts"] = nlohmann::ordered_json::array();
    const auto addModuleTexts = [&](std::span<const ModuleText> texts) {
        for (const auto& [file, from, to] : texts) {
            plan["module_texts"].push_back({ { "file", file }, { "from", from }, { "to", to } });
        }
    };
    if (doorOpened) {
        addModuleTexts(doorOpen);
    }
    if (doorOpened || songOnly) {
        addModuleTexts(firstPullAtReady);
    }
    if (!moatRewards.empty()) {
        addModuleTexts(escapeAtTheSendOff);
    }
    if (zeldasExpression) {
        plan["module_copies"] =
            nlohmann::ordered_json::array({ { { "file", zeldasModule }, { "copy_of", preludeModule } } });
        addModuleTexts(zeldasOwnModule);
        const ModuleText readsHerExpression[] = { { zeldasModule, preludesExpression, *zeldasExpression } };
        addModuleTexts(readsHerExpression);
    }
    if (!templeRewards.empty()) {
        addModuleTexts(preludeReadsTheMedallion);
    }
    if (followThePass) {
        for (const std::string_view module : gerudoStepModules) {
            const ModuleText texts[] = { { module, spiritQuest, lightQuest }, { module, "Step01", "Ready" } };
            addModuleTexts(texts);
        }
        for (const std::string_view file : gerudoExpressionFiles) {
            const ModuleText texts[] = { { file, pastSpiritStep01, passHeld } };
            addModuleTexts(texts);
        }
        plan["pack_texts"] = nlohmann::ordered_json::array({ { { "pack", participantSchedules },
                                                               { "member", archeryAttendantReady },
                                                               { "from", pastSpiritStep01 },
                                                               { "to", passHeld } } });
        plan["forced_steps"] = nlohmann::ordered_json::array(
            { { { "quest", "SageOfLight" }, { "step", "Ready" }, { "flag", passRecord } } });
    }
    plan["event_entries"] = nlohmann::ordered_json::array();
    if (adultStart) {
        addModuleTexts(adultFirstScene);
        addNext(pastRaurusFilms);
        plan["event_entries"].push_back(
            { { "flow", sheiksFlow }, { "entry", pullsLastScene }, { "event", byThePedestal } });
    }
    for (const auto& [location, entry] : ownHandOvers) {
        if (std::ranges::find(gifts, location, &RemakeGift::location) != gifts.end()) {
            plan["event_entries"].push_back(
                { { "flow", GetInEventFlow }, { "entry", entry }, { "event", castleHandOver } });
        }
    }
    plan["cast_names"] = nlohmann::ordered_json::array();
    for (const RemakeGift& gift : gifts) {
        const std::string& placed = items.at(gift.location);
        // A place keeps its scene when it gives an item the scene casts: its cast, or at the target the large bag,
        // which the scene casts in a branch of its own (targetLargeBagBranch). A started gift's place takes junk as
        // its own item, and its scene still casts the gift.
        if (gift.cast && placed != *gift.cast &&
            !(gift.location == RC_LW_TARGET_IN_WOODS && placed == targetLargeBag)) {
            std::set<std::string> flows;
            for (const RemakeGift::Site& site : gift.sites) {
                if (flows.insert(site.flow).second) {
                    plan["cast_names"].push_back(
                        { { "flow", site.flow }, { "actor", *gift.cast }, { "name", placed } });
                }
            }
            if (gift.location == RC_HC_ZELDAS_LETTER) {
                plan["cast_names"].push_back(
                    { { "flow", GetInEventFlow }, { "actor", *gift.cast }, { "name", placed } });
            }
        }
    }
    plan["start_values"] = StartValues(settings, adultStart.has_value());
    if (biggoron) {
        for (const EventNext& next : biggoronNexts) {
            addNext(next);
        }
        plan["start_values"][swordOrderedAt] = 1;
        plan["event_writes"] = nlohmann::ordered_json::array(
            { { { "flow", eponaFlow }, { "event", eponaFreed }, { "flag", talonHome } } });
    }
    plan["stone_texts"] = nlohmann::ordered_json::array();
    for (const StoneHint& hint : hints) {
        plan["stone_texts"].push_back({ { "label", hint.stone.label }, { "text", hint.tagged } });
    }
    plan["message_texts"] = nlohmann::ordered_json::array();
    const auto addMessage = [&](const MessageText& message) {
        nlohmann::ordered_json& planned = plan["message_texts"].emplace_back(
            nlohmann::ordered_json{ { "file", message.file }, { "label", message.label } });
        if (message.copy) {
            planned["copy_of"] = message.copy->of;
            // A flow names a message by its file without the extension and its label.
            addText(message.copy->flow, message.copy->event, message.copy->param,
                    message.file.substr(0, message.file.size() - std::string_view(".msbt").size()) + ":" +
                        message.label);
        }
        if (message.after) {
            planned["after"] = true;
        }
        planned["text"] = message.tagged;
    };
    std::ranges::for_each(messages, addMessage);
    if (!moatRewards.empty()) {
        std::ranges::for_each(stonesLines, addMessage);
    }
    if (songOnly) {
        std::ranges::for_each(songOnlyLines, addMessage);
    }
    if (!templeRewards.empty()) {
        std::ranges::for_each(medallionsLines, addMessage);
        std::ranges::for_each(lessonLines, addMessage);
    }
    std::vector<std::string> copies;
    for (const auto& [copy, named] : NamedCopies()) {
        if (std::ranges::find(std::views::values(items), copy) == std::views::values(items).end()) {
            continue;
        }
        copies.push_back(copy);
        for (const NamedItemMessage& message : named.messages) {
            plan["message_texts"].push_back({ { "file", ItemMessages },
                                              { "label", message.label },
                                              { "copy_of", message.copyOf },
                                              { "text", message.text } });
        }
    }
    if (settings.smallKeys == DungeonItems::AnyKeyFitsAnyLock) {
        // The game's own words for its key say it fits only the locks of the place it was found in.
        plan["message_texts"].push_back({ { "file", ItemMessages },
                                          { "label", "Item_Dungeon_SmallKey_GetCaption" },
                                          { "text", "You can use it to unlock a door in any dungeon\n"
                                                    "or a cell in Gerudo Fortress." } });
    }
    addNext(pastJabusScene);
    addNext(pastTheFieldsFirstLight);
    plan["event_entries"].push_back(
        { { "flow", dodongosBannerAlone.flow }, { "entry", "C01" }, { "event", dodongosBannerAlone.event } });
    addNext(dodongosBannerAlone);
    for (const SceneCut& cut : lessonCuts) {
        plan[cut.list].push_back(cut.edit);
    }
    if (settings.skips.contains(Skip::TutorialMessages)) {
        for (const auto& [name, value] : TutorialValues()) {
            plan["start_values"][name] = value;
        }
        addNext(spinAttackGuideLeftOut);
    }
    plan["shops"] = nlohmann::ordered_json::array();
    const auto shopSlot = [](const RemakeShopSlot& slot) {
        nlohmann::ordered_json shopkeepers = nlohmann::ordered_json::array();
        for (const RemakeShopSlot::Shopkeeper& keeper : slot.shopkeepers) {
            shopkeepers.push_back({ { "actor", keeper.actor }, { "goods_list", keeper.goodsList } });
        }
        nlohmann::ordered_json shelves = nlohmann::ordered_json::array();
        for (const RemakeShopSlot::Shelf& shelf : slot.shelves) {
            shelves.push_back({ { "file", shelf.file }, { "hash", shelf.hash } });
        }
        return nlohmann::ordered_json{ { "shopkeepers", shopkeepers }, { "slot", slot.slot }, { "shelves", shelves } };
    };
    for (const RemakeShopSlot& slot : shops.shuffled) {
        nlohmann::ordered_json& planned = plan["shops"].emplace_back(shopSlot(slot));
        planned["item"] = items.at(slot.location);
        planned["price"] = Rando::Context::GetInstance()->GetItemLocation(slot.location)->GetPrice();
    }
    for (const RemakeShopSlot& slot : shops.kept) {
        const Rando::ItemLocation* location = Rando::Context::GetInstance()->GetItemLocation(slot.location);
        plan["shops"].emplace_back(shopSlot(slot))["goods"] = shops.goods.at(location->GetPlacedRandomizerGet()).goods;
    }
    // Wherever Mido blocks, a child can meet Zelda before Mido lets him by: he leaves through the Lost Woods, or
    // through the forest's exit where it is open. Where the exit's Kokiri blocks, in a "Closed" forest, a child can
    // meet Zelda through the Lost Woods before the Deku Tree, and so before that Kokiri lets him by.
    plan["castle_entries_removed"] = nlohmann::ordered_json::array();
    if (settings.forest != Forest::Open) {
        plan["castle_entries_removed"].push_back({ { "file", midoSchedule } });
    }
    if (settings.forest == Forest::Closed) {
        plan["castle_entries_removed"].push_back({ { "file", exitKokiriSchedule } });
    }
    // Darunia's son gives what the Goron Tunic's place holds only as a participant of the Fire quest, up to its step
    // TalkDaruniaJr. Past it his own schedule applies, and its entry for a son no bomb has hit stands at his post and
    // talks with no gift. That entry holds instead until his gift has opened the door, as a copy of his schedule at
    // StopDaruniaJr: he rolls until a bomb stops him, and only then his talk opens and gives.
    plan["schedule_entries"] = nlohmann::ordered_json::array();
    plan["schedule_entries"].push_back(
        { { "file", daruniaJrSchedule },
          { "replaces", "SageOfFire_Step01_DaruniaJr_BombHit" },
          { "flag", daruniaJrDoorOpen },
          { "copy_of", "Component/AIScheduleParam/"
                       "SageOfFire_StopDaruniaJr_Npc_Goron_DaruniaJr_Adult.game__component__AIScheduleParam.bgyml" },
          { "talk", "1396283892_2764576692_2425371882_D_T" } });
    for (const auto& [flag, joined] : daruniaJrAfterTemple) {
        plan["schedule_entries"].push_back({ { "file", daruniaJrSchedule },
                                             { "replaces", flag },
                                             { "flag", joined },
                                             { "talk", daruniaJrAfterTempleTalk } });
    }
    plan["opening_skipped"] = adultStart || settings.skips.contains(Skip::OpeningMovie);
    plan["cutscenes_skipped"] = settings.skips.contains(Skip::SkippableScenes);
    plan["skulltulas"] = nlohmann::ordered_json::array();
    for (const RemakeSkulltula& skulltula : skulltulas) {
        plan["skulltulas"].push_back({ { "hash", skulltula.actor.hash },
                                       { "files", skulltula.actor.files },
                                       { "item", items.at(skulltula.location) } });
    }
    plan["loose_items"] = nlohmann::ordered_json::array();
    for (const RemakeChest& looseItem : looseItems) {
        const std::string& item = items.at(looseItem.location);
        if (item != looseItem.item) {
            const RemakeChest::Actor& actor = looseItem.actors.front();
            plan["loose_items"].push_back({ { "hash", actor.hash }, { "files", actor.files }, { "item", item } });
        }
    }
    plan["claims"] = nlohmann::ordered_json::array();
    for (const RemakeGift& gift : gifts) {
        if (gift.claim) {
            plan["claims"].push_back(gift.claim->name);
        }
        if (gift.gate) {
            plan["claims"].push_back(gift.gate->claim);
        }
    }
    plan["expressions"] = nlohmann::ordered_json::array();
    plan["expressions"].push_back(
        { { "name", danceGiven }, { "all_of", nlohmann::ordered_json::array({ danceGiftPlayed }) } });
    plan["expressions"].push_back({ { "name", stonesAfterStep01 },
                                    { "all_of", nlohmann::ordered_json::array({ "Get_StoneOfFire_IsCompleted_Exp",
                                                                                "Get_StoneOfWater_IsCompleted_Exp",
                                                                                "DoorOfTime_IsAfter_Step01_Exp" }) } });
    plan["expressions"].push_back(
        { { "name", fireAfterTalon },
          { "all_of", nlohmann::ordered_json::array(
                          { "Get_StoneOfFire_IsCompleted_Exp", "Goto_HyruleCastle_IsAfter_Step03_02_Exp" }) } });
    for (const auto& [flag, joined] : daruniaJrAfterTemple) {
        plan["expressions"].push_back(
            { { "name", joined }, { "all_of", nlohmann::ordered_json::array({ flag, daruniaJrDoorOpen }) } });
    }
    if (settings.bridge == Bridge::AllDungeons) {
        plan["expressions"].push_back({ { "name", eightBosses }, { "all_of", eightBossesDone } });
    }
    if (!templeRewards.empty()) {
        plan["expressions"].push_back(AllHeld(templeRewardsHeld, templeRewards));
        plan["expressions"].push_back(AllHeld(forestMedallionHeld, forestMedallion));
        nlohmann::ordered_json burning = AllHeld(kakarikoBurning, kakarikosMedallions);
        burning["redefines"] = true;
        plan["expressions"].push_back(burning);
    }
    if (!moatRewards.empty()) {
        plan["expressions"].push_back(AllHeld(moatRewardsHeld, moatRewards));
    }
    if (songOnly) {
        plan["expressions"].push_back({ { "name", altarIgnoresTheSong },
                                        { "all_of", nlohmann::ordered_json::array({ doorScenePlayed }) },
                                        { "redefines", true } });
    }
    if (biggoron) {
        plan["claims"].push_back(biggoronClaim);
        plan["expressions"].push_back(
            { { "name", biggoronGiven }, { "all_of", nlohmann::ordered_json::array({ biggoronClaim }) } });
    }
    if (followThePass) {
        plan["expressions"].push_back(
            { { "name", gatekeeperTalked }, { "all_of", nlohmann::ordered_json::array({ gatekeeperTalkedFlag }) } });
        plan["expressions"].push_back(
            { { "name", passHeld }, { "all_of", nlohmann::ordered_json::array({ passRecord }) } });
        for (const auto& [name, allOf, noneOf] : gerudoExpressions) {
            nlohmann::ordered_json& redefined =
                plan["expressions"].emplace_back(nlohmann::ordered_json{ { "name", name }, { "all_of", allOf } });
            if (!noneOf.empty()) {
                redefined["none_of"] = noneOf;
            }
            redefined["redefines"] = true;
        }
    }
    plan["cow_copies"] = nlohmann::ordered_json::array();
    plan["gates"] = nlohmann::ordered_json::array();
    for (const RemakeGift& gift : gifts) {
        if (!gift.gate) {
            continue;
        }
        if (gift.gate->copy) {
            nlohmann::ordered_json placements = nlohmann::ordered_json::array();
            for (const auto& [file, hash] : gift.gate->placements) {
                placements.push_back({ { "file", file }, { "hash", hash } });
            }
            plan["cow_copies"].push_back({ { "name", *gift.gate->copy }, { "placements", placements } });
        }
        plan["gates"].push_back({ { "flow", gift.gate->flow },
                                  { "entry", gift.gate->entry },
                                  { "claim", gift.gate->claim },
                                  { "item", items.at(gift.location) },
                                  { "age", gift.gate->age } });
    }
    plan["start_items"] = nlohmann::ordered_json::array();
    for (const StartStep& started : StartWithInOrder(settings)) {
        for (const StartStep& step : StepsTo(started)) {
            for (size_t find = 0; find < step.finds; ++find) {
                plan["start_items"].push_back(step.actor);
            }
        }
    }
    for (int token = 0; token < settings.tokens; ++token) {
        plan["start_items"].push_back(TokenName);
    }
    // As SoH's, free carpenters start the pass their rescue gives, unless the pass is shuffled or started.
    if (settings.gerudoFortress == GerudoFortress::Free && !followThePass) {
        plan["start_items"].push_back(PassName);
    }
    if (adultStart) {
        plan["start_items"].push_back(masterSword);
        plan["start_items"].push_back(adultStart->raurusGift);
    }
    plan["start_hearts"] = settings.hearts;
    if (!copies.empty()) {
        plan["dungeon_item_copies"] = copies;
    }
    if (settings.smallKeys == DungeonItems::AnyKeyFitsAnyLock) {
        plan["small_keys_fit_any_lock"] = true;
    }
    // The ocarinas the seed hands over at a place other than the game's own gift of each, which the patcher builds so
    // that a raise shows them. A start is no place.
    nlohmann::ordered_json moved = nlohmann::ordered_json::array();
    for (const auto& [location, item] : items) {
        const auto own = std::ranges::find(gifts, location, &RemakeGift::location);
        if (Rando::Context::GetInstance()->GetItemLocation(location)->GetPlacedRandomizerGet() ==
                RG_PROGRESSIVE_OCARINA &&
            (own == gifts.end() || own->item != item)) {
            moved.push_back(item);
        }
    }
    if (!moved.empty()) {
        plan["moved_ocarinas"] = moved;
    }
    return plan;
}
