#pragma once

#include <QString>
#include <QStringList>

#include <optional>
#include <span>
#include <variant>

// The folder that holds the seed in use, in the mods folder of the program played with.
constexpr char ModName[] = "Kaepora";

// How an emulator that starts a new mod switched off says whether the Kaepora folder is on.
struct ModSwitch {
    // The game's menu entry, in the emulator's own words, that opens the list where the player turns a mod on.
    QString settingsMenu;
    // The emulator's own words for the button that adds a folder of games, for a player it shows no game.
    QString addGames;
    // True when the emulator's settings say it will not load the Kaepora folder in its mods folder. False when they
    // say it will, and when there are none that Kaepora can read.
    bool (*keepsKaeporaOff)();
};

struct ModsFolder {
    // Its data folder's name: in %APPDATA% on Windows, and in XDG_DATA_HOME or ~/.local/share elsewhere.
    QString dataFolder;
    // The game's menu entry, in the emulator's own words, that opens its mods folder.
    QString modsMenu;
    // None for an emulator that loads every mod in its mods folder.
    std::optional<ModSwitch> modSwitch;

    // The folder it loads this game's mods from. Empty when it is not found on this computer: its load folder is
    // missing.
    QString folder() const;
    bool is(const QString& folder) const;
};

struct LongshotProfile {};

struct TriforceFolder {};

using SeedPlace = std::variant<ModsFolder, LongshotProfile, TriforceFolder>;

struct EmulatorProgram {
    // Names a program a player chooses can have that only this emulator's releases use.
    QStringList programNames;
    // Names of files that only this emulator's releases unpack beside its program.
    QStringList besideFiles;
};

struct LongshotBuilder {};

struct TriforceGame {};

using Starter = std::variant<EmulatorProgram, LongshotBuilder, TriforceGame>;

// How the tracker and the checks window read the game, which Play asks the program to serve.
enum class Reads { DebugServer, ControlBridge };

struct Program {
    QString name;
    SeedPlace seeds;
    Starter start;
    Reads reads;
};

// The programs with a build for this operating system, the default first.
std::span<const Program> Programs();

// The program these clues point to, for a player who has not picked one. An emulator's clue comes first, then
// Longshot or Triforce when only one of them is found.
const Program& ProgramOfClues(const QString& emulator, const QString& modsFolder, bool longshotFound,
                              bool triforceFound);

// The control bridge Play names for the program's game whose seeds go into the folder: a socket in the user's runtime
// folder, which Longshot and Triforce take only in a folder that no other user can write in, or a named pipe on
// Windows, whose names every user shares. Triforce counts a game folder as one user's (host/hos_instance.h).
QString BridgeName(const QString& program, const QString& folder);

// An emulator loads a game's mods only from the folder named for the game's id, wherever its load folder is.
bool IsNamedForTheGame(const QString& folder);

#ifndef Q_OS_WIN
// The XDG folder its variable names, else the one in the home folder. A variable that is not an absolute path is
// ignored, as the XDG spec says.
QString XdgFolder(const char* variable, const char* inHome);
#endif
