#include "tracker.h"

#include "bytes.h"
#include "game_file.h"
#include "pictures.h"

#include <QFileInfo>
#include <QStringList>
#include <QTest>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>

static std::vector<quint32> Read(const Tracker& tracker, std::string_view menu, std::map<std::string, quint32> held) {
    held.try_emplace(Scene.name, Murmur3("KokiriForest_Child"));
    std::vector<quint32> read;
    for (const SavedValue& value : tracker.values()) {
        const auto found = held.find(value.name);
        read.push_back(value.name == MenuState.name ? Murmur3(menu) : found == held.end() ? 0 : found->second);
    }
    return read;
}

static QStringList Shown(const Tracker& tracker, const QStringList& names) {
    const std::vector<CellView> cells = tracker.cells();
    QStringList shown;
    for (const QString& name : names) {
        const auto cell = std::ranges::find(cells, name.toStdString(), &CellView::name);
        if (cell == cells.end()) {
            shown.append(name + ": no such cell");
            continue;
        }
        shown.append(QString("%1: %2 %3").arg(name, cell->picture, cell->lit ? "lit" : "unlit") +
                     (cell->count ? QString(" %1").arg(*cell->count) : "") +
                     (cell->count && cell->total ? QString("/%1").arg(*cell->total) : ""));
    }
    return shown;
}

static bool ShowsNothing(const Tracker& tracker) {
    return std::ranges::none_of(tracker.cells(), [](const CellView& cell) { return cell.lit || cell.count; });
}

// Each boss's cell, the saved value that tells it beaten, and that value once it is: the quest its warp out completes,
// at Complete, and for Ganon, who has no warp, his kill count.
struct Boss {
    QString name;
    std::string value;
    quint32 beaten;
};
static const Boss Bosses[] = {
    { "Gohma", "Step_Get_StoneOfForest", Murmur3("Complete") },
    { "King Dodongo", "Step_Get_StoneOfFire", Murmur3("Complete") },
    { "Barinade", "Step_Get_StoneOfWater", Murmur3("Complete") },
    { "Phantom Ganon", "Step_SageOfForest", Murmur3("Complete") },
    { "Volvagia", "Step_SageOfFire", Murmur3("Complete") },
    { "Morpha", "Step_SageOfWater", Murmur3("Complete") },
    { "Twinrova", "Step_SageOfSpirit", Murmur3("Complete") },
    { "Bongo Bongo", "Step_SageOfShadow", Murmur3("Complete") },
    { "Ganon", "DefeatedEnemyNum.Enemy_DungeonBoss_Ganon", 1 },
};

static QStringList BossesShown(const Tracker& tracker) {
    QStringList names;
    for (const Boss& boss : Bosses) {
        names.append(boss.name);
    }
    return Shown(tracker, names);
}

static QStringList BossesLit(const std::set<QString>& lit) {
    QStringList shown;
    for (const auto& [name, value, beaten] : Bosses) {
        shown.append(QString("%1: MapIconBoss_01 %2").arg(name, lit.contains(name) ? "lit" : "unlit"));
    }
    return shown;
}

struct Reward {
    QString name;
    QString picture;
    std::string value;
};
static const Reward Rewards[] = {
    { "Kokiri Emerald", "DataFileImportantIcon_00", "PouchData.Item_Stone_Forest.StockNum" },
    { "Goron Ruby", "DataFileImportantIcon_01", "PouchData.Item_Stone_Fire.StockNum" },
    { "Zora Sapphire", "DataFileImportantIcon_02", "PouchData.Item_Stone_Water.StockNum" },
    { "Forest Medallion", "DataFileImportantIcon_04", "PouchData.Item_Medal_Forest.StockNum" },
    { "Fire Medallion", "DataFileImportantIcon_05", "PouchData.Item_Medal_Fire.StockNum" },
    { "Water Medallion", "DataFileImportantIcon_06", "PouchData.Item_Medal_Water.StockNum" },
    { "Spirit Medallion", "DataFileImportantIcon_07", "PouchData.Item_Medal_Spirit.StockNum" },
    { "Shadow Medallion", "DataFileImportantIcon_08", "PouchData.Item_Medal_Shadow.StockNum" },
    { "Light Medallion", "DataFileImportantIcon_03", "PouchData.Item_Medal_Light.StockNum" },
};

static QStringList RewardsShown(const Tracker& tracker) {
    QStringList names;
    for (const Reward& reward : Rewards) {
        names.append(reward.name);
    }
    return Shown(tracker, names);
}

static QStringList RewardsLit(const std::set<QString>& lit) {
    QStringList shown;
    for (const auto& [name, picture, value] : Rewards) {
        shown.append(QString("%1: %2 %3").arg(name, picture, lit.contains(name) ? "lit" : "unlit"));
    }
    return shown;
}

static std::map<std::string, quint32> EveryRewardHeld() {
    std::map<std::string, quint32> held;
    for (const Reward& reward : Rewards) {
        held.emplace(reward.value, 1);
    }
    return held;
}

struct DungeonItem {
    QString name;
    std::string value;
};
static const DungeonItem MapsAndCompasses[] = {
    { "Great Deku Tree Map", "DungeonInfo.InsideTheDekuTree.IsGetMap" },
    { "Great Deku Tree Compass", "DungeonInfo.InsideTheDekuTree.IsGetCompass" },
    { "Dodongo's Cavern Map", "DungeonInfo.DodongoCavern.IsGetMap" },
    { "Dodongo's Cavern Compass", "DungeonInfo.DodongoCavern.IsGetCompass" },
    { "Jabu-Jabu's Belly Map", "DungeonInfo.InsideJabuJabuBelly.IsGetMap" },
    { "Jabu-Jabu's Belly Compass", "DungeonInfo.InsideJabuJabuBelly.IsGetCompass" },
    { "Forest Temple Map", "DungeonInfo.ForestTemple.IsGetMap" },
    { "Forest Temple Compass", "DungeonInfo.ForestTemple.IsGetCompass" },
    { "Fire Temple Map", "DungeonInfo.FireTemple.IsGetMap" },
    { "Fire Temple Compass", "DungeonInfo.FireTemple.IsGetCompass" },
    { "Water Temple Map", "DungeonInfo.WaterTemple.IsGetMap" },
    { "Water Temple Compass", "DungeonInfo.WaterTemple.IsGetCompass" },
    { "Spirit Temple Map", "DungeonInfo.SpiritTemple.IsGetMap" },
    { "Spirit Temple Compass", "DungeonInfo.SpiritTemple.IsGetCompass" },
    { "Shadow Temple Map", "DungeonInfo.ShadowTemple.IsGetMap" },
    { "Shadow Temple Compass", "DungeonInfo.ShadowTemple.IsGetCompass" },
    { "Bottom of the Well Map", "DungeonInfo.BottomOfTheWell.IsGetMap" },
    { "Bottom of the Well Compass", "DungeonInfo.BottomOfTheWell.IsGetCompass" },
    { "Ice Cavern Map", "DungeonInfo.IceCavern.IsGetMap" },
    { "Ice Cavern Compass", "DungeonInfo.IceCavern.IsGetCompass" },
};

static QStringList Places(const Tracker& tracker, std::string_view block) {
    QStringList places;
    for (const CellView& cell : tracker.cells()) {
        if (cell.block == block) {
            places.append(QString("%1 %2: %3").arg(cell.row).arg(cell.column).arg(cell.name));
        }
    }
    places.sort();
    return places;
}

static QStringList Labels(const Tracker& tracker, std::string_view block) {
    QStringList labels;
    for (const CellView& cell : tracker.cells()) {
        if (cell.block == block && !cell.label.empty()) {
            labels.append(QString("%1: %2").arg(cell.name, cell.label));
        }
    }
    labels.sort();
    return labels;
}

class TrackerTest : public QObject {
    Q_OBJECT

private slots:
    void aTierShowsItsHighestStageHeld() {
        Tracker tracker;
        tracker.take(Read(tracker, "None",
                          { { "PouchData.Item_Hookshot.StockNum", 1 },
                            { "PouchData.Item_Longshot.StockNum", 1 },
                            { "PouchData.Item_Scale_Gold.StockNum", 1 },
                            { "PlayerStatus.LiftGrade", Murmur3("Middle") },
                            { "PouchContentMaxNum.Rupee", 1000 } }));
        QCOMPARE(Shown(tracker, { "Hookshot", "Scale", "Strength", "Wallet" }),
                 QStringList({ "Hookshot: Item_Longshot lit", "Scale: Item_Scale_Gold lit",
                               "Strength: Armor_Adult_Gauntlet_Silver lit", "Wallet: Item_Wallet_Large lit" }));
    }

    void aChainShowsTheLastItemHeld() {
        Tracker tracker;
        tracker.take(Read(tracker, "None",
                          { { "PouchData.Item_ZeldaLetter.StockNum", 1 },
                            { "PouchData.Armor_Child_Mask_Truth.StockNum", 1 },
                            { "PouchData.Item_ClaimCheck.StockNum", 1 } }));
        QCOMPARE(
            Shown(tracker, { "Child trade item", "Adult trade item" }),
            QStringList({ "Child trade item: Armor_Child_Mask_Truth lit", "Adult trade item: Item_ClaimCheck lit" }));
    }

    void aBottleShowsItsContents() {
        Tracker tracker;
        tracker.take(Read(tracker, "None",
                          { { "PouchData.BottleA.StockNum", 1 },
                            { "PlayerStatus.AssignableItem.BottleInfo.BottleA.BottleItem", Murmur3("Fairy") },
                            { "PouchData.BottleB.StockNum", 1 },
                            { "PlayerStatus.AssignableItem.BottleInfo.BottleB.BottleItem", Murmur3("Empty") },
                            { "PouchData.BottleC.StockNum", 1 },
                            { "PlayerStatus.AssignableItem.BottleInfo.BottleC.BottleItem", Murmur3("Letter") } }));
        QCOMPARE(Shown(tracker, { "Bottle 1", "Bottle 2", "Bottle 3" }),
                 QStringList({ "Bottle 1: Item_Bottle_Fairy lit", "Bottle 2: Item_Bottle lit",
                               "Bottle 3: Item_Bottle_Letter lit" }));
    }

    void theFifthBottleShowsItsContents() {
        Tracker tracker;
        tracker.take(Read(tracker, "None",
                          { { "PouchData.BottleE.StockNum", 1 },
                            { "PlayerStatus.AssignableItem.BottleInfo.BottleE.BottleItem", Murmur3("Empty") } }));
        QCOMPARE(Shown(tracker, { "Bottle 5" }), QStringList{ "Bottle 5: Item_Bottle lit" });
        tracker.take(Read(tracker, "None",
                          { { "PouchData.BottleE.StockNum", 1 },
                            { "PlayerStatus.AssignableItem.BottleInfo.BottleE.BottleItem", Murmur3("Bug") } }));
        QCOMPARE(Shown(tracker, { "Bottle 5" }), QStringList{ "Bottle 5: Item_Bottle_Bug lit" });
    }

    void magicShowsTheMeterThenTheGiftOfDoubledMagic() {
        Tracker tracker;
        tracker.take(Read(tracker, "None", { { "PlayerStatus.MPMax", 240 } }));
        QCOMPARE(Shown(tracker, { "Magic" }), QStringList{ "Magic: Item_FairyBless_MP lit" });
        tracker.take(Read(tracker, "None", { { "PlayerStatus.MPMax", 480 } }));
        QCOMPARE(Shown(tracker, { "Magic" }), QStringList{ "Magic: Item_FairyBless_MPDouble lit" });
    }

    void aCountShowsItsNumber() {
        Tracker tracker;
        tracker.take(Read(tracker, "None",
                          { { "PouchData.Item_Token_Gold.StockNum", 23 },
                            { "PlayerStatus.MaxLife", 28 },
                            { "IsGet.Item_DekuStick", 1 },
                            { "PouchContentMaxNum.DekuStick", 20 },
                            { "PouchData.Obj_Heart_Piece.StockNum", 2 } }));
        QCOMPARE(Shown(tracker, { "Gold Skulltula Tokens", "Hearts", "Deku Sticks", "Pieces of Heart" }),
                 QStringList({ "Gold Skulltula Tokens: Item_Token_Gold lit 23", "Hearts: HeartW_00_ASTC4x4 lit 7",
                               "Deku Sticks: Item_DekuStick lit 20", "Pieces of Heart: CollectHeartPiece_01 lit 2" }));
    }

    void aSmallKeyLightsFromTheFirstFoundAndCountsTheFoundOfItsDungeonsTotal() {
        Tracker tracker;
        tracker.take(Read(
            tracker, "None",
            { { "DungeonInfo.ForestTemple.SmallKeyTotalNum", 1 }, { "DungeonInfo.FireTemple.SmallKeyTotalNum", 8 } }));
        QCOMPARE(Shown(tracker, { "Forest Temple Small Keys", "Fire Temple Small Keys", "Water Temple Small Keys" }),
                 QStringList({ "Forest Temple Small Keys: Item_Dungeon_SmallKey lit 1/5",
                               "Fire Temple Small Keys: Item_Dungeon_SmallKey lit 8/8",
                               "Water Temple Small Keys: Item_Dungeon_SmallKey unlit 0/4" }));
    }

    void eachDungeonShowsItsSmallKeysWithNoSharedCount() {
        QCOMPARE(Places(Tracker(), "dungeons"),
                 QStringList({ "0 0: Forest Temple Small Keys", "0 1: Fire Temple Small Keys",
                               "0 2: Water Temple Small Keys", "0 3: Spirit Temple Small Keys",
                               "0 4: Shadow Temple Small Keys", "0 5: Bottom of the Well Small Keys",
                               "0 6: Gerudo Proving Grounds Small Keys", "0 7: Ganondorf's Castle Small Keys",
                               "1 0: Forest Temple Boss Key", "1 1: Fire Temple Boss Key", "1 2: Water Temple Boss Key",
                               "1 3: Spirit Temple Boss Key", "1 4: Shadow Temple Boss Key",
                               "1 7: Ganondorf's Castle Boss Key" }));
    }

    void withKeysThatFitAnyLockOneCountStandsBesideTheLabeledBossKeys() {
        Tracker tracker;
        tracker.show({ CellGroup::Bosses, CellGroup::SharedKeys });
        QCOMPARE(Places(tracker, "dungeons"),
                 QStringList({ "0 0: Small Keys", "0 1: Forest Temple Boss Key", "0 2: Fire Temple Boss Key",
                               "0 3: Water Temple Boss Key", "0 4: Spirit Temple Boss Key",
                               "0 5: Shadow Temple Boss Key", "0 6: Ganondorf's Castle Boss Key" }));
        QCOMPARE(Labels(tracker, "dungeons"),
                 QStringList({ "Fire Temple Boss Key: Fire", "Forest Temple Boss Key: Forest",
                               "Ganondorf's Castle Boss Key: Ganon", "Shadow Temple Boss Key: Shadow",
                               "Spirit Temple Boss Key: Spirit", "Water Temple Boss Key: Water" }));
        tracker.take(Read(tracker, "None",
                          { { "DungeonInfo.FinalBattleField.SmallKeyTotalNum", 12 },
                            { "DungeonInfo.WaterTemple.IsGetBossKey", 1 } }));
        QCOMPARE(Shown(tracker, { "Small Keys", "Water Temple Boss Key", "Fire Temple Boss Key" }),
                 QStringList({ "Small Keys: Item_Dungeon_SmallKey lit 12/45",
                               "Water Temple Boss Key: Item_Dungeon_BossKey lit",
                               "Fire Temple Boss Key: Item_Dungeon_BossKey unlit" }));
    }

    void aBossLightsAloneOnceBeaten() {
        for (const auto& [name, value, beaten] : Bosses) {
            Tracker tracker;
            tracker.take(Read(tracker, "None", { { value, beaten } }));
            QCOMPARE(BossesShown(tracker), BossesLit({ name }));
        }
    }

    void aBossFallenBeforeItsWarpOutShowsDark() {
        Tracker tracker;
        tracker.take(Read(tracker, "None", { { "Step_Get_StoneOfForest", Murmur3("GoToWarpPoint") } }));
        QCOMPARE(BossesShown(tracker), BossesLit({}));
    }

    void aNewGameShowsEveryBossDark() {
        std::map<std::string, quint32> newGame{ { "PlayerStatus.MaxLife", 12 } };
        for (const auto& [name, value, beaten] : Bosses) {
            newGame.emplace(value, value.starts_with("Step_") ? Murmur3("NotReady") : 0);
        }
        Tracker tracker;
        QVERIFY(tracker.take(Read(tracker, "None", newGame)));
        QCOMPARE(BossesShown(tracker), BossesLit({}));
    }

    void theQuestGroupHoldsItsCellsInPlace() {
        QCOMPARE(Places(Tracker(), "quest"),
                 QStringList({ "0 0: Gold Skulltula Tokens", "0 1: Hearts", "0 2: Pieces of Heart", "0 3: Gohma",
                               "0 4: King Dodongo", "0 5: Barinade", "1 0: Phantom Ganon", "1 1: Volvagia",
                               "1 2: Morpha", "1 3: Twinrova", "1 4: Bongo Bongo", "1 5: Ganon" }));
    }

    void theRewardsTakeTheBossMarksPlaces() {
        Tracker tracker;
        tracker.show({ CellGroup::Counts, CellGroup::Rewards, CellGroup::DungeonKeys });
        QCOMPARE(Places(tracker, "quest"),
                 QStringList({ "0 0: Gold Skulltula Tokens", "0 1: Hearts", "0 2: Pieces of Heart",
                               "0 3: Kokiri Emerald", "0 4: Goron Ruby", "0 5: Zora Sapphire", "1 0: Forest Medallion",
                               "1 1: Fire Medallion", "1 2: Water Medallion", "1 3: Spirit Medallion",
                               "1 4: Shadow Medallion", "1 5: Light Medallion" }));
    }

    void bothGroupsStandUnderARowOfTheCounts() {
        Tracker tracker;
        tracker.show({ CellGroup::CountsRow, CellGroup::RewardsAndBosses, CellGroup::DungeonKeys });
        QCOMPARE(Places(tracker, "quest"),
                 QStringList({ "0 0.5: Gold Skulltula Tokens", "0 2.5: Hearts", "0 4.5: Pieces of Heart",
                              "1 0: Kokiri Emerald", "1 1: Goron Ruby", "1 2: Zora Sapphire", "1 3: Gohma",
                              "1 4: King Dodongo", "1 5: Barinade", "2 0: Forest Medallion", "2 1: Fire Medallion",
                              "2 2: Water Medallion", "2 3: Spirit Medallion", "2 4: Shadow Medallion",
                              "2 5: Light Medallion", "3 0: Phantom Ganon", "3 1: Volvagia", "3 2: Morpha",
                              "3 3: Twinrova", "3 4: Bongo Bongo", "3 5: Ganon" }));
        QCOMPARE(Labels(tracker, "quest"),
                 QStringList({ "Barinade: Jabu", "Bongo Bongo: Shadow", "Fire Medallion: Fire",
                              "Forest Medallion: Forest", "Ganon: Ganon", "Gohma: Deku", "Goron Ruby: Goron",
                              "King Dodongo: Dodongo", "Kokiri Emerald: Kokiri", "Light Medallion: Light",
                              "Morpha: Water", "Phantom Ganon: Forest", "Shadow Medallion: Shadow",
                              "Spirit Medallion: Spirit", "Twinrova: Spirit", "Volvagia: Fire",
                              "Water Medallion: Water", "Zora Sapphire: Zora" }));
        tracker.take(Read(tracker, "None",
                          { { "PouchData.Item_Medal_Fire.StockNum", 1 },
                            { "Step_SageOfShadow", Murmur3("Complete") },
                            { "PlayerStatus.MaxLife", 28 } }));
        QCOMPARE(RewardsShown(tracker), RewardsLit({ "Fire Medallion" }));
        QCOMPARE(BossesShown(tracker), BossesLit({ "Bongo Bongo" }));
        QCOMPARE(Shown(tracker, { "Hearts" }), QStringList{ "Hearts: HeartW_00_ASTC4x4 lit 7" });
    }

    void aRewardLightsAloneOnceHeld() {
        for (const auto& [name, picture, value] : Rewards) {
            Tracker tracker;
            tracker.show({ CellGroup::Rewards, CellGroup::DungeonKeys });
            tracker.take(Read(tracker, "None", { { value, 1 } }));
            QCOMPARE(RewardsShown(tracker), RewardsLit({ name }));
        }
    }

    void withTheBossMarksARewardHeldLightsNothing() {
        Tracker tracker;
        tracker.take(Read(tracker, "None", EveryRewardHeld()));
        QCOMPARE(BossesShown(tracker), BossesLit({}));
        QCOMPARE(Shown(tracker, { "Forest Medallion" }), QStringList{ "Forest Medallion: no such cell" });
    }

    void theQuestGroupChangesEitherWay() {
        std::map<std::string, quint32> held = EveryRewardHeld();
        held.emplace("Step_Get_StoneOfForest", Murmur3("Complete"));
        Tracker tracker;
        tracker.take(Read(tracker, "None", held));
        tracker.show({ CellGroup::Rewards, CellGroup::DungeonKeys });
        QCOMPARE(RewardsShown(tracker),
                 RewardsLit({ "Kokiri Emerald", "Goron Ruby", "Zora Sapphire", "Forest Medallion", "Fire Medallion",
                              "Water Medallion", "Spirit Medallion", "Shadow Medallion", "Light Medallion" }));
        QCOMPARE(Shown(tracker, { "Gohma" }), QStringList{ "Gohma: no such cell" });
        tracker.show({ CellGroup::Bosses, CellGroup::DungeonKeys });
        QCOMPARE(BossesShown(tracker), BossesLit({ "Gohma" }));
        QCOMPARE(Shown(tracker, { "Kokiri Emerald" }), QStringList{ "Kokiri Emerald: no such cell" });
    }

    void theMapsAndCompassesStandInPairsUnderTheirDungeons() {
        QCOMPARE(Places(Tracker(), "maps"), QStringList());
        Tracker tracker;
        tracker.show({ CellGroup::Counts, CellGroup::Bosses, CellGroup::DungeonKeys, CellGroup::MapsAndCompasses });
        QCOMPARE(Places(tracker, "maps"),
                 QStringList({ "0 0: Great Deku Tree Map", "0 1: Great Deku Tree Compass", "0 2: Dodongo's Cavern Map",
                               "0 3: Dodongo's Cavern Compass", "0 4: Jabu-Jabu's Belly Map",
                               "0 5: Jabu-Jabu's Belly Compass", "0 6: Forest Temple Map", "0 7: Forest Temple Compass",
                               "0 8: Fire Temple Map", "0 9: Fire Temple Compass", "1 0: Water Temple Map",
                               "1 1: Water Temple Compass", "1 2: Spirit Temple Map", "1 3: Spirit Temple Compass",
                               "1 4: Shadow Temple Map", "1 5: Shadow Temple Compass", "1 6: Bottom of the Well Map",
                               "1 7: Bottom of the Well Compass", "1 8: Ice Cavern Map", "1 9: Ice Cavern Compass" }));
        QCOMPARE(Labels(tracker, "maps"),
                 QStringList({ "Bottom of the Well Compass: Well", "Bottom of the Well Map: Well",
                               "Dodongo's Cavern Compass: Dodongo", "Dodongo's Cavern Map: Dodongo",
                               "Fire Temple Compass: Fire", "Fire Temple Map: Fire", "Forest Temple Compass: Forest",
                               "Forest Temple Map: Forest", "Great Deku Tree Compass: Deku", "Great Deku Tree Map: Deku",
                               "Ice Cavern Compass: Ice", "Ice Cavern Map: Ice", "Jabu-Jabu's Belly Compass: Jabu",
                               "Jabu-Jabu's Belly Map: Jabu", "Shadow Temple Compass: Shadow",
                               "Shadow Temple Map: Shadow", "Spirit Temple Compass: Spirit", "Spirit Temple Map: Spirit",
                               "Water Temple Compass: Water", "Water Temple Map: Water" }));
    }

    void aMapOrACompassLightsAloneOnceHeld() {
        for (const auto& [name, value] : MapsAndCompasses) {
            Tracker tracker;
            tracker.show({ CellGroup::MapsAndCompasses });
            tracker.take(Read(tracker, "None", { { value, 1 } }));
            QStringList lit;
            for (const CellView& cell : tracker.cells()) {
                if (cell.lit) {
                    lit.append(QString("%1: %2").arg(QString::fromStdString(cell.name), cell.picture));
                }
            }
            QCOMPARE(lit, QStringList{ name + (name.endsWith("Map") ? ": Item_Dungeon_Map" : ": Item_Dungeon_Compass") });
        }
    }

    void aCellWithNothingHeldShowsItsFirstPictureUnlit() {
        Tracker tracker;
        tracker.take(Read(tracker, "None", {}));
        QCOMPARE(
            Shown(tracker, { "Megaton Hammer", "Hookshot", "Bottle 1", "Child trade item", "Forest Temple Boss Key" }),
            QStringList({ "Megaton Hammer: Item_Hammer unlit", "Hookshot: Item_Hookshot unlit",
                          "Bottle 1: Item_Bottle unlit", "Child trade item: Item_WeirdEgg unlit",
                          "Forest Temple Boss Key: Item_Dungeon_BossKey unlit" }));
    }

    void nothingShowsFromTheTitleUntilPlay() {
        const std::map<std::string, quint32> finished = { { "PouchData.Item_Hammer.StockNum", 1 },
                                                          { "PouchData.Item_Token_Gold.StockNum", 100 },
                                                          { "PlayerStatus.MaxLife", 80 } };
        Tracker tracker;
        QVERIFY(!tracker.take(Read(tracker, "Title", finished)));
        QVERIFY(ShowsNothing(tracker));
        QVERIFY(!tracker.take(Read(tracker, "Loading", finished)));
        QVERIFY(ShowsNothing(tracker));
        QVERIFY(tracker.take(Read(tracker, "None", finished)));
        const QStringList shown = { "Megaton Hammer: Item_Hammer lit", "Hearts: HeartW_00_ASTC4x4 lit 20" };
        QCOMPARE(Shown(tracker, { "Megaton Hammer", "Hearts" }), shown);
        QVERIFY(!tracker.take(Read(tracker, "Loading", {})));
        QVERIFY(!tracker.take(Read(tracker, "ItemMenu", {})));
        QCOMPARE(Shown(tracker, { "Megaton Hammer", "Hearts" }), shown);
        QVERIFY(tracker.take(Read(tracker, "Title", finished)));
        QVERIFY(ShowsNothing(tracker));
    }

    void aNewGameShowsWhatLinkHolds() {
        Tracker tracker;
        QVERIFY(tracker.take(
            Read(tracker, "None", { { Scene.name, Murmur3("KokiriForest_Child") }, { "PlayerStatus.MaxLife", 12 } })));
        QCOMPARE(Shown(tracker, { "Hearts" }), QStringList{ "Hearts: HeartW_00_ASTC4x4 lit 3" });
    }

    void nothingShowsWhileTheGameBootsBeforeTheTitle() {
        Tracker tracker;
        QVERIFY(!tracker.take(Read(tracker, "None", { { Scene.name, Murmur3("") }, { "PlayerStatus.MaxLife", 12 } })));
        QVERIFY(ShowsNothing(tracker));
    }

    void theGameHasEveryPictureTheTableNames() {
        GameFile game(QFileInfo(qEnvironmentVariable("KAEPORA_GAME_NUP")).filesystemFilePath());
        const std::vector<std::string> names = Tracker().pictures();
        QVERIFY(std::ranges::find(names, "Item_Longshot") != names.end());
        QCOMPARE(ReadPictures(game, names).size(), names.size());
    }
};

QTEST_GUILESS_MAIN(TrackerTest)

#include "tracker_test.moc"
