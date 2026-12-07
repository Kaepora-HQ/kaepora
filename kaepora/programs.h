#pragma once

#include <QString>
#include <QStringList>

#include <optional>
#include <span>
#include <variant>

// The folder that holds the seed in use, in an emulator's mods folder or in a Longshot profile's mods.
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

using SeedPlace = std::variant<ModsFolder, LongshotProfile>;

struct EmulatorProgram {
    // Names a program a player chooses can have that only this emulator's releases use.
    QStringList programNames;
    // Names of files that only this emulator's releases unpack beside its program.
    QStringList besideFiles;
};

struct LongshotBuilder {};

using Starter = std::variant<EmulatorProgram, LongshotBuilder>;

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
// Longshot when it is found.
const Program& ProgramOfClues(const QString& emulator, const QString& modsFolder, bool longshotFound);

// An emulator loads a game's mods only from the folder named for the game's id, wherever its load folder is.
bool IsNamedForTheGame(const QString& folder);

#ifndef Q_OS_WIN
// The XDG folder its variable names, else the one in the home folder. A variable that is not an absolute path is
// ignored, as the XDG spec says.
QString XdgFolder(const char* variable, const char* inHome);
#endif
