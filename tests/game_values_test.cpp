#include "fake_game.h"
#include "game_values.h"
#include "game_watch.h"

#include "bytes.h"

#include <QTcpServer>
#include <QTest>

#include <format>

using enum ValueType;

constexpr quint64 ElsewhereAt = 0x80E51000;

// Longer than a call waits for an answer.
constexpr int StartingWait = 10'000;

static QString Refusal(const GameChannel& channel, const QString& program = "Lichii") {
    try {
        GameValues game(channel, program);
        return {};
    } catch (const GameUnreadable& unreadable) { return unreadable.what(); }
}

static QString Failure(GameValues& game, std::span<const SavedValue> values) {
    try {
        game.read(values);
        return {};
    } catch (const GameUnreadable& unreadable) { return unreadable.what(); }
}

class GameValuesTest : public QObject {
    Q_OBJECT

private slots:
    void readsAValueOfEachTypeByName() {
        FakeLichii lichii({ { "Opened", Bool, 0 },
                            { "Found", Bool, 1 },
                            { "Hearts", Int, 12 },
                            { "Sword", Enum, Murmur3("Kokiri") },
                            { "Grade", Enum, Murmur3("First") },
                            { .name = "Scene", .type = String64, .text = "KokiriForest_Child" } });
        lichii.set("Hearts", 13);
        lichii.set("Grade", Murmur3("Second"));
        lichii.set("Scene", "LostWood_Child");
        const std::vector<SavedValue> wanted = {
            { "Found", Bool }, { "Hearts", Int }, { "Grade", Enum }, { "Scene", String64 }
        };
        QCOMPARE(GameValues(lichii.channel(), "Lichii").read(wanted),
                 (std::vector<quint32>{ 1, 13, Murmur3("Second"), Murmur3("LostWood_Child") }));
    }

    void readsAValueTheGameNamesOnlyByItsHash() {
        FakeLichii lichii({ { "Menu", Enum, Murmur3("Title") } });
        const std::vector<SavedValue> wanted = { { std::format("0x{:08x}", Murmur3("Menu")), Enum } };
        QCOMPARE(GameValues(lichii.channel(), "Lichii").read(wanted), (std::vector<quint32>{ Murmur3("Title") }));
    }

    void readsAPerActorKeyByItsNumber() {
        FakeLichii lichii({ { "13609975487234437568", Key, 0 }, { "Found", Bool, 1 }, { "341792603838029977", Key, 1 } });
        GameValues game(lichii.channel(), "Lichii");
        const std::vector<SavedValue> wanted = {
            { "13609975487234437568", Key }, { "Found", Bool }, { "341792603838029977", Key }
        };
        QCOMPARE(game.read(wanted), (std::vector<quint32>{ 0, 1, 1 }));
        lichii.set("13609975487234437568", 1);
        QCOMPARE(game.read(wanted), (std::vector<quint32>{ 1, 1, 1 }));
    }

    void saysTheGameIsStartingUntilItsDataIsThere() {
        FakeLichii lichii({ { "Found", Bool, 1 } });
        GameValues game(lichii.channel(), "Lichii");
        const std::vector<SavedValue> found = { { "Found", Bool } };
        lichii.starting(false);
        QCOMPARE(Failure(game, found), "The game is starting.");
        lichii.starting(true);
        QCOMPARE(Failure(game, found), "The game is starting.");
    }

    void refusesWhenNothingListens() {
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost));
        const quint16 port = closed.serverPort();
        closed.close();
        QCOMPARE(Refusal(DebugServer{ port }), "Kaepora cannot reach the game. Start it with Play.");
    }

    void refusesWhenLichiiRunsAnotherProgram() {
        FakeLichii lichii({}, {});
        QCOMPARE(Refusal(lichii.channel()), "Lichii runs another game, or another version of this one. Kaepora works "
                                            "only with version 1.1.1, which Lichii shows as 1.1.1 or 2.0.0.");
    }

    void refusesWhenTheProgramIsFoundTwice() {
        FakeLichii lichii({}, { ProgramAt, ElsewhereAt });
        QCOMPARE(Refusal(lichii.channel()),
                 "Kaepora finds the game twice in Lichii's memory and cannot tell which one runs.");
    }

    void aWatchReportsTheFirstReadAndEachChange() {
        std::vector<std::vector<quint32>> changes;
        QObject reports;
        FakeLichii lichii({ { "Found", Bool, 0 }, { "Rupees", Int, 5 } });
        GameWatch watch(lichii.channel(), "Lichii", { { "Found", Bool }, { "Rupees", Int } });
        connect(&watch, &GameWatch::changed, &reports,
                [&](const std::vector<quint32>& read) { changes.push_back(read); });
        watch.start();
        QTRY_COMPARE(changes, (std::vector<std::vector<quint32>>{ { 0, 5 } }));
        QTest::qWait(4 * GameWatch::ReadPause);
        QCOMPARE(changes.size(), 1);
        lichii.set("Found", 1);
        QTRY_COMPARE(changes, (std::vector<std::vector<quint32>>{ { 0, 5 }, { 1, 5 } }));
    }

    void aWatchSaysWhyBeforeItsFirstRead() {
        QStringList reasons;
        QObject reports;
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost));
        const quint16 port = closed.serverPort();
        closed.close();
        GameWatch watch(DebugServer{ port }, "Lichii", { { "Found", Bool } });
        connect(&watch, &GameWatch::unreadable, &reports, [&](const QString& why) { reasons << why; });
        watch.start();
        QTRY_VERIFY(!reasons.isEmpty());
        QCOMPARE(reasons.front(), "Kaepora cannot reach the game. Start it with Play.");
    }

    void aWatchSaysWhyItLostTheGameAndFindsItAgainAtAnotherAddress() {
        std::vector<std::vector<quint32>> changes;
        QStringList reasons;
        QObject reports;
        FakeLichii lichii({ { "Found", Bool, 1 } });
        GameWatch watch(lichii.channel(), "Lichii", { { "Found", Bool } });
        connect(&watch, &GameWatch::changed, &reports,
                [&](const std::vector<quint32>& read) { changes.push_back(read); });
        connect(&watch, &GameWatch::unreadable, &reports, [&](const QString& why) { reasons << why; });
        watch.start();
        QTRY_COMPARE(changes.size(), 1);
        QVERIFY(reasons.isEmpty());
        lichii.quit();
        QTRY_VERIFY(!reasons.isEmpty());
        QCOMPARE(reasons.front(), "The game stopped answering.");
        lichii.start({ ElsewhereAt });
        QTRY_COMPARE(changes, (std::vector<std::vector<quint32>>{ { 1 }, { 1 } }));
    }

    // The tracker reads more values than the bridge takes ranges in one request.
    void readsALongshotGameThroughItsBridge() {
        const Tracker tracker;
        const std::vector<FakeValue> game = TrackerGame(
            tracker, { { MenuState.name, Murmur3("None") }, { "PouchData.Item_Longshot.StockNum", 1 } });
        FakeLongshot longshot(game);
        std::vector<quint32> held;
        for (const FakeValue& value : game) {
            held.push_back(value.type == String64 ? Murmur3(value.text) : value.value);
        }
        QCOMPARE(GameValues(longshot.channel(), "Longshot").read(tracker.values()), held);
    }

    void readsAPerActorKeyThroughLongshotsBridge() {
        FakeLongshot longshot(
            { { "13609975487234437568", Key, 0 }, { "Found", Bool, 1 }, { "341792603838029977", Key, 1 } });
        GameValues game(longshot.channel(), "Longshot");
        const std::vector<SavedValue> wanted = {
            { "13609975487234437568", Key }, { "Found", Bool }, { "341792603838029977", Key }
        };
        QCOMPARE(game.read(wanted), (std::vector<quint32>{ 0, 1, 1 }));
        longshot.set("13609975487234437568", 1);
        QCOMPARE(game.read(wanted), (std::vector<quint32>{ 1, 1, 1 }));
    }

    void aLongshotThatServesNoMemorySaysHowToStartIt() {
        FakeLongshot longshot({ { "Found", Bool, 1 } });
        longshot.serveNoMemory();
        QCOMPARE(Refusal(longshot.channel(), "Longshot"),
                 "Longshot does not let Kaepora read the game. Start it with Play.");
    }

    void aLongshotWithoutTheGameWhereKaeporaKnowsItSaysToUpdateKaepora() {
        FakeLongshot longshot({}, {});
        QCOMPARE(Refusal(longshot.channel(), "Longshot"),
                 "This Longshot is newer than Kaepora knows. Check for a new version of Kaepora.");
    }

    void aWatchSaysALongshotGameIsStartingUntilItAnswers() {
        std::vector<std::vector<quint32>> changes;
        QStringList reasons;
        QObject reports;
        FakeLongshot longshot({ { "Found", Bool, 1 } });
        longshot.holdConnections();
        GameWatch watch(longshot.channel(), "Longshot", { { "Found", Bool } });
        connect(&watch, &GameWatch::changed, &reports,
                [&](const std::vector<quint32>& read) { changes.push_back(read); });
        connect(&watch, &GameWatch::unreadable, &reports, [&](const QString& why) { reasons << why; });
        watch.start();
        QTRY_VERIFY_WITH_TIMEOUT(!reasons.isEmpty(), StartingWait);
        QCOMPARE(reasons.front(), "The game is starting.");
        QVERIFY(changes.empty());
        longshot.serve();
        QTRY_COMPARE_WITH_TIMEOUT(changes, (std::vector<std::vector<quint32>>{ { 1 } }), StartingWait);
    }
};

QTEST_GUILESS_MAIN(GameValuesTest)

#include "game_values_test.moc"
