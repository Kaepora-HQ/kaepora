#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

inline constexpr std::string_view ShuffledDungeonsSetting = "Shuffled dungeons";
inline constexpr std::string_view SmallKeysSetting = "Small keys";
inline constexpr std::string_view BossKeysSetting = "Boss keys";
inline constexpr std::string_view GanonsBossKeySetting = "Ganon's boss key";
inline constexpr std::string_view MapsAndCompassesSetting = "Maps and compasses";
inline constexpr std::string_view ForestSetting = "Kokiri Forest";
inline constexpr std::string_view DoorOfTimeSetting = "Door of Time";
inline constexpr std::string_view GerudoFortressSetting = "Gerudo Fortress";
inline constexpr std::string_view BridgeSetting = "Rainbow Bridge";
inline constexpr std::string_view TrialsSetting = "Ganon's trials";
inline constexpr std::string_view AgeSetting = "Age";
inline constexpr std::string_view SkipSetting = "Skip";
inline constexpr std::string_view StartWithSetting = "Start with";
inline constexpr std::string_view HeartsSetting = "Hearts";
inline constexpr std::string_view TokensSetting = "Tokens";
inline constexpr std::string_view ShopsSetting = "Shop goods";
inline constexpr std::string_view ShopPricesSetting = "Shop prices";
inline constexpr std::string_view ShopPriceSetting = "Shop price";
inline constexpr std::string_view ShopPriceRangeSetting = "Shop price range";
inline constexpr std::string_view GiftsSetting = "Gifts";
inline constexpr std::string_view RewardsSetting = "Dungeon rewards";
inline constexpr std::string_view SkulltulasSetting = "Gold Skulltulas";
inline constexpr std::string_view SongsSetting = "Songs";
inline constexpr std::string_view LooseItemsSetting = "Loose items";
inline constexpr std::string_view KokiriSwordSetting = "Kokiri Sword";
inline constexpr std::string_view LensSetting = "Lens of Truth";
inline constexpr std::string_view AllChecksReachableSetting = "All checks reachable";
inline constexpr std::string_view GossipStonesSetting = "Gossip stones";
inline constexpr std::string_view HintsFromCharactersSetting = "Hints from characters";

// A dungeon's folder in the game's files is also its label in LocationMsg/Location.msbt.
struct Dungeon {
    std::string_view folder;

    auto operator<=>(const Dungeon&) const = default;
};

inline constexpr Dungeon Dungeons[] = {
    { "InsideTheDekuTree" }, { "DodongoCavern" }, { "InsideJabuJabuBelly" },  { "ForestTemple" },
    { "FireTemple" },        { "WaterTemple" },   { "ShadowTemple" },         { "SpiritTemple" },
    { "BottomOfTheWell" },   { "IceCavern" },     { "GerudoTrainingGround" }, { "InsideGanonCastle" },
};

// The dungeons that end with a boss, in the game's order. Each boss hands over a stone or a medallion and leaves a
// Heart Container.
inline constexpr Dungeon BossDungeons[] = { { "InsideTheDekuTree" }, { "DodongoCavern" }, { "InsideJabuJabuBelly" },
                                            { "ForestTemple" },      { "FireTemple" },    { "WaterTemple" },
                                            { "ShadowTemple" },      { "SpiritTemple" } };

// The game's English name for the dungeon, which its banner shows, as remake/places.tsv records it from
// LocationMsg/Location.msbt.
std::string_view Name(const Dungeon& dungeon);

// How the game's English text names the dungeon inside a sentence, as remake/places.tsv records it.
std::string_view Says(const Dungeon& dungeon);

template <typename Value, size_t Size>
std::string_view Words(const std::pair<Value, std::string_view> (&choices)[Size], Value value) {
    return std::ranges::find(choices, value, &std::pair<Value, std::string_view>::first)->second;
}

// SoH's places for a dungeon's items: Vanilla, Own Dungeon, Any Dungeon, Overworld, Anywhere and Start With. Small keys
// have one more, Kaepora's own: placed as Anywhere places them, and one kind of key that fits every lock.
enum class DungeonItems { Vanilla, OwnDungeon, AnyDungeon, Overworld, Anywhere, AnyKeyFitsAnyLock, GivenAtTheStart };
inline constexpr std::pair<DungeonItems, std::string_view> SmallKeysChoices[] = {
    { DungeonItems::Vanilla, "Vanilla" },
    { DungeonItems::OwnDungeon, "Own dungeon" },
    { DungeonItems::AnyDungeon, "Any dungeon" },
    { DungeonItems::Overworld, "Overworld" },
    { DungeonItems::Anywhere, "Anywhere" },
    { DungeonItems::AnyKeyFitsAnyLock, "Any key fits any lock (experimental)" },
    { DungeonItems::GivenAtTheStart, "Not needed" },
};
inline constexpr std::pair<DungeonItems, std::string_view> BossKeysChoices[] = {
    { DungeonItems::Vanilla, "Vanilla" },
    { DungeonItems::OwnDungeon, "Own dungeon" },
    { DungeonItems::AnyDungeon, "Any dungeon" },
    { DungeonItems::Overworld, "Overworld" },
    { DungeonItems::Anywhere, "Anywhere" },
    { DungeonItems::GivenAtTheStart, "Not needed" },
};
// SoH's "Ganon's Boss Key", apart from the other boss keys, with its places and its Start With.
inline constexpr std::pair<DungeonItems, std::string_view> GanonsBossKeyChoices[] = {
    { DungeonItems::Vanilla, "Vanilla" },
    { DungeonItems::OwnDungeon, "Anywhere in the castle" },
    { DungeonItems::AnyDungeon, "Any dungeon" },
    { DungeonItems::Overworld, "Overworld" },
    { DungeonItems::Anywhere, "Anywhere" },
    { DungeonItems::GivenAtTheStart, "Not needed" },
};
inline constexpr std::pair<DungeonItems, std::string_view> MapsAndCompassesChoices[] = {
    { DungeonItems::Vanilla, "Vanilla" },
    { DungeonItems::OwnDungeon, "Own dungeon" },
    { DungeonItems::AnyDungeon, "Any dungeon" },
    { DungeonItems::Overworld, "Overworld" },
    { DungeonItems::Anywhere, "Anywhere" },
    { DungeonItems::GivenAtTheStart, "Given at the start" },
};

// Whether the choice lets a dungeon's items leave the dungeon, so that each is named for the dungeon it counts for.
inline bool LeaveTheirDungeon(DungeonItems choice) {
    return choice == DungeonItems::AnyDungeon || choice == DungeonItems::Overworld || choice == DungeonItems::Anywhere;
}

enum class Forest { Closed, ClosedDeku, Open };
inline constexpr std::pair<Forest, std::string_view> ForestChoices[] = {
    { Forest::Closed, "Closed" },
    { Forest::ClosedDeku, "Closed Deku" },
    { Forest::Open, "Open" },
};

enum class DoorOfTime { Vanilla, Stones, SongOnly, Open };
inline constexpr std::pair<DoorOfTime, std::string_view> DoorOfTimeChoices[] = {
    { DoorOfTime::Vanilla, "Vanilla" },
    { DoorOfTime::Stones, "Stones" },
    { DoorOfTime::SongOnly, "Song only" },
    { DoorOfTime::Open, "Open" },
};

// SoH's "Gerudo Fortress".
enum class GerudoFortress { Vanilla, Fast, Free };
inline constexpr std::pair<GerudoFortress, std::string_view> GerudoFortressChoices[] = {
    { GerudoFortress::Vanilla, "Vanilla" },
    { GerudoFortress::Fast, "Fast" },
    { GerudoFortress::Free, "Free" },
};

enum class Bridge { Vanilla, AllDungeons, Medallions, StonesAndMedallions, AlwaysOpen };
inline constexpr std::pair<Bridge, std::string_view> BridgeChoices[] = {
    { Bridge::Vanilla, "Vanilla" },
    { Bridge::AllDungeons, "All dungeons" },
    { Bridge::Medallions, "Medallions" },
    { Bridge::StonesAndMedallions, "Stones and medallions" },
    { Bridge::AlwaysOpen, "Always open" },
};

enum class Trials { AllSix, None };
inline constexpr std::pair<Trials, std::string_view> TrialsChoices[] = {
    { Trials::AllSix, "All six" },
    { Trials::None, "None" },
};

// SoH's starting age. A random age is drawn with the seed, a child or an adult alike.
enum class Age { Child, Adult, Random };
inline constexpr std::pair<Age, std::string_view> AgeChoices[] = {
    { Age::Child, "Child" },
    { Age::Adult, "Adult" },
    { Age::Random, "Random" },
};

enum class Skip { OpeningMovie, SkippableScenes, TutorialMessages, SariasGreeting };
inline constexpr std::pair<Skip, std::string_view> SkipChoices[] = {
    { Skip::OpeningMovie, "Opening movie" },
    { Skip::SkippableScenes, "Player skippable scenes" },
    { Skip::TutorialMessages, "Tutorial messages" },
    { Skip::SariasGreeting, "Saria's greeting" },
};

// The settings of released seeds name each of the first two skips under a setting of its own, "Skipped" or "Played".
inline constexpr std::pair<std::string_view, Skip> ReleasedSkipSettings[] = {
    { "Opening", Skip::OpeningMovie },
    { "Cutscenes", Skip::SkippableScenes },
};

// A step of an item a seed can start with. An item comes in one step or in several, and a step includes the ones
// before it. Each step is a find, or as many finds of one actor: the actor whose records a new game holds after it,
// and the item that a place of the game names for that step, whose copy a seed that starts with the step leaves out of
// the pool. The names are the game's English ones.
struct StartStep {
    std::string_view item;
    std::string_view choice; // the words of a step among several; empty for an item of one step
    std::string_view name;   // in the settings, the spoiler log and the seed's details
    std::string_view actor;
    std::string_view copy;  // empty where no copy leaves the pool
    std::string_view about; // what the settings window says of the step, if anything
    size_t finds = 1;

    auto operator<=>(const StartStep&) const = default;
};

// SoH's started beans are a pack of ten, which the bean seller sells one at a time.
inline constexpr size_t MagicBeansPack = 10;

inline constexpr StartStep StartItems[] = {
    { "Kokiri Sword", "", "Kokiri Sword", "Weapon_Sword_Kokiri", "Item_Sword_Kokiri" },
    { "Biggoron Sword", "", "Biggoron Sword", "Weapon_Sword_Biggoron", "Item_Sword_Biggoron" },
    // SoH's pool keeps its Deku Shields whatever the start.
    { "Deku Shield", "", "Deku Shield", "Weapon_Shield_Deku", "" },
    { "Hylian Shield", "", "Hylian Shield", "Weapon_Shield_Hylian", "TBox_Shield_Hylian" },
    { "Mirror Shield", "", "Mirror Shield", "Weapon_Shield_Mirror", "Item_Shield_Mirror" },
    { "Iron Boots", "", "Iron Boots", "Armor_Adult_HeavyBoot", "Item_HeavyBoot" },
    { "Hover Boots", "", "Hover Boots", "Armor_Adult_HoverBoot", "Item_HoverBoot" },
    { "Goron Tunic", "", "Goron Tunic", "Armor_Adult_Goron", "Obj_Armor_Goron" },
    { "Zora Tunic", "", "Zora Tunic", "Armor_Adult_Zora", "Obj_Armor_Zora" },
    { "Megaton Hammer", "", "Megaton Hammer", "Item_Hammer", "Item_Hammer" },
    { "Boomerang", "", "Boomerang", "Item_Boomerang", "Item_Boomerang" },
    { "Din's Fire", "", "Din's Fire", "Item_DinFire", "Item_DinFire" },
    { "Farore's Wind", "", "Farore's Wind", "Item_FaroreWind", "Item_FaroreWind" },
    { "Nayru's Love", "", "Nayru's Love", "Item_NayruLove", "Item_NayruLove" },
    { "Fire Arrow", "", "Fire Arrow", "Item_Arrow_Fire", "Item_Arrow_Fire" },
    { "Ice Arrow", "", "Ice Arrow", "Item_Arrow_Ice", "Item_Arrow_Ice" },
    { "Light Arrow", "", "Light Arrow", "Item_Arrow_Light", "Item_Arrow_Light" },
    { "Lenses of Truth", "", "Lenses of Truth", "Armor_GlassTruth", "Item_GlassTruth" },
    { "Magic Beans", "", "Magic Beans", "Item_MagicBean", "", "Ten beans, and the bean seller has sold them all.",
      MagicBeansPack },
    { "Echo Gem", "", "Echo Gem", "Item_AgonyStone", "Item_AgonyStone" },
    { "Gerudo Pass", "", "Gerudo Pass", "Item_Token_Gerudo", "Item_Token_Gerudo" },
    { "Ruto's Letter", "", "Ruto's Letter", "Item_Bottle_Letter", "Item_Bottle_Letter",
      "In a bottle of its own, for King Zora." },
    // A started bottle leaves a bottle of the pool out, as SoH's does. The remake holds five bottles: the letter, three
    // empty and one Big Poe.
    { "Big Poe", "", "Big Poe", "Item_Bottle_BigPoe", "Item_Bottle",
      "In a bottle of its own. The poe collector in the Market buys it from adult Link." },
    { "Weird Egg", "", "Weird Egg", "Item_WeirdEgg", "Item_WeirdEgg",
      "Needs Malon's Egg among the Gifts: otherwise Malon hands you an egg of her own." },
    { "Zelda's Letter", "", "Zelda's Letter", "Item_ZeldaLetter", "Item_ZeldaLetter",
      "Kakariko's gate stands open from the start, as if you had shown the letter. Needs Zelda's Letter among the "
      "Gifts: otherwise Zelda hands you a letter of her own." },
    { "Biggoron Receipt", "", "Biggoron Receipt", "Item_ClaimCheck", "Item_ClaimCheck",
      "Biggoron is ready for it three days into the game. Needs Biggoron Quest among the Gifts: otherwise he gives "
      "for it only after the trade that ends with it." },
    { "Fairy Slingshot", "30 seeds", "Fairy Slingshot (30 seeds)", "Weapon_Range_SlingShot", "Item_Range_SlingShot" },
    { "Fairy Slingshot", "40 seeds", "Fairy Slingshot (40 seeds)", "Item_BulletBag_Medium", "Item_BulletBag_Medium" },
    { "Fairy Slingshot", "50 seeds", "Fairy Slingshot (50 seeds)", "Item_BulletBag_Large", "Item_BulletBag_Large" },
    { "Fairy Bow", "30 arrows", "Fairy Bow (30 arrows)", "Weapon_Range_Bow", "Item_Range_Bow" },
    { "Fairy Bow", "40 arrows", "Fairy Bow (40 arrows)", "Item_Quiver_Medium", "Item_Quiver_Medium" },
    { "Fairy Bow", "50 arrows", "Fairy Bow (50 arrows)", "Item_Quiver_Large", "Item_Quiver_Large" },
    { "Bomb Bag", "20 bombs", "Bomb Bag (20 bombs)", "Item_BombBag_Small", "Item_BombBag_Small" },
    { "Bomb Bag", "30 bombs", "Bomb Bag (30 bombs)", "Item_BombBag_Medium", "Item_BombBag_Medium" },
    { "Bomb Bag", "40 bombs", "Bomb Bag (40 bombs)", "Item_BombBag_Large", "Item_BombBag_Large" },
    { "Hookshot", "Hookshot", "Hookshot", "Item_Hookshot", "Item_Hookshot" },
    { "Hookshot", "Longshot", "Longshot", "Item_Longshot", "Item_Longshot" },
    { "Strength", "Goron Bracelet", "Goron Bracelet", "Armor_Child_Gauntlet_Goron", "Item_Gauntlet_Goron" },
    { "Strength", "Silver Gauntlets", "Silver Gauntlets", "Armor_Adult_Gauntlet_Silver", "Item_Gauntlet_Silver" },
    { "Strength", "Golden Gauntlets", "Golden Gauntlets", "Armor_Adult_Gauntlet_Gold", "Item_Gauntlet_Gold" },
    { "Scale", "Silver Scale", "Silver Scale", "Item_Scale_Silver", "Item_Scale_Silver" },
    { "Scale", "Golden Scale", "Golden Scale", "Item_Scale_Gold", "Item_Scale_Gold" },
    { "Wallet", "Adult's Wallet", "Adult's Wallet", "Item_Wallet_Medium", "Item_Wallet_Medium" },
    { "Wallet", "Giant's Wallet", "Giant's Wallet", "Item_Wallet_Large", "Item_Wallet_Large" },
    { "Magic", "Gift of Improved Spin", "Gift of Improved Spin", "Item_FairyBless_MP", "Item_FairyBless_MP",
      "a magic meter, and a charged spin attack shoots a wave of magic." },
    { "Magic", "Gift of Doubled Magic", "Gift of Doubled Magic", "Item_FairyBless_MPDouble", "Item_FairyBless_MPDouble",
      "the gift before it, and the meter holds twice as much." },
    // The first stick and the first nut are ammunition, which a place may give again.
    { "Deku Sticks", "10 sticks", "Deku Sticks (10)", "Item_DekuStick", "" },
    { "Deku Sticks", "20 sticks", "Deku Sticks (20)", "Item_StickBag_Medium", "Item_StickBag_Medium" },
    { "Deku Sticks", "30 sticks", "Deku Sticks (30)", "Item_StickBag_Large", "Item_StickBag_Large" },
    { "Deku Nuts", "20 nuts", "Deku Nuts (20)", "Item_DekuNut", "" },
    { "Deku Nuts", "30 nuts", "Deku Nuts (30)", "Item_NutBag_Medium", "Item_NutBag_Medium" },
    { "Deku Nuts", "40 nuts", "Deku Nuts (40)", "Item_NutBag_Large", "Item_NutBag_Large" },
    { "Ocarina", "Fairy Ocarina", "Fairy Ocarina", "Item_Ocarina_Fairy", "Item_Ocarina_Fairy" },
    // The pool's three bottles are Anju's, the poe collector's and Talon's, which comes with milk.
    { "Empty Bottles", "1 bottle", "Empty Bottles (1)", "Item_Bottle", "Item_Bottle" },
    { "Empty Bottles", "2 bottles", "Empty Bottles (2)", "Item_Bottle", "Item_Bottle" },
    { "Empty Bottles", "3 bottles", "Empty Bottles (3)", "Item_Bottle", "Item_Bottle_Milk" },
};

// The songs, in the game's order. Each is one step, and its place names the song itself.
inline constexpr StartStep StartSongs[] = {
    { "Zelda's Lullaby", "", "Zelda's Lullaby", "Item_Melody_ZeldaLullaby", "Item_Melody_ZeldaLullaby" },
    { "Epona's Song", "", "Epona's Song", "Item_Melody_EponaSong", "Item_Melody_EponaSong" },
    { "Saria's Song", "", "Saria's Song", "Item_Melody_SariaSong", "Item_Melody_SariaSong" },
    { "Sun's Song", "", "Sun's Song", "Item_Melody_SunSong", "Item_Melody_SunSong" },
    { "Song of Time", "", "Song of Time", "Item_Melody_TimeSong", "Item_Melody_TimeSong" },
    { "Song of Storms", "", "Song of Storms", "Item_Melody_StormSong", "Item_Melody_StormSong" },
    { "Minuet of the Forest", "", "Minuet of the Forest", "Item_Melody_ForestMinuet", "Item_Melody_ForestMinuet" },
    { "Bolero of Fire", "", "Bolero of Fire", "Item_Melody_FireBolero", "Item_Melody_FireBolero",
      "Young Link cannot walk out of the middle of the crater, and adult Link only with the Hookshot, the Hover Boots "
      "or a grown bean. Play it only once you know another warp song. Needs Kokiri Forest at Open or Closed Deku: "
      "young Link cannot walk back into a Closed forest." },
    { "Serenade of Water", "", "Serenade of Water", "Item_Melody_WaterSerenade", "Item_Melody_WaterSerenade",
      "Needs Kokiri Forest at Open or Closed Deku: young Link cannot walk back into a Closed forest." },
    { "Requiem of Spirit", "", "Requiem of Spirit", "Item_Melody_SpiritRequiem", "Item_Melody_SpiritRequiem",
      "Young Link cannot walk out of the Colossus, and adult Link only once the desert's gate is open. Play it only "
      "once you know another warp song. Needs Kokiri Forest at Open or Closed Deku: young Link cannot walk back into "
      "a Closed forest." },
    { "Nocturne of Shadow", "", "Nocturne of Shadow", "Item_Melody_ShadowNocturne", "Item_Melody_ShadowNocturne",
      "Needs Kokiri Forest at Open or Closed Deku: young Link cannot walk back into a Closed forest." },
    { "Prelude of Light", "", "Prelude of Light", "Item_Melody_LightPrelude", "Item_Melody_LightPrelude",
      "Needs Kokiri Forest at Open or Closed Deku: young Link cannot walk back into a Closed forest." },
};

// Every step, the items' and then the songs'.
inline constexpr auto StartSteps = [] {
    std::array<StartStep, std::size(StartItems) + std::size(StartSongs)> steps{};
    std::ranges::copy(StartSongs, std::ranges::copy(StartItems, steps.begin()).out);
    return steps;
}();

// The numbers a new game can start with, as SoH's: its hearts, three in the game, and its Gold Skulltula tokens.
struct StartCount {
    int least;
    int most;
};
inline constexpr StartCount StartHearts{ 1, 20 };
inline constexpr StartCount StartTokens{ 0, 100 };

// A count's value is the number of goods it shuffles in each shop. As in SoH's shopsanity, the fill puts the game's
// goods SoH keeps on the slots a count leaves, so a count of none moves the shops' goods among the shops.
enum class ShopCount { AmongTheShops, OnePerShop, TwoPerShop, ThreePerShop, FourPerShop, FivePerShop, SixPerShop,
                       SevenPerShop, RandomPerShop };
inline constexpr std::pair<ShopCount, std::string_view> ShopCountChoices[] = {
    { ShopCount::AmongTheShops, "Goods shuffled among the shops" },
    { ShopCount::OnePerShop, "One per shop shuffled" },
    { ShopCount::TwoPerShop, "Two per shop shuffled" },
    { ShopCount::ThreePerShop, "Three per shop shuffled" },
    { ShopCount::FourPerShop, "Four per shop shuffled" },
    { ShopCount::FivePerShop, "Five per shop shuffled" },
    { ShopCount::SixPerShop, "Six per shop shuffled" },
    { ShopCount::SevenPerShop, "Seven per shop shuffled" },
    { ShopCount::RandomPerShop, "A random number per shop" },
};
// "Shop goods" at this leaves every shop's goods where the game has them.
inline constexpr std::string_view VanillaShops = "Vanilla";

// SoH sets one price, and each end of a range, from 0 to 995 rupees in steps of 5.
inline constexpr int MostShopPrice = 995;
inline constexpr int ShopPriceStep = 5;

// Each slot's own price in the remake.
struct VanillaPrices {
    bool operator==(const VanillaPrices&) const = default;
};
struct CheapPrices {
    bool operator==(const CheapPrices&) const = default;
};
struct BalancedPrices {
    bool operator==(const BalancedPrices&) const = default;
};
struct OnePrice {
    int price = 100;

    bool operator==(const OnePrice&) const = default;
};
struct PricesBetween {
    int lowest = 20;
    int highest = 200;

    bool operator==(const PricesBetween&) const = default;
};
using ShopPrices = std::variant<VanillaPrices, CheapPrices, BalancedPrices, OnePrice, PricesBetween>;
// Each kind of price with its default numbers.
inline constexpr std::pair<ShopPrices, std::string_view> ShopPricesChoices[] = {
    { VanillaPrices{}, "Vanilla" },
    { CheapPrices{}, "Cheap" },
    { BalancedPrices{}, "Balanced" },
    { OnePrice{}, "One price" },
    { PricesBetween{}, "Between two prices" },
};
inline constexpr ShopPrices DefaultShopPrices = CheapPrices{};

// The choice of the prices' kind.
inline const std::pair<ShopPrices, std::string_view>& ShopPricesChoice(const ShopPrices& prices) {
    return *std::ranges::find(ShopPricesChoices, prices.index(),
                              [](const auto& choice) { return choice.first.index(); });
}

struct ShuffledShops {
    ShopCount count;
    ShopPrices prices = DefaultShopPrices; // the shuffled slots' prices, so none while the count shuffles no slot

    bool operator==(const ShuffledShops&) const = default;
};

// Whether any slot takes a price of "Shop prices": the game's goods sell at their own.
inline bool ShopPricesApply(const std::optional<ShuffledShops>& shops) {
    return shops && shops->count != ShopCount::AmongTheShops;
}

inline std::string_view ShopsWords(const std::optional<ShuffledShops>& shops) {
    return shops ? Words(ShopCountChoices, shops->count) : VanillaShops;
}

// A group of gift places a seed can shuffle: a row of the "Gifts" list, whole or by one of its choices. Each place of
// remake/gifts.tsv names its group.
struct GiftGroup {
    std::string_view row;
    std::string_view choice; // the words of a choice among several; empty for a row of one
    std::string_view name;   // in the settings and the spoiler log
    std::string_view about;  // what the group shuffles, as the settings window explains it

    auto operator<=>(const GiftGroup&) const = default;
};

// Adult Anju's place and Biggoron's, shuffled as SoH shuffles them with its adult trade off: the Claim Check and
// Biggoron's sword join the pool, and no Pocket Egg does, so the trade chain does not start.
inline constexpr std::string_view BiggoronQuest = "Biggoron Quest";

// The eight cows of remake/cows.tsv, which hand over an item the first time Epona's Song is played to them.
inline constexpr std::string_view CowsGroup = "Cows";

inline constexpr std::string_view StoryGiftsGroup = "Story gifts";
inline constexpr std::string_view GerudoPassGroup = "Gerudo Pass";

inline constexpr GiftGroup GiftGroups[] = {
    { "Minigames", "", "Minigames",
      "the fishing pond, the diving game, horseback archery, Bombchu Bowling, the frogs, the ocarina game in the Lost "
      "Woods, both shooting galleries, the Lost Woods target, the rolling Goron, Talon's and Anju's cuccos, and "
      "Dampé's digging tour." },
    { "Characters", "", "Characters",
      "the Skull Kid, the man on the roof, the lost dog's owner, the Big Poe buyer, and the lake laboratory's dive." },
    { "House of Skulltula", "", "House of Skulltula", "the five rewards for Gold Skulltula tokens." },
    { "100 Gold Skulltulas", "", "100 Gold Skulltulas",
      "the House of Skulltula's last reward, for all 100 tokens. A seed may then need every token." },
    { "Great Fairies", "", "Great Fairies", "the gifts of the six Great Fairies." },
    { StoryGiftsGroup, "", StoryGiftsGroup,
      "Darunia's dance, his son's thanks, King Zora's thanks, and Zelda's scene in the Temple of Time." },
    { GerudoPassGroup, "", GerudoPassGroup,
      "what you are handed in the scene after the carpenters' rescue. The Gerudo Pass joins the shuffle, and the "
      "Gerudo catch you until you hold it, even after the rescue." },
    { "Malon's Egg", "", "Malon's Egg", "what Malon hands you at the castle. Her egg joins the shuffle." },
    { "Zelda's Letter", "", "Zelda's Letter",
      "what Zelda hands you in the castle courtyard. Her letter joins the shuffle." },
    { "Ocarinas", "", "Ocarinas",
      "Saria's gift on the bridge and what Zelda leaves you in the castle's moat. Both ocarinas join the shuffle." },
    { CowsGroup, "", CowsGroup, "what each cow gives the first time you play Epona's Song to it." },
    { BiggoronQuest, "", BiggoronQuest,
      "what adult Anju and Biggoron hand you. The trade that starts with the Pocket Egg never begins." },
    { "Deku Scrubs", "One Time Rewards", "Deku Scrubs (One Time Rewards)",
      "the Deku theater's two prizes, and the four Deku Scrubs that sell a bigger bag or a Piece of Heart." },
};

// The groups whose places SoH's default seed keeps: its "Shuffle Weird Egg" starts at Vanilla, and its "Shuffle Gerudo
// Membership Card", "Shuffle Zelda's Letter", "Shuffle Ocarinas", "Shuffle Cows" and "Shuffle 100 GS Reward" start off.
inline constexpr std::string_view GiftGroupsKeptByDefault[] = { GerudoPassGroup, "Malon's Egg", "Zelda's Letter",
                                                                "Ocarinas", CowsGroup, "100 Gold Skulltulas" };

// The groups a seed shuffles unless its settings say otherwise: every group but those SoH's default seed keeps. SoH
// leaves its three one-time scrubs out of the game, which Kaepora cannot do, and their group holds the Deku Theater's
// two prizes, which SoH shuffles, so the group is in.
inline std::set<GiftGroup> DefaultGifts() {
    std::set<GiftGroup> groups(std::begin(GiftGroups), std::end(GiftGroups));
    std::erase_if(groups, [](const GiftGroup& group) {
        return std::ranges::find(GiftGroupsKeptByDefault, group.name) != std::end(GiftGroupsKeptByDefault);
    });
    return groups;
}

// "Shuffled among themselves" is SoH's "End of Dungeons": the rewards go only to the places that hand one over.
enum class Rewards { Vanilla, ShuffledAmongThemselves, Shuffled };
inline constexpr std::pair<Rewards, std::string_view> RewardsChoices[] = {
    { Rewards::Vanilla, "Vanilla" },
    { Rewards::ShuffledAmongThemselves, "Shuffled among themselves" },
    { Rewards::Shuffled, "Shuffled" },
};

enum class Skulltulas { Vanilla, InDungeons, InTheOverworld, All };
inline constexpr std::pair<Skulltulas, std::string_view> SkulltulasChoices[] = {
    { Skulltulas::Vanilla, "Vanilla" },
    { Skulltulas::InDungeons, "In dungeons" },
    { Skulltulas::InTheOverworld, "In the overworld" },
    { Skulltulas::All, "All" },
};

// SoH's song shuffle: "Shuffled among themselves" is its "Song Locations", "Dungeon rewards" its "Dungeon Rewards" and
// "Anywhere" its "Anywhere".
enum class Songs { Vanilla, ShuffledAmongThemselves, DungeonRewards, Anywhere };
inline constexpr std::pair<Songs, std::string_view> SongsChoices[] = {
    { Songs::Vanilla, "Vanilla" },
    { Songs::ShuffledAmongThemselves, "Shuffled among themselves" },
    { Songs::DungeonRewards, "Dungeon rewards" },
    { Songs::Anywhere, "Anywhere" },
};

enum class LooseItems { Vanilla, Shuffled };
inline constexpr std::pair<LooseItems, std::string_view> LooseItemsChoices[] = {
    { LooseItems::Vanilla, "Vanilla" },
    { LooseItems::Shuffled, "Shuffled" },
};

// SoH's "Shuffle Kokiri Sword".
enum class KokiriSword { Vanilla, Shuffled };
inline constexpr std::pair<KokiriSword, std::string_view> KokiriSwordChoices[] = {
    { KokiriSword::Vanilla, "Vanilla" },
    { KokiriSword::Shuffled, "Shuffled" },
};

enum class Lens { Needed, NeverNeeded };
inline constexpr std::pair<Lens, std::string_view> LensChoices[] = {
    { Lens::Needed, "Needed" },
    { Lens::NeverNeeded, "Never needed" },
};

// SoH's "All Checks Reachable".
enum class AllChecksReachable { Off, On };
inline constexpr std::pair<AllChecksReachable, std::string_view> AllChecksReachableChoices[] = {
    { AllChecksReachable::Off, "Off" },
    { AllChecksReachable::On, "On" },
};

enum class GossipStones { GiveHints, Vanilla };
inline constexpr std::pair<GossipStones, std::string_view> GossipStonesChoices[] = {
    { GossipStones::GiveHints, "Give hints" },
    { GossipStones::Vanilla, "Vanilla" },
};

enum class HintsFromCharacters { GiveHints, Vanilla };
inline constexpr std::pair<HintsFromCharacters, std::string_view> HintsFromCharactersChoices[] = {
    { HintsFromCharacters::GiveHints, "Give hints" },
    { HintsFromCharacters::Vanilla, "Vanilla" },
};

struct SeedSettings {
    std::set<Dungeon> shuffledDungeons{ std::begin(Dungeons), std::end(Dungeons) };
    DungeonItems smallKeys = DungeonItems::OwnDungeon;
    DungeonItems bossKeys = DungeonItems::OwnDungeon;
    DungeonItems ganonsBossKey = DungeonItems::Vanilla;
    DungeonItems mapsAndCompasses = DungeonItems::OwnDungeon;
    Forest forest = Forest::Closed;
    DoorOfTime doorOfTime = DoorOfTime::Vanilla;
    GerudoFortress gerudoFortress = GerudoFortress::Vanilla;
    Bridge bridge = Bridge::AllDungeons;
    Trials trials = Trials::AllSix;
    Age age = Age::Child;
    std::set<Skip> skips{ std::views::keys(SkipChoices).begin(), std::views::keys(SkipChoices).end() };
    std::set<StartStep> startWith; // at most one step of each item
    int hearts = 3;
    int tokens = 0;
    std::optional<ShuffledShops> shops; // none when "Shop goods" is "Vanilla"
    std::set<GiftGroup> gifts = DefaultGifts(); // at most one choice of each row
    Rewards rewards = Rewards::ShuffledAmongThemselves;
    Skulltulas skulltulas = Skulltulas::Vanilla;
    Songs songs = Songs::ShuffledAmongThemselves;
    LooseItems looseItems = LooseItems::Shuffled;
    KokiriSword kokiriSword = KokiriSword::Vanilla;
    Lens lens = Lens::Needed;
    AllChecksReachable allChecksReachable = AllChecksReachable::Off;
    GossipStones gossipStones = GossipStones::GiveHints;
    HintsFromCharacters hintsFromCharacters = HintsFromCharacters::GiveHints;

    bool operator==(const SeedSettings&) const = default;
};

// Whether "Age" may be "Adult" or "Random". SoH starts a child unless the Door of Time is open and Kokiri Forest not
// closed: a closed door keeps an adult from the Ocarina of Time it asks for, and a closed forest keeps in a child who
// comes back.
inline bool AnAdultCanStart(const SeedSettings& settings) {
    return settings.doorOfTime == DoorOfTime::Open && settings.forest != Forest::Closed;
}

// Where Ganon's boss key lies: as "Ganon's boss key" says, but in its own chest in the tower where "Shuffled dungeons"
// leaves Ganon's Castle out, which keeps the castle's chests. "Not needed" gives it at the start either way.
inline DungeonItems GanonsBossKeyPlace(const SeedSettings& settings) {
    const bool castleShuffled =
        settings.shuffledDungeons.contains(*std::ranges::find(Dungeons, "InsideGanonCastle", &Dungeon::folder));
    return castleShuffled || settings.ganonsBossKey == DungeonItems::GivenAtTheStart ? settings.ganonsBossKey
                                                                                      : DungeonItems::Vanilla;
}

std::optional<std::string> StartRefusal(const SeedSettings& settings, const StartStep& step);

// Why the settings cannot shuffle the songs as they say, if they cannot.
std::optional<std::string> SongsRefusal(const SeedSettings& settings);

inline bool CanStartWith(const SeedSettings& settings, const StartStep& step) {
    return !StartRefusal(settings, step);
}

// The steps the settings start with, in the list's order.
std::vector<StartStep> StartWithInOrder(const SeedSettings& settings);

// The step's item's steps up to it, in order: the finds that bring a new game to the step.
std::vector<StartStep> StepsTo(const StartStep& step);

nlohmann::ordered_json ToJson(const SeedSettings& settings);

// The settings from an object of the spoiler log's form. A setting the object leaves out has its default. Throws on
// an unknown setting or value.
SeedSettings ParseSeedSettings(const nlohmann::json& json);
