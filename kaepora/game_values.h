#pragma once

#include <QJsonObject>
#include <QTcpSocket>

#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

constexpr quint16 DebugServerPort = 21198;

enum class ValueType { Bool, Int, Enum, String64, Key };

struct SavedValue {
    // Or, for a value the game names nowhere, 0x and its hash in eight hex digits. A per-actor key's name is its 64-bit
    // number in decimal, the hash of the placed actor it belongs to.
    std::string name;
    ValueType type;
};

// what() is a sentence a player can read.
struct GameUnreadable : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The game holds no value of a name asked for.
struct NoSuchValue : GameUnreadable {
    using GameUnreadable::GameUnreadable;
};

// Its calls block.
class GameValues {
public:
    // Reads the game through the emulator's debug server on this port. The emulator's name goes only into the player's
    // messages.
    GameValues(quint16 port, const QString& emulator);

    // A Bool and a per-actor key as 0 or 1, an Int as its 32 bits, an Enum as its choice's hash, and a String64 as its
    // text's hash.
    std::vector<quint32> read(std::span<const SavedValue> values);

private:
    GameUnreadable garbled() const;
    QJsonObject call(const QString& method, const QJsonObject& params);
    QByteArray readMemory(quint64 address, qsizetype size);
    quint64 indexOf(const SavedValue& value, const char* head);
    quint64 keyAt(const SavedValue& value);

    const std::string emulator;
    QTcpSocket socket;
    int lastId = 0;
    quint64 program;
    struct Indexes {
        quint64 manager;
        std::map<ValueType, std::unordered_map<quint32, quint32>> byHash;
        quint64 keys;
        std::unordered_map<quint64, quint32> byKey;
    } indexes{};
};
