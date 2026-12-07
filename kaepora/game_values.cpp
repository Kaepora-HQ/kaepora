#include "game_values.h"

#include "bytes.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTcpSocket>
#include <QtEndian>

#include <algorithm>
#include <charconv>
#include <format>

// main's first 12 bytes in version 1.1.1.
constexpr char ProgramStart[] = "010000005c70c4039070c403";

// [[main + ManagerGlobal]] is the game data manager. It holds one table per type, 0x60 bytes apart from manager + 0x8,
// each with its entry count at +0x8, its entries at +0x10, a map of (hash, index) pairs at +0x18 and the map's capacity
// at +0x24.
constexpr quint64 ManagerGlobal = 0x4C7E180;
constexpr quint64 TableSpacing = 0x60;
constexpr qsizetype TableHeadSize = 0x28;

struct Table {
    ValueType type;
    quint64 slot;
    quint64 stride;
    quint64 offset;
    qsizetype width;
};

constexpr Table Tables[] = { { ValueType::Bool, 0, 0x18, 0x16, 1 },
                             { ValueType::Int, 2, 0x28, 0x1C, 4 },
                             { ValueType::Enum, 6, 0x38, 0x1C, 4 },
                             { ValueType::String64, 16, 0x108, 0x74, 64 } };
constexpr qsizetype TablesSize = TableSpacing * std::ranges::max(Tables, {}, &Table::slot).slot + TableHeadSize;

// The manager + KeysHead holds the count of the per-actor keys and, 8 bytes on, the address of their list: KeySize bytes
// a key, in the order of its 64-bit number, which comes first, with its value's byte at KeyValue. Count and address
// stay put while the game runs, and a load or a new game changes the values in place (measured in a running game).
constexpr quint64 KeysHead = 0xC58;
constexpr qsizetype KeySize = 0x10;
constexpr quint64 KeyValue = 0xC;

// The largest table, Bool, holds 11,292 values and the key list 11,660, so no map or list of the game's has 2^20.
constexpr quint32 MostEntries = 1 << 20;

// How long a call waits for an answer. The longest call, a debug server's search, ends after 2 seconds.
constexpr int Timeout = 5000;

constexpr char Unreached[] = "Kaepora cannot reach the game. Start it with Play.";
constexpr char Starting[] = "The game is starting.";

namespace {
// The program answered a read with an error, as it does for memory the game has not mapped.
struct Refused : GameUnreadable {
    using GameUnreadable::GameUnreadable;
};

struct Range {
    quint64 address;
    qsizetype size;
};
} // namespace

static quint32 Hash(const std::string& name) {
    return name.starts_with("0x") ? std::stoul(name.substr(2), nullptr, 16) : Murmur3(name);
}

static QString Hex(quint64 address) {
    return "0x" + QString::number(address, 16);
}

class GameMemory {
public:
    virtual ~GameMemory() = default;

    std::vector<QByteArray> read(std::span<const Range> ranges) {
        std::vector<QByteArray> read(ranges.size());
        std::vector<Range> asked;
        std::vector<size_t> of;
        qsizetype bytes = 0;
        const auto ask = [&] {
            const std::vector<QByteArray> held = readEach(asked);
            if (held.size() != asked.size()) {
                throw garbled();
            }
            for (size_t piece = 0; piece < asked.size(); ++piece) {
                if (held[piece].size() != asked[piece].size) {
                    throw garbled();
                }
                read[of[piece]] += held[piece];
            }
            asked.clear();
            of.clear();
            bytes = 0;
        };
        for (size_t range = 0; range < ranges.size(); ++range) {
            for (qsizetype offset = 0; offset < ranges[range].size; offset += mostBytes) {
                const qsizetype piece = std::min(mostBytes, ranges[range].size - offset);
                if (asked.size() == mostRanges || bytes + piece > mostBytes) {
                    ask();
                }
                asked.push_back({ ranges[range].address + offset, piece });
                of.push_back(range);
                bytes += piece;
            }
        }
        if (!asked.empty()) {
            ask();
        }
        return read;
    }

    QByteArray read(quint64 address, qsizetype size) {
        const Range range{ address, size };
        return read(std::span(&range, 1)).front();
    }

    quint64 main = 0;

protected:
    GameMemory(std::string program, size_t mostRanges, qsizetype mostBytes)
        : program(std::move(program)), mostRanges(mostRanges), mostBytes(mostBytes) {
    }

    GameUnreadable garbled() const {
        return GameUnreadable(program + " gave an answer Kaepora does not understand.");
    }

    QJsonObject call(QIODevice& socket, QJsonObject request, const char* unanswered) {
        const int id = ++lastId;
        request["id"] = id;
        socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
        while (!socket.canReadLine()) {
            if (!socket.waitForReadyRead(Timeout)) {
                throw GameUnreadable(id == 1 ? unanswered : "The game stopped answering.");
            }
        }
        const QJsonObject reply = QJsonDocument::fromJson(socket.readLine()).object();
        if (reply["id"].toInt() != id) {
            throw garbled();
        }
        return reply;
    }

    const std::string program;

private:
    // The bytes of each range, in one request.
    virtual std::vector<QByteArray> readEach(std::span<const Range> ranges) = 0;

    const size_t mostRanges;
    const qsizetype mostBytes;
    int lastId = 0;
};

namespace {
// Finds main by its first bytes, between where the emulators load it, and reads a range a call: the debug server
// answers each at once.
class DebugServerMemory : public GameMemory {
public:
    DebugServerMemory(quint16 port, std::string name) : GameMemory(std::move(name), 1, ReadLimit) {
        socket.connectToHost(QHostAddress::LocalHost, port);
        if (!socket.waitForConnected(Timeout)) {
            throw GameUnreadable(Unreached);
        }
        const QJsonObject search = call("search_memory", { { "pattern", ProgramStart },
                                                           { "regions", "all" },
                                                           { "start", Hex(ProgramFrom) },
                                                           { "end", Hex(ProgramTo) },
                                                           { "max_hits", 2 } });
        const QJsonArray hits = search["hits"].toArray();
        if (hits.size() > 1) {
            throw GameUnreadable(
                std::format("Kaepora finds the game twice in {}'s memory and cannot tell which one runs.", program));
        }
        if (!search["complete"].toBool()) {
            throw GameUnreadable(program + " was too busy to look for the game.");
        }
        if (hits.isEmpty()) {
            throw GameUnreadable(std::format("{0} runs another game, or another version of this one. Kaepora works "
                                             "only with version 1.1.1, which {0} shows as 1.1.1 or 2.0.0.",
                                             program));
        }
        bool ok = false;
        main = hits[0].toString().toULongLong(&ok, 16);
        if (!ok) {
            throw garbled();
        }
    }

private:
    static constexpr quint64 ProgramFrom = 0x80000000;
    static constexpr quint64 ProgramTo = 0x82000000;
    // The most bytes the debug server returns from one read.
    static constexpr qsizetype ReadLimit = 64 * 1024;

    QJsonObject call(const QString& method, const QJsonObject& params) {
        const QJsonObject reply = GameMemory::call(socket, { { "method", method }, { "params", params } }, Unreached);
        if (reply.contains("error")) {
            throw Refused(program + " could not read the game: " + reply["error"].toString().toStdString());
        }
        return reply["result"].toObject();
    }

    std::vector<QByteArray> readEach(std::span<const Range> ranges) override {
        const Range& range = ranges.front();
        const QJsonObject read = call("read_memory", { { "address", Hex(range.address) }, { "size", range.size } });
        return { QByteArray::fromHex(read["hex"].toString().toLatin1()) };
    }

    QTcpSocket socket;
};

// Longshot loads main at the same place at every start. Each request waits for the game's next controller read, so the
// ranges go in as few requests as the bridge takes (Longshot v4.0.0, docs/dev/reference/control-bridge.md).
class ControlBridgeMemory : public GameMemory {
public:
    ControlBridgeMemory(const QString& bridge, std::string name) : GameMemory(std::move(name), 64, 1 << 20) {
        socket.connectToServer(bridge);
        if (!socket.waitForConnected(Timeout)) {
            throw GameUnreadable(Unreached);
        }
        main = Main;
        QByteArray start;
        try {
            start = read(Main, sizeof ProgramStart / 2);
        } catch (const Refused&) {
        }
        if (start != QByteArray::fromHex(ProgramStart)) {
            throw GameUnreadable(
                std::format("This {} is newer than Kaepora knows. Check for a new version of Kaepora.", program));
        }
    }

private:
    static constexpr quint64 Main = 0x80020000;

    std::vector<QByteArray> readEach(std::span<const Range> ranges) override {
        QJsonArray asked;
        for (const Range& range : ranges) {
            asked.append(QJsonObject{ { "addr", Hex(range.address) }, { "size", range.size } });
        }
        // The builder takes a client at once, and the game answers once it serves.
        const QJsonObject reply = call(socket, { { "cmd", "mem_read_many" }, { "ranges", asked } }, Starting);
        const QString error = reply["error"].toString();
        if (error == "forbidden") {
            throw GameUnreadable(program + " does not let Kaepora read the game. Start it with Play.");
        }
        if (!reply["ok"].toBool()) {
            const std::string why = program + " could not read the game: " + reply["message"].toString().toStdString();
            if (error == "out_of_range") {
                throw Refused(why);
            }
            throw GameUnreadable(why);
        }
        // One range is answered as mem_read answers it.
        const QJsonArray held = asked.size() == 1 ? QJsonArray{ reply } : reply["ranges"].toArray();
        std::vector<QByteArray> read;
        for (const QJsonValue& range : held) {
            read.push_back(QByteArray::fromHex(range["data"].toString().toLatin1()));
        }
        return read;
    }

    QLocalSocket socket;
};
} // namespace

GameValues::GameValues(const GameChannel& channel, const QString& program) {
    const std::string name = program.toStdString();
    if (const auto* server = std::get_if<DebugServer>(&channel)) {
        memory = std::make_unique<DebugServerMemory>(server->port, name);
    } else {
        memory = std::make_unique<ControlBridgeMemory>(std::get<ControlBridge>(channel).name, name);
    }
}

GameValues::~GameValues() = default;

std::vector<quint32> GameValues::read(std::span<const SavedValue> values) {
    const auto pointer = [this](quint64 address) {
        return qFromLittleEndian<quint64>(memory->read(address, 8).constData());
    };
    // From the boot until the title, main's pointer to the manager leads nowhere the program can read (measured in a
    // running game): main's offset of the manager's slot until the loader relocates it, then a slot that holds no
    // manager.
    quint64 manager = 0;
    QByteArray tables;
    try {
        manager = pointer(pointer(memory->main + ManagerGlobal));
        tables = memory->read(manager + 0x8, TablesSize);
    } catch (const Refused&) { throw GameUnreadable(Starting); }
    if (manager != indexes.manager) {
        indexes = { manager, {} };
    }
    std::vector<Range> ranges;
    for (const SavedValue& value : values) {
        if (value.type == ValueType::Key) {
            ranges.push_back({ keyAt(value), 1 });
            continue;
        }
        const Table& table = *std::ranges::find(Tables, value.type, &Table::type);
        const char* head = tables.constData() + TableSpacing * table.slot;
        const quint64 entry = qFromLittleEndian<quint64>(head + 0x10) + indexOf(value, head) * table.stride;
        ranges.push_back({ entry + table.offset, table.width });
    }
    const std::vector<QByteArray> held = memory->read(ranges);
    std::vector<quint32> read;
    for (size_t index = 0; index < values.size(); ++index) {
        const char* bytes = held[index].constData();
        const ValueType type = values[index].type;
        read.push_back(type == ValueType::Bool || type == ValueType::Key ? bytes[0] != 0
                       : type == ValueType::String64                     ? Murmur3(bytes)
                                                                         : qFromLittleEndian<quint32>(bytes));
    }
    return read;
}

quint64 GameValues::indexOf(const SavedValue& value, const char* head) {
    std::unordered_map<quint32, quint32>& index = indexes.byHash[value.type];
    if (index.empty()) {
        const quint32 count = qFromLittleEndian<quint32>(head + 0x8);
        const quint32 capacity = qFromLittleEndian<quint32>(head + 0x24);
        if (capacity >= MostEntries) {
            throw GameUnreadable("The game's values are not where version 1.1.1 keeps them.");
        }
        const QByteArray pairs = memory->read(qFromLittleEndian<quint64>(head + 0x18), capacity * 8);
        for (quint32 pair = 0; pair < capacity; ++pair) {
            const quint32 at = qFromLittleEndian<quint32>(pairs.constData() + pair * 8 + 4);
            if (at < count) {
                index.emplace(qFromLittleEndian<quint32>(pairs.constData() + pair * 8), at);
            }
        }
    }
    const auto found = index.find(Hash(value.name));
    if (found == index.end()) {
        throw NoSuchValue("The game holds no value named " + value.name + ".");
    }
    return found->second;
}

quint64 GameValues::keyAt(const SavedValue& value) {
    if (indexes.byKey.empty()) {
        const QByteArray head = memory->read(indexes.manager + KeysHead, 0x10);
        const quint32 count = qFromLittleEndian<quint32>(head.first(4).constData());
        if (count >= MostEntries) {
            throw GameUnreadable("The game's values are not where version 1.1.1 keeps them.");
        }
        indexes.keys = qFromLittleEndian<quint64>(head.sliced(8).constData());
        const QByteArray list = memory->read(indexes.keys, count * KeySize);
        for (quint32 at = 0; at < count; ++at) {
            indexes.byKey.emplace(qFromLittleEndian<quint64>(list.constData() + at * KeySize), at);
        }
    }
    quint64 key = 0;
    std::from_chars(value.name.data(), value.name.data() + value.name.size(), key);
    const auto found = indexes.byKey.find(key);
    if (found == indexes.byKey.end()) {
        throw NoSuchValue("The game holds no value named " + value.name + ".");
    }
    return indexes.keys + found->second * KeySize + KeyValue;
}
