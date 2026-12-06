#include "generate.h"

#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/rng.h"
#include "soh/Enhancements/randomizer/3drando/fill.hpp"
#include "soh/Enhancements/randomizer/3drando/playthrough.hpp"
#include "soh/util.h"
#include "hints.h"
#include "overloaded.h"
#include "remake.h"
#include "seed_text.h"
#include "setup.h"
#include "version.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <set>
#include <span>
#include <stdexcept>

// With one kind of small key, the log names every small key, a thief's in the Gerudo Fortress too, as the game does.
constexpr std::string_view OneKindOfSmallKey = "Small Key";

static std::string PlacedName(RandomizerCheck location, const SeedSettings& settings) {
    const RandomizerGet item = Rando::Context::GetInstance()->GetItemLocation(location)->GetPlacedRandomizerGet();
    const ItemType type = Rando::StaticData::RetrieveItem(item).GetItemType();
    if (settings.smallKeys == DungeonItems::AnyKeyFitsAnyLock &&
        (type == ITEMTYPE_SMALLKEY || type == ITEMTYPE_FORTRESS_SMALLKEY)) {
        return std::string(OneKindOfSmallKey);
    }
    const auto own = SpoilerNames().find(item);
    return own != SpoilerNames().end() ? own->second : Rando::StaticData::RetrieveItem(item).GetName().GetEnglish();
}

static std::string SpoilerLog(const std::string& seed, const SeedSettings& settings, bool adultStart,
                              const std::vector<RemakeChest>& chests, const RemakeShops& shops,
                              const std::vector<RemakeGift>& gifts, const std::vector<RemakeSkulltula>& skulltulas,
                              const std::vector<RemakeSongPlace>& songs, const std::vector<StoneHint>& hints,
                              const std::vector<CharacterHintText>& characterHints) {
    nlohmann::ordered_json log = { { "kaepora", KAEPORA_VERSION }, { "seed", seed } };
    // A random age is drawn with the seed.
    if (settings.age == Age::Random) {
        log["age"] = Words(AgeChoices, adultStart ? Age::Adult : Age::Child);
    }
    log["settings"] = ToJson(settings);
    for (const char* list : { "locations", "playthrough", "hints", "hints from characters" }) {
        log[list] = nlohmann::ordered_json::object();
    }
    const auto addPlacement = [&](nlohmann::ordered_json& placements, RandomizerCheck location) {
        placements[Rando::StaticData::GetLocation(location)->GetName()] = PlacedName(location, settings);
    };
    for (const RemakeChest& chest : chests) {
        if (chest.shuffled) {
            addPlacement(log["locations"], chest.location);
        }
    }
    auto ctx = Rando::Context::GetInstance();
    // As SoH's spoiler log does, every slot a count shuffles or leaves, with what it sells and the price it asks.
    const auto sale = [&](const RemakeShopSlot& slot, const std::string& sold) {
        log["locations"][Rando::StaticData::GetLocation(slot.location)->GetName()] = {
            { "item", sold }, { "price", ctx->GetItemLocation(slot.location)->GetPrice() }
        };
    };
    for (const RemakeShopSlot& slot : shops.shuffled) {
        sale(slot, PlacedName(slot.location, settings));
    }
    for (const RemakeShopSlot& slot : shops.kept) {
        sale(slot, KeptGoodsName(ctx->GetItemLocation(slot.location)->GetPlacedRandomizerGet()));
    }
    for (const RemakeGift& gift : gifts) {
        addPlacement(log["locations"], gift.location);
    }
    for (const RemakeSkulltula& skulltula : skulltulas) {
        addPlacement(log["locations"], skulltula.location);
    }
    for (const RemakeSongPlace& place : songs) {
        addPlacement(log["locations"], place.location);
    }
    for (const std::vector<RandomizerCheck>& sphere : ctx->playthroughLocations) {
        nlohmann::ordered_json steps = nlohmann::ordered_json::object();
        for (RandomizerCheck location : sphere) {
            // Any ten tokens buy the same Skulltula House reward, so a token where the game has it tells a player
            // nothing.
            if (ctx->GetItemLocation(location)->GetPlacedRandomizerGet() != RG_GOLD_SKULLTULA_TOKEN ||
                log["locations"].contains(Rando::StaticData::GetLocation(location)->GetName())) {
                addPlacement(steps, location);
            }
        }
        if (!steps.empty()) {
            log["playthrough"][std::format("sphere {:02}", log["playthrough"].size())] = std::move(steps);
        }
    }
    for (const StoneHint& hint : hints) {
        log["hints"][Rando::StaticData::GetLocation(hint.stone.location)->GetName()] = hint.plain;
    }
    for (const CharacterHintText& hint : characterHints) {
        log["hints from characters"][Rando::StaticData::GetLocation(hint.hint)->GetName()].push_back(hint.plain);
    }
    return log.dump(4) + "\n";
}

static nlohmann::ordered_json Taken(const Record& record) {
    using json = nlohmann::ordered_json;
    return std::visit(
        Overloaded{ [](const TakenBool& value) { return json{ { "bool", value.name } }; },
                    [](const TakenInt& value) { return json{ { "int", value.name }, { "at_least", value.atLeast } }; },
                    [](const TakenEnum& value) { return json{ { "enum", value.name }, { "none_of", value.noneOf } }; },
                    [](const TakenKey& value) { return json{ { "key", value.hash } }; } },
        record);
}

// Each area of remake/places.tsv that holds a place of the seed, in the table's order, with the scenes Link stands in
// there and its places in SoH's order of locations, each with the saved values that tell it taken. A place is filed
// under the area a hint names for it.
static std::string ChecksList(std::vector<std::pair<RandomizerCheck, std::vector<Record>>> places) {
    std::ranges::sort(places, {}, &std::pair<RandomizerCheck, std::vector<Record>>::first);
    nlohmann::ordered_json areas = nlohmann::ordered_json::array();
    for (const RemakeArea& area : LoadRemakeAreas()) {
        nlohmann::ordered_json listed = nlohmann::ordered_json::array();
        for (const auto& [location, records] : places) {
            if (Rando::StaticData::GetLocation(location)->GetArea() != area.area) {
                continue;
            }
            nlohmann::ordered_json taken = nlohmann::ordered_json::array();
            std::ranges::transform(records, std::back_inserter(taken), Taken);
            listed.push_back({ { "name", Rando::StaticData::GetLocation(location)->GetName() }, { "taken", taken } });
        }
        if (!listed.empty()) {
            areas.push_back({ { "name", area.name }, { "scenes", area.scenes }, { "places", listed } });
        }
    }
    return nlohmann::ordered_json{ { "areas", areas } }.dump(2) + "\n";
}

static std::optional<DungeonItems> DungeonItemsChoice(const RemakeChest& place, const SeedSettings& settings) {
    switch (Rando::StaticData::RetrieveItem(place.sohItem).GetItemType()) {
        case ITEMTYPE_SMALLKEY:
            return settings.smallKeys;
        case ITEMTYPE_BOSSKEY:
            return place.sohItem == RG_GANONS_CASTLE_BOSS_KEY ? settings.ganonsBossKey : settings.bossKeys;
        case ITEMTYPE_MAP:
        case ITEMTYPE_COMPASS:
            return settings.mapsAndCompasses;
        default:
            return std::nullopt;
    }
}

static bool KeptInPlace(const RemakeChest& chest, const SeedSettings& settings) {
    // The prize always asks for the Lens, so a seed that never asks for the Lens keeps it as the game has it.
    if (chest.location == RC_MARKET_TREASURE_CHEST_GAME_REWARD && settings.lens == Lens::NeverNeeded) {
        return true;
    }
    if (chest.location == RC_KF_KOKIRI_SWORD_CHEST && settings.kokiriSword == KokiriSword::Vanilla) {
        return true;
    }
    const auto dungeon = std::ranges::find(Dungeons, chest.Folder(), &Dungeon::folder);
    if (dungeon != std::end(Dungeons) && !settings.shuffledDungeons.contains(*dungeon)) {
        return true;
    }
    return DungeonItemsChoice(chest, settings) == DungeonItems::Vanilla;
}

// SoH's shopsanity takes a shop's items in the order 7, 5, 8, 6, 3, 1, 4, 2, and a count stops at seven.
static constexpr int ShopsanityOrder[] = { 7, 5, 8, 6, 3, 1, 4 };

// The slots a count shuffles, and the slots it leaves for the game's goods, each in table order: the first items of
// each shop in SoH's order, as many as the count. A random number per shop draws each shop's count, one to seven, as
// the table reaches its item 1.
static RemakeShops SplitShops(const std::vector<RemakeShopSlot>& table, const std::map<RandomizerGet, KeptGoods>& goods,
                              ShopCount count) {
    RemakeShops shops{ .goods = goods };
    int shopCount = 0;
    for (const RemakeShopSlot& slot : table) {
        if (slot.number == 1) {
            shopCount = count == ShopCount::RandomPerShop ? static_cast<int>(Random(1, std::size(ShopsanityOrder) + 1))
                                                          : static_cast<int>(count);
        }
        const auto place = std::ranges::find(ShopsanityOrder, slot.number);
        const bool shuffled = place != std::end(ShopsanityOrder) && place - std::begin(ShopsanityOrder) < shopCount;
        (shuffled ? shops.shuffled : shops.kept).push_back(slot);
    }
    return shops;
}

static bool Shuffled(const RemakeSkulltula& skulltula, const SeedSettings& settings) {
    const auto dungeon = std::ranges::find(Dungeons, skulltula.actor.Folder(), &Dungeon::folder);
    if (dungeon != std::end(Dungeons) && !settings.shuffledDungeons.contains(*dungeon)) {
        return false;
    }
    switch (settings.skulltulas) {
        case Skulltulas::Vanilla:
            return false;
        case Skulltulas::InDungeons:
            return Rando::StaticData::GetLocation(skulltula.location)->IsDungeon();
        case Skulltulas::InTheOverworld:
            return Rando::StaticData::GetLocation(skulltula.location)->IsOverworld();
        case Skulltulas::All:
            return true;
    }
    return false;
}

// The place of the boss of each of BossDungeons, in its order, which hands over a stone or a medallion. Rauru's place
// is in none.
static constexpr RandomizerCheck Bosses[] = { RC_QUEEN_GOHMA, RC_KING_DODONGO, RC_BARINADE,    RC_PHANTOM_GANON,
                                              RC_VOLVAGIA,    RC_MORPHA,       RC_BONGO_BONGO, RC_TWINROVA };
static_assert(std::size(Bosses) == std::size(BossDungeons));

// A dungeon left out of the shuffle keeps what its boss hands over, as it keeps its chests.
static bool KeptInPlace(const RemakeGift& reward, const SeedSettings& settings) {
    const auto boss = std::ranges::find(Bosses, reward.location);
    return boss != std::end(Bosses) && !settings.shuffledDungeons.contains(BossDungeons[boss - std::begin(Bosses)]);
}

template <typename T> static std::vector<T> Joined(std::vector<T> first, const std::vector<T>& second) {
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

template <typename Place> static void GiveFiller(Place& place) {
    place.item = std::string(FillerName);
    place.sohItem = Filler;
}

// SoH's pool holds no key a seed needs none of and no map or compass it gives at the start, and junk in their stead.
static std::vector<RemakeChest> Pooled(std::vector<RemakeChest> places, const SeedSettings& settings) {
    for (RemakeChest& place : places) {
        if (place.shuffled && DungeonItemsChoice(place, settings) == DungeonItems::GivenAtTheStart) {
            GiveFiller(place);
        }
    }
    return places;
}

// A dungeon item that its row lets leave its dungeon is named for the dungeon it counts for, wherever it lands, as SoH
// names every one of them for its dungeon.
static std::vector<RemakeChest> NamedForTheirDungeon(std::vector<RemakeChest> places, const SeedSettings& settings) {
    for (RemakeChest& place : places) {
        if (const auto choice = DungeonItemsChoice(place, settings);
            place.shuffled && choice && LeaveTheirDungeon(*choice)) {
            place.item = NamedForItsDungeon(place.item, place.Folder());
        }
    }
    return places;
}

static std::vector<std::string_view> StartedCopies(const SeedSettings& settings) {
    std::vector<std::string_view> copies;
    for (const StartStep& started : StartWithInOrder(settings)) {
        for (const StartStep& step : StepsTo(started)) {
            if (!step.copy.empty()) {
                copies.push_back(step.copy);
            }
        }
    }
    return copies;
}

// SoH's balanced pool holds the hearts a start lacks of 20: a heart of the treasure game's piece and three more, then
// half the rest as Heart Containers and half as four pieces each.
static std::pair<int, int> SohHeartItems(int hearts) {
    if (hearts >= StartHearts.most) {
        return { 0, 0 };
    }
    const int rest = StartHearts.most - hearts - 1;
    return { rest - rest / 2, 4 + rest / 2 * 4 };
}

// The game's places hold SoH's heart items for its start of three hearts, so a start of more leaves the difference out
// of the pool. Each started token leaves a shuffled skulltula's out, as SoH's pool does.
static std::vector<std::string_view> StartedCounts(const SeedSettings& settings) {
    const auto [containers, pieces] = SohHeartItems(SeedSettings{}.hearts);
    const auto [startContainers, startPieces] = SohHeartItems(settings.hearts);
    std::vector<std::string_view> copies(std::max(0, containers - startContainers), "Obj_Heart_Container");
    copies.insert(copies.end(), std::max(0, pieces - startPieces), "Obj_Heart_Piece");
    copies.insert(copies.end(), settings.tokens, TokenName);
    return copies;
}

static std::vector<RemakeGift> GiftsIn(const std::vector<GroupedGift>& table, const std::set<GiftGroup>& groups) {
    std::vector<RemakeGift> gifts;
    for (const auto& [group, gift] : table) {
        if (groups.contains(group)) {
            gifts.push_back(gift);
        }
    }
    return gifts;
}

std::set<RandomizerCheck> ExcludedLocations(const SeedSettings& settings, const std::vector<RemakeChest>& table,
                                            const std::vector<GroupedGift>& gifts) {
    // A kept place that gives a bottle gives one more, and SoH's logic counts each bottle.
    const auto again = [&](const auto& place, std::string_view copy) {
        return place.item == copy && !Rando::StaticData::RetrieveItem(place.sohItem).IsBottleItem();
    };
    std::set<RandomizerCheck> places;
    for (const std::string_view copy : StartedCopies(settings)) {
        for (const RemakeChest& chest : table) {
            if ((!chest.shuffled || KeptInPlace(chest, settings)) && again(chest, copy)) {
                places.insert(chest.location);
            }
        }
        for (const auto& [group, gift] : gifts) {
            if (!settings.gifts.contains(group) && again(gift, copy)) {
                places.insert(gift.location);
            }
        }
    }
    // "Fast" keeps SoH's 1 Torch carpenter, whose thief still comes.
    if (settings.gerudoFortress != GerudoFortress::Vanilla) {
        places.insert({ RC_TH_DOUBLE_CELL_CARPENTER, RC_TH_DEAD_END_CARPENTER, RC_TH_STEEP_SLOPE_CARPENTER });
    }
    if (settings.gerudoFortress == GerudoFortress::Free) {
        places.insert({ RC_TH_1_TORCH_CARPENTER, RC_TH_FREED_CARPENTERS });
    }
    return places;
}

GeneratedSeed Generate(const std::string& text, const SeedSettings& settings) {
    // SoH's start-up runs once per process. The tables are built in, so a table that fails to load fails every call.
    [[maybe_unused]] static const bool started = (InitializeRandomizer(), true);
    static const std::vector<RemakeChest> table = LoadRemakeChests();
    static const std::vector<RemakeChest> looseItemTable = LoadRemakeLooseItems();
    static const std::vector<RemakeShopSlot> shopTable = LoadRemakeShops();
    static const std::map<RandomizerGet, KeptGoods> keptGoods = LoadKeptGoods();
    static const std::vector<GroupedGift> giftTable = LoadRemakeGifts(table);
    static const std::vector<RemakeGift> everyGift = [] {
        std::vector<RemakeGift> gifts;
        std::ranges::transform(giftTable, std::back_inserter(gifts), &GroupedGift::gift);
        return gifts;
    }();
    static const std::vector<RemakeGift> rewardTable = LoadRemakeRewards(table);
    // The fill puts no stone or medallion in a shop slot.
    [[maybe_unused]] static const bool shopGoodsChecked =
        (CheckShopGoods(Joined(table, looseItemTable), everyGift), true);
    static const std::vector<RemakeSkulltula> skulltulaTable = LoadRemakeSkulltulas();
    static const std::vector<RemakeSongPlace> songTable = LoadRemakeSongs();
    static const RemakeHintTables hintTables = LoadRemakeHintTables(Joined(table, looseItemTable),
                                                                    SplitShops(shopTable, keptGoods,
                                                                               ShopCount::SevenPerShop).shuffled,
                                                                    Joined(everyGift, rewardTable), skulltulaTable,
                                                                    songTable);

    const std::string seed = UpperCase(text);

    std::vector<RemakeChest> chests = table;
    for (RemakeChest& chest : chests) {
        chest.shuffled = chest.shuffled && !KeptInPlace(chest, settings);
    }
    chests = NamedForTheirDungeon(Pooled(std::move(chests), settings), settings);
    // The places that hand over a stone or a medallion give through an event flow's call, which the patcher writes as
    // it writes a gift's.
    std::vector<RemakeGift> gifts = GiftsIn(giftTable, settings.gifts);
    // Free carpenters leave no rescue.
    if (settings.gerudoFortress == GerudoFortress::Free) {
        std::erase_if(gifts, [](const RemakeGift& gift) { return gift.location == RC_TH_FREED_CARPENTERS; });
    }
    if (settings.rewards != Rewards::Vanilla) {
        std::ranges::copy_if(rewardTable, std::back_inserter(gifts),
                             [&](const RemakeGift& reward) { return !KeptInPlace(reward, settings); });
    }
    // SoH's pool with adult trade off holds the Claim Check and no Pocket Egg, and SoH's own list gives adult Anju's
    // place the Claim Check. Ours gives her place the Pocket Egg, as the game's Anju does, for the chain that adult
    // trade on keeps in the logic. The group that shuffles her place turns adult trade off.
    if (const auto anju = std::ranges::find(gifts, RC_KAK_ANJU_AS_ADULT, &RemakeGift::location); anju != gifts.end()) {
        anju->item = "Item_ClaimCheck";
        anju->sohItem = RG_CLAIM_CHECK;
    }
    std::vector<RemakeSongPlace> songs = settings.songs != Songs::Vanilla ? songTable : std::vector<RemakeSongPlace>{};
    std::vector<RemakeSkulltula> skulltulas;
    std::ranges::copy_if(skulltulaTable, std::back_inserter(skulltulas),
                         [&](const RemakeSkulltula& skulltula) { return Shuffled(skulltula, settings); });
    std::vector<RemakeChest> looseItems;
    if (settings.looseItems == LooseItems::Shuffled) {
        std::ranges::copy_if(looseItemTable, std::back_inserter(looseItems),
                             [&](const RemakeChest& looseItem) { return !KeptInPlace(looseItem, settings); });
    }
    // The plan leaves the game's pickup at a spot that holds its own item, so it takes each spot with its own item,
    // and the fill takes it with what it adds to the pool.
    std::vector<RemakeChest> pooledLooseItems = NamedForTheirDungeon(Pooled(looseItems, settings), settings);
    // SoH's pool puts junk in place of a started item.
    std::vector<std::string_view> leftOut = StartedCopies(settings);
    std::ranges::copy(StartedCounts(settings), std::back_inserter(leftOut));
    for (const std::string_view copy : leftOut) {
        const auto names = [&](const auto& place) { return place.item == copy; };
        const auto shuffledNames = [&](const RemakeChest& place) { return place.shuffled && names(place); };
        if (const auto chest = std::ranges::find_if(chests, shuffledNames); chest != chests.end()) {
            GiveFiller(*chest);
        } else if (const auto gift = std::ranges::find_if(gifts, names); gift != gifts.end()) {
            GiveFiller(*gift);
        } else if (const auto song = std::ranges::find_if(songs, names); song != songs.end()) {
            GiveFiller(*song);
        } else if (const auto looseItem = std::ranges::find_if(pooledLooseItems, names);
                   looseItem != pooledLooseItems.end()) {
            GiveFiller(*looseItem);
        } else if (const auto skulltula = std::ranges::find_if(skulltulas, names); skulltula != skulltulas.end()) {
            GiveFiller(*skulltula);
        }
    }
    const std::vector<RemakeChest> locations = Joined(chests, pooledLooseItems);

    SetOptions(settings);
    // The seed alone starts the random numbers. Settings that resolve at random draw first, so placements depend on
    // the seed and on what generation does, not on how the options are listed.
    Random_Init(SohUtils::Hash(seed));
    const RemakeShops shops = settings.shops ? SplitShops(shopTable, keptGoods, settings.shops->count) : RemakeShops{};
    auto ctx = Rando::Context::GetInstance();
    ctx->ClearItemLocations();
    if (Playthrough::Playthrough_Init(ExcludedLocations(settings, table, giftTable), enabledTricks, chests,
                                      pooledLooseItems, shops, gifts, skulltulas, songs) <= 0) {
        throw std::runtime_error("generation failed");
    }
    const std::map<RandomizerCheck, std::string> items =
        PlacedRemakeItems(locations, shops.shuffled, gifts, skulltulas, songs);
    // SoH draws a random age as it finalizes the settings, before the fill.
    std::optional<AdultStart> adultStart;
    if (ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_ADULT)) {
        adultStart =
            AdultStart{ items.contains(RC_GIFT_FROM_RAURU)
                            ? items.at(RC_GIFT_FROM_RAURU)
                            : std::ranges::find(rewardTable, RC_GIFT_FROM_RAURU, &RemakeGift::location)->item };
    }
    const std::vector<CharacterHintText> characterHints = settings.hintsFromCharacters == HintsFromCharacters::GiveHints
                                                              ? CharacterHints(hintTables, settings)
                                                              : std::vector<CharacterHintText>{};
    std::set<RandomizerCheck> named;
    // The gatekeeper refuses in the rescue's prize line while the pass is shuffled, which free carpenters do with no
    // rescue. The line names no item.
    std::map<RandomizerCheck, std::string> lined = items;
    if (CardPooledWithoutAPlace()) {
        lined.emplace(RC_TH_FREED_CARPENTERS, PassName);
    }
    std::vector<MessageText> messages = PrizeLines(hintTables, lined);
    for (const CharacterHintText& hint : characterHints) {
        named.insert(hint.place);
        messages.push_back(hint.message);
    }
    const std::vector<StoneHint> hints = settings.gossipStones == GossipStones::GiveHints
                                             ? PickHints(hintTables, items, named)
                                             : std::vector<StoneHint>{};
    std::vector<std::pair<RandomizerCheck, std::vector<Record>>> places;
    for (const RemakeChest& place : locations) {
        if (place.shuffled) {
            places.emplace_back(place.location, place.records);
        }
    }
    for (const RemakeShopSlot& slot : shops.shuffled) {
        places.emplace_back(slot.location, slot.records);
    }
    for (const RemakeGift& gift : gifts) {
        places.emplace_back(gift.location, gift.records);
    }
    for (const RemakeSkulltula& skulltula : skulltulas) {
        places.emplace_back(skulltula.location, skulltula.records);
    }
    for (const RemakeSongPlace& place : songs) {
        places.emplace_back(place.location, place.records);
    }
    return { SpoilerLog(seed, settings, adultStart.has_value(), locations, shops, gifts, skulltulas, songs, hints,
                        characterHints),
             RemakePlan(seed, chests, looseItems, shops, gifts, skulltulas, songs, settings, items, hints, messages,
                        adultStart),
             ChecksList(std::move(places)) };
}
