#include "longshot.h"

#include "programs.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

// The builder's command line and answers that Kaepora knows (Longshot v4.0.0, docs/dev/reference/build.md, "Info").
constexpr int Protocol = 2;

// A builder that had not run since the computer started took 12 to 15 s to answer on Windows (measured by the Longshot
// Launcher v2.0.0, which waits 90 s: src/game/builder_cli.rs:24-27).
constexpr int AnswerTime = 90'000;

// The exit status of a builder whose mod command has no tools behind it (docs/dev/reference/build.md, "The mod
// command").
constexpr int NoModTools = 125;

#ifdef Q_OS_WIN
constexpr char BuilderName[] = "Longshot.exe";
#else
constexpr char BuilderName[] = "Longshot.x86_64";
#endif

static QString KaeporaId() {
    return QString("local/") + ModName;
}

static QJsonObject ReadJson(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// Read in the Longshot Launcher's files as v2.0.0 writes them (docs/paths.md) and as it plays a profile's version
// (src/game/versions.rs:238-253 there), and as Longshot's builder picks the launcher's profile
// (builder/crates/build-driver/src/play.rs:390-404 and 455-498 in Longshot v4.0.0). A version the launcher would
// pick by an order of its own is none: another version builds another game.
QString FindLongshot(const QString& chosen) {
    if (QFileInfo(chosen).isFile()) {
        return chosen;
    }
#ifdef Q_OS_WIN
    const QDir local(qEnvironmentVariable("LOCALAPPDATA"));
    const QDir launcher(local.filePath("LongshotLauncher"));
    QDir data(local.filePath("Longshot/data"));
#else
    QDir data(XdgFolder("XDG_DATA_HOME", ".local/share") + "/longshot");
    const QDir launcher(data.filePath("launcher"));
#endif
    const QJsonObject settings = ReadJson(launcher.filePath("launcher-settings.json"));
    if (const QString moved = settings["dataFolder"].toString(); QDir::isAbsolutePath(moved)) {
        data.setPath(moved);
    }
    // The profile it plays: its start-up profile, else the one chosen last, else Default.
    QJsonObject profile;
    for (const QString& id :
         { settings["startupProfile"].toString(), settings["currentProfile"].toString(), QString("default") }) {
        if (const QString file = data.filePath("profiles/" + id + "/profile.json");
            !id.isEmpty() && QFileInfo(file).isFile()) {
            profile = ReadJson(file);
            break;
        }
    }
    // The one version with this value of the key.
    const auto version = [&](const char* key, const QString& value) {
        QStringList found;
        for (const QFileInfo& folder :
             QDir(data.filePath("versions")).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QJsonObject record = ReadJson(folder.filePath() + "/version.json");
            if (const QString builder = folder.filePath() + "/" + BuilderName;
                !value.isEmpty() && record["format"].toInt() == 1 && record[key].toString() == value &&
                QFileInfo(builder).isFile()) {
                found << builder;
            }
        }
        return found.size() == 1 ? found.front() : QString();
    };
    // The version the profile names, by its id or its release, else the library's default.
    if (const QString named = profile["version"].toString(); !named.isEmpty()) {
        const QString byId = version("id", named);
        return byId.isEmpty() ? version("version", named) : byId;
    }
    return version("id", ReadJson(launcher.filePath("library.json"))["default"].toString());
}

struct Answer {
    int status;
    QByteArray out;
};

// None when the builder did not start, crashed or did not answer in time.
static std::optional<Answer> Run(const QString& builder, const QStringList& arguments) {
    QProcess process;
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(builder, arguments);
    if (!process.waitForFinished(AnswerTime) || process.exitStatus() != QProcess::NormalExit) {
        process.kill();
        process.waitForFinished();
        return std::nullopt;
    }
    return Answer{ process.exitCode(), process.readAllStandardOutput() };
}

// The line of JSON that holds the key. The builder prints events before its answer.
static QJsonObject LineWith(const std::optional<Answer>& answer, const char* key) {
    for (const QByteArray& line : answer ? answer->out.split('\n') : QByteArrayList()) {
        if (const QJsonObject object = QJsonDocument::fromJson(line).object(); object.contains(key)) {
            return object;
        }
    }
    return {};
}

static std::optional<KaeporaMod> KaeporaModOf(const QJsonValue& row) {
    const QString code = row["build"]["code"].toString();
    return !row["on"].toBool()                 ? std::optional(KaeporaMod::Off)
           : code == "asks"                    ? std::optional(KaeporaMod::CodeAsks)
           : code == "waits"                   ? std::optional(KaeporaMod::BuildDue)
           : code == "none" || code == "built" ? std::optional(KaeporaMod::Loads)
                                               : std::nullopt;
}

// The builder's mod command on the profile.
static QStringList Mod(const LongshotFound& longshot, const char* output, const QStringList& words) {
    return QStringList{ "mod", "--profile", longshot.profile, "--output", output } + words;
}

// Read in Longshot v4.0.0: info's answer (builder/crates/longshot-builder/src/info.rs:1-21) and the profile's list of
// mods with what each will do (game/crates/modtool/src/cmd/state.rs:71-91), where an entry whose folder is gone is
// "missing" (state.rs:282-291). A mod of the emulators' layout loads its files while its code waits
// (game/crates/api/src/loader/mod.rs:1058-1060).
Longshot AskLongshot(const QString& builder) {
    const std::optional<Answer> asked = Run(builder, { "info", "--output", "json" });
    const QJsonObject info = asked && asked->status == 0 ? LineWith(asked, "protocol") : QJsonObject();
    const int protocol = info["protocol"].toInt();
    if (protocol > Protocol) {
        return LongshotMissing::Newer;
    }
    if (protocol < Protocol || !info["capabilities"]["builder"].toArray().contains("mod")) {
        return LongshotMissing::TooOld;
    }
    const QJsonValue profile = info["profile"];
    const QJsonValue game = info["game"]["exists"];
    if (!profile["dir"].isString() || !game.isBool()) {
        return LongshotMissing::Newer;
    }
    LongshotFound found{ builder, profile["dir"].toString(), profile["name"].toString(), game.toBool(), std::nullopt };
    // A profile's file need not name it.
    if (found.name.isEmpty()) {
        found.name = QFileInfo(found.profile).fileName();
    }

    const std::optional<Answer> listed = Run(builder, Mod(found, "json", { "installed" }));
    if (listed && listed->status == NoModTools) {
        return LongshotMissing::TooOld;
    }
    const QJsonObject mods = LineWith(listed, "command");
    if (!mods["ok"].toBool() || mods["result"]["format"].toInt() != 1) {
        return LongshotMissing::Newer;
    }
    for (const QJsonValue& row : mods["result"]["mods"].toArray()) {
        if (row["id"].toString() == KaeporaId() && row["state"].toString() != "missing") {
            const std::optional<KaeporaMod> mod = KaeporaModOf(row);
            if (!mod) {
                return LongshotMissing::Newer;
            }
            found.kaepora = KaeporaFolder{ *mod, row["in_profile"].toBool() };
        }
    }
    return found;
}

static QString ChangeKaeporaMod(const LongshotFound& longshot, const char* command) {
    const QJsonObject done =
        LineWith(Run(longshot.builder, Mod(longshot, "json", { command, KaeporaId() })), "command");
    if (done["ok"].toBool()) {
        return {};
    }
    const QString why = done["error"]["text"].toString();
    return why.isEmpty() ? "Longshot gave no answer Kaepora understands." : why;
}

QString SwitchOnKaepora(const LongshotFound& longshot) {
    return ChangeKaeporaMod(longshot, "enable");
}

QString RemoveKaepora(const LongshotFound& longshot) {
    return ChangeKaeporaMod(longshot, "remove");
}

QString LongshotBridge(const QString& profile) {
    const QString name =
        "kaepora-longshot-" + QCryptographicHash::hash(profile.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
#ifdef Q_OS_WIN
    return name;
#else
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/" + name + ".sock";
#endif
}

bool PlayLongshot(const LongshotFound& longshot, const QProcessEnvironment& environment) {
    QProcess play;
    play.setProgram(longshot.builder);
    play.setArguments({ "play", "--profile", longshot.profile, "--output", "user" });
    play.setProcessEnvironment(environment);
    return play.startDetached();
}

bool OpenAcceptWindow(const LongshotFound& longshot) {
    return QProcess::startDetached(longshot.builder, Mod(longshot, "user", { "allow", KaeporaId() }));
}
