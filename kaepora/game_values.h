#pragma once

#include <QString>

#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

constexpr quint16 DebugServerPort = 21198;

// An emulator's debug server, on a TCP port of this computer.
struct DebugServer {
    quint16 port;
    bool operator==(const DebugServer&) const = default;
};

// Longshot's control bridge: a Unix socket's path, or a Windows named pipe's name.
struct ControlBridge {
    QString name;
    bool operator==(const ControlBridge&) const = default;
};

using GameChannel = std::variant<DebugServer, ControlBridge>;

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

class GameMemory;

// Its calls block.
class GameValues {
public:
    // The name of the program that runs the game goes only into the player's messages.
    GameValues(const GameChannel& channel, const QString& program);
    ~GameValues();

    // A Bool and a per-actor key as 0 or 1, an Int as its 32 bits, an Enum as its choice's hash, and a String64 as its
    // text's hash.
    std::vector<quint32> read(std::span<const SavedValue> values);

private:
    quint64 indexOf(const SavedValue& value, const char* head);
    quint64 keyAt(const SavedValue& value);

    std::unique_ptr<GameMemory> memory;
    struct Indexes {
        quint64 manager;
        std::map<ValueType, std::unordered_map<quint32, quint32>> byHash;
        quint64 keys;
        std::unordered_map<quint64, quint32> byKey;
    } indexes{};
};
