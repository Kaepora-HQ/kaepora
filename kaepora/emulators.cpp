#include "emulators.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <algorithm>

constexpr char GameId[] = "0400486024DEC000";

#ifndef Q_OS_WIN
// Lichii and Fritchii ignore an XDG variable that is not an absolute path, as the XDG spec says.
static QString Xdg(const char* variable, const char* inHome) {
    const QString set = qEnvironmentVariable(variable);
    return QDir::isAbsolutePath(set) ? set : QDir::home().filePath(inHome);
}
#endif

#ifndef Q_OS_MACOS
// Whether one of Fritchii's lists of add-ons holds the Kaepora folder for this game. Each list is an array of games,
// each game with its id and an array of names.
static bool Lists(QSettings& settings, const QString& list, const QString& names, const QString& name) {
    const quint64 game = QString(GameId).toULongLong(nullptr, 16);
    bool listed = false;
    const int games = settings.beginReadArray(list);
    for (int i = 0; i < games; ++i) {
        settings.setArrayIndex(i);
        if (settings.value("title_id").toULongLong() == game) {
            const int count = settings.beginReadArray(names);
            for (int j = 0; j < count; ++j) {
                settings.setArrayIndex(j);
                listed = listed || settings.value(name).toString() == ModName;
            }
            settings.endArray();
        }
    }
    settings.endArray();
    return listed;
}

// Fritchii puts a mod folder it has not seen for a game on the game's disabled list and on its list of mods seen. The
// player turns it on in the game's Add-Ons, which takes it off the disabled list. Settings of a Fritchii that does not
// track the mods it has seen say nothing of what it will do.
static bool FritchiiKeepsKaeporaOff() {
#ifdef Q_OS_WIN
    const QString file = QDir(qEnvironmentVariable("APPDATA")).filePath("fritchii/config/qt-config.ini");
#else
    const QString file = QDir(Xdg("XDG_CONFIG_HOME", ".config")).filePath("fritchii/qt-config.ini");
#endif
    QSettings settings(file, QSettings::IniFormat);
    const bool tracking = settings.value("SeenAddOns/tracking").toString() == "true";
    const bool seen = Lists(settings, "SeenAddOns", "seen", "s");
    const bool disabled = Lists(settings, "DisabledAddOns", "disabled", "d");
    // Qt parses a group of the file when a value in it is first asked for, so the status holds only after the reads.
    return settings.status() == QSettings::NoError && tracking && (!seen || disabled);
}
#endif

std::span<const Emulator> Emulators() {
    static const Emulator emulators[] = {
        { "Lichii",
          "lichii",
          "Open folder → Mods",
          std::nullopt,
          { "lichii*.AppImage", "lichii.app" },
          { "lichii-updater.exe", "io.github.zortos293.lichii.desktop" } },
#ifndef Q_OS_MACOS
        // Fritchii has no build for macOS. Its Windows release holds a lichii.exe that starts the fritchii.exe beside
        // it.
        { "Fritchii",
          "fritchii",
          "Open Mod Data Location",
          ModSwitch{ "Configure Game", "Add Folder", FritchiiKeepsKaeporaOff },
          { "fritchii.exe", "fritchii*.AppImage" },
          { "fritchii.exe", "io.github.frizti.fritchii.desktop" } },
#endif
    };
    return emulators;
}

QString Emulator::modsFolder() const {
#ifdef Q_OS_WIN
    const QDir data(qEnvironmentVariable("APPDATA"));
#else
    const QDir data(Xdg("XDG_DATA_HOME", ".local/share"));
#endif
    const QString load = data.filePath(dataFolder + "/load");
    return QFileInfo(load).isDir() ? QDir(load).filePath(GameId) : QString();
}

bool Emulator::isModsFolder(const QString& folder) const {
    const QString own = modsFolder();
    return !folder.isEmpty() && !own.isEmpty() && QDir(folder) == QDir(own);
}

// The one emulator that fits, or none when both or neither do.
template <typename Fits>
static const Emulator* OnlyOne(Fits fits) {
    const std::span<const Emulator> emulators = Emulators();
    return std::ranges::count_if(emulators, fits) == 1 ? &*std::ranges::find_if(emulators, fits) : nullptr;
}

// The program comes before the mods folder: a player who pressed Play chose it, while the folder may be one it never
// reads. Its own name comes before the files beside it, since one folder often holds both emulators' AppImages.
const Emulator& EmulatorOfClues(const QString& program, const QString& modsFolder) {
    const QFileInfo file(program);
    const auto named = [&](const Emulator& one) { return QDir::match(one.programNames, file.fileName()); };
    const auto beside = [&](const Emulator& one) {
        return !program.isEmpty() &&
               !file.dir().entryList(one.besideFiles, QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty();
    };
    const Emulator* const clues[] = {
        OnlyOne(named),
        OnlyOne(beside),
        OnlyOne([&](const Emulator& one) { return one.isModsFolder(modsFolder); }),
        OnlyOne([](const Emulator& one) { return !one.modsFolder().isEmpty(); }),
    };
    const auto told = std::ranges::find_if(clues, [](const Emulator* one) { return one != nullptr; });
    return told != std::end(clues) ? **told : Emulators().front();
}

bool IsNamedForTheGame(const QString& folder) {
    return QFileInfo(folder).fileName() == GameId;
}
