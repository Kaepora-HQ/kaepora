#include "browser.h"
#include "fake_lichii.h"
#include "tracker_painter.h"
#include "tracker_window.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QContextMenuEvent>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QToolTip>

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

static const QColor Red(200, 40, 40);
static const QColor Blue(40, 60, 210);
static const QColor Green(0, 177, 64);
static const TrackerLook FirstLook{ .cell = 48, .background = QColor(0x1c, 0x1f, 0x27), .hidden = {} };

static QImage Flat(const QColor& color) {
    QImage image(8, 8, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    return image;
}

static CellView Cell(const std::string& block, const std::string& picture, bool lit) {
    return { .block = block, .row = 0, .column = 0, .name = picture, .picture = picture, .lit = lit };
}

// The grid drawn over an opaque color no cell uses, so a pixel the painter leaves alone shows.
static QImage Painted(const TrackerLook& look, const std::vector<CellView>& cells,
                      const QHash<QString, QImage>& pictures) {
    QImage image(TrackerSize(look, cells), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::magenta);
    QPainter painter(&image);
    PaintTracker(painter, look, cells, pictures);
    return image;
}

static QPoint Center(const TrackerLook& look, const std::vector<CellView>& cells) {
    return TrackerBoxes(look, cells).front().center();
}

static bool IsGray(const QColor& color) {
    return color.red() == color.green() && color.green() == color.blue();
}

static int Count(const QImage& image, const std::function<bool(const QColor&)>& counted) {
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            count += counted(image.pixelColor(x, y)) ? 1 : 0;
        }
    }
    return count;
}

static QColor ColorOf(const std::string& picture) {
    const quint32 hash = Murmur3(picture);
    return QColor(hash & 0xFF, hash >> 8 & 0xFF, hash >> 16 & 0xFF);
}

static QHash<QString, QImage> Pictures(const Tracker& tracker) {
    QHash<QString, QImage> pictures;
    for (const std::string& name : tracker.pictures()) {
        pictures.insert(QString::fromStdString(name), Flat(ColorOf(name)));
    }
    return pictures;
}

static QRect BoxOf(const std::string& name, const std::set<CellGroup>& groups = NoSeedGroups,
                   const TrackerLook& look = FirstLook) {
    Tracker tracker;
    tracker.show(groups);
    const std::vector<CellView> cells = tracker.cells();
    const auto cell = std::ranges::find(cells, name, &CellView::name);
    return TrackerBoxes(look, cells).at(cell - cells.begin());
}

static QPoint CenterOf(const std::string& name, const std::set<CellGroup>& groups = NoSeedGroups,
                       const TrackerLook& look = FirstLook) {
    return BoxOf(name, groups, look).center();
}

static QColor ColorAt(const QImage& shot, const std::string& name, const std::set<CellGroup>& groups = NoSeedGroups,
                      const TrackerLook& look = FirstLook) {
    return shot.pixelColor(CenterOf(name, groups, look) * shot.devicePixelRatio());
}

static QSize SizeShowing(const std::set<CellGroup>& groups) {
    Tracker tracker;
    tracker.show(groups);
    return TrackerSize(FirstLook, tracker.cells());
}

static const std::set<CellGroup> RewardsSeed = { CellGroup::Counts, CellGroup::Rewards, CellGroup::DungeonKeys };
static const std::set<CellGroup> MapsSeed = { CellGroup::Counts, CellGroup::Bosses, CellGroup::DungeonKeys,
                                              CellGroup::MapsAndCompasses };

static QString NameAt(QWidget& window, const QPoint& point) {
    QHelpEvent help(QEvent::ToolTip, point, window.mapToGlobal(point));
    QApplication::sendEvent(&window, &help);
    return QToolTip::text();
}

static quint16 ClosedPort() {
    QTcpServer server;
    server.listen(QHostAddress::LocalHost);
    return server.serverPort();
}

static QAction* Entry(QWidget& window, const QStringList& path) {
    QMenu* menu = window.findChild<QMenu*>(Qt::FindDirectChildrenOnly);
    QAction* entry = nullptr;
    for (const QString& step : path) {
        const QList<QAction*> actions = menu->actions();
        const auto found = std::ranges::find(actions, step, &QAction::text);
        if (found == actions.end()) {
            return nullptr;
        }
        entry = *found;
        menu = entry->menu();
    }
    return entry;
}

static bool Choose(QWidget& window, const QStringList& path) {
    QContextMenuEvent click(QContextMenuEvent::Mouse, QPoint(1, 1), window.mapToGlobal(QPoint(1, 1)));
    QApplication::sendEvent(&window, &click);
    QMenu* menu = window.findChild<QMenu*>(Qt::FindDirectChildrenOnly);
    QAction* entry = Entry(window, path);
    if (menu == nullptr || !menu->isVisible() || entry == nullptr) {
        return false;
    }
    entry->trigger();
    menu->hide();
    return true;
}

static QUrl PageAt(quint16 port, const QString& host = "127.0.0.1") {
    return QUrl(QString("http://%1:%2/").arg(host).arg(port));
}

static QImage Served(quint16 port) {
    return QImage::fromData(Read(Ask(PageAt(port), Get(Picture(Current(PageAt(port)))))).body, "PNG");
}

static int Alpha(int strength) {
    return qRound(255 * strength / 100.0);
}

static QDialog* BrowserSource(QWidget& window) {
    if (!Choose(window, { "Browser source…" })) {
        return nullptr;
    }
    auto* dialog = window.findChild<QDialog*>();
    return dialog != nullptr && dialog->isVisible() && dialog->windowTitle() == "Browser source" ? dialog : nullptr;
}

static QStringList Links(const QDialog& dialog) {
    QList<QLineEdit*> fields = dialog.findChildren<QLineEdit*>();
    fields.removeIf([](const QLineEdit* field) { return !field->isVisible(); });
    std::ranges::sort(fields, {}, [&](const QLineEdit* field) { return field->mapTo(&dialog, QPoint()).y(); });
    QStringList links;
    for (const QLineEdit* field : fields) {
        links << field->text();
    }
    return links;
}

static bool Shows(const QDialog& dialog, const QString& text) {
    return std::ranges::any_of(dialog.findChildren<QLabel*>(),
                               [&](const QLabel* label) { return label->isVisible() && label->text() == text; });
}

static bool ChooseBackground(QWidget& window, const QColor& color) {
    if (!Choose(window, { "Background color…" })) {
        return false;
    }
    auto* dialog = window.findChild<QColorDialog*>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return false;
    }
    dialog->setCurrentColor(color);
    dialog->accept();
    return true;
}

class TrackerWindowTest : public QObject {
    Q_OBJECT

private slots:
    void init() {
        QSettings().clear();
    }

    void aLitCellShowsItsPicture() {
        const std::vector cells = { Cell("items", "red", true) };
        QCOMPARE(Painted(FirstLook, cells, { { "red", Flat(Red) } }).pixelColor(Center(FirstLook, cells)), Red);
    }

    void anUnlitCellShowsItsPictureInAFaintGray() {
        const TrackerLook black{ .cell = 48, .background = Qt::black, .hidden = {} };
        const std::vector cells = { Cell("items", "red", false) };
        const QColor shown = Painted(black, cells, { { "red", Flat(Red) } }).pixelColor(Center(black, cells));
        QVERIFY2(IsGray(shown) && shown.red() > 0 && shown.red() < qGray(Red.rgb()), qPrintable(shown.name()));
    }

    void aTintedCellShowsItsTint() {
        std::vector cells = { Cell("songs", "white", true) };
        cells.front().tint = "#6fd65c";
        QCOMPARE(Painted(FirstLook, cells, { { "white", Flat(Qt::white) } }).pixelColor(Center(FirstLook, cells)),
                 QColor("#6fd65c"));
    }

    void aCountIsDrawnAtTheCellsLowerRight() {
        std::vector cells = { Cell("items", "red", true) };
        const QImage plain = Painted(FirstLook, cells, { { "red", Flat(Red) } });
        cells.front().count = 7;
        const QImage counted = Painted(FirstLook, cells, { { "red", Flat(Red) } });
        const QPoint center = Center(FirstLook, cells);
        int drawn = 0;
        for (int y = 0; y < plain.height(); ++y) {
            for (int x = 0; x < plain.width(); ++x) {
                if (plain.pixel(x, y) != counted.pixel(x, y)) {
                    ++drawn;
                    QVERIFY2(x > center.x() && y > center.y(), qPrintable(QString("%1, %2").arg(x).arg(y)));
                }
            }
        }
        QVERIFY(drawn > 0);
    }

    void aCountOfAllIsDrawnInAColorOfItsOwn() {
        const TrackerLook black{ .cell = 128, .background = Qt::black, .hidden = {} };
        std::vector cells = { Cell("dungeons", "clear", true) };
        cells.front().total = 5;
        const auto colored = [&](int count) {
            cells.front().count = count;
            return Count(Painted(black, cells, { { "clear", Flat(Qt::transparent) } }),
                         [](const QColor& color) { return !IsGray(color); });
        };
        QCOMPARE(colored(2), 0);
        QVERIFY(colored(5) > 0);
    }

    void aLabelStandsAboveItsOwnRow() {
        const TrackerLook black{ .cell = 48, .background = Qt::black, .hidden = {} };
        std::vector cells = { Cell("quest", "red", true), Cell("quest", "red", true) };
        cells[1].row = 1;
        cells[1].label = "Fire";
        const std::vector<QRect> boxes = TrackerBoxes(black, cells);
        const QImage image = Painted(black, cells, { { "red", Flat(Red) } });
        int drawn = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor color = image.pixelColor(x, y);
                if (color != QColor(Qt::black) && color != Red) {
                    ++drawn;
                    QVERIFY2(y > boxes[0].bottom() && y < boxes[1].top(), qPrintable(QString("%1, %2").arg(x).arg(y)));
                }
            }
        }
        QVERIFY(drawn > 0);
    }

    void eachLabelStandsAboveItsOwnCell() {
        const TrackerLook black{ .cell = 48, .background = Qt::black, .hidden = {} };
        const std::vector<CellView> cells = Tracker().cells();
        const std::vector<QRect> boxes = TrackerBoxes(black, cells);
        const QImage image = Painted(black, cells, {});
        const std::set<std::string> labeled = { "Gohma",  "King Dodongo", "Barinade",    "Phantom Ganon", "Volvagia",
                                                 "Morpha", "Twinrova",     "Bongo Bongo", "Ganon" };
        for (const std::string name :
             { "Gold Skulltula Tokens", "Hearts", "Pieces of Heart", "Gohma", "King Dodongo", "Barinade",
               "Phantom Ganon", "Volvagia", "Morpha", "Twinrova", "Bongo Bongo", "Ganon" }) {
            const auto cell = std::ranges::find(cells, name, &CellView::name);
            QVERIFY2(cell != cells.end(), name.c_str());
            const QRect box = boxes[size_t(cell - cells.begin())];
            const QRect above(box.left(), box.top() - black.cell * 3 / 10, box.width(), black.cell * 3 / 10);
            const int drawn = Count(image.copy(above), [](const QColor& color) { return color != Qt::black; });
            QVERIFY2((drawn > 0) == labeled.contains(name), name.c_str());
        }
    }

    void neighborsWithOneLabelShareItCenteredOverThem() {
        const TrackerLook black{ .cell = 48, .background = Qt::black, .hidden = {} };
        std::vector cells = { Cell("maps", "red", true), Cell("maps", "red", true) };
        cells[1].column = 1;
        cells[0].label = cells[1].label = "Fire";
        const std::vector<QRect> boxes = TrackerBoxes(black, cells);
        const QImage image = Painted(black, cells, { { "red", Flat(Red) } });
        const int middle = (boxes[0].right() + boxes[1].left()) / 2;
        const QRect strip(middle - 2, boxes[0].top() - black.cell * 3 / 10, 5, black.cell * 3 / 10);
        QVERIFY(Count(image.copy(strip), [](const QColor& color) { return color != Qt::black; }) > 0);
    }

    void aHiddenBlockTakesNoRoom() {
        const std::vector items = { Cell("items", "red", true) };
        const std::vector both = { Cell("items", "red", true), Cell("songs", "blue", true) };
        TrackerLook hiding = FirstLook;
        hiding.hidden = { "songs" };
        QCOMPARE(TrackerSize(hiding, both), TrackerSize(FirstLook, items));
        QVERIFY(TrackerSize(FirstLook, both).height() > TrackerSize(FirstLook, items).height());
        QCOMPARE(Count(Painted(hiding, both, { { "red", Flat(Red) }, { "blue", Flat(Blue) } }),
                       [](const QColor& color) { return color == Blue; }),
                 0);
    }

    void aPictureFillsACellOfTheLooksSide() {
        for (const int side : { 36, 48, 64 }) {
            TrackerLook look = FirstLook;
            look.cell = side;
            const QImage image = Painted(look, { Cell("items", "red", true) }, { { "red", Flat(Red) } });
            QCOMPARE(Count(image, [](const QColor& color) { return color == Red; }), side * side);
        }
    }

    void theBackgroundFillsTheGrid() {
        const QImage image = Painted(FirstLook, { Cell("items", "red", true) }, { { "red", Flat(Red) } });
        QCOMPARE(image.pixelColor(0, 0), FirstLook.background);
        QCOMPARE(image.pixelColor(image.width() - 1, image.height() - 1), FirstLook.background);
    }

    void aSeeThroughBackgroundLeavesSeeThroughPixels() {
        const TrackerLook clear{ .cell = 48, .background = Qt::transparent, .hidden = {} };
        const QImage image = Painted(clear, { Cell("items", "red", true) }, { { "red", Flat(Red) } });
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
    }

    void aWindowLightsWhatTheGameHolds() {
        const Tracker tracker;
        FakeLichii lichii(
            TrackerGame(tracker, { { MenuState.name, Murmur3("Title") }, { "PouchData.Item_Hookshot.StockNum", 1 } }));
        TrackerWindow window(lichii.port, ClosedPort(), Pictures(tracker));
        QStringList statuses;
        connect(&window, &TrackerWindow::statusChanged, this, [&](const QString& status) { statuses << status; });
        window.show();
        QTRY_COMPARE(statuses, QStringList{ "The tracker is waiting for a game to start." });
        const QImage waiting = window.grab().toImage();
        for (const CellView& cell : tracker.cells()) {
            QVERIFY2(ColorAt(waiting, cell.name) != ColorOf(cell.picture), cell.name.c_str());
        }
        lichii.set(MenuState.name, Murmur3("None"));
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Hookshot"), ColorOf("Item_Hookshot"));
        QCOMPARE(statuses.back(), "The tracker follows the game.");
        lichii.set("PouchData.Item_Longshot.StockNum", 1);
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Hookshot"), ColorOf("Item_Longshot"));
    }

    void theBossesBeatenLightInTheWindowAndOnThePage() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") },
                                                 { "Step_Get_StoneOfFire", Murmur3("Complete") },
                                                 { "Step_SageOfWater", Murmur3("Complete") } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        const QColor mark = ColorOf("MapIconBoss_01");
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "King Dodongo"), mark);
        const QImage grid = window.grab().toImage();
        const QImage page = Served(port);
        for (const std::string boss : { "Gohma", "King Dodongo", "Barinade", "Phantom Ganon", "Volvagia", "Morpha",
                                        "Twinrova", "Bongo Bongo" }) {
            const bool beaten = boss == "King Dodongo" || boss == "Morpha";
            QVERIFY2((ColorAt(grid, boss) == mark) == beaten, boss.c_str());
            QVERIFY2((page.pixelColor(CenterOf(boss)) == mark) == beaten, boss.c_str());
        }
    }

    void ganonAloneLightsInTheWindowAndOnThePage() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(
            tracker, { { MenuState.name, Murmur3("None") }, { "DefeatedEnemyNum.Enemy_DungeonBoss_Ganon", 1 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        const QColor mark = ColorOf("MapIconBoss_01");
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Ganon"), mark);
        const QImage grid = window.grab().toImage();
        const QImage page = Served(port);
        for (const std::string boss : { "Gohma", "King Dodongo", "Barinade", "Phantom Ganon", "Volvagia", "Morpha",
                                        "Twinrova", "Bongo Bongo", "Ganon" }) {
            QVERIFY2((ColorAt(grid, boss) == mark) == (boss == "Ganon"), boss.c_str());
            QVERIFY2((page.pixelColor(CenterOf(boss)) == mark) == (boss == "Ganon"), boss.c_str());
        }
    }

    void theRewardsHeldLightInTheWindowAndOnThePageAtTheSameSize() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") },
                                                 { "PouchData.Item_Stone_Fire.StockNum", 1 },
                                                 { "PouchData.Item_Medal_Shadow.StockNum", 1 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.setSeedGroups(RewardsSeed);
        window.show();
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Goron Ruby", RewardsSeed), ColorOf("DataFileImportantIcon_01"));
        const QImage grid = window.grab().toImage();
        const QImage page = Served(port);
        QCOMPARE(window.size(), TrackerSize(FirstLook, tracker.cells()));
        QCOMPARE(page.size(), grid.size());
        const std::pair<std::string, std::string> rewards[] = {
            { "Kokiri Emerald", "DataFileImportantIcon_00" },   { "Goron Ruby", "DataFileImportantIcon_01" },
            { "Zora Sapphire", "DataFileImportantIcon_02" },    { "Forest Medallion", "DataFileImportantIcon_04" },
            { "Fire Medallion", "DataFileImportantIcon_05" },   { "Water Medallion", "DataFileImportantIcon_06" },
            { "Spirit Medallion", "DataFileImportantIcon_07" }, { "Shadow Medallion", "DataFileImportantIcon_08" },
            { "Light Medallion", "DataFileImportantIcon_03" },
        };
        for (const auto& [reward, picture] : rewards) {
            const bool held = reward == "Goron Ruby" || reward == "Shadow Medallion";
            QVERIFY2((ColorAt(grid, reward, RewardsSeed) == ColorOf(picture)) == held, reward.c_str());
            QVERIFY2((page.pixelColor(CenterOf(reward, RewardsSeed)) == ColorOf(picture)) == held, reward.c_str());
        }
    }

    void theWindowThePageAndTheEntriesFollowTheSeedInUse() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") },
                                                 { "Step_Get_StoneOfForest", Murmur3("Complete") },
                                                 { "PouchData.Item_Stone_Forest.StockNum", 1 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        const QPoint place = CenterOf("Gohma");
        const QColor mark = ColorOf("MapIconBoss_01");
        const QColor emerald = ColorOf("DataFileImportantIcon_00");
        QTRY_COMPARE(window.grab().toImage().pixelColor(place), mark);
        QCOMPARE(Served(port).pixelColor(place), mark);
        QVERIFY(!Entry(window, { "Show", "Stones and medallions" })->isChecked());
        QVERIFY(Entry(window, { "Show", "Bosses" })->isChecked());

        window.setSeedGroups(RewardsSeed);
        QCOMPARE(window.grab().toImage().pixelColor(place), emerald);
        QCOMPARE(Served(port).pixelColor(place), emerald);
        QTRY_COMPARE(NameAt(window, place), "Kokiri Emerald");
        QCOMPARE(window.size(), TrackerSize(FirstLook, tracker.cells()));
        QVERIFY(Entry(window, { "Show", "Stones and medallions" })->isChecked());
        QVERIFY(!Entry(window, { "Show", "Bosses" })->isChecked());

        window.setSeedGroups(NoSeedGroups);
        QCOMPARE(window.grab().toImage().pixelColor(place), mark);
        QCOMPARE(Served(port).pixelColor(place), mark);
        QTRY_COMPARE(NameAt(window, place), "Gohma");
        QVERIFY(!Entry(window, { "Show", "Stones and medallions" })->isChecked());
        QVERIFY(Entry(window, { "Show", "Bosses" })->isChecked());
    }

    void bothChosenStandUnderTheCountsAndLightFromWhatIsHeld() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") },
                                                 { "PouchData.Item_Medal_Fire.StockNum", 1 },
                                                 { "Step_SageOfShadow", Murmur3("Complete") },
                                                 { "PlayerStatus.MaxLife", 28 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        QVERIFY(Choose(window, { "Show", "Stones and medallions" }));
        QVERIFY(Entry(window, { "Show", "Stones and medallions" })->isChecked());
        QVERIFY(Entry(window, { "Show", "Bosses" })->isChecked());
        const std::set both = { CellGroup::CountsRow, CellGroup::RewardsAndBosses, CellGroup::DungeonKeys };
        QCOMPARE(window.size(), SizeShowing(both));
        QCOMPARE(window.size(), QSize(332, 862));
        const QColor mark = ColorOf("MapIconBoss_01");
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Bongo Bongo", both), mark);
        const QImage grid = window.grab().toImage();
        const QImage page = Served(port);
        QCOMPARE(page.size(), grid.size());
        for (const QImage& shown : { grid, page }) {
            QCOMPARE(ColorAt(shown, "Fire Medallion", both), ColorOf("DataFileImportantIcon_05"));
            QVERIFY(ColorAt(shown, "Shadow Medallion", both) != ColorOf("DataFileImportantIcon_08"));
            QCOMPARE(ColorAt(shown, "Bongo Bongo", both), mark);
            QVERIFY(ColorAt(shown, "Volvagia", both) != mark);
            QCOMPARE(ColorAt(shown, "Hearts", both), ColorOf("HeartW_00_ASTC4x4"));
        }
        QTRY_COMPARE(NameAt(window, CenterOf("Gohma", both)), "Gohma");
        QTRY_COMPARE(NameAt(window, CenterOf("Kokiri Emerald", both)), "Kokiri Emerald");
    }

    void aCountInARowOfItsOwnStandsCenteredOverTwoColumnsWithBothOrNeither() {
        const std::set both = { CellGroup::CountsRow, CellGroup::RewardsAndBosses, CellGroup::DungeonKeys };
        const std::set neither = { CellGroup::CountsRow, CellGroup::DungeonKeys };
        for (const auto& [count, left, right] : { std::tuple{ "Gold Skulltula Tokens", "Kokiri Emerald", "Goron Ruby" },
                                                  std::tuple{ "Hearts", "Zora Sapphire", "Gohma" },
                                                  std::tuple{ "Pieces of Heart", "King Dodongo", "Barinade" } }) {
            const QRect box = BoxOf(count, both);
            QCOMPARE(box.center().x(), (BoxOf(left, both).center().x() + BoxOf(right, both).center().x()) / 2);
            QCOMPARE(box.size(), BoxOf(left, both).size());
            QVERIFY2(box.bottom() < BoxOf(left, both).top(), count);
            QCOMPARE(BoxOf(count, neither), box);
        }
    }

    void aChoiceOutlastsAChangeOfSeedAndANewWindow() {
        const Tracker tracker;
        const quint16 port = ClosedPort();
        const std::set neither = { CellGroup::CountsRow, CellGroup::DungeonKeys };
        auto first = std::make_unique<TrackerWindow>(port, ClosedPort(), Pictures(tracker));
        first->show();
        QVERIFY(Choose(*first, { "Show", "Bosses" }));
        QCOMPARE(first->size(), SizeShowing(neither));
        first->setSeedGroups(RewardsSeed);
        QCOMPARE(first->size(), SizeShowing(RewardsSeed));
        first->setSeedGroups(NoSeedGroups);
        QCOMPARE(first->size(), SizeShowing(neither));
        QVERIFY(!Entry(*first, { "Show", "Bosses" })->isChecked());
        first->close();
        first.reset();

        TrackerWindow second(port, ClosedPort(), Pictures(tracker));
        second.setSeedGroups(NoSeedGroups);
        second.show();
        QCOMPARE(second.size(), SizeShowing(neither));
        QVERIFY(!Entry(second, { "Show", "Bosses" })->isChecked());
    }

    void aChoiceEqualToTheSeedsDefaultFollowsTheNextSeed() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        QVERIFY(Choose(window, { "Show", "Stones and medallions" }));
        QVERIFY(Choose(window, { "Show", "Stones and medallions" }));
        QCOMPARE(window.size(), SizeShowing(NoSeedGroups));
        window.setSeedGroups(RewardsSeed);
        QVERIFY(Entry(window, { "Show", "Stones and medallions" })->isChecked());
        QVERIFY(!Entry(window, { "Show", "Bosses" })->isChecked());
        QCOMPARE(window.size(), SizeShowing(RewardsSeed));
        QTRY_COMPARE(NameAt(window, CenterOf("Kokiri Emerald", RewardsSeed)), "Kokiri Emerald");
    }

    void theQuestEntriesWaitForTheQuestStatus() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        QVERIFY(Choose(window, { "Show", "Quest status" }));
        QVERIFY(!Entry(window, { "Show", "Stones and medallions" })->isEnabled());
        QVERIFY(!Entry(window, { "Show", "Bosses" })->isEnabled());
        QVERIFY(Choose(window, { "Show", "Quest status" }));
        QVERIFY(Entry(window, { "Show", "Stones and medallions" })->isEnabled());
        QVERIFY(Entry(window, { "Show", "Bosses" })->isEnabled());
    }

    void theMapsAndCompassesHeldLightInTheWindowAndOnThePage() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") },
                                                 { "DungeonInfo.FireTemple.IsGetMap", 1 },
                                                 { "DungeonInfo.IceCavern.IsGetCompass", 1 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        QVERIFY(Choose(window, { "Show", "Maps and compasses" }));
        QCOMPARE(window.size(), SizeShowing(MapsSeed));
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Fire Temple Map", MapsSeed), ColorOf("Item_Dungeon_Map"));
        const QImage grid = window.grab().toImage();
        const QImage page = Served(port);
        QCOMPARE(page.size(), grid.size());
        Tracker shown;
        shown.show(MapsSeed);
        std::vector<CellView> maps = shown.cells();
        std::erase_if(maps, [](const CellView& cell) { return cell.block != "maps"; });
        QCOMPARE(maps.size(), 20);
        for (const QImage& image : { grid, page }) {
            for (const CellView& cell : maps) {
                const bool held = cell.name == "Fire Temple Map" || cell.name == "Ice Cavern Compass";
                const std::string picture = cell.name.ends_with("Map") ? "Item_Dungeon_Map" : "Item_Dungeon_Compass";
                QVERIFY2((ColorAt(image, cell.name, MapsSeed) == ColorOf(picture)) == held, cell.name.c_str());
            }
        }
        QTRY_COMPARE(NameAt(window, CenterOf("Fire Temple Map", MapsSeed)), "Fire Temple Map");
    }

    void theMapsAndCompassesFollowTheSeedInUse() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        window.setSeedGroups(MapsSeed);
        QVERIFY(window.height() > SizeShowing(NoSeedGroups).height());
        QCOMPARE(window.size(), SizeShowing(MapsSeed));
        QVERIFY(Entry(window, { "Show", "Maps and compasses" })->isChecked());
        QTRY_COMPARE(NameAt(window, CenterOf("Ice Cavern Compass", MapsSeed)), "Ice Cavern Compass");

        window.setSeedGroups(NoSeedGroups);
        QCOMPARE(window.size(), QSize(332, 744));
        QVERIFY(!Entry(window, { "Show", "Maps and compasses" })->isChecked());
    }

    void aMapsChoiceOutlastsAChangeOfSeedAndANewWindow() {
        const Tracker tracker;
        const quint16 port = ClosedPort();
        const std::set rewardsAndMaps = { CellGroup::Counts, CellGroup::Rewards, CellGroup::DungeonKeys,
                                          CellGroup::MapsAndCompasses };
        auto first = std::make_unique<TrackerWindow>(port, ClosedPort(), Pictures(tracker));
        first->show();
        QVERIFY(Choose(*first, { "Show", "Maps and compasses" }));
        QCOMPARE(first->size(), SizeShowing(MapsSeed));
        first->setSeedGroups(RewardsSeed);
        QCOMPARE(first->size(), SizeShowing(rewardsAndMaps));
        first->setSeedGroups(NoSeedGroups);
        QCOMPARE(first->size(), SizeShowing(MapsSeed));
        first->close();
        first.reset();

        TrackerWindow second(port, ClosedPort(), Pictures(tracker));
        second.setSeedGroups(NoSeedGroups);
        second.show();
        QCOMPARE(second.size(), SizeShowing(MapsSeed));
        QVERIFY(Entry(second, { "Show", "Maps and compasses" })->isChecked());
    }

    void aMapsChoiceEqualToTheSeedsDefaultFollowsTheNextSeed() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        QVERIFY(Choose(window, { "Show", "Maps and compasses" }));
        QVERIFY(Choose(window, { "Show", "Maps and compasses" }));
        QCOMPARE(window.size(), SizeShowing(NoSeedGroups));
        window.setSeedGroups(MapsSeed);
        QVERIFY(Entry(window, { "Show", "Maps and compasses" })->isChecked());
        QCOMPARE(window.size(), SizeShowing(MapsSeed));
    }

    void theMapsEntryFollowsTheDungeonKeysAndWorksWithThemHidden() {
        const Tracker tracker;
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(tracker));
        window.show();
        QStringList entries;
        for (const QAction* entry : Entry(window, { "Show" })->menu()->actions()) {
            entries << entry->text();
        }
        QCOMPARE(entries, QStringList({ "Items", "Equipment", "Quest status", "Stones and medallions", "Bosses", "Songs",
                                        "Dungeon keys", "Maps and compasses" }));
        QVERIFY(Choose(window, { "Show", "Dungeon keys" }));
        QVERIFY(Entry(window, { "Show", "Maps and compasses" })->isEnabled());
        QVERIFY(Choose(window, { "Show", "Maps and compasses" }));
        TrackerLook hiding = FirstLook;
        hiding.hidden = { "dungeons" };
        Tracker shown;
        shown.show(MapsSeed);
        QCOMPARE(window.size(), TrackerSize(hiding, shown.cells()));
        QTRY_COMPARE(NameAt(window, CenterOf("Forest Temple Map", MapsSeed, hiding)), "Forest Temple Map");
    }

    void theWindowAndThePageTakeTheSizeOfTheSeedsKeys() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") },
                                                 { "DungeonInfo.FinalBattleField.SmallKeyTotalNum", 3 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        const std::set shared = { CellGroup::Counts, CellGroup::Bosses, CellGroup::SharedKeys };
        window.setSeedGroups(shared);
        QCOMPARE(window.size(), SizeShowing(shared));
        QVERIFY(window.height() < SizeShowing(NoSeedGroups).height());
        const QColor key = ColorOf("Item_Dungeon_SmallKey");
        QTRY_COMPARE(ColorAt(window.grab().toImage(), "Small Keys", shared), key);
        QCOMPARE(Served(port).pixelColor(CenterOf("Small Keys", shared)), key);
        QTRY_COMPARE(NameAt(window, CenterOf("Small Keys", shared)), "Small Keys");

        window.setSeedGroups(NoSeedGroups);
        QCOMPARE(window.size(), SizeShowing(NoSeedGroups));
        QCOMPARE(Served(port).size(), window.size());
        QTRY_COMPARE(NameAt(window, CenterOf("Forest Temple Small Keys")), "Forest Temple Small Keys");
    }

    void aWindowSaysWhatItDoesUntilItCloses() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("Title") } }), {});
        auto window = std::make_unique<TrackerWindow>(lichii.port, ClosedPort(), Pictures(tracker));
        QStringList statuses;
        connect(window.get(), &TrackerWindow::statusChanged, this, [&](const QString& status) { statuses << status; });
        const QString another = "Lichii runs another game, or another version of this one. Kaepora works only with "
                                "version 1.1.1, which Lichii shows as 1.1.1 or 2.0.0.";
        QTRY_COMPARE(statuses, QStringList{ another });
        lichii.quit();
        lichii.start({ ProgramAt });
        QTRY_COMPARE(statuses, QStringList({ another, "The tracker is waiting for a game to start." }));
        lichii.set(MenuState.name, Murmur3("None"));
        QTRY_COMPARE(statuses, QStringList({ another, "The tracker is waiting for a game to start.",
                                             "The tracker follows the game." }));
        window.reset();
        QTRY_COMPARE(lichii.connections(), 0);
    }

    void iconSizeChangesTheCells() {
        const Tracker tracker;
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(tracker));
        window.show();
        QCOMPARE(window.windowTitle(), "Kaepora Tracker");
        QCOMPARE(window.size(), TrackerSize(FirstLook, tracker.cells()));
        QVERIFY(Entry(window, { "Icon size", "Medium" })->isChecked());
        QVERIFY(Choose(window, { "Icon size", "Large" }));
        QCOMPARE(window.size(),
                 TrackerSize({ .cell = 64, .background = FirstLook.background, .hidden = {} }, tracker.cells()));
        QVERIFY(Choose(window, { "Icon size", "Small" }));
        QCOMPARE(window.size(),
                 TrackerSize({ .cell = 36, .background = FirstLook.background, .hidden = {} }, tracker.cells()));
    }

    void showHidesABlock() {
        const Tracker tracker;
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(tracker));
        window.show();
        QVERIFY(Choose(window, { "Show", "Songs" }));
        QCOMPARE(window.size(), TrackerSize({ .cell = 48, .background = FirstLook.background, .hidden = { "songs" } },
                                            tracker.cells()));
        QVERIFY(Choose(window, { "Show", "Songs" }));
        QCOMPARE(window.size(), TrackerSize(FirstLook, tracker.cells()));
    }

    void oneColumnKeepsTheSizeOfTheStrip() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        QVERIFY(Entry(window, { "Columns", "1" })->isChecked());
        QCOMPARE(window.size(), QSize(332, 744));
    }

    void columnsStandTheBlocksSideBySide() {
        const Tracker tracker;
        const quint16 port = ClosedPort();
        TrackerWindow window(ClosedPort(), port, Pictures(tracker));
        window.show();
        const QSize one = window.size();
        QVERIFY(Choose(window, { "Columns", "2" }));
        QVERIFY(window.width() > one.width());
        QVERIFY(window.height() < one.height());
        TrackerLook two = FirstLook;
        two.columns = 2;
        const std::vector<CellView> cells = tracker.cells();
        QCOMPARE(window.size(), TrackerSize(two, cells));
        QCOMPARE(Served(port).size(), window.size());
        const std::vector<QRect> boxes = TrackerBoxes(two, cells);
        const QImage shot = window.grab().toImage();
        QRect items;
        QRect songs;
        for (size_t i = 0; i < cells.size(); ++i) {
            QVERIFY2(window.rect().contains(boxes[i]), cells[i].name.c_str());
            QVERIFY2(ColorAt(shot, cells[i].name, NoSeedGroups, two) != two.background, cells[i].name.c_str());
            for (size_t j = 0; j < i; ++j) {
                QVERIFY2(!boxes[i].intersects(boxes[j]), (cells[i].name + " on " + cells[j].name).c_str());
            }
            if (cells[i].block == "items") {
                items |= boxes[i];
            }
            if (cells[i].block == "songs") {
                songs |= boxes[i];
            }
        }
        QVERIFY(songs.left() > items.right());
        QVERIFY(songs.top() < items.bottom());
    }

    void columnsBeyondTheBlocksShownTakeNoRoom() {
        const std::vector<CellView> cells = Tracker().cells();
        TrackerLook one = FirstLook;
        one.hidden = { "items", "equipment", "quest" };
        TrackerLook two = one;
        two.columns = 2;
        TrackerLook five = one;
        five.columns = 5;
        QVERIFY(TrackerSize(two, cells).width() > TrackerSize(one, cells).width());
        QCOMPARE(TrackerSize(five, cells), TrackerSize(two, cells));
    }

    void theColumnsChosenAreRemembered() {
        const Tracker tracker;
        const quint16 port = ClosedPort();
        auto first = std::make_unique<TrackerWindow>(port, ClosedPort(), Pictures(tracker));
        first->show();
        QVERIFY(Choose(*first, { "Columns", "3" }));
        first->close();
        first.reset();

        TrackerWindow second(port, ClosedPort(), Pictures(tracker));
        second.show();
        TrackerLook three = FirstLook;
        three.columns = 3;
        QCOMPARE(second.size(), TrackerSize(three, tracker.cells()));
        QVERIFY(Entry(second, { "Columns", "3" })->isChecked());
    }

    void backgroundColorSetsTheColor() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        QVERIFY(ChooseBackground(window, Green));
        QCOMPARE(window.grab().toImage().pixelColor(0, 0), Green);
    }

    void aNewWindowOpensAsTheLastWasLeft() {
        const Tracker tracker;
        const quint16 port = ClosedPort();
        auto first = std::make_unique<TrackerWindow>(port, ClosedPort(), Pictures(tracker));
        first->show();
        QVERIFY(Choose(*first, { "Icon size", "Small" }));
        QVERIFY(Choose(*first, { "Show", "Songs" }));
        QVERIFY(ChooseBackground(*first, Green));
        first->move(123, 45);
        first->close();
        first.reset();

        TrackerWindow second(port, ClosedPort(), Pictures(tracker));
        second.show();
        QCOMPARE(second.size(),
                 TrackerSize({ .cell = 36, .background = Green, .hidden = { "songs" } }, tracker.cells()));
        QCOMPARE(second.pos(), QPoint(123, 45));
        QCOMPARE(second.grab().toImage().pixelColor(0, 0), Green);
        QVERIFY(Entry(second, { "Icon size", "Small" })->isChecked());
        QVERIFY(!Entry(second, { "Show", "Songs" })->isChecked());
    }

    void pointingAtACellShowsItsName() {
        TrackerWindow window(ClosedPort(), ClosedPort(), Pictures(Tracker()));
        window.show();
        const QPoint hammer = CenterOf("Megaton Hammer");
        QHelpEvent help(QEvent::ToolTip, hammer, window.mapToGlobal(hammer));
        QApplication::sendEvent(&window, &help);
        QTRY_COMPARE(QToolTip::text(), "Megaton Hammer");
    }

    void thePageShowsTheGridOverTheBackgroundAtItsStrength() {
        const Tracker tracker;
        FakeLichii lichii(
            TrackerGame(tracker, { { MenuState.name, Murmur3("None") }, { "PouchData.Item_Hookshot.StockNum", 1 } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        window.show();
        QTRY_COMPARE(window.grab().toImage().pixelColor(CenterOf("Hookshot")), ColorOf("Item_Hookshot"));
        const QImage grid = window.grab().toImage();
        const QImage page = Served(port);
        QCOMPARE(page.size(), grid.size());
        QCOMPARE(page.pixelColor(CenterOf("Hookshot")), ColorOf("Item_Hookshot"));
        QCOMPARE(page.pixelColor(0, 0).alpha(), Alpha(70));

        QDialog* dialog = BrowserSource(window);
        QVERIFY(dialog != nullptr);
        dialog->findChild<QSlider*>()->setValue(100);
        QCOMPARE(Served(port).pixelColor(0, 0), grid.pixelColor(0, 0));
        dialog->findChild<QSlider*>()->setValue(0);
        QCOMPARE(Served(port).pixelColor(0, 0).alpha(), 0);
    }

    void aListenerIsToldWhenACellLightsOrTheLookChangesWithTheWindowHidden() {
        const Tracker tracker;
        FakeLichii lichii(TrackerGame(tracker, { { MenuState.name, Murmur3("None") } }));
        const quint16 port = ClosedPort();
        TrackerWindow window(lichii.port, port, Pictures(tracker));
        QStringList statuses;
        connect(&window, &TrackerWindow::statusChanged, this, [&](const QString& status) { statuses << status; });
        QTRY_COMPARE(statuses, QStringList{ "The tracker follows the game." });
        QTcpSocket stream;
        Open(stream, PageAt(port), Get(Changes));
        QTRY_COMPARE(Told(stream).size(), 1);
        const int reads = 4 * int(GameWatch::ReadPause.count());
        QTest::qWait(reads);
        QCOMPARE(Told(stream).size(), 1);
        lichii.set("PouchData.Item_Hookshot.StockNum", 1);
        QTRY_COMPARE(Told(stream).size(), 2);
        QTest::qWait(reads);
        QCOMPARE(Told(stream).size(), 2);
        QVERIFY(Choose(window, { "Icon size", "Large" }));
        QTRY_COMPARE(Told(stream).size(), 3);
    }

    void browserSourceGivesTheLinkAndThePagesSize() {
        const quint16 port = ClosedPort();
        TrackerWindow window(ClosedPort(), port, Pictures(Tracker()));
        window.show();
        QVERIFY(Choose(window, { "Icon size", "Large" }));
        QVERIFY(Choose(window, { "Show", "Songs" }));
        QDialog* dialog = BrowserSource(window);
        QVERIFY(dialog != nullptr);
        QCOMPARE(Links(*dialog), QStringList{ PageAt(port).toString() });
        const QSize size = Served(port).size();
        QVERIFY(
            Shows(*dialog,
                  QString("Set the source's width to %1 and its height to %2.").arg(size.width()).arg(size.height())));
        QCOMPARE(size, window.size());
        const QList<QPushButton*> buttons = dialog->findChildren<QPushButton*>();
        const auto copy = std::ranges::find(buttons, QString("Copy"), &QPushButton::text);
        QVERIFY(copy != buttons.end());
        (*copy)->click();
        QCOMPARE(QApplication::clipboard()->text(), PageAt(port).toString());
    }

    void theBoxLetsOtherComputersShowTheTracker() {
        const std::optional<QHostAddress> address = NetworkAddress();
        if (!address) {
            QSKIP("This computer has no network address.");
        }
        const quint16 port = ClosedPort();
        const QUrl there = PageAt(port, address->toString());
        TrackerWindow window(ClosedPort(), port, Pictures(Tracker()));
        window.show();
        QDialog* dialog = BrowserSource(window);
        QVERIFY(dialog != nullptr);
        auto* box = dialog->findChild<QCheckBox*>();
        QCOMPARE(box->text(), "Let other computers on my network show the tracker");
        QVERIFY(!box->isChecked());
        QVERIFY(Ask(there, Get("/")).isEmpty());

        box->click();
        QCOMPARE(Read(Ask(there, Get("/"))).code, 200);
        const QStringList links = Links(*dialog);
        QCOMPARE(links.front(), PageAt(port).toString());
        QVERIFY2(links.contains(there.toString()), qPrintable(links.join(' ')));
        for (const QString& link : links.mid(1, links.size() - 2)) {
            QVERIFY2(!QHostAddress(QUrl(link).host()).isNull(), qPrintable(links.join(' ')));
        }
        QVERIFY2(QHostAddress(QUrl(links.back()).host()).isNull(), qPrintable(links.join(' ')));
        QVERIFY(Shows(*dialog, "In OBS on the other computer, use one of these links."));
        QVERIFY(Shows(*dialog, QString("Both computers must be on the same network. If the page does not load there, "
                                       "allow port %1 through this computer's firewall.")
                                   .arg(port)));

        box->click();
        QVERIFY(Ask(there, Get("/")).isEmpty());
        QCOMPARE(Links(*dialog), QStringList{ PageAt(port).toString() });
        QCOMPARE(Read(Ask(PageAt(port), Get("/"))).code, 200);
    }

    void aNewWindowServesThePageAsTheLastLeftIt() {
        const std::optional<QHostAddress> address = NetworkAddress();
        if (!address) {
            QSKIP("This computer has no network address.");
        }
        const quint16 port = ClosedPort();
        auto first = std::make_unique<TrackerWindow>(ClosedPort(), port, Pictures(Tracker()));
        first->show();
        QDialog* dialog = BrowserSource(*first);
        QVERIFY(dialog != nullptr);
        dialog->findChild<QCheckBox*>()->click();
        dialog->findChild<QSlider*>()->setValue(30);
        first->close();
        first.reset();

        TrackerWindow second(ClosedPort(), port, Pictures(Tracker()));
        second.show();
        QCOMPARE(Read(Ask(PageAt(port, address->toString()), Get("/"))).code, 200);
        QCOMPARE(Served(port).pixelColor(0, 0).alpha(), Alpha(30));
        dialog = BrowserSource(second);
        QVERIFY(dialog != nullptr);
        QVERIFY(dialog->findChild<QCheckBox*>()->isChecked());
        QCOMPARE(dialog->findChild<QSlider*>()->value(), 30);
    }

    void browserSourceSaysWhenAnotherProgramHoldsThePort() {
        QTcpServer holder;
        QVERIFY(holder.listen(QHostAddress::LocalHost));
        const quint16 port = holder.serverPort();
        TrackerWindow window(ClosedPort(), port, Pictures(Tracker()));
        window.show();
        QDialog* dialog = BrowserSource(window);
        QVERIFY(dialog != nullptr);
        QVERIFY(Shows(*dialog, QString("Kaepora cannot serve the page. Another program is using port %1.").arg(port)));
        QCOMPARE(Links(*dialog), QStringList());

        holder.close();
        dialog->close();
        QTRY_COMPARE(window.findChild<QDialog*>(), nullptr);
        dialog = BrowserSource(window);
        QVERIFY(dialog != nullptr);
        QCOMPARE(Links(*dialog), QStringList{ PageAt(port).toString() });
        QCOMPARE(Read(Ask(PageAt(port), Get("/"))).code, 200);
    }
};

int main(int argc, char** argv) {
    // The window remembers its look in the settings, so they go to a file in a temporary folder.
    QTemporaryDir settings;
    if (!settings.isValid()) {
        return 1;
    }
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    QApplication app(argc, argv);
    QApplication::setOrganizationName("kaepora");
    QApplication::setApplicationName("kaepora");
    TrackerWindowTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tracker_window_test.moc"
