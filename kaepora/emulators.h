#pragma once

#include <QString>
#include <QStringList>

#include <optional>
#include <span>

// The folder in the mods folder that holds the seed in use.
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

struct Emulator {
    QString name;
    // Its data folder's name: in %APPDATA% on Windows, and in XDG_DATA_HOME or ~/.local/share elsewhere.
    QString dataFolder;
    // The game's menu entry, in the emulator's own words, that opens its mods folder.
    QString modsMenu;
    // None for an emulator that loads every mod in its mods folder.
    std::optional<ModSwitch> modSwitch;
    // Names a program a player chooses can have that only this emulator's releases use.
    QStringList programNames;
    // Names of files that only this emulator's releases unpack beside its program.
    QStringList besideFiles;

    // The folder it loads this game's mods from. Empty when it is not found on this computer: its load folder is
    // missing.
    QString modsFolder() const;
    bool isModsFolder(const QString& folder) const;
};

// The emulators with a build for this operating system, the default first.
std::span<const Emulator> Emulators();

// The emulator these clues point to, for a player who has not picked one.
const Emulator& EmulatorOfClues(const QString& program, const QString& modsFolder);

// An emulator loads a game's mods only from the folder named for the game's id, wherever its load folder is.
bool IsNamedForTheGame(const QString& folder);
