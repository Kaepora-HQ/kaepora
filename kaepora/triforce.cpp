#include "triforce.h"

#include "programs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>
#endif

// The game's program in a folder that holds a game, by Triforce's names for it (Triforce v0.9.3.1,
// launcher/Logic/Game.cs, FindExe). A folder Setup built on Linux holds the game in bin, and beside it a script named
// triforce that opens the launcher.
static QString GameIn(const QString& folder) {
#ifdef Q_OS_WIN
    const QStringList programs = { "Triforce.exe" };
#else
    const QStringList programs = { "bin/triforce", "triforce" };
#endif
    const QDir game(folder);
    if (folder.isEmpty() || !QFileInfo(game.filePath("image.bin")).isFile()) {
        return {};
    }
    const auto found = std::ranges::find_if(
        programs, [&](const QString& program) { return QFileInfo(game.filePath(program)).isFile(); });
    return found != programs.end() ? game.filePath(*found) : QString();
}

// The folder of Triforce's last good build, as it records it (launcher/Logic/Platform/Settings.cs): a value in the
// registry on Windows, and on Linux the last out= line of its builder.ini. RegGetValueW opens the key only to query
// it and makes no key that is missing. Qt's QSettings opens a native key for writing even to read a value, and makes
// the key when it is missing.
static QString RecordedFolder() {
#ifdef Q_OS_WIN
    constexpr wchar_t Key[] = L"Software\\Triforce";
    constexpr wchar_t Value[] = L"GameFolder";
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, Key, Value, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS) {
        return {};
    }
    std::wstring folder(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, Key, Value, RRF_RT_REG_SZ, nullptr, folder.data(), &size) != ERROR_SUCCESS) {
        return {};
    }
    return QString::fromWCharArray(folder.c_str());
#else
    QFile record(XdgFolder("XDG_CONFIG_HOME", ".config") + "/triforce/builder.ini");
    QString folder;
    for (const QByteArray& line : record.open(QIODevice::ReadOnly) ? record.readAll().split('\n') : QByteArrayList()) {
        if (line.startsWith("out=")) {
            folder = QString::fromUtf8(line.sliced(4));
        }
    }
    return folder;
#endif
}

// The game keeps its files in its program's folder, or in the folder above when the program is in a bin folder there
// (host/hos_paths.h).
QString FindTriforce(const QString& chosen) {
    const QFileInfo program(chosen);
    QString folder =
        QFileInfo(program.dir().filePath("image.bin")).isFile() ? program.path() : QFileInfo(program.path()).path();
    if (!program.isFile() || GameIn(folder).isEmpty()) {
        folder = RecordedFolder();
    }
    return GameIn(folder).isEmpty() ? QString() : QDir::cleanPath(QFileInfo(folder).absoluteFilePath());
}

// Triforce loads its mods in the order of their names, with ASCII letters' case ignored, and the last to hold a file
// wins it (host/mods.c, mod_cmp), but a file of ~Link colors gives way to another mod's (link_colors_path). A mod whose
// name starts with - or _ is switched off.
bool TriforceLoadsInPlaceOfTheSeed(const QString& mod) {
    return !mod.startsWith('-') && !mod.startsWith('_') && mod != "~Link colors" &&
           mod.toUtf8().toLower() > QByteArray(ModName).toLower();
}

// The game asks about a new version of Triforce unless HOOKSHOT_NO_UPDATE_CHECK is set (host/hos_update.c). On Linux
// HOS_LOG_FILE keeps the game's log in its folder wherever its output goes (host/hos_main.c).
bool PlayTriforce(const QString& folder, QProcessEnvironment environment) {
#ifndef Q_OS_WIN
    environment.insert("HOS_LOG_FILE", "1");
#endif
    QProcess game;
    game.setProgram(GameIn(folder));
    game.setWorkingDirectory(folder);
    game.setProcessEnvironment(environment);
    return game.startDetached();
}
