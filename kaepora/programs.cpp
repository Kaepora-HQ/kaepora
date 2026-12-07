#include "programs.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

constexpr char GameId[] = "0400486024DEC000";

#ifndef Q_OS_WIN
QString XdgFolder(const char* variable, const char* inHome) {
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
    const QString file = QDir(XdgFolder("XDG_CONFIG_HOME", ".config")).filePath("fritchii/qt-config.ini");
#endif
    QSettings settings(file, QSettings::IniFormat);
    const bool tracking = settings.value("SeenAddOns/tracking").toString() == "true";
    const bool seen = Lists(settings, "SeenAddOns", "seen", "s");
    const bool disabled = Lists(settings, "DisabledAddOns", "disabled", "d");
    // Qt parses a group of the file when a value in it is first asked for, so the status holds only after the reads.
    return settings.status() == QSettings::NoError && tracking && (!seen || disabled);
}
#endif

std::span<const Program> Programs() {
    static const Program programs[] = {
        { "Lichii", ModsFolder{ "lichii", "Open folder → Mods", std::nullopt },
          EmulatorProgram{ { "lichii*.AppImage", "lichii.app" },
                           { "lichii-updater.exe", "io.github.zortos293.lichii.desktop" } },
          Reads::DebugServer },
#ifndef Q_OS_MACOS
        // Fritchii, Longshot and Triforce have no build for macOS. Fritchii's Windows release holds a lichii.exe that
        // starts the fritchii.exe beside it.
        { "Fritchii",
          ModsFolder{ "fritchii", "Open Mod Data Location",
                      ModSwitch{ "Configure Game", "Add Folder", FritchiiKeepsKaeporaOff } },
          EmulatorProgram{ { "fritchii.exe", "fritchii*.AppImage" },
                           { "fritchii.exe", "io.github.frizti.fritchii.desktop" } },
          Reads::DebugServer },
        { "Longshot", LongshotProfile{}, LongshotBuilder{}, Reads::ControlBridge },
        { "Triforce", TriforceFolder{}, TriforceGame{}, Reads::ControlBridge },
#endif
    };
    return programs;
}

QString ModsFolder::folder() const {
#ifdef Q_OS_WIN
    const QDir data(qEnvironmentVariable("APPDATA"));
#else
    const QDir data(XdgFolder("XDG_DATA_HOME", ".local/share"));
#endif
    const QString load = data.filePath(dataFolder + "/load");
    return QFileInfo(load).isDir() ? QDir(load).filePath(GameId) : QString();
}

bool ModsFolder::is(const QString& folder) const {
    const QString own = this->folder();
    return !folder.isEmpty() && !own.isEmpty() && QDir(folder) == QDir(own);
}

template <typename Fits>
static const Program* OnlyOne(Fits fits) {
    const std::span<const Program> programs = Programs();
    return std::ranges::count_if(programs, fits) == 1 ? &*std::ranges::find_if(programs, fits) : nullptr;
}

// The program comes before the mods folder: a player who pressed Play chose it, while the folder may be one it never
// reads. Its own name comes before the files beside it, since one folder often holds both emulators' AppImages.
const Program& ProgramOfClues(const QString& emulator, const QString& modsFolder, bool longshotFound,
                              bool triforceFound) {
    const QFileInfo file(emulator);
    const auto named = [&](const Program& one) {
        const auto* program = std::get_if<EmulatorProgram>(&one.start);
        return program != nullptr && QDir::match(program->programNames, file.fileName());
    };
    const auto beside = [&](const Program& one) {
        const auto* program = std::get_if<EmulatorProgram>(&one.start);
        return program != nullptr && !emulator.isEmpty() &&
               !file.dir().entryList(program->besideFiles, QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty();
    };
    const Program* const clues[] = {
        OnlyOne(named),
        OnlyOne(beside),
        OnlyOne([&](const Program& one) {
            const auto* own = std::get_if<ModsFolder>(&one.seeds);
            return own != nullptr && own->is(modsFolder);
        }),
        OnlyOne([](const Program& one) {
            const auto* own = std::get_if<ModsFolder>(&one.seeds);
            return own != nullptr && !own->folder().isEmpty();
        }),
        OnlyOne([&](const Program& one) {
            return std::holds_alternative<LongshotBuilder>(one.start)
                       ? longshotFound
                       : std::holds_alternative<TriforceGame>(one.start) && triforceFound;
        }),
    };
    const auto told = std::ranges::find_if(clues, [](const Program* one) { return one != nullptr; });
    return told != std::end(clues) ? **told : Programs().front();
}

QString BridgeName(const QString& program, const QString& folder) {
    const QString name = QString("kaepora-%1-%2").arg(
        program.toLower(), QCryptographicHash::hash(folder.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
#ifdef Q_OS_WIN
    return name;
#else
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/" + name + ".sock";
#endif
}

bool IsNamedForTheGame(const QString& folder) {
    return QFileInfo(folder).fileName() == GameId;
}
