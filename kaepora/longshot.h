#pragma once

#include <QProcessEnvironment>
#include <QString>

#include <optional>
#include <variant>

// What Longshot's list of mods says of the Kaepora folder in the profile.
enum class KaeporaMod {
    // Longshot loads none of it.
    Off,
    // Longshot loads its files, and its code waits for the player to accept it.
    CodeAsks,
    // Longshot loads its files, and its accepted code is not in the game as it is built now.
    BuildDue,
    // Longshot loads it whole.
    Loads,
};

// The Kaepora folder in the profile, as Longshot's list of mods has it.
struct KaeporaFolder {
    KaeporaMod mod;
    // The profile's own list names it, so Longshot's command takes it out. A folder it does not name is Kaepora's
    // alone.
    bool listed;
};

// Every command Kaepora runs names the profile, so it acts on the profile the window shows.
struct LongshotFound {
    // Longshot's builder, the program that plays a profile.
    QString builder;
    // The folder and the name of the profile it plays.
    QString profile;
    QString name;
    // The profile names a game file that is there.
    bool hasGame;
    // None when the profile holds no Kaepora folder.
    std::optional<KaeporaFolder> kaepora;
};

enum class LongshotMissing { NotFound, TooOld, Newer };

using Longshot = std::variant<LongshotMissing, LongshotFound>;

// The builder the player chose, else the one the Longshot Launcher plays its profile with. Empty when there is none.
QString FindLongshot(const QString& chosen);

// Asks the builder. Blocks.
Longshot AskLongshot(const QString& builder);

// Each runs Longshot's own command and returns its words for why it failed, or nothing.
QString SwitchOnKaepora(const LongshotFound& longshot);
QString RemoveKaepora(const LongshotFound& longshot);

// The bridge Play names and Longshot listens on, for the profile: a socket in the user's runtime folder, which Longshot
// takes only in a folder that no other user can write in, or a named pipe on Windows, whose names every user shares.
QString LongshotBridge(const QString& profile);

// Each starts the builder and returns whether it started. Play builds the game when it must and starts it, and the
// builder shows its own windows while it builds.
bool PlayLongshot(const LongshotFound& longshot, const QProcessEnvironment& environment);
// Longshot's own window that asks the player to accept Kaepora's code.
bool OpenAcceptWindow(const LongshotFound& longshot);
