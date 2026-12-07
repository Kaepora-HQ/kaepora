#pragma once

#include "game_values.h"
#include "tracker.h"

#include "bytes.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QUuid>
#include <QtEndian>

#include <algorithm>
#include <charconv>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct FakeValue {
    std::string_view name;
    ValueType type;
    quint32 value;
    std::string_view text;
};

constexpr quint64 ProgramAt = 0x8027C000;

// The game's values laid out in memory as the game lays them out, served on a thread of its own by a front end: an
// emulator's debug server or Longshot's control bridge. A front end makes its server a child of host on that thread,
// and stops in its destructor.
class FakeGame {
public:
    // Changes the value and leaves its saved copy, so a read of the copy gives the old value.
    void set(std::string_view name, quint32 value) {
        change(name, [&](FakeValue& held) { held.value = value; });
    }

    void set(std::string_view name, std::string_view text) {
        change(name, [&](FakeValue& held) { held.text = text; });
    }

    // As the game starts, until its title (measured in a running game): main's pointer to the manager's slot is main's
    // offset of the slot, before the loader relocates it, and the slot then holds no manager.
    void starting(bool relocated) {
        onItsThread([&] {
            qToLittleEndian(relocated ? slotAt : quint64(0x4e842a8), at(mainAt + 0x4C7E180, 8));
            qToLittleEndian(quint64(0), at(slotAt, 8));
        });
    }

protected:
    explicit FakeGame(std::vector<FakeValue> values) : values(std::move(values)) {
        host.moveToThread(&thread);
        thread.start();
    }

    virtual ~FakeGame() = default;

    void stop() {
        onItsThread([&] { qDeleteAll(host.children()); });
        thread.quit();
        thread.wait();
    }

    void onItsThread(const std::function<void()>& call) {
        QMetaObject::invokeMethod(&host, call, Qt::BlockingQueuedConnection);
    }

    void take(QIODevice* socket, const std::function<QJsonObject(const QJsonObject&)>& answer) {
        QObject::connect(socket, &QIODevice::readyRead, socket, [socket, answer] {
            while (socket->canReadLine()) {
                const QJsonObject request = QJsonDocument::fromJson(socket->readLine()).object();
                QJsonObject reply = answer(request);
                reply["id"] = request["id"];
                socket->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
            }
        });
    }

    char* at(quint64 address, qint64 size) {
        auto region = memory.upper_bound(address);
        if (region == memory.begin()) {
            return nullptr;
        }
        --region;
        const quint64 offset = address - region->first;
        return offset + size <= quint64(region->second.size()) ? region->second.data() + offset : nullptr;
    }

    void layOut(const std::vector<quint64>& programs) {
        memory.clear();
        for (const quint64 program : programs) {
            place(QByteArray::fromHex("010000005c70c4039070c403"), program);
        }
        QByteArray manager(0xC68, 0);
        for (const Table& table : Tables) {
            std::vector<const FakeValue*> held;
            for (const FakeValue& value : values) {
                if (value.type == table.type) {
                    held.push_back(&value);
                }
            }
            // Empty pairs hold an index past the count, as a hash map's do.
            QByteArray pairs(MapCapacity * PairSize, char(0xFF));
            QByteArray entries(table.stride * held.size(), 0);
            for (size_t index = 0; index < held.size(); ++index) {
                const int pair = (index + 1) * MapCapacity / (held.size() + 1);
                qToLittleEndian(Hash(held[index]->name), pairs.data() + pair * PairSize);
                qToLittleEndian(quint32(index), pairs.data() + pair * PairSize + 4);
                char* value = entries.data() + index * table.stride + table.offset;
                write(value, *held[index]);
                write(value + Width(table.type), *held[index]);
            }
            const quint64 entriesAt = place(entries);
            for (size_t index = 0; index < held.size(); ++index) {
                addresses[held[index]->name] = entriesAt + index * table.stride + table.offset;
            }
            char* head = manager.data() + 0x8 + 0x60 * table.slot;
            qToLittleEndian(quint32(held.size()), head + 0x8);
            qToLittleEndian(entriesAt, head + 0x10);
            qToLittleEndian(place(pairs), head + 0x18);
            qToLittleEndian(quint32(MapCapacity), head + 0x24);
        }
        // The per-actor keys: their count, the address of their list, and 16 bytes a key in the order of its number,
        // with its value at +0xC.
        std::vector<const FakeValue*> keys;
        for (const FakeValue& value : values) {
            if (value.type == Key) {
                keys.push_back(&value);
            }
        }
        std::ranges::sort(keys, {}, [](const FakeValue* key) { return KeyNumber(key->name); });
        QByteArray list(0x10 * keys.size(), 0);
        for (size_t index = 0; index < keys.size(); ++index) {
            qToLittleEndian(KeyNumber(keys[index]->name), list.data() + index * 0x10);
            write(list.data() + index * 0x10 + 0xC, *keys[index]);
        }
        const quint64 listAt = place(list);
        for (size_t index = 0; index < keys.size(); ++index) {
            addresses[keys[index]->name] = listAt + index * 0x10 + 0xC;
        }
        qToLittleEndian(quint32(keys.size()), manager.data() + 0xC58);
        qToLittleEndian(listAt, manager.data() + 0xC60);
        QByteArray pointer(8, 0);
        qToLittleEndian(place(manager), pointer.data());
        const QByteArray slot = pointer;
        slotAt = place(slot);
        qToLittleEndian(slotAt, pointer.data());
        if (!programs.empty()) {
            mainAt = programs.front();
            place(pointer, mainAt + 0x4C7E180);
        }
    }

    static QString Hex(quint64 address) {
        return "0x" + QString::number(address, 16);
    }

    QObject host;
    std::map<quint64, QByteArray> memory;
    static constexpr int ReadLimit = 64 * 1024;

private:
    using enum ValueType;

    struct Table {
        ValueType type;
        int slot;
        int stride;
        int offset;
    };
    static constexpr Table Tables[] = {
        { Bool, 0, 0x18, 0x16 }, { Int, 2, 0x28, 0x1C }, { Enum, 6, 0x38, 0x1C }, { String64, 16, 0x108, 0x74 }
    };
    static constexpr int PairSize = 8;
    static constexpr int MapCapacity = 2 * ReadLimit / PairSize;

    quint64 mainAt = 0;
    quint64 slotAt = 0;
    QThread thread;
    std::vector<FakeValue> values;
    quint64 next = 0x2107000000;
    std::map<std::string_view, quint64> addresses;

    static quint32 Hash(std::string_view name) {
        return name.starts_with("0x") ? std::stoul(std::string(name.substr(2)), nullptr, 16) : Murmur3(name);
    }

    static int Width(ValueType type) {
        return type == Bool || type == Key ? 1 : type == String64 ? 64 : 4;
    }

    static quint64 KeyNumber(std::string_view name) {
        quint64 key = 0;
        std::from_chars(name.data(), name.data() + name.size(), key);
        return key;
    }

    void change(std::string_view name, const std::function<void(FakeValue&)>& edit) {
        onItsThread([&] {
            for (FakeValue& held : values) {
                if (held.name == name) {
                    edit(held);
                    write(at(addresses.at(name), Width(held.type)), held);
                }
            }
        });
    }

    quint64 place(const QByteArray& bytes, std::optional<quint64> address = {}) {
        const quint64 start = address.value_or(next);
        memory[start] = bytes;
        next = std::max(next, start + bytes.size() + 0x10000);
        return start;
    }

    static void write(char* bytes, const FakeValue& value) {
        if (value.type == Bool || value.type == Key) {
            *bytes = char(value.value);
        } else if (value.type == String64) {
            *std::ranges::copy(value.text, bytes).out = 0;
        } else {
            qToLittleEndian(value.value, bytes);
        }
    }
};

// An emulator's debug server, on a TCP port of this computer, with main wherever the emulator loaded it.
class FakeLichii final : public FakeGame {
public:
    explicit FakeLichii(std::vector<FakeValue> values, const std::vector<quint64>& programs = { ProgramAt })
        : FakeGame(std::move(values)) {
        onItsThread([&] {
            server = new QTcpServer(&host);
            QObject::connect(server, &QTcpServer::newConnection, server, [this] {
                while (QTcpSocket* socket = server->nextPendingConnection()) {
                    take(socket, [this](const QJsonObject& request) {
                        return answer(request["method"].toString(), request["params"].toObject());
                    });
                }
            });
        });
        start(programs);
    }

    ~FakeLichii() override {
        stop();
    }

    void quit() {
        onItsThread([&] {
            server->close();
            qDeleteAll(server->findChildren<QTcpSocket*>());
        });
    }

    int connections() {
        int open = 0;
        onItsThread([&] {
            for (const QTcpSocket* socket : server->findChildren<QTcpSocket*>()) {
                open += socket->state() == QAbstractSocket::ConnectedState ? 1 : 0;
            }
        });
        return open;
    }

    void start(const std::vector<quint64>& programs) {
        onItsThread([&] {
            layOut(programs);
            server->listen(QHostAddress::LocalHost, port);
            port = server->serverPort();
        });
    }

    GameChannel channel() const {
        return DebugServer{ port };
    }

    quint16 port = 0;

private:
    QTcpServer* server = nullptr;

    static quint64 Address(const QJsonValue& value) {
        return value.toString().toULongLong(nullptr, 16);
    }

    QJsonObject answer(const QString& method, const QJsonObject& params) {
        if (method == "read_memory") {
            const quint64 address = Address(params["address"]);
            const int size = params["size"].toInt();
            if (size < 1 || size > ReadLimit) {
                return { { "error", QString("size must be 1 to %1 bytes").arg(ReadLimit) } };
            }
            const char* bytes = at(address, size);
            if (bytes == nullptr) {
                return { { "error", "guest address " + Hex(address) + " is not mapped" } };
            }
            return { { "result", QJsonObject{ { "hex", QString(QByteArray(bytes, size).toHex()) } } } };
        }
        if (method == "search_memory") {
            const QByteArray pattern = QByteArray::fromHex(params["pattern"].toString().toLatin1());
            const quint64 start = Address(params["start"]);
            const quint64 end = Address(params["end"]);
            const int most = params["max_hits"].toInt();
            QJsonArray hits;
            for (const auto& [first, bytes] : memory) {
                for (qsizetype found = bytes.indexOf(pattern); found != -1; found = bytes.indexOf(pattern, found + 1)) {
                    if (first + found >= start && first + found < end && hits.size() < most) {
                        hits.append(Hex(first + found));
                    }
                }
            }
            // Lichii stops at the last hit asked for, and its search is then not complete.
            return { { "result", QJsonObject{ { "hits", hits }, { "complete", hits.size() < most } } } };
        }
        return { { "error", "unknown method \"" + method + '"' } };
    }
};

// Longshot loads main here at every start.
constexpr quint64 LongshotMain = 0x80020000;

// Longshot's control bridge, on a local socket of a name of its own, as docs/dev/reference/control-bridge.md at
// Longshot v4.0.0 describes it: mem_read_many takes at most 64 ranges and 1 MB, and answers one range as mem_read does.
class FakeLongshot final : public FakeGame {
public:
    // Triforce's game serves the same bridge, with its program at the same address, on the name Play gives it.
    explicit FakeLongshot(std::vector<FakeValue> values, const std::vector<quint64>& programs = { LongshotMain },
                          const QString& bridge = "kaepora-test-bridge-" + QUuid::createUuid().toString(QUuid::Id128))
        : FakeGame(std::move(values)), name(bridge) {
        onItsThread([&] {
            layOut(programs);
            auto* server = new QLocalServer(&host);
            QObject::connect(server, &QLocalServer::newConnection, server, [this, server] {
                while (QLocalSocket* socket = server->nextPendingConnection()) {
                    if (serving) {
                        take(socket, [this](const QJsonObject& request) { return answer(request); });
                    } else {
                        held.push_back(socket);
                    }
                }
            });
            server->listen(name);
        });
    }

    ~FakeLongshot() override {
        stop();
    }

    // A game started without HOS_CONTROL_MEM serves no memory.
    void serveNoMemory() {
        onItsThread([&] { memoryServed = false; });
    }

    // Until the game serves its bridge, the builder holds each client's connection and nothing answers it.
    void holdConnections() {
        onItsThread([&] { serving = false; });
    }

    void serve() {
        onItsThread([&] {
            serving = true;
            for (QLocalSocket* socket : held) {
                if (socket != nullptr) {
                    take(socket, [this](const QJsonObject& request) { return answer(request); });
                    emit socket->readyRead();
                }
            }
            held.clear();
        });
    }

    GameChannel channel() const {
        return ControlBridge{ name };
    }

private:
    static constexpr int MostRanges = 64;
    static constexpr qint64 MostBytes = 1 << 20;

    const QString name;
    std::vector<QPointer<QLocalSocket>> held;
    bool serving = true;
    bool memoryServed = true;

    static QJsonObject Error(const QString& error, const QString& message) {
        return { { "ok", false }, { "error", error }, { "message", message } };
    }

    // A whole JSON number, or a string of decimal digits or 0x hex.
    static quint64 Number(const QJsonValue& value) {
        return value.isString() ? value.toString().toULongLong(nullptr, 0) : quint64(value.toDouble());
    }

    QJsonObject answer(const QJsonObject& request) {
        if (request["cmd"] != "mem_read_many") {
            return Error("unknown_cmd", "no such command");
        }
        if (!memoryServed) {
            return Error("forbidden",
                         "guest memory is off: set HOS_CONTROL_MEM=ro for reads or rw for reads and writes");
        }
        const QJsonArray asked = request["ranges"].toArray();
        if (asked.isEmpty() || asked.size() > MostRanges) {
            return Error("bad_request", QString("1 to %1 ranges").arg(MostRanges));
        }
        qint64 total = 0;
        QJsonArray read;
        for (const QJsonValue& range : asked) {
            const quint64 address = Number(range["addr"]);
            const qint64 size = qint64(Number(range["size"]));
            total += size;
            if (total > MostBytes) {
                return Error("bad_request", QString("at most %1 bytes a request").arg(MostBytes));
            }
            const char* bytes = at(address, size);
            if (bytes == nullptr) {
                return Error("out_of_range", Hex(address) + " is not mapped guest memory");
            }
            read.append(QJsonObject{ { "addr", qint64(address) },
                                     { "size", size },
                                     { "data", QString(QByteArray(bytes, size).toHex()) } });
        }
        QJsonObject reply = asked.size() == 1 ? read[0].toObject() : QJsonObject{ { "ranges", read } };
        reply["ok"] = true;
        reply["format"] = "hex";
        return reply;
    }
};

inline std::vector<FakeValue> TrackerGame(const Tracker& tracker, const std::map<std::string_view, quint32>& held) {
    std::vector<FakeValue> game;
    for (const SavedValue& value : tracker.values()) {
        const auto found = held.find(value.name);
        game.push_back({ value.name, value.type, found != held.end() ? found->second : 0,
                         value.name == Scene.name ? "KokiriForest_Child" : "" });
    }
    return game;
}
