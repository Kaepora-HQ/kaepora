#include "checks.h"
#include "checks_window.h"
#include "fake_game.h"

#include "bytes.h"

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <map>
#include <memory>
#include <stdexcept>
#include <string>

using enum ValueType;

constexpr char ChestOpen[] = "IsTreasureBoxOpen.16757992849254467386";
constexpr char SoldByTheChild[] = "Shop_SoldNum.Npc_Kokiri_001_Shop_Child.4";
constexpr char SoldByTheAdult[] = "Shop_SoldNum.Npc_Kokiri_001_Shop_Adult.4";
constexpr char SkulltulaKey[] = "13609975487234437568";
constexpr char PoesSold[] = "GhostShop_CouponNum";
constexpr char AnjusStep[] = "Step_SubEvent_GetSwordBigGoron";

constexpr char ChecksList[] = R"json({
  "areas": [
    {
      "name": "Kokiri Forest",
      "scenes": ["KokiriForest_Child", "KokiriForest_Adult"],
      "places": [
        { "name": "KF Kokiri Sword Chest", "taken": [{ "bool": "IsTreasureBoxOpen.16757992849254467386" }] },
        { "name": "KF Shop Item 5", "taken": [
          { "int": "Shop_SoldNum.Npc_Kokiri_001_Shop_Child.4", "at_least": 1 },
          { "int": "Shop_SoldNum.Npc_Kokiri_001_Shop_Adult.4", "at_least": 1 }] },
        { "name": "KF GS Know It All House", "taken": [{ "key": "13609975487234437568" }] }
      ]
    },
    {
      "name": "Kakariko Village",
      "scenes": ["KakarikoVillage_Child", "KakarikoVillage_Adult"],
      "places": [
        { "name": "Market 10 Big Poes", "taken": [{ "int": "GhostShop_CouponNum", "at_least": 500 }] },
        { "name": "Kak Anju as Adult", "taken": [
          { "enum": "Step_SubEvent_GetSwordBigGoron", "none_of": ["NotReady", "Ready"] }] }
      ]
    }
  ]
})json";
constexpr char SpoilerLog[] = R"json({
  "locations": {
    "KF Kokiri Sword Chest": "Fairy Slingshot",
    "KF Shop Item 5": { "item": "Arrows (10)", "price": 30 },
    "KF GS Know It All House": "Hover Boots",
    "Market 10 Big Poes": "Bomb Bag (20 bombs)",
    "Kak Anju as Adult": "Claim Check"
  }
})json";

// Hyrule Field's scenes hold Lake Hylia and Lon Lon Ranch too.
constexpr char SharedScenes[] = R"json({ "areas": [
    { "name": "Kokiri Forest", "scenes": ["KokiriForest_Child"], "places": [
        { "name": "KF Kokiri Sword Chest", "taken": [{ "bool": "IsTreasureBoxOpen.16757992849254467386" }] }] },
    { "name": "Hyrule Field", "scenes": ["HyruleField_Child", "HyruleField_Adult"], "places": [
        { "name": "HF Ocarina of Time Item", "taken": [{ "bool": "HavePlayedEvent.Dm_MelodyGet_Time" }] }] },
    { "name": "Lake Hylia", "scenes": ["HyruleField_Child", "HyruleField_Adult"], "places": [
        { "name": "LH Lab Dive", "taken": [{ "bool": "Npc_Hylia_045_HasDived" }] }] },
    { "name": "Lon Lon Ranch", "scenes": ["HyruleField_Child", "HyruleField_Adult"], "places": [
        { "name": "LLR Talons Chickens", "taken": [{ "bool": "IsClear_Minigame_FindOutCucco" }] }] }
] })json";
constexpr char SharedScenesLog[] = R"json({ "locations": { "KF Kokiri Sword Chest": "Fairy Slingshot",
    "HF Ocarina of Time Item": "Hover Boots", "LH Lab Dive": "Bombchus (5)", "LLR Talons Chickens": "Empty Bottle" } })json";

// Every value of the list at its new game's default, and Link in Kokiri Forest.
static std::map<std::string, quint32> NewGame() {
    return { { AnjusStep, Murmur3("NotReady") }, { Scene.name, Murmur3("KokiriForest_Child") } };
}

static std::vector<quint32> Read(const Checks& checks, std::string_view menu, std::map<std::string, quint32> held) {
    held.merge(NewGame());
    std::vector<quint32> read;
    for (const SavedValue& value : checks.values()) {
        const auto found = held.find(value.name);
        read.push_back(value.name == MenuState.name ? Murmur3(menu) : found == held.end() ? 0 : found->second);
    }
    return read;
}

static QStringList Taken(const Checks& checks) {
    QStringList taken;
    for (const AreaView& area : checks.areas()) {
        for (const PlaceView& place : area.places) {
            if (place.taken) {
                taken << QString::fromStdString(area.name + ": " + place.name + ": " + place.item);
            }
        }
    }
    return taken;
}

static QStringList Counts(const Checks& checks) {
    QStringList counts;
    for (const AreaView& area : checks.areas()) {
        counts << QString("%1 %2/%3").arg(area.name).arg(area.taken).arg(area.places.size());
    }
    return counts;
}

static QStringList Current(const Checks& checks) {
    QStringList current;
    for (const AreaView& area : checks.areas()) {
        if (area.current) {
            current << QString::fromStdString(area.name);
        }
    }
    return current;
}

static QString Refusal(std::string_view checks, std::string_view log) {
    try {
        Checks{ checks, log };
        return {};
    } catch (const std::exception& refused) { return refused.what(); }
}

// The fake names its values by the list's own names, so the list must outlive the fake.
static std::vector<FakeValue> SeedsGame(const Checks& checks, const std::map<std::string_view, quint32>& held) {
    std::vector<FakeValue> game;
    for (const SavedValue& value : checks.values()) {
        const auto found = held.find(value.name);
        const quint32 start = value.name == AnjusStep ? Murmur3("NotReady") : 0;
        game.push_back({ value.name, value.type, found != held.end() ? found->second : start,
                         value.name == Scene.name ? "KokiriForest_Child" : "" });
    }
    return game;
}

static std::vector<FakeValue> SeedsGame(const std::map<std::string_view, quint32>& held) {
    static const Checks checks(ChecksList, SpoilerLog);
    return SeedsGame(checks, held);
}

static quint16 ClosedPort() {
    QTcpServer closed;
    closed.listen(QHostAddress::LocalHost);
    return closed.serverPort();
}

static QString Status(const QWidget& window) {
    return window.findChild<QLabel*>()->text();
}

static QTreeWidget* List(const QWidget& window) {
    return window.findChild<QTreeWidget*>();
}

static QCheckBox* Box(const QWidget& window, const QString& text) {
    for (QCheckBox* box : window.findChildren<QCheckBox*>()) {
        if (box->text() == text) {
            return box;
        }
    }
    return nullptr;
}

// Each row the list shows, an area's with its count and an open area's places under it with what they held.
static QStringList Rows(const QWidget& window) {
    QStringList rows;
    const QTreeWidget* list = List(window);
    for (int at = 0; at < list->topLevelItemCount(); ++at) {
        const QTreeWidgetItem* area = list->topLevelItem(at);
        if (area->isHidden()) {
            continue;
        }
        rows << area->text(0) + " " + area->text(1);
        for (int place = 0; area->isExpanded() && place < area->childCount(); ++place) {
            if (!area->child(place)->isHidden()) {
                rows << ("  " + area->child(place)->text(0) + " " + area->child(place)->text(1)).trimmed();
            }
        }
    }
    return rows;
}

// Whether the row is drawn in the system's dimmed text color. Any other row keeps the list's own colors.
static bool Dimmed(const QWidget& window, const QString& text) {
    const QTreeWidgetItem* row = List(window)->findItems(text, Qt::MatchExactly | Qt::MatchRecursive).front();
    const QBrush dimmed = List(window)->palette().brush(QPalette::Disabled, QPalette::Text);
    if (row->foreground(0) == dimmed && row->foreground(1) == dimmed) {
        return true;
    }
    if (row->foreground(0) == QBrush() && row->foreground(1) == QBrush()) {
        return false;
    }
    throw std::runtime_error(text.toStdString() + " has a color of its own");
}

class ChecksTest : public QObject {
    Q_OBJECT

private slots:
    void init() {
        QSettings().clear();
    }

    void nothingIsTakenAtTheTitleOrBeforeAGamesFirstScene() {
        Checks checks(ChecksList, SpoilerLog);
        const std::map<std::string, quint32> everything = { { ChestOpen, 1 }, { SkulltulaKey, 1 }, { PoesSold, 500 } };
        QVERIFY(!checks.take(Read(checks, "Title", everything)));
        QVERIFY(!checks.inPlay());
        std::map<std::string, quint32> booting = everything;
        booting[Scene.name] = Murmur3("");
        QVERIFY(!checks.take(Read(checks, "None", booting)));
        QCOMPARE(Taken(checks), QStringList{});
        QCOMPARE(Counts(checks), QStringList({ "Kokiri Forest 0/3", "Kakariko Village 0/2" }));
    }

    void eachRecordMarksItsPlaceTakenWithWhatItHeld() {
        Checks checks(ChecksList, SpoilerLog);
        QVERIFY(checks.take(Read(checks, "None", {})));
        QVERIFY(checks.inPlay());
        QCOMPARE(Taken(checks), QStringList{});
        QVERIFY(checks.take(Read(checks, "None", { { ChestOpen, 1 } })));
        QCOMPARE(Taken(checks), QStringList{ "Kokiri Forest: KF Kokiri Sword Chest: Fairy Slingshot" });
        QCOMPARE(Counts(checks), QStringList({ "Kokiri Forest 1/3", "Kakariko Village 0/2" }));
        QVERIFY(!checks.take(Read(checks, "None", { { ChestOpen, 1 }, { PoesSold, 400 } })));
        QVERIFY(!checks.take(
            Read(checks, "None", { { ChestOpen, 1 }, { PoesSold, 400 }, { AnjusStep, Murmur3("Ready") } })));
        QVERIFY(checks.take(Read(checks, "None",
                                 { { SoldByTheAdult, 1 },
                                   { SkulltulaKey, 1 },
                                   { PoesSold, 500 },
                                   { AnjusStep, Murmur3("StartSubEvent") } })));
        QCOMPARE(Taken(checks), QStringList({ "Kokiri Forest: KF Shop Item 5: Arrows (10) for 30 rupees",
                                              "Kokiri Forest: KF GS Know It All House: Hover Boots",
                                              "Kakariko Village: Market 10 Big Poes: Bomb Bag (20 bombs)",
                                              "Kakariko Village: Kak Anju as Adult: Claim Check" }));
        QCOMPARE(Counts(checks), QStringList({ "Kokiri Forest 2/3", "Kakariko Village 2/2" }));
        QVERIFY(!checks.take(Read(checks, "None",
                                  { { SoldByTheChild, 1 },
                                    { SoldByTheAdult, 1 },
                                    { SkulltulaKey, 1 },
                                    { PoesSold, 500 },
                                    { AnjusStep, Murmur3("StartSubEvent") } })));
    }

    void theTitleClearsTheMarksAndANewGameShowsNone() {
        Checks checks(ChecksList, SpoilerLog);
        const std::map<std::string, quint32> taken = { { ChestOpen, 1 }, { SkulltulaKey, 1 } };
        checks.take(Read(checks, "None", taken));
        QVERIFY(!checks.take(Read(checks, "Loading", {})));
        QCOMPARE(Taken(checks).size(), 2);
        QVERIFY(checks.take(Read(checks, "Title", taken)));
        QCOMPARE(Taken(checks), QStringList{});
        QVERIFY(!checks.take(Read(checks, "Loading", taken)));
        QVERIFY(checks.take(Read(checks, "None", {})));
        QCOMPARE(Taken(checks), QStringList{});
    }

    void linksSceneMakesItsAreaCurrentAndASceneOfNoAreaKeepsIt() {
        Checks checks(ChecksList, SpoilerLog);
        checks.take(Read(checks, "None", {}));
        QCOMPARE(Current(checks), QStringList{ "Kokiri Forest" });
        QVERIFY(checks.take(Read(checks, "None", { { Scene.name, Murmur3("KakarikoVillage_Adult") } })));
        QCOMPARE(Current(checks), QStringList{ "Kakariko Village" });
        QVERIFY(!checks.take(Read(checks, "None", { { Scene.name, Murmur3("SageRoom") } })));
        QCOMPARE(Current(checks), QStringList{ "Kakariko Village" });
        QVERIFY(checks.take(Read(checks, "Title", {})));
        QCOMPARE(Current(checks), QStringList{});
    }

    void aSceneOfSeveralAreasMakesEachOfThemCurrent() {
        Checks checks(SharedScenes, SharedScenesLog);
        checks.take(Read(checks, "None", { { Scene.name, Murmur3("HyruleField_Adult") } }));
        QCOMPARE(Current(checks), QStringList({ "Hyrule Field", "Lake Hylia", "Lon Lon Ranch" }));
        checks.take(Read(checks, "None", {}));
        QCOMPARE(Current(checks), QStringList{ "Kokiri Forest" });
    }

    void aShopSlotOfOneRupeeSaysRupee() {
        Checks checks(ChecksList, R"json({ "locations": {
            "KF Kokiri Sword Chest": "Fairy Slingshot", "KF Shop Item 5": { "item": "Deku Nuts (5)", "price": 1 },
            "KF GS Know It All House": "Hover Boots", "Market 10 Big Poes": "Bomb Bag (20 bombs)",
            "Kak Anju as Adult": "Claim Check" } })json");
        checks.take(Read(checks, "None", { { SoldByTheChild, 1 } }));
        QCOMPARE(Taken(checks), QStringList{ "Kokiri Forest: KF Shop Item 5: Deku Nuts (5) for 1 rupee" });
    }

    void aListOrALogNotAsASeedWritesItIsRefused() {
        const QString refused = "This seed's list of checks cannot be read. Make a new seed to follow its checks.";
        QCOMPARE(Refusal(R"json({ "areas": [{ "name": "Kokiri Forest" }] })json", SpoilerLog), refused);
        QCOMPARE(Refusal(ChecksList, R"json({ "locations": {} })json"), refused);
        constexpr char HexKey[] = R"json({ "areas": [{ "name": "Kokiri Forest", "scenes": [], "places": [
            { "name": "KF GS Know It All House", "taken": [{ "key": "0x9d2c5680a1b3c4d7" }] }] }] })json";
        QCOMPARE(Refusal(HexKey, SpoilerLog), refused);
    }

    void theWindowFollowsTheGameInItsOwnWords() {
        FakeLichii lichii(SeedsGame({ { MenuState.name, Murmur3("Title") } }));
        ChecksWindow window(lichii.channel(), "Lichii", Checks(ChecksList, SpoilerLog));
        window.show();
        QCOMPARE(window.windowTitle(), "Kaepora Checks");
        QTRY_COMPARE(Status(window), "Waiting for a game to start.");
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "Kakariko Village 0 / 2" }));
        lichii.set(MenuState.name, Murmur3("None"));
        QTRY_COMPARE(Status(window), "0 of 5 checks taken");
        lichii.set(PoesSold, 500);
        lichii.set(AnjusStep, Murmur3("Complete"));
        lichii.set(SkulltulaKey, 1);
        QTRY_COMPARE(Status(window), "3 of 5 checks taken");
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 1 / 3", "KF Kokiri Sword Chest", "KF Shop Item 5",
                                             "KF GS Know It All House Hover Boots", "Kakariko Village 2 / 2" }));
        QVERIFY(!Dimmed(window, "KF Kokiri Sword Chest"));
        QVERIFY(Dimmed(window, "KF GS Know It All House"));
        QVERIFY(!Dimmed(window, "Kokiri Forest"));
        QVERIFY(Dimmed(window, "Kakariko Village"));
    }

    void theWindowSaysWhyItCannotReadTheGame() {
        ChecksWindow window(DebugServer{ ClosedPort() }, "Lichii", Checks(ChecksList, SpoilerLog));
        QTRY_COMPARE(Status(window), "Kaepora cannot reach the game. Start it with Play.");
    }

    void aGameItCannotReadIsNamedForTheEmulatorPlayedWith() {
        FakeLichii fritchii(SeedsGame({ { MenuState.name, Murmur3("Title") } }), {});
        ChecksWindow window(fritchii.channel(), "Fritchii", Checks(ChecksList, SpoilerLog));
        QTRY_COMPARE(Status(window), "Fritchii runs another game, or another version of this one. Kaepora works only "
                                     "with version 1.1.1, which Fritchii shows as 1.1.1 or 2.0.0.");
    }

    void aGameThatLacksAValueOfTheSeedWasNotStartedWithIt() {
        std::vector<FakeValue> game = SeedsGame({ { MenuState.name, Murmur3("None") } });
        std::erase_if(game, [](const FakeValue& value) { return value.name == SkulltulaKey; });
        FakeLichii lichii(game);
        ChecksWindow window(lichii.channel(), "Lichii", Checks(ChecksList, SpoilerLog));
        QTRY_COMPARE(Status(window), "The game that is running was not started with this seed. Start it with Play.");
    }

    void followLinkOpensLinksAreaAloneAndOffLeavesTheListAsItIs() {
        FakeLichii lichii(SeedsGame({ { MenuState.name, Murmur3("None") } }));
        ChecksWindow window(lichii.channel(), "Lichii", Checks(ChecksList, SpoilerLog));
        window.show();
        QVERIFY(Box(window, "Follow Link")->isChecked());
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "KF Kokiri Sword Chest", "KF Shop Item 5",
                                                 "KF GS Know It All House", "Kakariko Village 0 / 2" }));
        lichii.set(Scene.name, "KakarikoVillage_Child");
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "Kakariko Village 0 / 2", "Market 10 Big Poes",
                                                 "Kak Anju as Adult" }));

        Box(window, "Follow Link")->click();
        lichii.set(Scene.name, "KokiriForest_Adult");
        QTest::qWait(4 * GameWatch::ReadPause);
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "Kakariko Village 0 / 2", "Market 10 Big Poes",
                                             "Kak Anju as Adult" }));

        lichii.set(MenuState.name, Murmur3("Title"));
        QTRY_COMPARE(Status(window), "Waiting for a game to start.");
        QTest::qWait(4 * GameWatch::ReadPause);
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "Kakariko Village 0 / 2", "Market 10 Big Poes",
                                             "Kak Anju as Adult" }));
    }

    void theTitleClosesEveryAreaWhileFollowLinkIsOn() {
        FakeLichii lichii(SeedsGame({ { MenuState.name, Murmur3("None") } }));
        ChecksWindow window(lichii.channel(), "Lichii", Checks(ChecksList, SpoilerLog));
        window.show();
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "KF Kokiri Sword Chest", "KF Shop Item 5",
                                                 "KF GS Know It All House", "Kakariko Village 0 / 2" }));
        lichii.set(MenuState.name, Murmur3("Title"));
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 3", "Kakariko Village 0 / 2" }));
    }

    void followLinkOpensEveryAreaOfLinksScene() {
        const Checks seed(SharedScenes, SharedScenesLog);
        FakeLichii lichii(SeedsGame(seed, { { MenuState.name, Murmur3("None") } }));
        ChecksWindow window(lichii.channel(), "Lichii", Checks(SharedScenes, SharedScenesLog));
        window.show();
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 1", "KF Kokiri Sword Chest", "Hyrule Field 0 / 1",
                                                 "Lake Hylia 0 / 1", "Lon Lon Ranch 0 / 1" }));
        lichii.set(Scene.name, "HyruleField_Child");
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 0 / 1", "Hyrule Field 0 / 1", "HF Ocarina of Time Item",
                                                 "Lake Hylia 0 / 1", "LH Lab Dive", "Lon Lon Ranch 0 / 1",
                                                 "LLR Talons Chickens" }));
    }

    void searchOpensEveryAreaWithAMatchAndFollowLinkWaits() {
        FakeLichii lichii(SeedsGame({ { MenuState.name, Murmur3("None") }, { SkulltulaKey, 1 } }));
        ChecksWindow window(lichii.channel(), "Lichii", Checks(ChecksList, SpoilerLog));
        window.show();
        auto* search = window.findChild<QLineEdit*>();
        QCOMPARE(search->placeholderText(), "Search places and items");
        QTRY_COMPARE(Status(window), "1 of 5 checks taken");
        QTest::keyClicks(search, "boots");
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 1 / 3", "KF GS Know It All House Hover Boots" }));
        search->clear();
        QTest::keyClicks(search, "anju");
        QCOMPARE(Rows(window), QStringList({ "Kakariko Village 0 / 2", "Kak Anju as Adult" }));
        lichii.set(Scene.name, "KokiriForest_Adult");
        QTest::qWait(4 * GameWatch::ReadPause);
        QCOMPARE(Rows(window), QStringList({ "Kakariko Village 0 / 2", "Kak Anju as Adult" }));
        search->clear();
        QTest::keyClicks(search, "kakariko");
        QCOMPARE(Rows(window), QStringList({ "Kakariko Village 0 / 2", "Market 10 Big Poes", "Kak Anju as Adult" }));
        search->clear();
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 1 / 3", "KF Kokiri Sword Chest", "KF Shop Item 5",
                                             "KF GS Know It All House Hover Boots", "Kakariko Village 0 / 2" }));
    }

    void hideTakenHidesTakenPlacesAndAnAreaWithNothingLeft() {
        FakeLichii lichii(SeedsGame({ { MenuState.name, Murmur3("None") },
                                      { SkulltulaKey, 1 },
                                      { PoesSold, 500 },
                                      { AnjusStep, Murmur3("Complete") } }));
        ChecksWindow window(lichii.channel(), "Lichii", Checks(ChecksList, SpoilerLog));
        window.show();
        QVERIFY(!Box(window, "Hide taken")->isChecked());
        QTRY_COMPARE(Status(window), "3 of 5 checks taken");
        Box(window, "Hide taken")->click();
        QCOMPARE(Rows(window), QStringList({ "Kokiri Forest 1 / 3", "KF Kokiri Sword Chest", "KF Shop Item 5" }));
        lichii.set(ChestOpen, 1);
        QTRY_COMPARE(Rows(window), QStringList({ "Kokiri Forest 2 / 3", "KF Shop Item 5" }));
    }

    void aNewWindowOpensAsTheLastWasLeft() {
        auto first = std::make_unique<ChecksWindow>(DebugServer{ ClosedPort() }, "Lichii", Checks(ChecksList, SpoilerLog));
        first->show();
        Box(*first, "Hide taken")->click();
        Box(*first, "Follow Link")->click();
        // Qt moves a window that would reopen past the screen's edge, and the window's first size follows the
        // system's fonts, so the window is left well inside the screen.
        const QRect screen = first->screen()->availableGeometry();
        first->setGeometry(QRect(screen.topLeft() + QPoint(screen.width(), screen.height()) / 8, screen.size() / 2));
        const QRect left = first->geometry();
        first->close();
        first.reset();

        ChecksWindow second(DebugServer{ ClosedPort() }, "Lichii", Checks(ChecksList, SpoilerLog));
        second.show();
        QVERIFY(Box(second, "Hide taken")->isChecked());
        QVERIFY(!Box(second, "Follow Link")->isChecked());
        QCOMPARE(second.geometry(), left);
    }
};

int main(int argc, char** argv) {
    // The window keeps its choices in the settings, so each run of the tests keeps them in a temporary folder of its
    // own.
    QTemporaryDir settings;
    if (!settings.isValid()) {
        return 1;
    }
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    QApplication app(argc, argv);
    QApplication::setOrganizationName("kaepora");
    QApplication::setApplicationName("kaepora");
    ChecksTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "checks_test.moc"
