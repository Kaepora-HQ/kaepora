#include "seed_settings.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <iterator>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>

template <typename Value, size_t Size>
static Value Parse(const std::pair<Value, std::string_view> (&choices)[Size], const std::string& setting,
                   const nlohmann::json& words) {
    const auto found =
        std::ranges::find(choices, words.get<std::string>(), &std::pair<Value, std::string_view>::second);
    if (found == std::end(choices)) {
        throw std::runtime_error(setting + ": unknown value " + words.dump());
    }
    return found->first;
}

static int ShopPrice(std::string_view setting, const nlohmann::json& value) {
    if (!value.is_number_integer() || value.get<std::int64_t>() < 0 || value.get<std::int64_t>() > MostShopPrice ||
        value.get<std::int64_t>() % ShopPriceStep != 0) {
        throw std::runtime_error(std::string(setting) + ": " + value.dump() +
                                 " is not a price of 0 to 995 rupees in steps of 5");
    }
    return value.get<int>();
}

static PricesBetween ShopPriceRange(const nlohmann::json& value) {
    const std::string setting(ShopPriceRangeSetting);
    if (!value.is_array() || value.size() != 2) {
        throw std::runtime_error(setting + ": " + value.dump() + " is not two prices");
    }
    const PricesBetween range{ ShopPrice(setting, value[0]), ShopPrice(setting, value[1]) };
    if (range.lowest > range.highest) {
        throw std::runtime_error(setting + ": the first number is above its second in " + value.dump());
    }
    return range;
}

static int StartNumber(std::string_view setting, const nlohmann::json& value, StartCount count) {
    if (!value.is_number_integer() || value.get<std::int64_t>() < count.least ||
        value.get<std::int64_t>() > count.most) {
        throw std::runtime_error(
            std::format("{}: {} is not a number from {} to {}", setting, value.dump(), count.least, count.most));
    }
    return value.get<int>();
}

static std::set<StartStep> StartWith(const std::string& setting, const nlohmann::json& names) {
    std::set<StartStep> steps;
    for (const nlohmann::json& name : names) {
        const auto step = std::ranges::find(StartSteps, name.get<std::string>(), &StartStep::name);
        if (step == std::end(StartSteps)) {
            throw std::runtime_error(setting + ": unknown item " + name.dump());
        }
        if (const auto other = std::ranges::find(steps, step->item, &StartStep::item); other != steps.end()) {
            throw std::runtime_error(
                std::format("{}: {} and {} are steps of one item", setting, other->name, step->name));
        }
        steps.insert(*step);
    }
    return steps;
}

// The groups "Shuffled" names. Every release from 0.2.0 to 0.5.0 wrote "Shuffled" for 21 places: Characters, House of
// Skulltula, and Minigames without the six bigger bags, which no set of today's groups names. The window lists a seed
// whose log says it by those places.
static constexpr std::string_view ReleasedGiftGroups[] = { "Minigames", "Characters", "House of Skulltula",
                                                           "Story gifts" };

static const GiftGroup& GiftGroupNamed(const std::string& setting, const nlohmann::json& name) {
    const auto group = std::ranges::find(GiftGroups, name.get<std::string>(), &GiftGroup::name);
    if (group == std::end(GiftGroups)) {
        throw std::runtime_error(setting + ": unknown value " + name.dump());
    }
    return *group;
}

static std::set<GiftGroup> Gifts(const std::string& setting, const nlohmann::json& value) {
    if (value == nlohmann::json("Vanilla")) {
        return {};
    }
    if (value == nlohmann::json("Shuffled")) {
        std::set<GiftGroup> groups;
        for (const std::string_view name : ReleasedGiftGroups) {
            groups.insert(GiftGroupNamed(setting, std::string(name)));
        }
        return groups;
    }
    if (!value.is_array()) {
        throw std::runtime_error(setting + ": unknown value " + value.dump());
    }
    std::set<GiftGroup> groups;
    for (const nlohmann::json& name : value) {
        const GiftGroup& group = GiftGroupNamed(setting, name);
        if (const auto other = std::ranges::find(groups, group.row, &GiftGroup::row);
            other != groups.end() && *other != group) {
            throw std::runtime_error(
                std::format("{}: {} and {} are choices of one group", setting, other->name, group.name));
        }
        groups.insert(group);
    }
    return groups;
}

static void RefuseUnless(bool applies, std::string_view setting, std::string_view when) {
    if (!applies) {
        throw std::runtime_error(std::string(setting) + ": applies only " + std::string(when));
    }
}

static constexpr std::pair<bool, std::string_view> ReleasedSkipChoices[] = { { true, "Skipped" }, { false, "Played" } };
static constexpr std::string_view ReleasedNewAreaScenes = "New area scenes";

// The words the settings of released seeds have for the Vanilla bridge and the Vanilla door.
static constexpr std::string_view ReleasedVanillaBridge = "After the Light Arrows";
static constexpr std::string_view ReleasedVanillaDoor = "Closed";

static constexpr std::pair<std::string_view, std::string_view> ReleasedDungeonNames[] = {
    { "Deku Tree", "InsideTheDekuTree" },           { "Dodongo's Cavern", "DodongoCavern" },
    { "Jabu-Jabu's Belly", "InsideJabuJabuBelly" }, { "Gerudo Training Ground", "GerudoTrainingGround" },
    { "Ganon's Castle", "InsideGanonCastle" },
};

static Dungeon DungeonNamed(const std::string& setting, const nlohmann::json& value) {
    const std::string name = value.get<std::string>();
    const auto released =
        std::ranges::find(ReleasedDungeonNames, name, &std::pair<std::string_view, std::string_view>::first);
    const auto dungeon =
        released != std::end(ReleasedDungeonNames)
            ? std::ranges::find(Dungeons, released->second, &Dungeon::folder)
            : std::ranges::find_if(Dungeons, [&](const Dungeon& dungeon) { return Name(dungeon) == name; });
    if (dungeon == std::end(Dungeons)) {
        throw std::runtime_error(setting + ": unknown dungeon " + value.dump());
    }
    return *dungeon;
}

// Released seeds have one row for both kinds of key, which loads into each.
static constexpr std::string_view ReleasedKeysSetting = "Small and boss keys";

// The words the settings of released seeds have for two choices of the keys and of "Maps and compasses".
static constexpr std::pair<DungeonItems, std::string_view> ReleasedDungeonItemsChoices[] = {
    { DungeonItems::OwnDungeon, "Anywhere in their dungeon" },
    { DungeonItems::Vanilla, "In their own chests" },
};

template <size_t Size>
static DungeonItems ParseDungeonItems(const std::pair<DungeonItems, std::string_view> (&choices)[Size],
                                      const std::string& setting, const nlohmann::json& words) {
    const auto released = std::ranges::find(ReleasedDungeonItemsChoices, words.get<std::string>(),
                                            &std::pair<DungeonItems, std::string_view>::second);
    return released != std::end(ReleasedDungeonItemsChoices) ? released->first : Parse(choices, setting, words);
}

// The shop settings as read, by name. Only the prices in effect are kept: none while no slot is shuffled, a price only
// with one price and a range only between two prices. A left-out price takes its default.
static std::optional<ShuffledShops> ParseShops(const std::map<std::string_view, nlohmann::json>& read) {
    const auto goods = read.find(ShopsSetting);
    if (goods == read.end() || goods->second == nlohmann::json(VanillaShops)) {
        for (const std::string_view setting : std::views::keys(read)) {
            RefuseUnless(setting == ShopsSetting, setting, "while \"Shop goods\" shuffles");
        }
        return std::nullopt;
    }
    ShuffledShops shops{ .count = Parse(ShopCountChoices, std::string(ShopsSetting), goods->second) };
    if (shops.count == ShopCount::AmongTheShops) {
        for (const std::string_view setting : std::views::keys(read)) {
            RefuseUnless(setting == ShopsSetting, setting, "while \"Shop goods\" shuffles slots");
        }
        return shops;
    }
    if (const auto prices = read.find(ShopPricesSetting); prices != read.end()) {
        shops.prices = Parse(ShopPricesChoices, std::string(ShopPricesSetting), prices->second);
    }
    if (const auto price = read.find(ShopPriceSetting); price != read.end()) {
        OnePrice* one = std::get_if<OnePrice>(&shops.prices);
        RefuseUnless(one != nullptr, ShopPriceSetting, "with \"Shop prices\" at \"One price\"");
        one->price = ShopPrice(ShopPriceSetting, price->second);
    }
    if (const auto range = read.find(ShopPriceRangeSetting); range != read.end()) {
        PricesBetween* between = std::get_if<PricesBetween>(&shops.prices);
        RefuseUnless(between != nullptr, ShopPriceRangeSetting, "with \"Shop prices\" at \"Between two prices\"");
        *between = ShopPriceRange(range->second);
    }
    return shops;
}

// In a "Closed" forest the Kokiri at the bridge stops young Link walking back in until the Deku Tree is done (seen).
// The Minuet lands in the meadow, from which he walks home through the Lost Woods.
static constexpr std::string_view LandingOutside[] = { "Bolero of Fire", "Serenade of Water", "Requiem of Spirit",
                                                       "Nocturne of Shadow", "Prelude of Light" };

// The items a seed starts only while the gift group beside each shuffles their place. SoH starts the egg and the
// letter only while it shuffles them, as a kept place hands over its own. Biggoron's kept place gives the sword only
// after the eye drops' trade (read and seen), while SoH's logic gives it to an adult who holds the receipt.
static constexpr std::pair<std::string_view, std::string_view> StartedWithTheirPlace[] = {
    { "Weird Egg", "Malon's Egg" }, { "Zelda's Letter", "Zelda's Letter" }, { "Biggoron Receipt", BiggoronQuest }
};

std::optional<std::string> StartRefusal(const SeedSettings& settings, const StartStep& step) {
    if (settings.forest == Forest::Closed && std::ranges::find(LandingOutside, step.name) != std::end(LandingOutside)) {
        return std::format("{} lands outside Kokiri Forest, so it needs \"{}\" at \"{}\" or \"{}\"", step.name,
                           ForestSetting, Words(ForestChoices, Forest::Open), Words(ForestChoices, Forest::ClosedDeku));
    }
    const auto place =
        std::ranges::find(StartedWithTheirPlace, step.name, &std::pair<std::string_view, std::string_view>::first);
    if (place != std::end(StartedWithTheirPlace) &&
        std::ranges::find(settings.gifts, place->second, &GiftGroup::name) == settings.gifts.end()) {
        return std::format("{} needs \"{}\" among the \"{}\"", step.name, place->second, GiftsSetting);
    }
    return std::nullopt;
}

// The dungeons that hold a place "Dungeon rewards" fills: the bosses', the bottom of the well with its Lens of Truth's
// chest and the Gerudo Proving Grounds with the last chest of its maze. The Ice Cavern's Sheik takes a song whether the
// cavern is shuffled or not.
static constexpr auto SongRewardDungeons = [] {
    std::array<Dungeon, std::size(BossDungeons) + 2> dungeons{};
    std::ranges::copy(std::initializer_list<Dungeon>{ { "BottomOfTheWell" }, { "GerudoTrainingGround" } },
                      std::ranges::copy(BossDungeons, dungeons.begin()).out);
    return dungeons;
}();

std::optional<std::string> SongsRefusal(const SeedSettings& settings) {
    const std::string_view choice = Words(SongsChoices, settings.songs);
    // A child who warps out of a "Closed" forest before the Forest stone's quest is complete finds its bridge shut.
    if (settings.songs == Songs::Anywhere && settings.forest == Forest::Closed) {
        return std::format("{} can put a warp song inside the forest, so it needs \"{}\" at \"{}\" or \"{}\"",
                           choice, ForestSetting, Words(ForestChoices, Forest::Open),
                           Words(ForestChoices, Forest::ClosedDeku));
    }
    if (settings.songs != Songs::DungeonRewards) {
        return std::nullopt;
    }
    // Queen Gohma leaves her Heart Container in her room before the blue warp, and only the escape after it lets young
    // Link back over a "Closed" forest's bridge.
    if (settings.forest == Forest::Closed) {
        return std::format("{} can put a warp song where Queen Gohma leaves her Heart Container, so it needs \"{}\" at "
                           "\"{}\" or \"{}\"",
                           choice, ForestSetting, Words(ForestChoices, Forest::Open),
                           Words(ForestChoices, Forest::ClosedDeku));
    }
    if (settings.looseItems == LooseItems::Vanilla) {
        return std::format("{} puts songs where the bosses leave their Heart Containers, so it needs \"{}\" at \"{}\"",
                           choice, LooseItemsSetting, Words(LooseItemsChoices, LooseItems::Shuffled));
    }
    for (const Dungeon& dungeon : SongRewardDungeons) {
        if (!settings.shuffledDungeons.contains(dungeon)) {
            return std::format("{} needs \"{}\" among the \"{}\": one of its songs is found there", choice,
                               Name(dungeon), ShuffledDungeonsSetting);
        }
    }
    return std::nullopt;
}

std::vector<StartStep> StartWithInOrder(const SeedSettings& settings) {
    std::vector<StartStep> steps;
    std::ranges::copy_if(StartSteps, std::back_inserter(steps),
                         [&](const StartStep& step) { return settings.startWith.contains(step); });
    return steps;
}

std::vector<StartStep> StepsTo(const StartStep& step) {
    std::vector<StartStep> steps;
    for (const StartStep& other : StartSteps) {
        if (other.item == step.item) {
            steps.push_back(other);
        }
        if (other == step) {
            break;
        }
    }
    return steps;
}

nlohmann::ordered_json ToJson(const SeedSettings& settings) {
    nlohmann::ordered_json dungeons = nlohmann::ordered_json::array();
    for (const Dungeon& dungeon : Dungeons) {
        if (settings.shuffledDungeons.contains(dungeon)) {
            dungeons.push_back(Name(dungeon));
        }
    }
    nlohmann::ordered_json json = { { ShuffledDungeonsSetting, dungeons },
             { SmallKeysSetting, Words(SmallKeysChoices, settings.smallKeys) },
             { BossKeysSetting, Words(BossKeysChoices, settings.bossKeys) },
             { GanonsBossKeySetting, Words(GanonsBossKeyChoices, settings.ganonsBossKey) },
             { MapsAndCompassesSetting, Words(MapsAndCompassesChoices, settings.mapsAndCompasses) },
             { ForestSetting, Words(ForestChoices, settings.forest) },
             { DoorOfTimeSetting, Words(DoorOfTimeChoices, settings.doorOfTime) },
             { GerudoFortressSetting, Words(GerudoFortressChoices, settings.gerudoFortress) },
             { BridgeSetting, Words(BridgeChoices, settings.bridge) },
             { TrialsSetting, Words(TrialsChoices, settings.trials) },
             { AgeSetting, Words(AgeChoices, settings.age) },
             { SkipSetting, nlohmann::ordered_json::array() },
             { StartWithSetting, nlohmann::ordered_json::array() } };
    for (const auto& [skip, name] : SkipChoices) {
        if (settings.skips.contains(skip)) {
            json[std::string(SkipSetting)].push_back(name);
        }
    }
    for (const StartStep& step : StartWithInOrder(settings)) {
        json[std::string(StartWithSetting)].push_back(step.name);
    }
    json[std::string(HeartsSetting)] = settings.hearts;
    json[std::string(TokensSetting)] = settings.tokens;
    json[std::string(ShopsSetting)] = ShopsWords(settings.shops);
    if (ShopPricesApply(settings.shops)) {
        json[std::string(ShopPricesSetting)] = ShopPricesChoice(settings.shops->prices).second;
        if (const auto* one = std::get_if<OnePrice>(&settings.shops->prices)) {
            json[std::string(ShopPriceSetting)] = one->price;
        }
        if (const auto* between = std::get_if<PricesBetween>(&settings.shops->prices)) {
            json[std::string(ShopPriceRangeSetting)] = { between->lowest, between->highest };
        }
    }
    json[std::string(SkulltulasSetting)] = Words(SkulltulasChoices, settings.skulltulas);
    json[std::string(GiftsSetting)] = nlohmann::ordered_json::array();
    for (const GiftGroup& group : GiftGroups) {
        if (settings.gifts.contains(group)) {
            json[std::string(GiftsSetting)].push_back(group.name);
        }
    }
    json[std::string(SongsSetting)] = Words(SongsChoices, settings.songs);
    json[std::string(LooseItemsSetting)] = Words(LooseItemsChoices, settings.looseItems);
    json[std::string(RewardsSetting)] = Words(RewardsChoices, settings.rewards);
    json[std::string(KokiriSwordSetting)] = Words(KokiriSwordChoices, settings.kokiriSword);
    json[std::string(LensSetting)] = Words(LensChoices, settings.lens);
    json[std::string(AllChecksReachableSetting)] = Words(AllChecksReachableChoices, settings.allChecksReachable);
    json[std::string(GossipStonesSetting)] = Words(GossipStonesChoices, settings.gossipStones);
    json[std::string(HintsFromCharactersSetting)] = Words(HintsFromCharactersChoices, settings.hintsFromCharacters);
    return json;
}

SeedSettings ParseSeedSettings(const nlohmann::json& json) {
    static constexpr std::string_view ShopSettings[] = { ShopsSetting, ShopPricesSetting, ShopPriceSetting,
                                                         ShopPriceRangeSetting };
    SeedSettings settings;
    std::map<std::string_view, nlohmann::json> shops;
    for (const auto& [setting, value] : json.items()) {
        if (setting == ShuffledDungeonsSetting) {
            settings.shuffledDungeons.clear();
            for (const nlohmann::json& name : value) {
                settings.shuffledDungeons.insert(DungeonNamed(setting, name));
            }
        } else if (setting == SmallKeysSetting) {
            settings.smallKeys = ParseDungeonItems(SmallKeysChoices, setting, value);
        } else if (setting == BossKeysSetting) {
            settings.bossKeys = ParseDungeonItems(BossKeysChoices, setting, value);
        } else if (setting == ReleasedKeysSetting) {
            settings.smallKeys = settings.bossKeys = ParseDungeonItems(BossKeysChoices, setting, value);
        } else if (setting == GanonsBossKeySetting) {
            settings.ganonsBossKey = Parse(GanonsBossKeyChoices, setting, value);
        } else if (setting == MapsAndCompassesSetting) {
            settings.mapsAndCompasses = ParseDungeonItems(MapsAndCompassesChoices, setting, value);
        } else if (setting == ForestSetting) {
            settings.forest = Parse(ForestChoices, setting, value);
        } else if (setting == DoorOfTimeSetting) {
            settings.doorOfTime = value == nlohmann::json(ReleasedVanillaDoor)
                                      ? DoorOfTime::Vanilla
                                      : Parse(DoorOfTimeChoices, setting, value);
        } else if (setting == GerudoFortressSetting) {
            settings.gerudoFortress = Parse(GerudoFortressChoices, setting, value);
        } else if (setting == BridgeSetting) {
            settings.bridge =
                value == nlohmann::json(ReleasedVanillaBridge) ? Bridge::Vanilla : Parse(BridgeChoices, setting, value);
        } else if (setting == TrialsSetting) {
            settings.trials = Parse(TrialsChoices, setting, value);
        } else if (setting == AgeSetting) {
            settings.age = Parse(AgeChoices, setting, value);
        } else if (setting == SkipSetting) {
            settings.skips.clear();
            for (const nlohmann::json& name : value) {
                if (name != nlohmann::json(ReleasedNewAreaScenes)) {
                    settings.skips.insert(Parse(SkipChoices, setting, name));
                }
            }
        } else if (const auto released =
                       std::ranges::find(ReleasedSkipSettings, setting, &std::pair<std::string_view, Skip>::first);
                   released != std::end(ReleasedSkipSettings)) {
            RefuseUnless(!json.contains(std::string(SkipSetting)), setting, "without \"Skip\"");
            if (Parse(ReleasedSkipChoices, setting, value)) {
                settings.skips.insert(released->second);
            } else {
                settings.skips.erase(released->second);
            }
        } else if (setting == StartWithSetting) {
            settings.startWith = StartWith(setting, value);
        } else if (setting == HeartsSetting) {
            settings.hearts = StartNumber(setting, value, StartHearts);
        } else if (setting == TokensSetting) {
            settings.tokens = StartNumber(setting, value, StartTokens);
        } else if (const auto shop = std::ranges::find(ShopSettings, setting); shop != std::end(ShopSettings)) {
            shops.emplace(*shop, value);
        } else if (setting == GiftsSetting) {
            settings.gifts = Gifts(setting, value);
        } else if (setting == RewardsSetting) {
            settings.rewards = Parse(RewardsChoices, setting, value);
        } else if (setting == SkulltulasSetting) {
            settings.skulltulas = Parse(SkulltulasChoices, setting, value);
        } else if (setting == SongsSetting) {
            settings.songs = Parse(SongsChoices, setting, value);
        } else if (setting == LooseItemsSetting) {
            settings.looseItems = Parse(LooseItemsChoices, setting, value);
        } else if (setting == KokiriSwordSetting) {
            settings.kokiriSword = Parse(KokiriSwordChoices, setting, value);
        } else if (setting == LensSetting) {
            settings.lens = Parse(LensChoices, setting, value);
        } else if (setting == AllChecksReachableSetting) {
            settings.allChecksReachable = Parse(AllChecksReachableChoices, setting, value);
        } else if (setting == GossipStonesSetting) {
            settings.gossipStones = Parse(GossipStonesChoices, setting, value);
        } else if (setting == HintsFromCharactersSetting) {
            settings.hintsFromCharacters = Parse(HintsFromCharactersChoices, setting, value);
        } else {
            throw std::runtime_error("unknown setting \"" + setting + "\"");
        }
    }
    settings.shops = ParseShops(shops);
    if (settings.age != Age::Child && !AnAdultCanStart(settings)) {
        throw std::runtime_error(
            std::format("{}: an adult start needs the Door of Time open and Kokiri Forest not Closed", AgeSetting));
    }
    if (settings.age == Age::Adult && !settings.skips.contains(Skip::OpeningMovie)) {
        throw std::runtime_error(std::format("{}: an adult start has no opening, so it skips \"{}\"", SkipSetting,
                                             Words(SkipChoices, Skip::OpeningMovie)));
    }
    if (settings.age == Age::Adult && !settings.skips.contains(Skip::SariasGreeting)) {
        throw std::runtime_error(std::format("{}: an adult start has no greeting from Saria, so it skips \"{}\"",
                                             SkipSetting, Words(SkipChoices, Skip::SariasGreeting)));
    }
    for (const StartStep& step : StartWithInOrder(settings)) {
        if (const auto refusal = StartRefusal(settings, step)) {
            throw std::runtime_error(std::format("{}: {}", StartWithSetting, *refusal));
        }
    }
    if (const auto refusal = SongsRefusal(settings)) {
        throw std::runtime_error(std::format("{}: {}", SongsSetting, *refusal));
    }
    return settings;
}
