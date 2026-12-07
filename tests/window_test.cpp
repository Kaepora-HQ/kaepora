// End-to-end test of the window. It makes real seeds in this process, from the game file in KAEPORA_GAME_NUP, and
// compares them with what kaepora-make-seed, in KAEPORA_MAKE_SEED, makes in a process of its own.
#include "bytes.h"
#include "colors.h"
#include "compression.h"
#include "game_file.h"
#include "generator/seed_code.h"
#include "kaepora/color_choices.h"
#include "kaepora/game_values.h"
#include "kaepora/checks_window.h"
#include "kaepora/tracker_window.h"
#include "tests/fake_game.h"
#include "kaepora/window.h"
#include "materials.h"
#include "new_actor.h"
#include "pictures.h"
#include "program_patch.h"
#include "size_table.h"
#include "version.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDirListing>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHelpEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslSocket>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QTest>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <tuple>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

using Files = QMap<QString, QByteArray>;

constexpr char LatestPath[] = "/Kaepora-HQ/kaepora/releases/latest/download/latest.json";
constexpr char ReleasePage[] = "https://github.com/Kaepora-HQ/kaepora/releases/tag/v99.0.0";

static QByteArray Latest(const QString& version, const QString& page = ReleasePage) {
    return QJsonDocument(QJsonObject{ { "version", version }, { "url", page } }).toJson();
}

static QByteArray Answer(const QByteArray& status, const QByteArray& body, const QByteArray& headers = {}) {
    return "HTTP/1.1 " + status + "\r\n" + headers + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" +
           body;
}

static QByteArray Ok(const QByteArray& body) {
    return Answer("200 OK", body);
}

// What GitHub sends Qt for a release file that does not exist.
static const QByteArray NotFound = Answer("404 Not Found", R"({"error":"Not Found"})");

// GitHub's first redirect for the newest release's file, to the same file under the release's tag.
static const QByteArray ToTheTag =
    Answer("302 Found", {}, "Location: https://github.com/Kaepora-HQ/kaepora/releases/download/v99.0.0/latest.json\r\n");

static Files FilesIn(const QString& folder) {
    Files files;
    for (const auto& file :
         QDirListing(folder, QDirListing::IteratorFlag::FilesOnly | QDirListing::IteratorFlag::Recursive)) {
        QFile data(file.filePath());
        if (data.open(QIODevice::ReadOnly)) {
            files.insert(QDir(folder).relativeFilePath(file.filePath()), data.readAll());
        }
    }
    return files;
}

static QByteArray Read(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The words a player reads in a tooltip.
static QString TipText(const QString& tip) {
    QTextDocument document;
    document.setHtml(tip);
    return document.toPlainText().trimmed();
}

static QJsonObject ReadJson(const QString& path) {
    return QJsonDocument::fromJson(Read(path)).object();
}

static QString Hex(const Rgb& color) {
    return QColor(color.red, color.green, color.blue).name();
}

// A color in linear light, as sRGB.
static Rgb Srgb(const std::array<float, 3>& linear) {
    std::array<uint8_t, 3> channels{};
    for (size_t channel = 0; channel < channels.size(); ++channel) {
        const double value = linear[channel];
        channels[channel] =
            uint8_t(std::lround(255 * (value <= 0.0031308 ? 12.92 * value : 1.055 * std::pow(value, 1 / 2.4) - 0.055)));
    }
    return { channels[0], channels[1], channels[2] };
}

static const ColorEntry& Entry(std::string_view id) {
    return *std::ranges::find(ColorEntries(), id, &ColorEntry::id);
}

static ColorChoices EveryEntryAt(ColorChoice choice) {
    ColorChoices choices;
    for (const ColorEntry& entry : ColorEntries()) {
        choices[entry.id].choice = choice;
    }
    return choices;
}

static bool Near(const Rgb& color, const Rgb& expected, int off) {
    return std::abs(color.red - expected.red) <= off && std::abs(color.green - expected.green) <= off &&
           std::abs(color.blue - expected.blue) <= off;
}

// The mean color of the written picture's texels where the game's are in the band, each showing as much as the game's.
static Rgb WrittenMean(const Picture& game, Picture written, const Band& band) {
    for (size_t texel = 0; texel < written.rgba.size(); texel += 4) {
        const Rgb color{ uint8_t(game.rgba[texel]), uint8_t(game.rgba[texel + 1]), uint8_t(game.rgba[texel + 2]) };
        written.rgba[texel + 3] = InBand(band, color) ? game.rgba[texel + 3] : char(0);
    }
    return MeanColor(written, { .hue = { 0, 360 }, .saturation = { 0, 1 }, .value = { 0, 1 } });
}

// A port no program listens on.
static quint16 ClosedPort() {
    QTcpServer closed;
    closed.listen(QHostAddress::LocalHost);
    return closed.serverPort();
}

// Where a seed keeps the skip of scenes, its one piece of code.
static QString SkipFile() {
    return QString("exefs/%1.ips").arg(QLatin1StringView(PatchedBuildId));
}

static void Write(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(data);
    }
}

// Stands in for GitHub as Qt's proxy for this process. An HTTPS request opens a tunnel to it with CONNECT, and it
// answers over TLS with a certificate for github.com that this process trusts.
class FakeGitHub : public QTcpServer {
public:
    QByteArray answer;
    int requests = 0;
    // Runs when the request for latest.json arrives, before its answer goes out.
    std::function<void()> requested;

    explicit FakeGitHub(const QString& folder) {
        // An RSA key, since Qt's Schannel backend, the one Windows uses, can serve only an RSA or a DSA key. macOS
        // trusts a server's certificate only when it names the server's use. The key is left unencrypted with -nodes,
        // since macOS's own openssl, LibreSSL, does not know OpenSSL 3's -noenc.
        QProcess openssl;
        openssl.start("openssl", { "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=github.com",
                                   "-addext", "subjectAltName=DNS:github.com", "-addext",
                                   "extendedKeyUsage=serverAuth", "-keyout", folder + "/github.key", "-out",
                                   folder + "/github.pem" });
        if (!openssl.waitForFinished() || openssl.exitCode() != 0) {
            qFatal("openssl made no certificate: %s", openssl.readAllStandardError().constData());
        }
        certificate = QSslCertificate(Read(folder + "/github.pem"));
        key = QSslKey(Read(folder + "/github.key"), QSsl::Rsa);
        listen(QHostAddress::LocalHost);
        QNetworkProxy::setApplicationProxy({ QNetworkProxy::HttpProxy, serverAddress().toString(), serverPort() });
        QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
        tls.addCaCertificate(certificate);
        QSslConfiguration::setDefaultConfiguration(tls);
    }

protected:
    void incomingConnection(qintptr descriptor) override {
        auto* socket = new QSslSocket(this);
        socket->setSocketDescriptor(descriptor);
        socket->setLocalCertificate(certificate);
        socket->setPrivateKey(key);
        connect(socket, &QSslSocket::readyRead, socket, [this, socket] {
            // A request ends with an empty line.
            if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n")) {
                return;
            }
            const QByteArray request = socket->readAll();
            const bool offline = answer.isEmpty();
            if (!socket->isEncrypted() && offline) {
                socket->disconnectFromHost();
            } else if (!socket->isEncrypted()) {
                socket->write("HTTP/1.1 200 Connection established\r\n\r\n");
                socket->startServerEncryption();
            } else {
                ++requests;
                const bool latest = request.startsWith(QByteArray("GET ") + LatestPath + ' ');
                if (latest && requested) {
                    requested();
                }
                socket->write(latest ? answer : NotFound);
            }
        });
    }

private:
    QSslCertificate certificate;
    QSslKey key;
};

class WindowTest : public QObject {
    Q_OBJECT

public:
    explicit WindowTest(const QString& temporaryHome) : home(temporaryHome), mods(home + "/mods"), github(home) {
        QDesktopServices::setUrlHandler("https", this, "openUrl");
    }

    ~WindowTest() override {
        QDesktopServices::unsetUrlHandler("https");
    }

    Q_INVOKABLE void openUrl(const QUrl& url) {
        opened << url;
    }

private:
    // Making a seed takes about a second and a half.
    static constexpr int MakeTimeout = 60'000;
    static constexpr int NoRequestWait = 1000;

    const QString game = qEnvironmentVariable("KAEPORA_GAME_NUP");
    const QString library = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/kaepora/seeds";
    // On Windows Qt reads the home folder from the system, not from HOME, so QDir::home() is the real profile, which
    // every run of the test program shares.
    const QString home;
    const QString mods;
    FakeGitHub github;
    QList<QUrl> opened;
    // The port the window's trackers read the game on: a closed one, unless a test runs a fake game.
    quint16 lichiiPort = 0;
    std::unique_ptr<Window> window;

    QPushButton* button(const QString& text) const {
        for (QPushButton* button : window->findChildren<QPushButton*>()) {
            if (button->window() == window.get() && button->isVisible() && button->text() == text) {
                return button;
            }
        }
        return nullptr;
    }

    QTreeWidget* list() const {
        return window->findChild<QTreeWidget*>();
    }

    QStringList listed(int column = 0) const {
        QStringList texts;
        for (int row = 0; row < list()->topLevelItemCount(); ++row) {
            texts << list()->topLevelItem(row)->text(column);
        }
        return texts;
    }

    bool shows(const QString& text) const {
        const QLabel* found = label(text);
        return found != nullptr && found->isVisible();
    }

    QStringList texts() const {
        QStringList texts;
        for (const QLabel* label : window->findChildren<QLabel*>()) {
            if (label->isVisible()) {
                texts << label->text();
            }
        }
        return texts;
    }

    QLabel* label(const QString& text) const {
        for (QLabel* label : window->findChildren<QLabel*>()) {
            if (label->text() == text) {
                return label;
            }
        }
        return nullptr;
    }

    QTreeWidgetItem* entry(const QString& seed) const {
        for (int row = 0; row < list()->topLevelItemCount(); ++row) {
            if (list()->topLevelItem(row)->text(0).split(' ').front() == seed) {
                return list()->topLevelItem(row);
            }
        }
        return nullptr;
    }

    QStringList buttonTexts(const QMessageBox* box) const {
        QStringList texts;
        for (const QAbstractButton* button : box->buttons()) {
            texts << button->text();
        }
        texts.sort();
        return texts;
    }

    QMessageBox* box() const {
        for (QMessageBox* box : window->findChildren<QMessageBox*>()) {
            if (box->isVisible()) {
                return box;
            }
        }
        return nullptr;
    }

    // Types the seed and presses "Create seed". True once the window has made it.
    bool create(const QString& seed) {
        seedBox()->clear();
        QTest::keyClicks(seedBox(), seed);
        return pressCreate();
    }

    bool pressCreate() {
        QPushButton* create = button("Create seed");
        create->click();
        return !create->isEnabled() && shows("Creating seed…") &&
               QTest::qWaitFor([&] { return create->isEnabled(); }, MakeTimeout);
    }

    // Presses "Use this seed" on the seed selected. True once the window has put it in use or refused.
    bool use() {
        QPushButton* use = button("Use this seed");
        use->click();
        return QTest::qWaitFor([&] { return use->isEnabled(); }, MakeTimeout);
    }

    QCheckBox* checkBox(const QString& text) const {
        for (QCheckBox* box : window->findChildren<QCheckBox*>()) {
            if (box->window() == window.get() && box->text() == text) {
                return box;
            }
        }
        return nullptr;
    }

    // The files of the mod in use, under its romfs folder.
    Files inUse() const {
        return FilesIn(mods + "/Kaepora/romfs");
    }

    static QWidget* trackerWindow() {
        const QWidgetList windows = QApplication::topLevelWidgets();
        const auto found = std::ranges::find_if(windows, [](const QWidget* window) {
            return window->isVisible() && window->windowTitle() == "Kaepora Tracker";
        });
        return found == windows.end() ? nullptr : *found;
    }

    static QTreeWidget* checksList() {
        const QWidgetList windows = QApplication::topLevelWidgets();
        const auto found = std::ranges::find_if(windows, [](const QWidget* window) {
            return window->isVisible() && window->windowTitle() == "Kaepora Checks";
        });
        return found == windows.end() ? nullptr : (*found)->findChild<QTreeWidget*>();
    }

    static QStringList checksAreas() {
        QStringList areas;
        for (int row = 0; row < checksList()->topLevelItemCount(); ++row) {
            areas << checksList()->topLevelItem(row)->text(0);
        }
        return areas;
    }

    // Each place is taken by the chest IsTreasureBoxOpen.<its number in the list, from 1>.
    void putChecksInLibrary(const QString& seed, const std::string& area, const std::vector<std::string>& places) {
        putInLibrary(seed, KAEPORA_VERSION, {});
        nlohmann::ordered_json listed = nlohmann::ordered_json::array();
        nlohmann::ordered_json log = nlohmann::ordered_json::parse(Read(library + "/" + seed + "/spoiler.json"));
        for (size_t at = 0; at < places.size(); ++at) {
            const nlohmann::ordered_json chest = { { "bool", std::format("IsTreasureBoxOpen.{}", at + 1) } };
            listed.push_back({ { "name", places[at] }, { "taken", nlohmann::ordered_json::array({ chest }) } });
            log["locations"][places[at]] = "Hover Boots";
        }
        const nlohmann::ordered_json checks = {
            { "areas",
              nlohmann::ordered_json::array(
                  { { { "name", area }, { "scenes", nlohmann::ordered_json::array() }, { "places", listed } } }) }
        };
        Write(library + "/" + seed + "/checks.json", QByteArray::fromStdString(checks.dump()));
        Write(library + "/" + seed + "/spoiler.json", QByteArray::fromStdString(log.dump()));
    }

    static QWidget* checksWindow() {
        return checksList() == nullptr ? nullptr : checksList()->window();
    }

    QDialog* dialog() const {
        for (QDialog* dialog : window->findChildren<QDialog*>()) {
            if (dialog->isVisible() && dialog->windowTitle() == "Seed settings") {
                return dialog;
            }
        }
        return nullptr;
    }

    QPushButton* dialogButton(const QString& text) const {
        for (QPushButton* button : dialog()->findChildren<QPushButton*>()) {
            if (button->text() == text) {
                return button;
            }
        }
        return nullptr;
    }

    QCheckBox* dungeon(const QString& name) const {
        for (QCheckBox* box : dialog()->findChildren<QCheckBox*>()) {
            if (box->text() == name) {
                return box;
            }
        }
        return nullptr;
    }

    QList<QCheckBox*> skipBoxes() const {
        QList<QCheckBox*> boxes;
        for (QGroupBox* group : dialog()->findChildren<QGroupBox*>()) {
            auto* form = qobject_cast<QFormLayout*>(group->layout());
            for (int row = 0; group->title() == "Start" && row < form->rowCount(); ++row) {
                if (qobject_cast<QLabel*>(form->itemAt(row, QFormLayout::LabelRole)->widget())->text() == "Skip") {
                    QLayout* column = form->itemAt(row, QFormLayout::FieldRole)->layout();
                    for (int index = 0; index < column->count(); ++index) {
                        boxes << qobject_cast<QCheckBox*>(column->itemAt(index)->widget());
                    }
                }
            }
        }
        return boxes;
    }

    QCheckBox* skipBox(const QString& name) const {
        for (QCheckBox* box : skipBoxes()) {
            if (box->text() == name) {
                return box;
            }
        }
        return nullptr;
    }

    // The control of the row with the label, of the type asked: "Songs" labels a choice under "Shuffle" and a list
    // under "Start".
    template <typename Control>
    Control* labeled(const QString& label) const {
        for (QLabel* text : dialog()->findChildren<QLabel*>()) {
            if (auto* control = qobject_cast<Control*>(text->buddy()); text->text() == label && control != nullptr) {
                return control;
            }
        }
        return nullptr;
    }

    QComboBox* choice(const QString& label) const {
        return labeled<QComboBox>(label);
    }

    QLabel* rowLabel(const QString& text) const {
        for (QLabel* label : dialog()->findChildren<QLabel*>()) {
            if (label->text() == text) {
                return label;
            }
        }
        return nullptr;
    }

    QPushButton* listButton(const QString& label) const {
        return labeled<QPushButton>(label);
    }

    QPushButton* itemsToStartWith() const {
        return listButton("Items");
    }

    QPushButton* songsToStartWith() const {
        return listButton("Songs");
    }

    QDialog* openList(const QString& title) const {
        for (QDialog* dialog : window->findChildren<QDialog*>()) {
            if (dialog->isVisible() && dialog->windowTitle() == title) {
                return dialog;
            }
        }
        return nullptr;
    }

    QDialog* startWithDialog() const {
        return openList("Start with");
    }

    // Qt deletes a closed list later. Deleting it now keeps its boxes out of the settings dialog's children.
    void closeList(const QString& title, const QString& text) {
        for (QPushButton* button : openList(title)->findChildren<QPushButton*>()) {
            if (button->text() == text) {
                button->click();
                break;
            }
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    void closeStartWith(const QString& text) {
        closeList("Start with", text);
    }

    // The choice of an open list's row.
    QComboBox* listRow(const QString& title, const QString& row) const {
        for (QLabel* text : openList(title)->findChildren<QLabel*>()) {
            if (text->text() == row) {
                return qobject_cast<QComboBox*>(text->buddy());
            }
        }
        return nullptr;
    }

    QComboBox* stepsOf(const QString& item) const {
        return listRow("Start with", item);
    }

    void startWith(const QStringList& names, const QMap<QString, QString>& steps = {}) {
        itemsToStartWith()->click();
        for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
            box->setChecked(names.contains(box->text()));
        }
        for (const auto& [item, step] : steps.asKeyValueRange()) {
            stepsOf(item)->setCurrentText(step);
        }
        closeStartWith("OK");
    }

    // Ticks the named songs whose boxes a player can tick, and unticks the others.
    void startWithSongs(const QStringList& names) {
        songsToStartWith()->click();
        for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
            if (box->isEnabled()) {
                box->setChecked(names.contains(box->text()));
            }
        }
        closeStartWith("OK");
    }

    // SoH's default seed shuffles every gift group but 100 Gold Skulltulas, the Gerudo Pass, Malon's Egg, Zelda's
    // Letter, the ocarinas and the cows, the songs among the song places, the loose items and the dungeon rewards among
    // the places that hand one over, and leaves the shops, the Gold Skulltulas, the Kokiri Sword and Ganon's boss key.
    void expectSohsDefaultShuffles() {
        QCOMPARE(choice("Ganon's boss key")->currentText(), QString("Vanilla"));
        QCOMPARE(choice("Shop goods")->currentText(), QString("Vanilla"));
        QCOMPARE(choice("Gold Skulltulas")->currentText(), QString("Vanilla"));
        QCOMPARE(listButton("Gifts")->text(), QString("7 of 13 groups"));
        listButton("Gifts")->click();
        const QStringList keptByDefault{ "100 Gold Skulltulas", "Gerudo Pass", "Malon's Egg", "Zelda's Letter",
                                         "Ocarinas", "Cows" };
        for (QCheckBox* box : openList("Gifts")->findChildren<QCheckBox*>()) {
            QCOMPARE(box->isChecked(), !keptByDefault.contains(box->text()));
        }
        QCOMPARE(listRow("Gifts", "Deku Scrubs")->currentText(), QString("One Time Rewards"));
        closeList("Gifts", "Cancel");
        QCOMPARE(choice("Songs")->currentText(), QString("Shuffled among themselves"));
        QCOMPARE(choice("Loose items")->currentText(), QString("Shuffled"));
        QCOMPARE(choice("Kokiri Sword")->currentText(), QString("Vanilla"));
        QCOMPARE(choice("Dungeon rewards")->currentText(), QString("Shuffled among themselves"));
    }

    void shuffleGifts(const QStringList& groups, const QString& dekuScrubs = "Vanilla") {
        listButton("Gifts")->click();
        for (QCheckBox* box : openList("Gifts")->findChildren<QCheckBox*>()) {
            box->setChecked(groups.contains(box->text()));
        }
        listRow("Gifts", "Deku Scrubs")->setCurrentText(dekuScrubs);
        closeList("Gifts", "OK");
    }

    // The labels of a group's rows, in order.
    QStringList rows(const QString& title) const {
        QStringList labels;
        for (QGroupBox* group : dialog()->findChildren<QGroupBox*>()) {
            if (group->title() == title) {
                auto* form = qobject_cast<QFormLayout*>(group->layout());
                for (int row = 0; row < form->rowCount(); ++row) {
                    labels << qobject_cast<QLabel*>(form->itemAt(row, QFormLayout::LabelRole)->widget())->text();
                }
            }
        }
        return labels;
    }

    void chooseForestOutKeysInChestsLensNeverNeeded() {
        button("Settings…")->click();
        QVERIFY(dialog() != nullptr);
        dungeon("Forest Temple")->click();
        choice("Small keys")->setCurrentText("Vanilla");
        choice("Lens of Truth")->setCurrentText("Never needed");
    }

    void answer(const QString& text) {
        for (QAbstractButton* answer : box()->buttons()) {
            if (answer->text() == text) {
                answer->click();
            }
        }
    }

    void select(const QString& seed) {
        list()->setCurrentItem(entry(seed));
    }

    static constexpr char TakesTheChoices[] =
        "Seed 7 is in use and takes these choices when this window closes. Restart the game if it is running.";

    QLineEdit* seedBox() const {
        for (QLineEdit* field : window->findChildren<QLineEdit*>()) {
            if (!field->isReadOnly() && field->window() == window.get()) {
                return field;
            }
        }
        return nullptr;
    }

    // A seed in the library as far as the list can tell, without making it.
    void listSeed(const QString& seed) {
        Write(library + "/" + seed + "/romfs/Pack/Other.pack.zs", "other");
        Write(library + "/" + seed + "/spoiler.json", "{}");
    }

    bool showsTheDrawOf(const QString& seed) {
        return std::ranges::all_of(ColorEntries(), [&](const ColorEntry& entry) {
            const ColorEntry& drawn = entry.follows.empty() ? entry : Entry(entry.follows);
            return Shown(showEntry(entry).swatch) == Hex(RandomColor(seed.toStdString(), drawn));
        });
    }

    QLayoutItem* windowField(const QString& label) const {
        auto* form = qobject_cast<QFormLayout*>(window->layout()->itemAt(0)->layout());
        for (int row = 0; row < form->rowCount(); ++row) {
            QLayoutItem* name = form->itemAt(row, QFormLayout::LabelRole);
            if (name != nullptr && qobject_cast<QLabel*>(name->widget())->text() == label) {
                return form->itemAt(row, QFormLayout::FieldRole);
            }
        }
        return nullptr;
    }

    QString colorsLine() const {
        QLayoutItem* row = windowField("Colors");
        return row == nullptr ? QString() : qobject_cast<QLabel*>(row->widget())->text();
    }

    QDialog* colorsWindow() const {
        for (QDialog* dialog : window->findChildren<QDialog*>()) {
            if (dialog->isVisible() && dialog->windowTitle() == "Colors") {
                return dialog;
            }
        }
        return nullptr;
    }

    bool openColors() {
        QPushButton* open = button("Colors…");
        if (open == nullptr) {
            return false;
        }
        open->click();
        return QTest::qWaitFor([&] { return colorsWindow() != nullptr; }, MakeTimeout);
    }

    void closeColors() {
        colorsButton("Close")->click();
    }

    bool randomizeAllColors() {
        if (!openColors()) {
            return false;
        }
        advanced()->setChecked(true);
        colorsButton("Randomize all")->click();
        closeColors();
        return colorsWindow() == nullptr;
    }

    QPushButton* colorsButton(const QString& text) const {
        for (QPushButton* button : colorsWindow()->findChildren<QPushButton*>()) {
            if (button->isVisible() && button->text() == text) {
                return button;
            }
        }
        return nullptr;
    }

    QCheckBox* advanced() const {
        for (QCheckBox* box : colorsWindow()->findChildren<QCheckBox*>()) {
            if (box->text() == "Advanced") {
                return box;
            }
        }
        return nullptr;
    }

    QListWidget* colorGroups() const {
        return colorsWindow()->findChild<QListWidget*>();
    }

    QStringList shownGroups() const {
        QStringList names;
        for (int row = 0; row < colorGroups()->count(); ++row) {
            if (!colorGroups()->item(row)->isHidden()) {
                names << colorGroups()->item(row)->text();
            }
        }
        return names;
    }

    void showGroup(const QString& name) {
        colorGroups()->setCurrentItem(colorGroups()->findItems(name, Qt::MatchExactly).front());
    }

    struct ColorRow {
        QLabel* swatch = nullptr;
        QLabel* name = nullptr;
        QComboBox* choice = nullptr;
        QPushButton* choose = nullptr;
        QCheckBox* lock = nullptr;
    };

    QList<ColorRow> shownRows() const {
        QList<ColorRow> rows;
        for (QComboBox* choice : colorsWindow()->findChildren<QComboBox*>()) {
            if (!choice->isVisible()) {
                continue;
            }
            auto* grid = qobject_cast<QGridLayout*>(choice->parentWidget()->layout());
            int row = 0;
            int column = 0;
            int rowSpan = 0;
            int columnSpan = 0;
            grid->getItemPosition(grid->indexOf(choice), &row, &column, &rowSpan, &columnSpan);
            const auto at = [&](int column) { return grid->itemAtPosition(row, column)->widget(); };
            rows << ColorRow{ qobject_cast<QLabel*>(at(column - 2)), qobject_cast<QLabel*>(at(column - 1)), choice,
                              qobject_cast<QPushButton*>(at(column + 1)), qobject_cast<QCheckBox*>(at(column + 2)) };
        }
        std::ranges::sort(rows, {}, [](const ColorRow& row) { return row.choice->y(); });
        return rows;
    }

    QStringList shownEntries() const {
        QStringList names;
        for (const ColorRow& row : shownRows()) {
            names << row.name->text();
        }
        return names;
    }

    ColorRow colorRow(const ColorEntry& entry) const {
        for (const ColorRow& row : shownRows()) {
            if (row.name->text() == QString::fromStdString(entry.name)) {
                return row;
            }
        }
        return {};
    }

    ColorRow showEntry(const ColorEntry& entry) {
        advanced()->setChecked(true);
        showGroup(QString::fromStdString(entry.group));
        return colorRow(entry);
    }

    static QString Shown(QLabel* swatch) {
        if (!swatch->text().isEmpty()) {
            return swatch->text();
        }
        const QImage picture = swatch->grab().toImage();
        return picture.pixelColor(picture.rect().center()).name();
    }

    void openWithDefaultColors() {
        QSettings().remove("colors");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
    }

    void openWithSeedInUse(const QString& seed) {
        Write(mods + "/Kaepora/seed.txt", seed.toUtf8());
        window = std::make_unique<Window>(lichiiPort);
        window->show();
    }

    void putInLibrary(const QString& seed, const std::string& version, const SeedSettings& settings) {
        QVERIFY(QDir().mkpath(library + "/" + seed + "/romfs"));
        const nlohmann::ordered_json log = { { "kaepora", version },
                                             { "seed", seed.toStdString() },
                                             { "settings", ToJson(settings) } };
        Write(library + "/" + seed + "/spoiler.json", QByteArray::fromStdString(log.dump()));
    }

    void pasteAfterChoosingASeedAndSettings(const QString& copied) {
        QTest::keyClicks(seedBox(), "ZELDA");
        chooseForestOutKeysInChestsLensNeverNeeded();
        dialogButton("OK")->click();
        QGuiApplication::clipboard()->setText(copied);
        button("Paste seed code")->click();
    }

    void expectTheSeedAndTheSettingsChosen() {
        QCOMPARE(seedBox()->text(), QString("ZELDA"));
        const QString chosen = "Forest Temple not shuffled, small keys in their own chests, Lens never needed";
        QVERIFY(shows(chosen));
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows(chosen));
    }

    QString chooseAnEmulatorProgram() {
#ifdef Q_OS_MACOS
        const QString emulator = home + "/Applications/Lichii.app";
        const QString program = emulator + "/Contents/MacOS/lichii-program";
        Write(emulator + "/Contents/Info.plist", R"(<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>lichii-program</string>
<key>CFBundlePackageType</key><string>APPL</string></dict></plist>
)");
#else
        const QString emulator = home + "/lichii";
        const QString program = emulator;
#endif
        Write(program, {});
        QSettings().setValue("emulator", emulator);
        return program;
    }

    void chooseAnEmptyGameFile() {
        Write(home + "/game.nup", {});
        QSettings().setValue("gameFile", home + "/game.nup");
    }

    void leaveOut(const QStringList& dungeons) {
        button("Settings…")->click();
        for (const QString& name : dungeons) {
            dungeon(name)->setChecked(false);
        }
        dialogButton("OK")->click();
    }

    static QString loadFolder(const QString& dataFolder) {
#ifdef Q_OS_WIN
        return QDir(qEnvironmentVariable("APPDATA")).filePath(dataFolder + "/load");
#else
        return QDir::home().filePath(".local/share/" + dataFolder + "/load");
#endif
    }

    static QString gameFolder(const QString& dataFolder) {
        return QDir(loadFolder(dataFolder)).filePath("0400486024DEC000");
    }

    static QString fritchiisSettings() {
#ifdef Q_OS_WIN
        return QDir(qEnvironmentVariable("APPDATA")).filePath("fritchii/config/qt-config.ini");
#else
        return QDir::home().filePath(".config/fritchii/qt-config.ini");
#endif
    }

    // Where the Longshot Launcher keeps its settings, and Longshot's profiles and versions.
    static QString longshotLauncher() {
#ifdef Q_OS_WIN
        return QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("LongshotLauncher");
#else
        return QDir::home().filePath(".local/share/longshot/launcher");
#endif
    }

    static QString longshotData() {
#ifdef Q_OS_WIN
        return QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("Longshot/data");
#else
        return QDir::home().filePath(".local/share/longshot");
#endif
    }

    static QString longshotProfile() {
        return longshotData() + "/profiles/default";
    }

    static QString standInFolder() {
        return qEnvironmentVariable("KAEPORA_LONGSHOT_ANSWERS");
    }

    // What Longshot v4.0.0 answered in a run, cut to what Kaepora reads.
    static QJsonObject longshotSaid(const QString& name) {
        return QJsonDocument::fromJson(fixture("longshot-v4.0.0.json")).object()[name].toObject();
    }

    // Whole or not at all, as the stand-in may be reading the file. Windows refuses to replace a file another program
    // has open, so the write is tried again until it lands.
    static void writeWhole(const QString& path, const QByteArray& data) {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QVERIFY(QTest::qWaitFor([&] {
            QSaveFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
        }));
    }

    static void longshotAnswers(const QString& command, const QJsonObject& answer, int status = 0) {
        writeWhole(standInFolder() + "/" + command + ".out",
                   QJsonDocument(answer).toJson(QJsonDocument::Compact) + "\n");
        writeWhole(standInFolder() + "/" + command + ".status", QByteArray::number(status));
    }

    static void longshotLists(const QString& row) {
        QJsonObject installed = longshotSaid("installed");
        QJsonObject result = installed["result"].toObject();
        QJsonArray mods = result["mods"].toArray();
        mods.append(longshotSaid(row));
        result["mods"] = mods;
        installed["result"] = result;
        longshotAnswers("mod-installed", installed);
    }

    static QJsonObject longshotInfo(const std::function<void(QJsonObject& info)>& change = {},
                                    const QString& profileFolder = longshotProfile()) {
        QJsonObject info = longshotSaid("info");
        QJsonObject profile = info["profile"].toObject();
        profile["dir"] = profileFolder;
        info["profile"] = profile;
        if (change) {
            change(info);
        }
        return info;
    }

    static void installLongshot() {
        const QString version = longshotData() + "/versions/4b6165706f726131";
        Write(longshotLauncher() + "/launcher-settings.json", R"({"format":2,"currentProfile":"default"})");
        Write(longshotProfile() + "/profile.json",
              R"({"v":1,"name":"Default","game":"/game/oot.nup","mods_recorded":1,"version":"4b6165706f726131"})");
        Write(version + "/version.json",
              R"({"format":1,"id":"4b6165706f726131","version":"v4.0.0","build":"default"})");
#ifdef Q_OS_WIN
        const QString builder = version + "/Longshot.exe";
#else
        const QString builder = version + "/Longshot.x86_64";
#endif
        QVERIFY(QDir().mkpath(version));
        QVERIFY(QFile::copy(LONGSHOT_STAND_IN, builder));
        longshotAnswers("info", longshotInfo());
        longshotAnswers("mod-installed", longshotSaid("installed"));
        longshotAnswers("mod-enable", longshotSaid("enable"));
        longshotAnswers("mod-remove", longshotSaid("remove"));
    }

    // Each with the bridge's switches after its arguments.
    static QStringList longshotCallsWithSwitches() {
        QStringList calls;
        for (const QFileInfo& call : QDir(standInFolder() + "/calls").entryInfoList(QDir::Files)) {
            calls << QString::fromUtf8(Read(call.filePath()));
        }
        return calls;
    }

    // The bridge each Play in the profile named, with Longshot's memory served to read only.
    static QStringList bridgesPlayed(const QString& profile) {
        const QString play = "play --profile " + profile + " --output user HOS_CONTROL=";
        const QString readOnly = " HOS_CONTROL_MEM=ro";
        QStringList bridges;
        for (const QString& call : longshotCallsWithSwitches()) {
            if (call.startsWith(play) && call.endsWith(readOnly)) {
                bridges << call.mid(play.size()).chopped(readOnly.size());
            }
        }
        return bridges;
    }

    static QStringList longshotCalls() {
        QStringList calls;
        for (const QString& call : longshotCallsWithSwitches()) {
            calls << call.section(" HOS_CONTROL=", 0, 0);
        }
        return calls;
    }

    static QString longshotNote(const QString& line) {
        return "Kaepora puts seeds in your Longshot profile, Default." + (line.isEmpty() ? QString() : "\n" + line);
    }

    static constexpr char NoTriforce[] = "Kaepora cannot find a Triforce game. Build the game in Triforce first, or "
                                         "choose Triforce's program below.";
    static constexpr char NoSkipsInTriforce[] =
        "Triforce does not skip scenes for you. Skip each one with the button the game shows.";

    QString triforceGame(const QString& name = "Triforce") const {
        return home + "/Games/" + name;
    }

    static QString triforceLine(const QString& folder) {
        return "Kaepora puts seeds in the mods folder of your Triforce game, " + QDir::toNativeSeparators(folder) + ".";
    }

    static QString triforceProgram(const QString& folder) {
#ifdef Q_OS_WIN
        return folder + "/Triforce.exe";
#else
        return folder + "/bin/triforce";
#endif
    }

    static void buildTriforce(const QString& folder) {
        Write(folder + "/image.bin", "image");
        Write(folder + "/triforce", "#!/bin/sh\n");
        QVERIFY(QDir().mkpath(QFileInfo(triforceProgram(folder)).path()));
        QVERIFY(QFile::copy(TRIFORCE_STAND_IN, triforceProgram(folder)));
    }

    void recordTriforce(const QString& folder) const {
        Write(home + "/.config/triforce/builder.ini",
              ("out=" + home + "/Games/Old\nlanguage=en\nout=" + folder + "\n").toUtf8());
    }

    void chooseTriforce(const QString& folder) {
        buildTriforce(folder);
        QSettings().setValue("triforce", triforceProgram(folder));
        QSettings().setValue("playWith", "Triforce");
    }

    static QMap<QString, QString> started(const QString& folder) {
        QMap<QString, QString> values;
        for (const QString& line : QString::fromUtf8(Read(folder + "/started.txt")).split('\n')) {
            values.insert(line.section('=', 0, 0), line.section('=', 1));
        }
        return values;
    }

    // The fixtures are the add-on groups of settings files that Fritchii v6.5 wrote.
    static QByteArray fixture(const QString& name) {
        QFile written(QString(FIXTURES) + "/" + name);
        return written.open(QIODevice::ReadOnly) ? written.readAll() : QByteArray();
    }

    static void writeFritchiisSettings(const QString& name) {
        Write(fritchiisSettings(), fixture(name));
    }

    QComboBox* playWith() const {
        for (QComboBox* choice : window->findChildren<QComboBox*>()) {
            if (choice->window() == window.get() && choice->itemText(0) == "Lichii") {
                return choice;
            }
        }
        return nullptr;
    }

    QString playingWith() const {
        return playWith() == nullptr ? QString() : playWith()->currentText();
    }

    // Seed 7 in the library, with the files its mod holds.
    void putSevenInLibrary() {
        Write(library + "/7/romfs/Pack/Other.pack.zs", "seven");
        Write(library + "/7/" + SkipFile(), QByteArray::fromStdString(ProgramPatch()));
        Write(library + "/7/spoiler.json", "{}");
    }

    QStringList paths() const {
        QStringList paths;
        for (QLineEdit* field : window->findChildren<QLineEdit*>()) {
            paths << field->text();
        }
        return paths;
    }

    QString lineWith(const QString& words) const {
        for (const QString& text : texts()) {
            if (text.contains(words)) {
                return text;
            }
        }
        return {};
    }

    void reopen() {
        window = std::make_unique<Window>(lichiiPort);
        window->show();
    }

    // Picks the emulator in the drop-down with the keyboard, as a person does.
    void pick(const QString& name) {
        QComboBox* choice = playWith();
        const int wanted = choice->findText(name);
        while (choice->currentIndex() != wanted) {
            QTest::keyClick(choice, wanted > choice->currentIndex() ? Qt::Key_Down : Qt::Key_Up);
        }
    }

    // Chooses the file in the dialog the row's Choose… opens.
    void chooseInRow(const QString& label, const QString& path) {
        QTimer::singleShot(0, this, [path] {
            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            dialog->selectFile(path);
            static_cast<QDialog*>(dialog)->accept();
        });
        QLayout* row = windowField(label)->layout();
        qobject_cast<QPushButton*>(row->itemAt(row->count() - 1)->widget())->click();
    }

    // Opens the window with "Check for new versions" as it is by default. True once its request has finished.
    bool openAndAsk(const QByteArray& answer) {
        github.answer = answer;
        QSettings().remove("checkForNewVersions");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QSignalSpy replies(window->findChild<QNetworkAccessManager*>(), &QNetworkAccessManager::finished);
        return replies.wait();
    }

private slots:
    void init() {
        lichiiPort = ClosedPort();
        QDir(library).removeRecursively();
        QDir(mods).removeRecursively();
        QVERIFY(QDir().mkpath(mods));
        for (const char* emulator : { "lichii", "fritchii" }) {
            QDir(loadFolder(emulator)).removeRecursively();
        }
        QFile::remove(fritchiisSettings());
        for (const QString& longshot : { longshotLauncher(), longshotData(), standInFolder() }) {
            QDir(longshot).removeRecursively();
        }
        for (const QString& triforce : { home + "/Games", home + "/.config/triforce" }) {
            QDir(triforce).removeRecursively();
        }
        QSettings settings;
        settings.clear();
        settings.setValue("gameFile", game);
        settings.setValue("modsFolder", mods);
        // The window asks GitHub on every open while this box is ticked. The tests of that tick it.
        settings.setValue("checkForNewVersions", false);
        // With every entry at Vanilla, a seed in use is the seed's own mod. The tests of colors choose Random.
        RememberColors(EveryEntryAt(ColorChoice::Vanilla));
        github.answer = NotFound;
        github.requests = 0;
        github.requested = nullptr;
        opened.clear();
        window = std::make_unique<Window>(lichiiPort);
        window->show();
    }

    void cleanup() {
        window.reset();
    }

    void lichiisModsFolderIsTheDefault() {
        // A fresh Lichii has its load folder, but no folder in it for the game until a mod is put there.
        QVERIFY(QDir().mkpath(loadFolder("lichii")));
        QSettings().remove("modsFolder");
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
        QVERIFY2(paths().contains(gameFolder("lichii")), qPrintable(paths().join(", ")));
    }

    void aModsFolderNotNamedForTheGameSaysLichiiDoesNotLoadIt() {
        const QString line = lineWith("Lichii does not load this game's mods from this folder");
        QVERIFY2(line.contains("right-click the game"), qPrintable(texts().join("\n")));
        QVERIFY(button("Use Lichii's folder") == nullptr);

        const QString portable = home + "/Lichii/user/load/0400486024DEC000";
        QVERIFY(QDir().mkpath(portable));
        QSettings().setValue("modsFolder", portable);
        reopen();
        QVERIFY(paths().contains(portable));
        QVERIFY2(lineWith("Lichii").isEmpty(), qPrintable(texts().join("\n")));
    }

    void anEmptyModsFolderSaysWhereLichiiKeepsIt() {
        QSettings().remove("modsFolder");
        reopen();
        const QString line = lineWith("Choose the folder Lichii loads this game's mods from");
        QVERIFY2(line.contains("right-click the game"), qPrintable(texts().join("\n")));
    }

    void withNoSeedInUseUseLichiisFolderOnlyChangesTheFolder() {
        const QString lichii = gameFolder("lichii");
        Write(lichii + "/Kaepora/seed.txt", "7");
        const Files before = FilesIn(lichii);
        reopen();
        QVERIFY(shows("No seed in use"));
        QVERIFY(!lineWith("Lichii does not load this game's mods from this folder").isEmpty());
        QPushButton* use = button("Use Lichii's folder");
        QVERIFY2(use != nullptr, qPrintable(texts().join("\n")));

        use->click();
        QVERIFY(paths().contains(lichii));
        QVERIFY(!paths().contains(mods));
        QVERIFY2(lineWith("Lichii").isEmpty(), qPrintable(texts().join("\n")));
        QVERIFY(button("Use Lichii's folder") == nullptr);
        QVERIFY(shows("Seed 7 is in use"));
        QCOMPARE(FilesIn(lichii), before);
        reopen();
        QVERIFY(paths().contains(lichii));
    }

    void useLichiisFolderPutsTheSeedInUseThere() {
        chooseAnEmptyGameFile();
        chooseAnEmulatorProgram();
        putSevenInLibrary();
        QVERIFY(QDir().mkpath(loadFolder("lichii")));
        const QString lichii = gameFolder("lichii");
        openWithSeedInUse("7");
        QVERIFY(shows("Seed 7 is in use"));

        button("Use Lichii's folder")->click();
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QVERIFY(paths().contains(lichii));
        QCOMPARE(FilesIn(lichii + "/Kaepora/romfs"), FilesIn(library + "/7/romfs"));
        QCOMPARE(FilesIn(lichii + "/Kaepora/exefs"), FilesIn(library + "/7/exefs"));
        QCOMPARE(listed(), QStringList{ "7 (in use)" });
        QVERIFY(button("Play")->isEnabled());
    }

    // Lichii makes its load folder the first time it runs, which can be while the window is open.
    void lichiisFolderFoundAfterTheWindowOpenedShowsTheButton() {
        listSeed("7");
        QSettings().remove("modsFolder");
        reopen();
        QVERIFY(!lineWith("Choose the folder Lichii loads this game's mods from").isEmpty());
        QVERIFY(button("Use Lichii's folder") == nullptr);

        QVERIFY(QDir().mkpath(loadFolder("lichii")));
        select("7");
        button("Delete")->click();
        answer("Delete");
        QVERIFY2(button("Use Lichii's folder") != nullptr, qPrintable(texts().join("\n")));
    }

    void withOnlyFritchiiFoundTheWindowPlaysWithFritchii() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        QVERIFY(QDir().mkpath(loadFolder("fritchii")));
        QSettings().remove("modsFolder");
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
        QVERIFY2(paths().contains(gameFolder("fritchii")), qPrintable(paths().join(", ")));
    }

    void aKeptModsFolderOfFritchiisPlaysWithFritchii() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        QVERIFY(QDir().mkpath(loadFolder("lichii")));
        QVERIFY(QDir().mkpath(gameFolder("fritchii")));
        QSettings().setValue("modsFolder", gameFolder("fritchii"));
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
    }

    // Fritchii's Windows release holds a lichii.exe that starts the fritchii.exe beside it. Linux players keep both
    // emulators' AppImages in one folder.
    void aKeptProgramOfFritchiisPlaysWithFritchiiOverLichiisFolder() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        QVERIFY(QDir().mkpath(loadFolder("fritchii")));
        QVERIFY(QDir().mkpath(gameFolder("lichii")));
        QSettings().setValue("modsFolder", gameFolder("lichii"));
        Write(home + "/Fritchii-v6.5/fritchii.exe", {});
        Write(home + "/Fritchii-v6.5/lichii.exe", {});
        QSettings().setValue("emulator", home + "/Fritchii-v6.5/lichii.exe");
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
        const QString line = lineWith("This is Lichii's mods folder. Fritchii does not load mods from it");
        QVERIFY2(!line.isEmpty(), qPrintable(texts().join("\n")));
        QVERIFY(button("Use Fritchii's folder") != nullptr);

        Write(home + "/Applications/Fritchii-v6.5-Linux-x86_64.AppImage", {});
        Write(home + "/Applications/lichii-linux-x86_64.AppImage", {});
        QSettings().setValue("emulator", home + "/Applications/Fritchii-v6.5-Linux-x86_64.AppImage");
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
        QSettings().setValue("emulator", home + "/Applications/lichii-linux-x86_64.AppImage");
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
        Write(home + "/Applications/Fritchii.AppImage", {});
        QSettings().setValue("emulator", home + "/Applications/Fritchii.AppImage");
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
    }

    // Lichii can run for the first time on a computer where Fritchii is the emulator played with.
    void aFolderFilledInIsKeptOnceASeedIsInUseThere() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        putSevenInLibrary();
        QVERIFY(QDir().mkpath(loadFolder("fritchii")));
        QSettings().remove("modsFolder");
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
        select("7");
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));

        QVERIFY(QDir().mkpath(loadFolder("lichii")));
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
        QVERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
    }

    void withNoPickChoosingFritchiisProgramPlaysWithFritchii() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        QVERIFY(QDir().mkpath(loadFolder("fritchii")));
        QVERIFY(QDir().mkpath(gameFolder("lichii")));
        QSettings().setValue("modsFolder", gameFolder("lichii"));
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));

        const QString fritchii = home + "/Fritchii-v6.5/fritchii.exe";
        Write(fritchii, {});
        chooseInRow("Emulator (optional)", fritchii);
        QCOMPARE(playingWith(), QString("Fritchii"));
        QVERIFY2(!lineWith("This is Lichii's mods folder. Fritchii does not load mods from it").isEmpty(),
                 qPrintable(texts().join("\n")));
        QVERIFY(button("Use Fritchii's folder") != nullptr);

        const QString lichii = home + "/Applications/lichii-linux-x86_64.AppImage";
        Write(lichii, {});
        chooseInRow("Emulator (optional)", lichii);
        QCOMPARE(playingWith(), QString("Lichii"));
    }

    void aPickStaysWhenTheOtherEmulatorsProgramIsChosen() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        QVERIFY(QDir().mkpath(loadFolder("lichii")));
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
        pick("Fritchii");
        const QString lichii = home + "/Applications/lichii-linux-x86_64.AppImage";
        Write(lichii, {});
        chooseInRow("Emulator (optional)", lichii);
        QCOMPARE(playingWith(), QString("Fritchii"));
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
    }

    void withFritchiiChosenUseFritchiisFolderPutsTheSeedInUseThere() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        chooseAnEmptyGameFile();
        chooseAnEmulatorProgram();
        putSevenInLibrary();
        QVERIFY(QDir().mkpath(loadFolder("fritchii")));
        Write(gameFolder("lichii") + "/Kaepora/seed.txt", "7");
        QSettings().setValue("modsFolder", gameFolder("lichii"));
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
        QVERIFY(shows("Seed 7 is in use"));

        pick("Fritchii");
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
        QVERIFY(paths().contains(gameFolder("lichii")));
        const QString line = lineWith("This is Lichii's mods folder. Fritchii does not load mods from it");
        QVERIFY2(!line.isEmpty(), qPrintable(texts().join("\n")));

        button("Use Fritchii's folder")->click();
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QVERIFY(paths().contains(gameFolder("fritchii")));
        QCOMPARE(FilesIn(gameFolder("fritchii") + "/Kaepora/romfs"), FilesIn(library + "/7/romfs"));
        QCOMPARE(FilesIn(gameFolder("fritchii") + "/Kaepora/exefs"), FilesIn(library + "/7/exefs"));
        QVERIFY2(lineWith("mods").isEmpty(), qPrintable(texts().join("\n")));
        QVERIFY(button("Play")->isEnabled());
    }

    void aSeedFritchiiKeepsOffSaysHowToTurnItOnUntilItIsOn() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        Write(gameFolder("fritchii") + "/Kaepora/seed.txt", "7");
        QSettings().setValue("modsFolder", gameFolder("fritchii"));
        QSettings().setValue("playWith", "Fritchii");
        const QString off = "Fritchii starts a new mod switched off, so the game is not randomized yet. With the game "
                            "closed, right-click it in Fritchii, choose Configure Game, turn on Kaepora, and click OK. "
                            "If Fritchii shows no game, click its Add Folder button and choose the folder that holds "
                            "the game file first.";
        for (const char* fixture : { "fritchii-kaepora-not-seen.ini", "fritchii-kaepora-off.ini" }) {
            writeFritchiisSettings(fixture);
            reopen();
            QVERIFY2(shows(off), qPrintable(QString(fixture) + ": " + texts().join("\n")));
        }

        // Fritchii writes its settings when the player clicks OK, while Kaepora's window is in the background.
        QWidget elsewhere;
        elsewhere.show();
        elsewhere.activateWindow();
        QTRY_VERIFY(!window->isActiveWindow());
        writeFritchiisSettings("fritchii-kaepora-on.ini");
        window->activateWindow();
        QTRY_VERIFY2(!shows(off), qPrintable(texts().join("\n")));
    }

    void withoutFritchiisSettingsNoNoteSaysTheSeedIsOff() {
#ifdef Q_OS_MACOS
        QSKIP("Fritchii has no build for macOS");
#endif
        Write(gameFolder("fritchii") + "/Kaepora/seed.txt", "7");
        QSettings().setValue("modsFolder", gameFolder("fritchii"));
        QSettings().setValue("playWith", "Fritchii");
        reopen();
        QVERIFY(shows("Seed 7 is in use"));
        QVERIFY2(lineWith("switched off").isEmpty(), qPrintable(texts().join("\n")));

        // Fritchii rewrites the file in place, so Kaepora can read one it is still writing.
        Write(fritchiisSettings(), "[SeenAddOns]\ntracking=true\n[DisabledAdd");
        reopen();
        QVERIFY2(lineWith("switched off").isEmpty(), qPrintable(texts().join("\n")));
        const QByteArray on = fixture("fritchii-kaepora-on.ini");
        Write(fritchiisSettings(), on.left(on.indexOf("1\\seen\\2\\s\\default") + 15));
        reopen();
        QVERIFY2(lineWith("switched off").isEmpty(), qPrintable(texts().join("\n")));
    }

    void longshotFoundThroughItsLauncherIsPickedAfterEmulatorsClues() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        QSettings().remove("modsFolder");
        reopen();
        QCOMPARE(playingWith(), QString("Longshot"));
        QVERIFY2(shows("Asking Longshot…"), qPrintable(texts().join("\n")));
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));
        QVERIFY(!shows("Mods folder"));
        QVERIFY(!shows("Emulator (optional)"));
        QVERIFY(shows("Longshot (optional)"));
        QVERIFY(longshotCalls().contains("info --output json"));

        const QString lichii = home + "/Applications/lichii-linux-x86_64.AppImage";
        Write(lichii, {});
        QSettings().setValue("emulator", lichii);
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
        QSettings().remove("emulator");
        QVERIFY(QDir().mkpath(loadFolder("fritchii")));
        reopen();
        QCOMPARE(playingWith(), QString("Fritchii"));
    }

    void usingASeedWithLongshotPutsItInTheProfileAndSwitchesItOn() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        putSevenInLibrary();
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));
        // Longshot lists the folder copied in once Kaepora's command has switched it on.
        longshotLists("Kaepora on, with no code");
        select("7");
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QCOMPARE(FilesIn(longshotProfile() + "/mods/Kaepora/romfs"), FilesIn(library + "/7/romfs"));
        QCOMPARE(FilesIn(longshotProfile() + "/mods/Kaepora/exefs"), FilesIn(library + "/7/exefs"));
        QVERIFY2(longshotCalls().contains("mod --profile " + longshotProfile() + " --output json enable local/Kaepora"),
                 qPrintable(longshotCalls().join("\n")));
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));
    }

    // Longshot runs no seed code but the skip of scenes, and a seed from Kaepora 0.10.0 holds more.
    void withLongshotASeedWhoseCodeHoldsMoreThanTheSkipIsRefused() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        putSevenInLibrary();
        // A record before the IPS32 file's EEOF changes one more word of the program.
        QByteArray more = QByteArray::fromStdString(ProgramPatch());
        more.insert(more.size() - 4, QByteArray::fromHex("001000000004d503201f"));
        Write(library + "/8/romfs/Pack/Eight.pack.zs", "eight");
        Write(library + "/8/" + SkipFile(), more);
        Write(library + "/8/spoiler.json", "{}");
        longshotLists("Kaepora on, with no code");
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));
        select("8");
        button("Use this seed")->click();
        QTRY_VERIFY(box() != nullptr);
        QCOMPARE(box()->text(), QString("Seed 8 was made by an older version of Kaepora and plays only in an emulator. "
                                        "Create a new seed to play with Longshot."));
        answer("OK");
        QVERIFY(!QFileInfo::exists(longshotProfile() + "/mods/Kaepora"));
        select("7");
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
    }

    void theLongshotNoteSaysWhatLongshotSays_data() {
        QTest::addColumn<QString>("row");
        QTest::addColumn<bool>("game");
        QTest::addColumn<int>("protocol");
        QTest::addColumn<QString>("line");
        QTest::addColumn<bool>("play");
        QTest::addColumn<bool>("accept");
        QTest::newRow("found") << QString() << true << 2 << longshotNote({}) << false << false;
        QTest::newRow("no game file") << "Kaepora on, with no code" << false << 2
                                      << "Longshot has no game file yet. Build the game once in the Longshot Launcher."
                                      << false << false;
        QTest::newRow("newer") << QString() << true << 3
                               << "This Longshot is newer than Kaepora knows. Check for a new version of Kaepora."
                               << false << false;
        QTest::newRow("switched off")
            << "Kaepora off" << true << 2
            << longshotNote("Longshot has Kaepora switched off, so the game will not be randomized. Click Use this "
                            "seed to switch it on.")
            << true << false;
        QTest::newRow("code asks") << "Kaepora on, its code asks" << true << 2
                                   << longshotNote("Longshot will load this seed. To let it skip scenes for you, "
                                                   "accept Kaepora's code in Longshot.")
                                   << true << true;
        QTest::newRow("build due") << "Kaepora on, its code waits for a build" << true << 2
                                   << longshotNote("Longshot builds the game again when you press Play. This takes "
                                                   "about half a minute.")
                                   << true << false;
        QTest::newRow("no code") << "Kaepora on, with no code" << true << 2 << longshotNote({}) << true << false;
    }

    void theLongshotNoteSaysWhatLongshotSays() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        QFETCH(QString, row);
        QFETCH(bool, game);
        QFETCH(int, protocol);
        QFETCH(QString, line);
        QFETCH(bool, play);
        QFETCH(bool, accept);
        installLongshot();
        longshotAnswers("info", longshotInfo([&](QJsonObject& info) {
                            info["protocol"] = protocol;
                            info["game"] = QJsonObject{ { "path", "/game/oot.nup" }, { "exists", game } };
                        }));
        if (!row.isEmpty()) {
            Write(longshotProfile() + "/mods/Kaepora/seed.txt", "7");
            longshotLists(row);
        }
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows(line), qPrintable(texts().join("\n")));
        QCOMPARE(button("Play")->isEnabled(), play);
        QCOMPARE(button("Accept in Longshot…") != nullptr, accept);
    }

    void withoutLongshotTheNoteSaysToSetItUp() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows("Kaepora cannot find Longshot 4.0 or later. Set it up with the Longshot Launcher first, or "
                           "choose Longshot's program below."),
                     qPrintable(texts().join("\n")));
        listSeed("7");
        select("7");
        QVERIFY(!button("Use this seed")->isEnabled());
        QVERIFY(!button("Play")->isEnabled());
    }

    // Longshot 3.2's builder has no info command, and Kaepora needs one that runs mod commands.
    void anOldLongshotSaysToUpdate() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        const QString old = "This Longshot is too old for Kaepora. Update it to 4.0 or later in the Longshot Launcher.";
        installLongshot();
        QSettings().setValue("playWith", "Longshot");
        longshotAnswers("info", {}, 2);
        reopen();
        QTRY_VERIFY2(shows(old), qPrintable(texts().join("\n")));
        window.reset();
        longshotAnswers("info", longshotInfo([](QJsonObject& info) {
                            QJsonObject capabilities = info["capabilities"].toObject();
                            QJsonArray builder;
                            for (const QJsonValue& can : capabilities["builder"].toArray()) {
                                if (can.toString() != "mod") {
                                    builder.append(can);
                                }
                            }
                            capabilities["builder"] = builder;
                            info["capabilities"] = capabilities;
                        }));
        reopen();
        QTRY_VERIFY2(shows(old), qPrintable(texts().join("\n")));
    }

    void theAcceptButtonOpensLongshotsWindowThatAsks() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        Write(longshotProfile() + "/mods/Kaepora/seed.txt", "7");
        longshotLists("Kaepora on, its code asks");
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(button("Accept in Longshot…") != nullptr, qPrintable(texts().join("\n")));
        button("Accept in Longshot…")->click();
        QTRY_VERIFY2(
            longshotCalls().contains("mod --profile " + longshotProfile() + " --output user allow local/Kaepora"),
            qPrintable(longshotCalls().join("\n")));
    }

    // Named for the profile, so that a Kaepora opened again reads the game a Play started, and never takes another
    // profile's game for it.
    void playStartsLongshotsBuilderWithTheProfilesBridgeOn() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        const QString other = longshotData() + "/profiles/p-0000000b";
        Write(longshotProfile() + "/mods/Kaepora/seed.txt", "7");
        Write(other + "/mods/Kaepora/seed.txt", "7");
        longshotLists("Kaepora on, with no code");
        QSettings().setValue("playWith", "Longshot");
        for (int plays = 1; plays <= 2; ++plays) {
            reopen();
            QTRY_VERIFY2(button("Play")->isEnabled(), qPrintable(texts().join("\n")));
            button("Play")->click();
            QTRY_COMPARE(bridgesPlayed(longshotProfile()).size(), plays);
        }
        longshotAnswers("info", longshotInfo({}, other));
        reopen();
        QTRY_VERIFY2(button("Play")->isEnabled(), qPrintable(texts().join("\n")));
        button("Play")->click();
        QTRY_COMPARE(bridgesPlayed(other).size(), 1);
        const QStringList bridges = bridgesPlayed(longshotProfile());
        QCOMPARE(bridges[1], bridges[0]);
        QVERIFY2(bridgesPlayed(other)[0] != bridges[0], qPrintable(bridges[0]));
#ifdef Q_OS_WIN
        QVERIFY2(!bridges[0].contains('/') && !bridges[0].contains('\\'), qPrintable(bridges[0]));
#else
        QCOMPARE(QFileInfo(bridges[0]).path(), QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation));
#endif
    }

    // Longshot says the build is due until it has built the game, and the Play that started the build told the player.
    void theBuildNoteGoesOncePlayHasStartedLongshot() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        Write(longshotProfile() + "/mods/Kaepora/seed.txt", "7");
        longshotLists("Kaepora on, its code waits for a build");
        QSettings().setValue("playWith", "Longshot");
        reopen();
        const QString due = "Longshot builds the game again when you press Play. This takes about half a minute.";
        QTRY_VERIFY2(shows(longshotNote(due)), qPrintable(texts().join("\n")));
        button("Play")->click();
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));

        // The window asks Longshot again when it comes to the front, while Longshot still builds. The profile's new name
        // shows the answer is in.
        QWidget elsewhere;
        elsewhere.show();
        elsewhere.activateWindow();
        QTRY_VERIFY(!window->isActiveWindow());
        longshotAnswers("info", longshotInfo([](QJsonObject& info) {
                            QJsonObject profile = info["profile"].toObject();
                            profile["name"] = "Main";
                            info["profile"] = profile;
                        }));
        window->activateWindow();
        QTRY_VERIFY2(shows("Kaepora puts seeds in your Longshot profile, Main."), qPrintable(texts().join("\n")));
    }

    // The launcher's own choice of profile can change while the window shows the one it asked about.
    void deletingTheSeedInUseRemovesItFromTheProfileTheWindowShows() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        putSevenInLibrary();
        Write(longshotProfile() + "/mods/Kaepora/seed.txt", "7");
        longshotLists("Kaepora on, with no code");
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        select("7");
        button("Delete")->click();
        QCOMPARE(box()->text(), QString("Delete seed 7?\n\nIt is the seed in use, so it is also removed from your "
                                        "Longshot profile."));
        longshotAnswers("info", longshotInfo({}, longshotData() + "/profiles/p-0000000b"));
        answer("Delete");
        QTRY_VERIFY(!QFileInfo::exists(library + "/7"));
        QStringList removals = longshotCalls().filter(" remove ");
        QCOMPARE(removals, QStringList{ "mod --profile " + longshotProfile() + " --output json remove local/Kaepora" });
    }

    // A copy cut short, or a folder taken away by hand, leaves the profile's entry with no folder.
    void aListedKaeporaWhoseFolderIsGoneIsNoSeedInUse() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        putSevenInLibrary();
        longshotLists("Kaepora listed, with its folder gone");
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));
        QVERIFY(shows("No seed in use"));
        select("7");
        QVERIFY(button("Use this seed")->isEnabled());
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QVERIFY2(longshotCalls().contains("mod --profile " + longshotProfile() + " --output json enable local/Kaepora"),
                 qPrintable(longshotCalls().join("\n")));
    }

    // A switch that failed leaves Kaepora's folder with no entry in the profile's list, and Longshot's command finds
    // nothing to take out.
    void deletingAFolderLongshotDoesNotListRemovesItAndTheSeed() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        putSevenInLibrary();
        Write(longshotProfile() + "/mods/Kaepora/seed.txt", "7");
        longshotLists("Kaepora off");
        longshotAnswers("mod-remove", longshotSaid("remove, of a folder the profile does not list"), 1);
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        select("7");
        button("Delete")->click();
        answer("Delete");
        QTRY_VERIFY(!QFileInfo::exists(library + "/7"));
        QVERIFY(!QFileInfo::exists(longshotProfile() + "/mods/Kaepora"));
        QCOMPARE(box(), nullptr);
    }

    // Another version of Longshot builds another game, so Kaepora takes no version the launcher would pick by an order
    // of its own.
    void withNoVersionNamedLongshotIsTheLibrarysDefaultOrNone() {
#ifdef Q_OS_MACOS
        QSKIP("Longshot has no build for macOS");
#endif
        installLongshot();
        Write(longshotProfile() + "/profile.json", R"({"v":1,"name":"Default","game":"/game/oot.nup"})");
        QSettings().setValue("playWith", "Longshot");
        reopen();
        QTRY_VERIFY2(shows("Kaepora cannot find Longshot 4.0 or later. Set it up with the Longshot Launcher first, or "
                           "choose Longshot's program below."),
                     qPrintable(texts().join("\n")));
        Write(longshotLauncher() + "/library.json", R"({"format":1,"default":"4b6165706f726131"})");
        reopen();
        QTRY_VERIFY2(shows(longshotNote({})), qPrintable(texts().join("\n")));
    }

    void triforceFoundThroughItsRecordIsPickedWhenNoOtherProgramIs() {
#ifndef Q_OS_LINUX
        QSKIP("Triforce keeps its record on Windows in the registry, which here is the real one");
#endif
        buildTriforce(triforceGame());
        recordTriforce(triforceGame());
        QSettings().remove("modsFolder");
        reopen();
        QCOMPARE(playingWith(), QString("Triforce"));
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
        QVERIFY(!shows("Mods folder"));
        QVERIFY(!shows("Emulator (optional)"));
        QVERIFY(!shows("Longshot (optional)"));
        QVERIFY(shows("Triforce (optional)"));

        const QString lichii = home + "/Applications/lichii-linux-x86_64.AppImage";
        Write(lichii, {});
        QSettings().setValue("emulator", lichii);
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
        QSettings().remove("emulator");
        installLongshot();
        reopen();
        QCOMPARE(playingWith(), QString("Lichii"));
    }

    void withoutABuiltTriforceGameTheLineSaysToBuildIt() {
#ifndef Q_OS_LINUX
        QSKIP("Triforce keeps its record on Windows in the registry, which here is the real one");
#endif
        putSevenInLibrary();
        QSettings().setValue("playWith", "Triforce");
        reopen();
        QVERIFY2(shows(NoTriforce), qPrintable(texts().join("\n")));
        select("7");
        QVERIFY(!button("Use this seed")->isEnabled());
        QVERIFY(!button("Play")->isEnabled());

        QVERIFY(QDir().mkpath(triforceGame() + "/mods"));
        recordTriforce(triforceGame());
        reopen();
        QVERIFY2(shows(NoTriforce), qPrintable(texts().join("\n")));
        Write(home + "/.config/triforce/builder.ini", ("out=" + triforceGame() + "\nout=\n").toUtf8());
        buildTriforce(triforceGame());
        reopen();
        QVERIFY2(shows(NoTriforce), qPrintable(texts().join("\n")));

        QWidget elsewhere;
        elsewhere.show();
        elsewhere.activateWindow();
        QTRY_VERIFY(!window->isActiveWindow());
        recordTriforce(triforceGame());
        window->activateWindow();
        QTRY_VERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
        select("7");
        QVERIFY(button("Use this seed")->isEnabled());
    }

    void theTriforceRowFindsTheGameItsProgramIsIn() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        buildTriforce(triforceGame());
        QSettings().setValue("playWith", "Triforce");
        reopen();
        chooseInRow("Triforce (optional)", triforceProgram(triforceGame()));
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
        reopen();
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
#ifndef Q_OS_WIN
        chooseInRow("Triforce (optional)", triforceGame() + "/triforce");
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
#endif
        Write(home + "/Downloads/Triforce.exe", {});
        chooseInRow("Triforce (optional)", home + "/Downloads/Triforce.exe");
        QVERIFY2(shows(NoTriforce), qPrintable(texts().join("\n")));
    }

    void usingASeedWithTriforcePutsItInTheGameWithoutCode() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        chooseTriforce(triforceGame());
        putSevenInLibrary();
        Write(library + "/8/romfs/Pack/Other.pack.zs", "eight");
        Write(library + "/8/spoiler.json", "{}");
        reopen();
        select("7");
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QCOMPARE(FilesIn(triforceGame() + "/mods/Kaepora/romfs"), FilesIn(library + "/7/romfs"));
        QVERIFY(!QFileInfo::exists(triforceGame() + "/mods/Kaepora/exefs"));
        QVERIFY2(shows(triforceLine(triforceGame()) + "\n" + NoSkipsInTriforce), qPrintable(texts().join("\n")));
        QCOMPARE(box(), nullptr);
        QCOMPARE(QSettings().value("modsFolder").toString(), mods);

        select("8");
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 8 is in use"), qPrintable(texts().join("\n")));
        QCOMPARE(FilesIn(triforceGame() + "/mods/Kaepora/romfs"), FilesIn(library + "/8/romfs"));
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
    }

    // Triforce's own randomizer names its seeds ~Randomizer. A mod is switched off by a name that starts with - or _,
    // the name sorting last with letters' case ignored wins a file, and Triforce's ~Link colors gives way to any
    // other mod.
    void theTriforceWarningNamesOnlyModsThatCanWinTheSeedsFiles() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        chooseTriforce(triforceGame());
        putSevenInLibrary();
        const QString triforceMods = triforceGame() + "/mods/";
        for (const char* mod : { "~Randomizer 1", "~Link colors", "audio", "-Old seed", "_Kept" }) {
            Write(triforceMods + mod + "/romfs/Pack/Other.pack.zs", "other");
        }
        Write(triforceMods + "~Textures/romfs/Pack/Textures.pack.zs", "textures");
        reopen();
        select("7");
        QVERIFY(use());
        QVERIFY2(box() != nullptr, qPrintable(texts().join("\n")));
        QCOMPARE(box()->text(), QString("These mods in Triforce change the same files as the seed:\n\n~Randomizer "
                                        "1\n\nThe game may load their files in place of the seed's. Switch them off "
                                        "in Triforce before you play."));
    }

    void playStartsTriforcesGameInItsFolderWithTheBridgeOn() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        chooseTriforce(triforceGame());
        Write(triforceGame() + "/mods/Kaepora/seed.txt", "7");
        reopen();
        QVERIFY2(button("Play")->isEnabled(), qPrintable(texts().join("\n")));
        button("Play")->click();
        QTRY_VERIFY(QFileInfo::exists(triforceGame() + "/started.txt"));
        const QMap<QString, QString> game = started(triforceGame());
        QCOMPARE(game["arguments"], QString());
        QCOMPARE(game["HOS_CONTROL_MEM"], QString("ro"));
        QCOMPARE(game["HOOKSHOT_NO_UPDATE_CHECK"], QString());
        const QString bridge = game["HOS_CONTROL"];
        QVERIFY(!bridge.isEmpty());
        QVERIFY(QFile::remove(triforceGame() + "/started.txt"));
        reopen();
        button("Play")->click();
        QTRY_VERIFY(QFileInfo::exists(triforceGame() + "/started.txt"));
        QCOMPARE(started(triforceGame())["HOS_CONTROL"], bridge);
#ifdef Q_OS_WIN
        QCOMPARE(game["HOS_LOG_FILE"], QString());
#else
        QCOMPARE(game["HOS_LOG_FILE"], QString("1"));
        QCOMPARE(QFileInfo(bridge).path(), QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation));
#endif

        chooseTriforce(triforceGame("Triforce 2"));
        Write(triforceGame("Triforce 2") + "/mods/Kaepora/seed.txt", "7");
        reopen();
        button("Play")->click();
        QTRY_VERIFY(QFileInfo::exists(triforceGame("Triforce 2") + "/started.txt"));
        QVERIFY(!started(triforceGame("Triforce 2"))["HOS_CONTROL"].isEmpty());
        QVERIFY(started(triforceGame("Triforce 2"))["HOS_CONTROL"] != bridge);
    }

    void withTriforceASeedWhoseCodeHoldsMoreThanTheSkipIsRefused() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        chooseTriforce(triforceGame());
        putSevenInLibrary();
        // A record before the IPS32 file's EEOF changes one more word of the program.
        QByteArray more = QByteArray::fromStdString(ProgramPatch());
        more.insert(more.size() - 4, QByteArray::fromHex("001000000004d503201f"));
        Write(library + "/8/romfs/Pack/Eight.pack.zs", "eight");
        Write(library + "/8/" + SkipFile(), more);
        Write(library + "/8/spoiler.json", "{}");
        reopen();
        select("8");
        button("Use this seed")->click();
        QTRY_VERIFY(box() != nullptr);
        QCOMPARE(box()->text(), QString("Seed 8 was made by an older version of Kaepora and plays only in an emulator. "
                                        "Create a new seed to play with Triforce."));
        answer("OK");
        QVERIFY(!QFileInfo::exists(triforceGame() + "/mods/Kaepora"));
        select("7");
        QVERIFY(use());
        QTRY_VERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QVERIFY2(shows(triforceLine(triforceGame()) + "\n" + NoSkipsInTriforce), qPrintable(texts().join("\n")));
    }

    void aTriforceProgramThatIsNoGameLeavesTheRecordToSpeak() {
#ifndef Q_OS_LINUX
        QSKIP("Triforce keeps its record on Windows in the registry, which here is the real one");
#endif
        buildTriforce(triforceGame());
        recordTriforce(triforceGame());
        QSettings().setValue("playWith", "Triforce");
        reopen();
        const QString appImage = home + "/Applications/Triforce-v0.9.3.1-x86_64.AppImage";
        Write(appImage, {});
        chooseInRow("Triforce (optional)", appImage);
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
    }

    void theChecksWindowClosesWhenTriforcesGameFolderChanges() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        putChecksInLibrary("7", "Kokiri Forest", { "KF Kokiri Sword Chest" });
        for (const QString& game : { triforceGame(), triforceGame("Triforce 2") }) {
            buildTriforce(game);
            Write(game + "/mods/Kaepora/seed.txt", "7");
        }
        QSettings().setValue("playWith", "Triforce");
        QSettings().setValue("triforce", triforceProgram(triforceGame()));
        reopen();
        button("Checks")->click();
        QVERIFY(checksList() != nullptr);
        chooseInRow("Triforce (optional)", triforceProgram(triforceGame("Triforce 2")));
        QVERIFY2(shows(triforceLine(triforceGame("Triforce 2"))), qPrintable(texts().join("\n")));
        QTRY_COMPARE(checksList(), nullptr);
#ifdef Q_OS_LINUX
        QSettings().remove("triforce");
        recordTriforce(triforceGame());
        reopen();
        button("Checks")->click();
        QVERIFY(checksList() != nullptr);
        QWidget elsewhere;
        elsewhere.show();
        elsewhere.activateWindow();
        QTRY_VERIFY(!window->isActiveWindow());
        recordTriforce(triforceGame("Triforce 2"));
        window->activateWindow();
        QTRY_VERIFY2(shows(triforceLine(triforceGame("Triforce 2"))), qPrintable(texts().join("\n")));
        QTRY_COMPARE(checksList(), nullptr);
#endif
    }

    void theChecksWindowFollowsATriforceGameOnTheBridgePlayNamed() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        putChecksInLibrary("7", "Kokiri Forest", { "KF Kokiri Sword Chest" });
        chooseTriforce(triforceGame());
        Write(triforceGame() + "/mods/Kaepora/seed.txt", "7");
        reopen();
        button("Play")->click();
        QTRY_VERIFY(QFileInfo::exists(triforceGame() + "/started.txt"));
        FakeLongshot triforce({ { MenuState.name, ValueType::Enum, Murmur3("None") },
                                { .name = Scene.name, .type = ValueType::String64, .text = "KokiriForest_Child" },
                                { "IsTreasureBoxOpen.1", ValueType::Bool, 1 } },
                              { LongshotMain }, started(triforceGame())["HOS_CONTROL"]);
        button("Checks")->click();
        QTRY_COMPARE(checksWindow()->findChild<QLabel*>()->text(), "1 of 1 checks taken");
    }

    // The window looks for Triforce's record at every start, so a key it made would be on every Windows player's PC.
    void lookingForTriforceMakesNoRegistryKey() {
#ifndef Q_OS_WIN
        QSKIP("Triforce keeps its record in the registry only on Windows");
#else
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Triforce", 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
            const bool recorded =
                RegQueryValueExW(key, L"GameFolder", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
            RegCloseKey(key);
            if (recorded) {
                QSKIP("Triforce has a record on this PC");
            }
            QFAIL("HKEY_CURRENT_USER\\Software\\Triforce is there, with no record in it");
        }
        QSettings().setValue("playWith", "Triforce");
        reopen();
        QVERIFY2(shows(NoTriforce), qPrintable(texts().join("\n")));
        QCOMPARE(RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Triforce", 0, KEY_QUERY_VALUE, &key),
                 LONG(ERROR_FILE_NOT_FOUND));
#endif
    }

    void deletingTheSeedInUseRemovesItFromTriforce() {
#ifdef Q_OS_MACOS
        QSKIP("Triforce has no build for macOS");
#endif
        chooseTriforce(triforceGame());
        putSevenInLibrary();
        Write(triforceGame() + "/mods/Kaepora/seed.txt", "7");
        Write(triforceGame() + "/mods/Kaepora/romfs/Pack/Other.pack.zs", "seven");
        Write(triforceGame() + "/mods/~Randomizer 12345/romfs/Pack/Other.pack.zs", "other");
        reopen();
        QVERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        select("7");
        button("Delete")->click();
        QCOMPARE(box()->text(), QString("Delete seed 7?\n\nIt is the seed in use, so it is also removed from the mods "
                                        "folder of your Triforce game."));
        answer("Delete");
        QVERIFY(!QFileInfo::exists(library + "/7"));
        QVERIFY(!QFileInfo::exists(triforceGame() + "/mods/Kaepora"));
        QVERIFY(QFileInfo::exists(triforceGame() + "/mods/~Randomizer 12345/romfs/Pack/Other.pack.zs"));
        QVERIFY(shows("No seed in use"));
    }

    void createSeed() {
        QVERIFY(create("7"));
        QCOMPARE(listed(), QStringList{ "7" });
        QCOMPARE(list()->currentItem()->text(0), QString("7"));
        QVERIFY(shows("No seed in use"));
        QVERIFY(QFileInfo(library + "/7/romfs").isDir());
        QVERIFY(QFileInfo(library + "/7/spoiler.json").isFile());
    }

    void useSeed() {
        QVERIFY(create("7"));
        QVERIFY(create("8"));
        const Files seven = FilesIn(library + "/7/romfs");
        const Files eight = FilesIn(library + "/8/romfs");
        QString shared;
        for (const QString& file : seven.keys()) {
            if (eight.contains(file)) {
                shared = file;
            }
        }
        QVERIFY(!shared.isEmpty());
        Write(mods + "/Same files/romfs/" + shared, "other");
        Write(mods + "/Other files/romfs/Pack/Other.pack.zs", "other");
        const Files same = FilesIn(mods + "/Same files");
        const Files other = FilesIn(mods + "/Other files");

        select("7");
        QVERIFY(use());
        QVERIFY(box() != nullptr);
        QVERIFY(box()->text().contains("Same files"));
        QVERIFY(!box()->text().contains("Other files"));
        box()->close();
        QCOMPARE(FilesIn(mods + "/Kaepora/romfs"), seven);
        const Files patch = FilesIn(library + "/7/exefs");
        QCOMPARE(patch.keys(), QStringList{ "E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348.ips" });
        QCOMPARE(FilesIn(mods + "/Kaepora/exefs"), patch);
        QCOMPARE(listed(), (QStringList{ "8", "7 (in use)" }));

        select("8");
        QVERIFY(use());
        QVERIFY(box() != nullptr);
        QVERIFY(box()->text().contains("Same files"));
        box()->close();
        QCOMPARE(FilesIn(mods + "/Kaepora/romfs"), eight);
        QCOMPARE(listed(), (QStringList{ "8 (in use)", "7" }));

        QCOMPARE(FilesIn(mods + "/Same files"), same);
        QCOMPARE(FilesIn(mods + "/Other files"), other);
    }

    // A seed with no program patch, as one that skips no scene has, replaces one that carried it, whole.
    void useSeedWithNoProgramPatch() {
        QVERIFY(create("7"));
        putInLibrary("8", KAEPORA_VERSION, {});
        Write(library + "/8/romfs/Pack/Eight.pack.zs", "eight");
        select("7");
        QVERIFY(use());
        QVERIFY(QFileInfo(mods + "/Kaepora/exefs").isDir());

        select("8");
        QVERIFY(use());
        QCOMPARE(listed(), (QStringList{ "8 (in use)", "7" }));
        QCOMPARE(inUse(), FilesIn(library + "/8/romfs"));
        QVERIFY(!QFileInfo::exists(mods + "/Kaepora/exefs"));
    }

    // The list holds a seed whole, so a seed whose romfs is gone after the list read it is broken, and putting it in use
    // says so. The list then leaves the seed out.
    void aSeedWhoseRomfsIsGoneIsRefused() {
        putInLibrary("8", KAEPORA_VERSION, {});
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(QDir(library + "/8/romfs").removeRecursively());
        select("8");
        button("Use this seed")->click();
        QTRY_VERIFY_WITH_TIMEOUT(box() != nullptr, MakeTimeout);
        const QString refused = box()->text();
        QVERIFY2(refused.startsWith("The seed could not be put in the mods folder.\n\n"), qPrintable(refused));
        box()->close();
        QVERIFY(!QFileInfo::exists(mods + "/Kaepora"));
    }

    void deleteSeedInUse() {
        QVERIFY(create("7"));
        QVERIFY(use());
        QVERIFY(box() == nullptr);
        QVERIFY(QFileInfo(mods + "/Kaepora/romfs").isDir());

        button("Delete")->click();
        QVERIFY(box() != nullptr);
        QVERIFY(box()->text().contains("seed 7"));
        QVERIFY(box()->text().contains("in use"));
        answer("Delete");
        QVERIFY(!QFileInfo::exists(library + "/7"));
        QVERIFY(!QFileInfo::exists(mods + "/Kaepora"));
        QCOMPARE(listed(), QStringList{});
    }

    void existingSeedIsRefused() {
        QVERIFY(create("7"));
        const Files before = FilesIn(library);
        button("Create seed")->click();
        QVERIFY(box() != nullptr);
        QVERIFY(box()->text().contains("seed named 7"));
        QVERIFY(!shows("Creating seed…"));
        box()->close();
        QCOMPARE(FilesIn(library), before);
        QCOMPARE(listed(), QStringList{ "7" });
    }

    void seedTextIgnoresCase() {
        QVERIFY(create("owl"));
        QCOMPARE(listed(), QStringList{ "OWL" });
        QCOMPARE(ReadJson(library + "/OWL/spoiler.json")["seed"].toString(), QString("OWL"));
        QVERIFY(!create("OWL"));
        QVERIFY(box()->text().contains("seed named OWL"));
    }

    void aListedSeedOfTheSameNameThatIsAnotherGameMustBeDeleted() {
        chooseAnEmptyGameFile();
        SeedSettings lensNeverNeeded;
        lensNeverNeeded.lens = Lens::NeverNeeded;
        const QString sameGame = "A seed named OWL is already in the list. Type another seed, or use that one.";
        const QString anotherGame = "A seed named OWL is already in the list, with other settings or from another "
                                    "version of Kaepora. Delete it to create this one.";
        const std::tuple<std::string, SeedSettings, QString> listed[] = {
            { KAEPORA_VERSION, {}, sameGame },
            { KAEPORA_VERSION, lensNeverNeeded, anotherGame },
            { "0.6.0", {}, anotherGame },
        };
        for (const auto& [version, settings, refusal] : listed) {
            QDir(library).removeRecursively();
            putInLibrary("OWL", version, settings);
            window = std::make_unique<Window>(lichiiPort);
            window->show();
            QVERIFY(!create("OWL"));
            QCOMPARE(box()->text(), refusal);
            QVERIFY(!shows("Creating seed…"));
        }
    }

    void aSeedMadeFromAnotherSeedsCodeIsTheSameGame() {
        chooseForestOutKeysInChestsLensNeverNeeded();
        dialogButton("OK")->click();
        QVERIFY(create("OWL"));
        const QByteArray log = Read(library + "/OWL/spoiler.json");
        button("Copy seed code")->click();
        button("Delete")->click();
        answer("Delete");
        button("Settings…")->click();
        dialogButton("Defaults")->click();
        dialogButton("OK")->click();
        QVERIFY(shows("Default settings"));
        seedBox()->clear();

        button("Paste seed code")->click();
        QCOMPARE(seedBox()->text(), QString("OWL"));
        QVERIFY(shows("Forest Temple not shuffled, small keys in their own chests, Lens never needed"));
        QVERIFY(pressCreate());
        QCOMPARE(Read(library + "/OWL/spoiler.json"), log);
    }

    void everySettingSurvivesASeedCode() {
        const auto step = [](std::string_view name) { return *std::ranges::find(StartSteps, name, &StartStep::name); };
        const auto group = [](std::string_view name) { return *std::ranges::find(GiftGroups, name, &GiftGroup::name); };
        // An adult start needs the Door of Time open and the forest not Closed. It must also skip the opening movie and
        // Saria's greeting. Songs anywhere need the forest not Closed too.
        SeedSettings changed{ .shuffledDungeons = { Dungeons[0], Dungeons[11] },
                              .smallKeys = DungeonItems::GivenAtTheStart,
                              .bossKeys = DungeonItems::Anywhere,
                              .ganonsBossKey = DungeonItems::GivenAtTheStart,
                              .mapsAndCompasses = DungeonItems::Overworld,
                              .forest = Forest::Open,
                              .doorOfTime = DoorOfTime::Open,
                              .gerudoFortress = GerudoFortress::Free,
                              .bridge = Bridge::AlwaysOpen,
                              .trials = Trials::None,
                              .age = Age::Adult,
                              .skips = { Skip::OpeningMovie, Skip::SariasGreeting },
                              .startWith = { step("Biggoron Sword"), step("Fairy Bow (50 arrows)"), step("Longshot"),
                                             step("Gift of Doubled Magic"), step("Fairy Ocarina"),
                                             step("Empty Bottles (3)"), step("Bolero of Fire") },
                              .hearts = 20,
                              .tokens = 100,
                              .shops = ShuffledShops{ ShopCount::RandomPerShop },
                              .gifts = { group(GerudoPassGroup), group("Deku Scrubs (One Time Rewards)"),
                                         group(CowsGroup) },
                              .rewards = Rewards::Shuffled,
                              .skulltulas = Skulltulas::All,
                              .songs = Songs::Anywhere,
                              .looseItems = LooseItems::Vanilla,
                              .kokiriSword = KokiriSword::Shuffled,
                              .lens = Lens::NeverNeeded,
                              .allChecksReachable = AllChecksReachable::On,
                              .gossipStones = GossipStones::Vanilla,
                              .hintsFromCharacters = HintsFromCharacters::Vanilla };
        for (const ShopPrices& prices :
             { ShopPrices(VanillaPrices{}), ShopPrices(CheapPrices{}), ShopPrices(BalancedPrices{}),
               ShopPrices(OnePrice{ 995 }), ShopPrices(PricesBetween{ 5, 990 }) }) {
            changed.shops->prices = prices;
            QDir(library).removeRecursively();
            putInLibrary("OWL", KAEPORA_VERSION, changed);
            window = std::make_unique<Window>(lichiiPort);
            window->show();
            select("OWL");
            button("Copy seed code")->click();
            // A line copied from a chat ends with a line break.
            QGuiApplication::clipboard()->setText(QGuiApplication::clipboard()->text() + "\n");
            button("Paste seed code")->click();
            QCOMPARE(seedBox()->text(), QString("OWL"));
            QCOMPARE(QSettings().value("seedSettings").toString(), QString::fromStdString(ToJson(changed).dump()));
        }
    }

    void eachBridgeChoiceSurvivesASeedCode() {
        for (const auto& [bridge, words] : BridgeChoices) {
            const auto read = ParseSeedCode(ToSeedCode("OWL", { .bridge = bridge }));
            QVERIFY(std::holds_alternative<SharedSeed>(read));
            QCOMPARE(std::get<SharedSeed>(read).settings.bridge, bridge);
        }
    }

    void eachDoorChoiceSurvivesASeedCode() {
        for (const auto& [door, words] : DoorOfTimeChoices) {
            const auto read = ParseSeedCode(ToSeedCode("OWL", { .doorOfTime = door }));
            QVERIFY(std::holds_alternative<SharedSeed>(read));
            QCOMPARE(std::get<SharedSeed>(read).settings.doorOfTime, door);
        }
    }

    void aSeedCodeOfAnotherVersionNamesBothVersions() {
        pasteAfterChoosingASeedAndSettings("99.0.0_OWL_ABCDEFGHIJKLMNOPQ");
        QVERIFY(box() != nullptr);
        QCOMPARE(box()->text(), QString("This seed code is from Kaepora 99.0.0, and this is Kaepora " KAEPORA_VERSION
                                        ". The same seed can be a different game in another version, so both "
                                        "players need the same version."));
        expectTheSeedAndTheSettingsChosen();
    }

    void whatWasCopiedIsNotASeedCodeThisVersionCanRead() {
        const QString withOneMoreSetting = QString::fromStdString(ToSeedCode("OWL", {})) + "A";
        pasteAfterChoosingASeedAndSettings(withOneMoreSetting);
        QVERIFY(box() != nullptr);
        QCOMPARE(box()->text(), QString("What you copied is not a seed code that Kaepora can read. Copy the whole code "
                                        "and click Paste seed code again."));
        expectTheSeedAndTheSettingsChosen();
    }

    void onlyASeedOfThisVersionHasASeedCode() {
        putInLibrary("OLD", "0.6.0", {});
        putInLibrary("NEW", KAEPORA_VERSION, {});
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        select("OLD");
        QVERIFY(!button("Copy seed code")->isEnabled());
        QCOMPARE(button("Copy seed code")->toolTip(),
                 QString("Only a seed made by this version of Kaepora has a seed code."));
        select("NEW");
        QVERIFY(button("Copy seed code")->isEnabled());
    }

    void deleteLeavesAnotherSeedInUse() {
        QVERIFY(create("7"));
        QVERIFY(create("8"));
        select("7");
        QVERIFY(use());
        const Files inUse = FilesIn(mods + "/Kaepora");

        select("8");
        button("Delete")->click();
        QVERIFY(!box()->text().contains("in use"));
        answer("Delete");
        QVERIFY(!QFileInfo::exists(library + "/8"));
        QCOMPARE(FilesIn(mods + "/Kaepora"), inUse);
        QCOMPARE(listed(), QStringList{ "7 (in use)" });
    }

    void useRefusesAFolderItDidNotMake() {
        QVERIFY(create("7"));
        Write(mods + "/Kaepora/romfs/Pack/Other.pack.zs", "other");
        const Files other = FilesIn(mods + "/Kaepora");

        QVERIFY(use());
        QVERIFY(box() != nullptr);
        QVERIFY(box()->text().contains("did not make"));
        box()->close();
        QCOMPARE(FilesIn(mods + "/Kaepora"), other);
        QCOMPARE(listed(), QStringList{ "7" });
    }

    void aCopyCutShortIsNotInUse() {
        QVERIFY(create("7"));
        QVERIFY(use());
        // What a copy leaves when the program ends half way: the first name of the file naming the seed, and some files.
        QVERIFY(QFile::rename(mods + "/Kaepora/seed.txt", mods + "/Kaepora/seed.copying"));
        const QStringList files = FilesIn(mods + "/Kaepora/romfs").keys();
        QVERIFY(QFile::remove(mods + "/Kaepora/romfs/" + files.front()));

        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("No seed in use"));
        QCOMPARE(listed(), QStringList{ "7" });
        QVERIFY(!QFileInfo::exists(mods + "/Kaepora"));
    }

    void aSeedCutShortCanBeMadeAgain() {
        // What making a seed leaves when the program ends half way: its files, and its spoiler log cut short under the
        // name it has until it is written in full.
        Write(library + "/7/romfs/Pack/Other.pack.zs", "other");
        Write(library + "/7/spoiler.json.part", "{\"seed\": \"7\", \"sett");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(), QStringList{});

        QVERIFY(create("7"));
        QCOMPARE(listed(), QStringList{ "7" });
        QVERIFY(QFileInfo(library + "/7/spoiler.json").isFile());
        QVERIFY(!QFileInfo::exists(library + "/7/romfs/Pack/Other.pack.zs"));
        QVERIFY(!QFileInfo::exists(library + "/7/spoiler.json.part"));
    }

    void withNoProgramForTheSpoilerLogItsFolderOpens() {
        listSeed("8");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        select("8");
        button("Open spoiler log")->click();
        // The offscreen platform has no program for any file: it opens nothing and warns.
        static QObject* const fileManager = this;
        const QtMessageHandler warn = qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString&) {
            QDesktopServices::setUrlHandler("file", fileManager, "openUrl");
        });
        answer("Open spoiler log");
        qInstallMessageHandler(warn);
        QDesktopServices::unsetUrlHandler("file");
        QCOMPARE(opened, QList<QUrl>{ QUrl::fromLocalFile(library + "/8") });
        QCOMPARE(box()->text(), QString("No program on this computer is set to open the spoiler log, so Kaepora opened "
                                        "its folder. Open spoiler.json there with a text editor."));
    }

    void settingsGoIntoTheSeed() {
        QVERIFY(shows("Default settings"));
        chooseForestOutKeysInChestsLensNeverNeeded();
        dialogButton("OK")->click();
        QVERIFY(dialog() == nullptr);
        const QString summary = "Forest Temple not shuffled, small keys in their own chests, Lens never needed";
        const QString details = "Shuffled dungeons: All but Forest Temple\n"
                                "Small keys: Vanilla\n"
                                "Boss keys: Own dungeon\n"
                                "Ganon's boss key: Vanilla\n"
                                "Maps and compasses: Own dungeon\n"
                                "Kokiri Forest: Closed\n"
                                "Door of Time: Vanilla\n"
                                "Gerudo Fortress: Vanilla\n"
                                "Rainbow Bridge: All dungeons\n"
                                "Ganon's trials: All six\n"
                                "Age: Child\n"
                                "Skip: Opening movie, Player skippable scenes, Tutorial messages and Saria's greeting\n"
                                "Start with: None\n"
                                "Hearts: 3\n"
                                "Tokens: 0\n"
                                "Shop goods: Vanilla\n"
                                "Gold Skulltulas: Vanilla\n"
                                "Gifts: All but 100 Gold Skulltulas, Gerudo Pass, Malon's Egg, Zelda's Letter, "
                                "Ocarinas and Cows\n"
                                "Songs: Shuffled among themselves\n"
                                "Loose items: Shuffled\n"
                                "Dungeon rewards: Shuffled among themselves\n"
                                "Kokiri Sword: Vanilla\n"
                                "Lens of Truth: Never needed\n"
                                "All checks reachable: Off\n"
                                "Gossip stones: Give hints\n"
                                "Hints from characters: Give hints";
        QVERIFY(shows(summary));
        QCOMPARE(label(summary)->toolTip(), details);

        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Small keys"].toString(), QString("Vanilla"));
        QCOMPARE(settings["Maps and compasses"].toString(), QString("Own dungeon"));
        QCOMPARE(settings["Lens of Truth"].toString(), QString("Never needed"));
        QCOMPARE(settings["Shuffled dungeons"].toArray().size(), 11);
        QVERIFY(!settings["Shuffled dungeons"].toArray().contains(QString("Forest Temple")));
        QCOMPARE(listed(1), QStringList{ summary });
        QCOMPARE(entry("7")->toolTip(1), details);
    }

    void vanillaStonesGoIntoTheSeed() {
        button("Settings…")->click();
        choice("Gossip stones")->setCurrentText("Vanilla");
        dialogButton("OK")->click();
        QVERIFY(create("7"));
        const QJsonObject spoiler = ReadJson(library + "/7/spoiler.json");
        QCOMPARE(spoiler["settings"].toObject()["Gossip stones"].toString(), QString("Vanilla"));
        QVERIFY(spoiler["hints"].toObject().isEmpty());
    }

    void vanillaCharactersGoIntoTheSeed() {
        button("Settings…")->click();
        choice("Hints from characters")->setCurrentText("Vanilla");
        dialogButton("OK")->click();
        QVERIFY(create("7"));
        const QJsonObject spoiler = ReadJson(library + "/7/spoiler.json");
        QCOMPARE(spoiler["settings"].toObject()["Hints from characters"].toString(), QString("Vanilla"));
        QVERIFY(spoiler["hints from characters"].toObject().isEmpty());
        QVERIFY(!spoiler["hints"].toObject().isEmpty());
    }

    void aClosedDekuForestGoesIntoTheSeed() {
        button("Settings…")->click();
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        dialogButton("OK")->click();
        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Kokiri Forest"].toString(), QString("Closed Deku"));
        QCOMPARE(listed(1), QStringList{ "Forest exit open" });
        QVERIFY(entry("7")->toolTip(1).split('\n').contains("Kokiri Forest: Closed Deku"));
    }

    void anOpenDoorOfTimeGoesIntoTheSeed() {
        button("Settings…")->click();
        choice("Door of Time")->setCurrentText("Open");
        dialogButton("OK")->click();
        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Door of Time"].toString(), QString("Open"));
        QCOMPARE(listed(1), QStringList{ "Door of Time open" });
        QVERIFY(entry("7")->toolTip(1).split('\n').contains("Door of Time: Open"));
    }

    void anAdultStartGoesIntoTheSeed() {
        button("Settings…")->click();
        choice("Door of Time")->setCurrentText("Open");
        choice("Kokiri Forest")->setCurrentText("Open");
        choice("Age")->setCurrentText("Adult");
        dialogButton("OK")->click();
        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Age"].toString(), QString("Adult"));
        QCOMPARE(listed(1), QStringList{ "Forest open, Door of Time open, starts as an adult" });
        QVERIFY(entry("7")->toolTip(1).split('\n').contains("Age: Adult"));
    }

    void aRandomAgeShowsInTheSummary() {
        button("Settings…")->click();
        choice("Door of Time")->setCurrentText("Open");
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        choice("Age")->setCurrentText("Random");
        dialogButton("OK")->click();
        QVERIFY(shows("Forest exit open, Door of Time open, random age"));
        QVERIFY(
            label("Forest exit open, Door of Time open, random age")->toolTip().split('\n').contains("Age: Random"));
    }

    void anAdultStartWaitsForAnOpenDoorAndAForestNotClosed() {
        button("Settings…")->click();
        const QString tip = "Child: a new game starts in Link's house, as in the game.\n"
                            "Adult: a new game starts at the Master Sword's pedestal in the Temple of Time, with the "
                            "Master Sword and what the Sage of Light gives. Put the sword back to become a child.\n"
                            "Random: the seed picks a child or an adult, and the spoiler log says which.\n"
                            "An adult start needs the Door of Time open and Kokiri Forest not Closed.";
        QCOMPARE(TipText(choice("Age")->toolTip()), tip);
        QCOMPARE(TipText(rowLabel("Age")->toolTip()), tip);
        const auto grayed = [&] { return !choice("Age")->isEnabled() && choice("Age")->currentText() == "Child"; };
        const auto open = [&] { return choice("Age")->isEnabled(); };
        QVERIFY(grayed());
        choice("Door of Time")->setCurrentText("Open");
        QVERIFY(grayed());
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        QVERIFY(open());
        choice("Age")->setCurrentText("Random");
        choice("Kokiri Forest")->setCurrentText("Closed");
        QVERIFY(grayed());
        dialogButton("OK")->click();
        QVERIFY(shows("Door of Time open"));
    }

    void theOpeningMovieWaitsForAStartThatCanBeAChild() {
        button("Settings…")->click();
        choice("Door of Time")->setCurrentText("Open");
        choice("Kokiri Forest")->setCurrentText("Open");
        skipBox("Opening movie")->setChecked(false);
        choice("Age")->setCurrentText("Adult");
        QVERIFY(!skipBox("Opening movie")->isEnabled());
        QVERIFY(skipBox("Opening movie")->isChecked());
        QCOMPARE(TipText(skipBox("Opening movie")->toolTip()),
                 QString("Opening movie: the narrated movie and Navi waking Link. A new game starts in Link's house. "
                         "An adult start has no opening, so this box stays checked for one."));
        choice("Age")->setCurrentText("Random");
        QVERIFY(skipBox("Opening movie")->isEnabled());
        skipBox("Opening movie")->setChecked(false);
        dialogButton("OK")->click();
        QVERIFY(shows("Forest open, Door of Time open, random age, opening movie played"));
    }

    void sariasGreetingWaitsForAStartThatCanBeAChild() {
        const QString greeting = "Saria's greeting 😢";
        button("Settings…")->click();
        choice("Door of Time")->setCurrentText("Open");
        choice("Kokiri Forest")->setCurrentText("Open");
        skipBox(greeting)->setChecked(false);
        choice("Age")->setCurrentText("Adult");
        QVERIFY(!skipBox(greeting)->isEnabled());
        QVERIFY(skipBox(greeting)->isChecked());
        QCOMPARE(TipText(skipBox(greeting)->toolTip()),
                 QString("Saria's greeting: Saria's welcome outside Link's house. An adult start has no greeting from "
                         "Saria, so this box stays checked for one."));
        choice("Age")->setCurrentText("Random");
        QVERIFY(skipBox(greeting)->isEnabled());
        skipBox(greeting)->setChecked(false);
        dialogButton("OK")->click();
        QVERIFY(shows("Forest open, Door of Time open, random age, Saria's greeting played"));
    }

    void aSkipLeftOutGoesIntoTheSeed() {
        button("Settings…")->click();
        skipBox("Opening movie")->setChecked(false);
        dialogButton("OK")->click();
        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Skip"].toArray(),
                 (QJsonArray{ "Player skippable scenes", "Tutorial messages", "Saria's greeting" }));
        QCOMPARE(listed(1), QStringList{ "Opening movie played" });
        QVERIFY(entry("7")->toolTip(1).split('\n').contains(
            "Skip: Player skippable scenes, Tutorial messages and Saria's greeting"));
    }

    void cancelChangesNothing() {
        chooseForestOutKeysInChestsLensNeverNeeded();
        dialogButton("Cancel")->click();
        QVERIFY(dialog() == nullptr);
        QVERIFY(shows("Default settings"));

        button("Settings…")->click();
        QVERIFY(dungeon("Forest Temple")->isChecked());
        QCOMPARE(choice("Small keys")->currentText(), QString("Own dungeon"));
        QCOMPARE(choice("Lens of Truth")->currentText(), QString("Needed"));
        dialogButton("Cancel")->click();
        QVERIFY(create("7"));
        QCOMPARE(listed(1), QStringList{ "Default settings" });
    }

    void defaultsSetsEveryControlBack() {
        chooseForestOutKeysInChestsLensNeverNeeded();
        choice("Maps and compasses")->setCurrentText("Vanilla");
        choice("Gossip stones")->setCurrentText("Vanilla");
        choice("Hints from characters")->setCurrentText("Vanilla");
        choice("All checks reachable")->setCurrentText("On");
        choice("Shop goods")->setCurrentText("Four per shop shuffled");
        choice("Gold Skulltulas")->setCurrentText("All");
        shuffleGifts({ "Characters" });
        choice("Songs")->setCurrentText("Vanilla");
        choice("Loose items")->setCurrentText("Vanilla");
        choice("Dungeon rewards")->setCurrentText("Shuffled");
        choice("Rainbow Bridge")->setCurrentText("Vanilla");
        for (QCheckBox* box : skipBoxes()) {
            box->setChecked(false);
        }
        dialogButton("Defaults")->click();
        for (QCheckBox* box : dialog()->findChildren<QCheckBox*>()) {
            QVERIFY(box->isChecked());
        }
        for (const QString label : { "Small keys", "Boss keys", "Maps and compasses" }) {
            QCOMPARE(choice(label)->currentText(), QString("Own dungeon"));
        }
        QCOMPARE(choice("Kokiri Forest")->currentText(), QString("Closed"));
        QCOMPARE(choice("Door of Time")->currentText(), QString("Vanilla"));
        QCOMPARE(choice("Rainbow Bridge")->currentText(), QString("All dungeons"));
        QCOMPARE(choice("Ganon's trials")->currentText(), QString("All six"));
        QCOMPARE(choice("Age")->currentText(), QString("Child"));
        QCOMPARE(choice("Shop goods")->currentText(), QString("Vanilla"));
        QCOMPARE(choice("Gold Skulltulas")->currentText(), QString("Vanilla"));
        expectSohsDefaultShuffles();
        QCOMPARE(choice("Lens of Truth")->currentText(), QString("Needed"));
        QCOMPARE(choice("All checks reachable")->currentText(), QString("Off"));
        QCOMPARE(choice("Gossip stones")->currentText(), QString("Give hints"));
        QCOMPARE(choice("Hints from characters")->currentText(), QString("Give hints"));
        dialogButton("OK")->click();
        QVERIFY(shows("Default settings"));
    }

    void dungeonRewardsOffersThreeChoices() {
        button("Settings…")->click();
        QStringList offered;
        for (int index = 0; index < choice("Dungeon rewards")->count(); ++index) {
            offered << choice("Dungeon rewards")->itemText(index);
        }
        QCOMPARE(offered, (QStringList{ "Vanilla", "Shuffled among themselves", "Shuffled" }));
    }

    void rainbowBridgeOffersFiveChoices() {
        button("Settings…")->click();
        QStringList offered;
        for (int index = 0; index < choice("Rainbow Bridge")->count(); ++index) {
            offered << choice("Rainbow Bridge")->itemText(index);
        }
        QCOMPARE(offered,
                 (QStringList{ "Vanilla", "All dungeons", "Medallions", "Stones and medallions", "Always open" }));
    }

    void doorOfTimeOffersFourChoices() {
        button("Settings…")->click();
        QStringList offered;
        for (int index = 0; index < choice("Door of Time")->count(); ++index) {
            offered << choice("Door of Time")->itemText(index);
        }
        QCOMPARE(offered, (QStringList{ "Vanilla", "Stones", "Song only", "Open" }));
    }

    void theDoorOfTimeRowSaysWhatTheDoorNeeds() {
        button("Settings…")->click();
        const QString tip = TipText(choice("Door of Time")->toolTip());
        QVERIFY(tip.split('\n').contains("Vanilla: the door opens when you play the Song of Time at the altar, once "
                                         "Zelda has met you at the castle's moat. She comes after you beat King "
                                         "Dodongo and Barinade. The stones do not count."));
        QVERIFY(tip.split('\n').contains("Stones: the door opens when you play the Song of Time at the altar, once "
                                         "Zelda has met you at the castle's moat, which she does when you hold all "
                                         "three Spiritual Stones."));
        QVERIFY(tip.split('\n').contains("Song only: the door opens when you play the Song of Time at the altar, and "
                                         "asks for nothing else."));
        QCOMPARE(TipText(rowLabel("Door of Time")->toolTip()), tip);
    }

    void aBridgeChoiceIsRemembered() {
        // "All dungeons" is the default, so the window remembers another choice first.
        for (const QString& bridge : QStringList{ "Always open", "All dungeons" }) {
            button("Settings…")->click();
            choice("Rainbow Bridge")->setCurrentText(bridge);
            dialogButton("OK")->click();
            window = std::make_unique<Window>(lichiiPort);
            window->show();
            button("Settings…")->click();
            QCOMPARE(choice("Rainbow Bridge")->currentText(), bridge);
            dialogButton("OK")->click();
        }
    }

    void theKokiriForestRowExplainsClosedDeku() {
        button("Settings…")->click();
        const QString tip = TipText(choice("Kokiri Forest")->toolTip());
        QVERIFY(tip.split('\n').contains("Closed Deku: the way out of the forest is open from the start. Mido still "
                                         "wants a sword and a shield before you reach the Great Deku Tree."));
        QCOMPARE(TipText(rowLabel("Kokiri Forest")->toolTip()), tip);
    }

    void theRainbowBridgeRowSaysWhatTheBridgeNeeds() {
        button("Settings…")->click();
        const QString tip = "Vanilla: the bridge appears once Zelda has met you in the Temple of Time as an adult. She "
                            "comes after you beat Bongo Bongo and Twinrova. The medallions and the Light Arrows do "
                            "not count.\n"
                            "All dungeons: the bridge appears once Zelda has met you in the Temple of Time as an "
                            "adult, which she does only after you have beaten all eight dungeon bosses.\n"
                            "Medallions: the bridge appears once Zelda has met you in the Temple of Time as an adult, "
                            "which she does only when you hold all six medallions. Sheik's lessons at the Temple of "
                            "Time and in Kakariko wait for their medallions too.\n"
                            "Stones and medallions: the bridge appears once Zelda has met you in the Temple of Time as "
                            "an adult, which she does only when you hold all three Spiritual Stones and all six "
                            "medallions. Sheik's lessons at the Temple of Time and in Kakariko wait for their "
                            "medallions too.\n"
                            "Always open: the bridge stands from the start.";
        QCOMPARE(TipText(choice("Rainbow Bridge")->toolTip()), tip);
        QCOMPARE(TipText(rowLabel("Rainbow Bridge")->toolTip()), tip);
    }

    void aGiftGroupSaysWhatItShuffles() {
        button("Settings…")->click();
        listButton("Gifts")->click();
        QStringList tips;
        for (QCheckBox* box : openList("Gifts")->findChildren<QCheckBox*>()) {
            if (box->text() == "Biggoron Quest") {
                tips << TipText(box->toolTip());
            }
        }
        QCOMPARE(tips, QStringList{ "Biggoron Quest: what adult Anju and Biggoron hand you. The trade that starts "
                                    "with the Pocket Egg never begins." });
        closeList("Gifts", "Cancel");
    }

    void theSettingsStartWithSohsDefaultShuffles() {
        button("Settings…")->click();
        expectSohsDefaultShuffles();
    }

    void shopGoodsOffersEachCountUpToSevenAndARandomNumber() {
        button("Settings…")->click();
        QStringList offered;
        for (int index = 0; index < choice("Shop goods")->count(); ++index) {
            offered << choice("Shop goods")->itemText(index);
        }
        QCOMPARE(offered, (QStringList{ "Vanilla", "Goods shuffled among the shops", "One per shop shuffled",
                                        "Two per shop shuffled",
                                        "Three per shop shuffled", "Four per shop shuffled", "Five per shop shuffled",
                                        "Six per shop shuffled", "Seven per shop shuffled",
                                        "A random number per shop" }));
        dialogButton("Cancel")->click();
    }

    QSpinBox* number(const QString& name) const {
        for (QSpinBox* box : dialog()->findChildren<QSpinBox*>()) {
            if (box->accessibleName() == name) {
                return box;
            }
        }
        return nullptr;
    }

    void shopPricesWaitForShopGoodsAndShowOnlyTheNumbersOfTheirChoice() {
        button("Settings…")->click();
        QStringList offered;
        for (int index = 0; index < choice("Shop prices")->count(); ++index) {
            offered << choice("Shop prices")->itemText(index);
        }
        QCOMPARE(offered, (QStringList{ "Vanilla", "Cheap", "Balanced", "One price", "Between two prices" }));
        QCOMPARE(choice("Shop prices")->currentText(), QString("Cheap"));
        const QStringList numbers{ "Shop price", "Lowest shop price", "Highest shop price" };
        for (const QString& name : numbers) {
            QCOMPARE(number(name)->minimum(), 0);
            QCOMPARE(number(name)->maximum(), 995);
            QCOMPARE(number(name)->singleStep(), 5);
        }
        const auto shown = [&] {
            QStringList on;
            for (const QString& name : numbers) {
                if (number(name)->isVisibleTo(dialog())) {
                    on << name;
                }
            }
            if (label("to")->isVisibleTo(dialog())) {
                on << "to";
            }
            return on;
        };
        const auto right = [&](const QWidget* widget) {
            QCoreApplication::processEvents();
            return widget->mapTo(dialog(), QPoint(widget->width(), 0)).x();
        };
        QVERIFY(!choice("Shop prices")->isEnabled());
        choice("Shop prices")->setCurrentText("One price");
        QCOMPARE(shown(), QStringList{});
        choice("Shop goods")->setCurrentText("Four per shop shuffled");
        QVERIFY(choice("Shop prices")->isEnabled());
        QCOMPARE(shown(), QStringList{ "Shop price" });
        choice("Shop prices")->setCurrentText("Between two prices");
        QCOMPARE(shown(), (QStringList{ "Lowest shop price", "Highest shop price", "to" }));
        choice("Shop prices")->setCurrentText("Balanced");
        QCOMPARE(shown(), QStringList{});
        // With no number, the choice spans the row as every other row's does.
        QCOMPARE(right(choice("Shop prices")), right(choice("Shop goods")));
        // Goods moved among the shops keep their own prices.
        choice("Shop goods")->setCurrentText("Goods shuffled among the shops");
        QVERIFY(!choice("Shop prices")->isEnabled());
        choice("Shop goods")->setCurrentText("Vanilla");
        QVERIFY(!choice("Shop prices")->isEnabled());
        QCOMPARE(right(choice("Shop prices")), right(choice("Shop goods")));
        dialogButton("Cancel")->click();
    }

    void shopPricesAreRememberedAndShowInTheDetails() {
        button("Settings…")->click();
        choice("Shop goods")->setCurrentText("Four per shop shuffled");
        choice("Shop prices")->setCurrentText("Between two prices");
        number("Lowest shop price")->setValue(300);
        number("Highest shop price")->setValue(150);
        number("Shop price")->setValue(45);
        dialogButton("OK")->click();
        QVERIFY(shows("Shop goods shuffled"));
        const QStringList details = label("Shop goods shuffled")->toolTip().split('\n');
        QVERIFY(details.contains("Shop prices: Between 150 and 300 rupees"));
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        button("Settings…")->click();
        QCOMPARE(choice("Shop prices")->currentText(), QString("Between two prices"));
        QCOMPARE(number("Lowest shop price")->value(), 150);
        QCOMPARE(number("Highest shop price")->value(), 300);
        // Only the prices in effect are kept, so the single price is back at its default.
        QCOMPARE(number("Shop price")->value(), 100);
        choice("Shop prices")->setCurrentText("One price");
        number("Shop price")->setValue(45);
        dialogButton("OK")->click();
        QVERIFY(label("Shop goods shuffled")->toolTip().split('\n').contains("Shop prices: One price of 45 rupees"));
    }

    void goodsBackAtVanillaLeaveNoPriceChoice() {
        button("Settings…")->click();
        choice("Shop goods")->setCurrentText("Four per shop shuffled");
        choice("Shop prices")->setCurrentText("One price");
        choice("Shop goods")->setCurrentText("Vanilla");
        dialogButton("OK")->click();
        QVERIFY(shows("Default settings"));
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("Default settings"));
    }

    void rememberedPricesWithVanillaGoodsStartAsTheDefaults() {
        QSettings().setValue("seedSettings", R"({"Shop goods": "Vanilla", "Shop prices": "One price", "Shop price": 45})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("Default settings"));
    }

    void theChoicesOfEachColumnLineUp() {
        button("Settings…")->click();
        QCoreApplication::processEvents();
        QMap<int, QSet<int>> columns;
        for (QComboBox* box : dialog()->findChildren<QComboBox*>()) {
            columns[box->parentWidget()->x()] << box->mapTo(dialog(), QPoint(0, 0)).x();
        }
        QCOMPARE(columns.size(), 2);
        for (const QSet<int>& lefts : std::as_const(columns)) {
            QCOMPARE(lefts.size(), 1);
        }
    }

    void theButtonsStayInAShortWindow() {
        button("Settings…")->click();
        const int height = dialog()->height() / 2;
        dialog()->resize(dialog()->width(), height);
        QCoreApplication::processEvents();
        QCOMPARE(dialog()->height(), height);
        for (const QString text : { "Defaults", "OK", "Cancel" }) {
            const QPushButton* shown = dialogButton(text);
            QVERIFY(dialog()->rect().contains(QRect(shown->mapTo(dialog(), QPoint(0, 0)), shown->size())));
        }
        QVERIFY(dialog()->findChild<QScrollArea*>()->verticalScrollBar()->isVisible());
    }

    void whatJoinsTheShuffleHasItsOwnGroup() {
        button("Settings…")->click();
        QStringList titles;
        for (QGroupBox* group : dialog()->findChildren<QGroupBox*>()) {
            titles << group->title();
        }
        QCOMPARE(titles, (QStringList{ "Dungeons", "Shuffle", "World", "Start", "Logic", "Hints" }));
        QCOMPARE(rows("Dungeons"),
                 (QStringList{ "Shuffled dungeons", "Small keys", "Boss keys", "Ganon's boss key",
                              "Maps and compasses" }));
        QCOMPARE(rows("Shuffle"), (QStringList{ "Shop goods", "Shop prices", "Gold Skulltulas", "Gifts", "Songs",
                                                "Loose items", "Dungeon rewards", "Kokiri Sword" }));
        QCOMPARE(rows("World"), (QStringList{ "Kokiri Forest", "Door of Time", "Gerudo Fortress", "Rainbow Bridge",
                                              "Ganon's trials" }));
        QCOMPARE(rows("Start"), (QStringList{ "Age", "Skip", "Items", "Songs", "Hearts", "Tokens" }));
    }

    void theShuffledDungeonsAreNamedAsTheGameNamesThem() {
        button("Settings…")->click();
        QStringList names;
        for (QGroupBox* group : dialog()->findChildren<QGroupBox*>()) {
            if (group->title() == "Dungeons") {
                auto* grid = qobject_cast<QGridLayout*>(
                    qobject_cast<QFormLayout*>(group->layout())->itemAt(0, QFormLayout::FieldRole)->layout());
                for (int column = 0; column < grid->columnCount(); ++column) {
                    for (int row = 0; row < grid->rowCount(); ++row) {
                        names << qobject_cast<QCheckBox*>(grid->itemAtPosition(row, column)->widget())->text();
                    }
                }
            }
        }
        QCOMPARE(names,
                 (QStringList{ "Great Deku Tree", "Dodongo Cavern", "Lord Jabu-Jabu's Belly", "Forest Temple",
                               "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple", "Bottom of the Well",
                               "Ice Cavern", "Gerudo Proving Grounds", "Inside Ganondorf's Castle" }));
    }

    void theSkipRowHasACheckedBoxForEachSkipOneUnderAnother() {
        button("Settings…")->click();
        QCoreApplication::processEvents();
        QStringList names;
        for (QCheckBox* box : skipBoxes()) {
            names << box->text();
            QVERIFY(box->isChecked());
            QCOMPARE(box->x(), skipBoxes().front()->x());
            QVERIFY(box == skipBoxes().front() || box->y() > skipBoxes()[names.size() - 2]->y());
        }
        QCOMPARE(names, (QStringList{ "Opening movie", "Player skippable scenes", "Tutorial messages",
                                      "Saria's greeting 😢" }));
    }

    void anUncheckedSkipShowsInTheSummary_data() {
        QTest::addColumn<QString>("skip");
        QTest::addColumn<QString>("summary");
        QTest::addColumn<QString>("details");
        QTest::newRow("opening movie") << "Opening movie" << "Opening movie played"
                                       << "Skip: Player skippable scenes, Tutorial messages and Saria's greeting";
        QTest::newRow("skippable scenes") << "Player skippable scenes" << "Player skippable scenes played"
                                          << "Skip: Opening movie, Tutorial messages and Saria's greeting";
        QTest::newRow("tutorial messages") << "Tutorial messages" << "Tutorial messages played"
                                           << "Skip: Opening movie, Player skippable scenes and Saria's greeting";
        QTest::newRow("Saria's greeting") << "Saria's greeting 😢" << "Saria's greeting played"
                                          << "Skip: Opening movie, Player skippable scenes and Tutorial messages";
    }

    void anUncheckedSkipShowsInTheSummary() {
        QFETCH(QString, skip);
        QFETCH(QString, summary);
        QFETCH(QString, details);
        button("Settings…")->click();
        skipBox(skip)->setChecked(false);
        dialogButton("OK")->click();
        QVERIFY(shows(summary));
        QVERIFY(label(summary)->toolTip().split('\n').contains(details));
    }

    void theStartWithListHasTheItems() {
        button("Settings…")->click();
        QCOMPARE(itemsToStartWith()->text(), QString("None"));
        itemsToStartWith()->click();
        QCOMPARE(startWithDialog()->windowTitle(), QString("Start with"));
        QStringList names;
        for (QGroupBox* column : startWithDialog()->findChildren<QGroupBox*>()) {
            names << column->title();
            for (QCheckBox* box : column->findChildren<QCheckBox*>()) {
                QVERIFY(!box->isChecked());
                names << box->text();
            }
        }
        QCOMPARE(names, (QStringList{ "Items",         "Kokiri Sword",   "Biggoron Sword",  "Deku Shield",
                                      "Hylian Shield", "Mirror Shield",  "Iron Boots",      "Hover Boots",
                                      "Goron Tunic",   "Zora Tunic",     "Megaton Hammer",  "Boomerang",
                                      "Din's Fire",    "Farore's Wind",  "Nayru's Love",    "Fire Arrow",
                                      "Ice Arrow",     "Light Arrow",    "Lenses of Truth", "Magic Beans",
                                      "Echo Gem",      "Gerudo Pass",    "Ruto's Letter",   "Big Poe",
                                      "Weird Egg",     "Zelda's Letter", "Biggoron Receipt" }));
        QList<QStringList> rows;
        for (QLabel* text : startWithDialog()->findChildren<QLabel*>()) {
            auto* steps = qobject_cast<QComboBox*>(text->buddy());
            QCOMPARE(steps->currentText(), QString("None"));
            rows << QStringList{ text->text() };
            for (int index = 0; index < steps->count(); ++index) {
                rows.back() << steps->itemText(index);
            }
        }
        QCOMPARE(rows, (QList<QStringList>{
                           { "Fairy Slingshot", "None", "30 seeds", "40 seeds", "50 seeds" },
                           { "Fairy Bow", "None", "30 arrows", "40 arrows", "50 arrows" },
                           { "Bomb Bag", "None", "20 bombs", "30 bombs", "40 bombs" },
                           { "Hookshot", "None", "Hookshot", "Longshot" },
                           { "Strength", "None", "Goron Bracelet", "Silver Gauntlets", "Golden Gauntlets" },
                           { "Scale", "None", "Silver Scale", "Golden Scale" },
                           { "Wallet", "None", "Adult's Wallet", "Giant's Wallet" },
                           { "Magic", "None", "Gift of Improved Spin", "Gift of Doubled Magic" },
                           { "Deku Sticks", "None", "10 sticks", "20 sticks", "30 sticks" },
                           { "Deku Nuts", "None", "20 nuts", "30 nuts", "40 nuts" },
                           { "Ocarina", "None", "Fairy Ocarina" },
                           { "Empty Bottles", "None", "1 bottle", "2 bottles", "3 bottles" },
                       }));
        QStringList buttons;
        for (QPushButton* button : startWithDialog()->findChildren<QPushButton*>()) {
            buttons << button->text();
        }
        buttons.sort();
        QCOMPARE(buttons, (QStringList{ "Cancel", "OK" }));
        closeStartWith("Cancel");
    }

    void itemsToStartWithGoIntoTheSeed() {
        button("Settings…")->click();
        startWith({ "Megaton Hammer", "Kokiri Sword", "Hover Boots", "Boomerang", "Hylian Shield" });
        QVERIFY(startWithDialog() == nullptr);
        QCOMPARE(itemsToStartWith()->text(), QString("5 items"));
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 5 items"));
        const QString line = "Start with: Kokiri Sword, Hylian Shield, Hover Boots, Megaton Hammer and Boomerang";
        QVERIFY(label("Starts with 5 items")->toolTip().split('\n').contains(line));

        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Start with"].toArray(),
                 (QJsonArray{ "Kokiri Sword", "Hylian Shield", "Hover Boots", "Megaton Hammer", "Boomerang" }));
        QCOMPARE(listed(1), QStringList{ "Starts with 5 items" });
        QVERIFY(entry("7")->toolTip(1).split('\n').contains(line));
    }

    void heartsAndTokensGoIntoTheSeed() {
        button("Settings…")->click();
        QCOMPARE(number("Hearts")->value(), 3);
        QCOMPARE(number("Tokens")->value(), 0);
        QCOMPARE((QList<int>{ number("Hearts")->minimum(), number("Hearts")->maximum(), number("Tokens")->minimum(),
                              number("Tokens")->maximum() }),
                 (QList<int>{ 1, 20, 0, 100 }));
        number("Hearts")->setValue(7);
        number("Tokens")->setValue(30);
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 7 hearts and 30 tokens"));
        QVERIFY(label("Starts with 7 hearts and 30 tokens")->toolTip().split('\n').contains("Hearts: 7"));

        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Hearts"].toInt(), 7);
        QCOMPARE(settings["Tokens"].toInt(), 30);
    }

    void stepsToStartWithGoIntoTheSeed() {
        button("Settings…")->click();
        startWith({ "Kokiri Sword" }, { { "Fairy Bow", "40 arrows" }, { "Hookshot", "Longshot" } });
        QCOMPARE(itemsToStartWith()->text(), QString("3 items"));
        dialogButton("OK")->click();
        const QString line = "Start with: Kokiri Sword, Fairy Bow (40 arrows) and Longshot";
        QVERIFY(label("Starts with 3 items")->toolTip().split('\n').contains(line));

        QVERIFY(create("8"));
        const QJsonObject settings = ReadJson(library + "/8/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Start with"].toArray(), (QJsonArray{ "Kokiri Sword", "Fairy Bow (40 arrows)", "Longshot" }));
    }

    void oneItemToStartWithIsOneItem() {
        button("Settings…")->click();
        startWith({ "Megaton Hammer" });
        QCOMPARE(itemsToStartWith()->text(), QString("1 item"));
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 1 item"));
    }

    void cancelLeavesTheItemsToStartWith() {
        button("Settings…")->click();
        startWith({ "Iron Boots", "Zora Tunic" });
        itemsToStartWith()->click();
        for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
            QCOMPARE(box->isChecked(), box->text() == "Iron Boots" || box->text() == "Zora Tunic");
            box->setChecked(false);
        }
        closeStartWith("Cancel");
        QCOMPARE(itemsToStartWith()->text(), QString("2 items"));
        dialogButton("Cancel")->click();
        QVERIFY(shows("Default settings"));
    }

    void defaultsClearsTheItemsToStartWith() {
        button("Settings…")->click();
        startWith({ "Boomerang" }, { { "Scale", "Golden Scale" } });
        dialogButton("Defaults")->click();
        QCOMPARE(itemsToStartWith()->text(), QString("None"));
        dialogButton("OK")->click();
        QVERIFY(shows("Default settings"));
    }

    void theSongsListHasTheTwelveSongs() {
        button("Settings…")->click();
        QCOMPARE(songsToStartWith()->text(), QString("None"));
        songsToStartWith()->click();
        QCOMPARE(startWithDialog()->windowTitle(), QString("Start with"));
        QStringList names;
        for (QGroupBox* column : startWithDialog()->findChildren<QGroupBox*>()) {
            names << column->title();
            for (QCheckBox* box : column->findChildren<QCheckBox*>()) {
                QVERIFY(!box->isChecked());
                names << box->text();
            }
        }
        QCOMPARE(names, (QStringList{ "Songs", "Zelda's Lullaby", "Epona's Song", "Saria's Song", "Sun's Song",
                                      "Song of Time", "Song of Storms", "Minuet of the Forest", "Bolero of Fire",
                                      "Serenade of Water", "Requiem of Spirit", "Nocturne of Shadow",
                                      "Prelude of Light" }));
        QVERIFY(startWithDialog()->findChildren<QComboBox*>().isEmpty());
        closeStartWith("Cancel");
    }

    void songsToStartWithGoIntoTheSeed() {
        button("Settings…")->click();
        // The Requiem lands outside the forest, so the forest's way out stands open.
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        startWith({ "Kokiri Sword" });
        startWithSongs({ "Requiem of Spirit", "Sun's Song" });
        QCOMPARE(itemsToStartWith()->text(), QString("1 item"));
        QCOMPARE(songsToStartWith()->text(), QString("2 songs"));
        // Each list keeps what the other holds.
        startWith({ "Kokiri Sword", "Boomerang" });
        QCOMPARE(songsToStartWith()->text(), QString("2 songs"));
        dialogButton("OK")->click();
        const QString summary = "Forest exit open, starts with 2 items and 2 songs";
        QVERIFY(shows(summary));
        const QString line = "Start with: Kokiri Sword, Boomerang, Sun's Song and Requiem of Spirit";
        QVERIFY(label(summary)->toolTip().split('\n').contains(line));

        QVERIFY(create("9"));
        const QJsonObject settings = ReadJson(library + "/9/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Start with"].toArray(),
                 (QJsonArray{ "Kokiri Sword", "Boomerang", "Sun's Song", "Requiem of Spirit" }));
    }

    void theSongsRowAndTheSongsThatStrandAChildExplainThemselves() {
        button("Settings…")->click();
        const QString row = "Songs every new game of this seed starts knowing. You still need an ocarina to play them. "
                            "With the songs shuffled, for each song you start with, one place that would hold a song "
                            "hands you one of the seed's items instead.";
        QCOMPARE(TipText(songsToStartWith()->toolTip()), row);
        for (QLabel* label : dialog()->findChildren<QLabel*>()) {
            if (label->buddy() == songsToStartWith()) {
                QCOMPARE(TipText(label->toolTip()), row);
            }
        }
        songsToStartWith()->click();
        QMap<QString, QString> tips;
        for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
            if (!box->toolTip().isEmpty()) {
                tips[box->text()] = TipText(box->toolTip());
            }
        }
        const QString warp = "Play it only once you know another warp song.";
        const QString forest = "Needs Kokiri Forest at Open or Closed Deku: young Link cannot walk back into a Closed "
                               "forest.";
        QCOMPARE(tips, (QMap<QString, QString>{
                           { "Requiem of Spirit", "Requiem of Spirit: Young Link cannot walk out of the Colossus, and "
                                                  "adult Link only once the desert's gate is open. " +
                                                      warp + " " + forest },
                           { "Bolero of Fire", "Bolero of Fire: Young Link cannot walk out of the middle of the "
                                               "crater, and adult Link only with the Hookshot, the Hover Boots or a "
                                               "grown bean. " +
                                                   warp + " " + forest },
                           { "Serenade of Water", "Serenade of Water: " + forest },
                           { "Nocturne of Shadow", "Nocturne of Shadow: " + forest },
                           { "Prelude of Light", "Prelude of Light: " + forest } }));
        closeStartWith("Cancel");
    }

    void anItemStartsOnlyWithItsPlaceShuffled() {
        button("Settings…")->click();
        const auto grayed = [&] {
            itemsToStartWith()->click();
            QStringList names;
            for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
                if (!box->isEnabled()) {
                    names << box->text();
                }
            }
            closeStartWith("Cancel");
            return names;
        };
        QCOMPARE(grayed(), (QStringList{ "Weird Egg", "Zelda's Letter" }));
        shuffleGifts({ "Malon's Egg", "Zelda's Letter" });
        QCOMPARE(grayed(), QStringList{ "Biggoron Receipt" });
        startWith({ "Weird Egg", "Zelda's Letter" });
        QCOMPARE(itemsToStartWith()->text(), QString("2 items"));
        shuffleGifts({ "Zelda's Letter" });
        QCOMPARE(itemsToStartWith()->text(), QString("1 item"));
        itemsToStartWith()->click();
        QStringList ticked;
        for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
            if (box->isChecked()) {
                ticked << box->text();
            }
        }
        QCOMPARE(ticked, QStringList{ "Zelda's Letter" });
        closeStartWith("Cancel");
    }

    void shufflingGoldSkulltulasTicksTheEchoGem() {
        button("Settings…")->click();
        const auto ticked = [&] {
            itemsToStartWith()->click();
            QStringList names;
            for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
                if (box->isChecked()) {
                    names << box->text();
                }
            }
            closeStartWith("Cancel");
            return names;
        };
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_End);
        QCOMPARE(choice("Gold Skulltulas")->currentText(), QString("All"));
        QCOMPARE(ticked(), QStringList{ "Echo Gem" });
        startWith({ "Kokiri Sword" });
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 1 item, Gold Skulltulas shuffled"));

        // The settings a player kept open as they were, and a move between two shuffled choices keeps the Echo Gem
        // unticked.
        button("Settings…")->click();
        QCOMPARE(ticked(), QStringList{ "Kokiri Sword" });
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_Up);
        QCOMPARE(choice("Gold Skulltulas")->currentText(), QString("In the overworld"));
        QCOMPARE(ticked(), QStringList{ "Kokiri Sword" });
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_Home);
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_End);
        QCOMPARE(ticked(), (QStringList{ "Kokiri Sword", "Echo Gem" }));
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_Home);
        QCOMPARE(choice("Gold Skulltulas")->currentText(), QString("Vanilla"));
        QCOMPARE(ticked(), QStringList{ "Kokiri Sword" });

        // An Echo Gem the player ticked stays ticked through a move to a shuffled choice and back.
        startWith({ "Echo Gem" });
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_End);
        QCOMPARE(ticked(), QStringList{ "Echo Gem" });
        QTest::keyClick(choice("Gold Skulltulas"), Qt::Key_Home);
        QCOMPARE(ticked(), QStringList{ "Echo Gem" });
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 1 item"));
        QVERIFY(label("Starts with 1 item")->toolTip().split('\n').contains("Start with: Echo Gem"));
    }

    void aClosedForestStartsNoWarpSongThatLandsOutside() {
        button("Settings…")->click();
        const QStringList outside = { "Bolero of Fire", "Serenade of Water", "Requiem of Spirit", "Nocturne of Shadow",
                                      "Prelude of Light" };
        // The grayed boxes of the "Songs" list, each named with its tick.
        const auto grayed = [&] {
            songsToStartWith()->click();
            QStringList names;
            for (QCheckBox* box : startWithDialog()->findChildren<QCheckBox*>()) {
                if (!box->isEnabled()) {
                    names << box->text() + (box->isChecked() ? " ticked" : "");
                }
            }
            closeStartWith("Cancel");
            return names;
        };
        QCOMPARE(choice("Kokiri Forest")->currentText(), QString("Closed"));
        QCOMPARE(grayed(), outside);
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        QCOMPARE(grayed(), QStringList{});
        startWithSongs({ "Prelude of Light", "Minuet of the Forest" });
        QCOMPARE(songsToStartWith()->text(), QString("2 songs"));
        choice("Kokiri Forest")->setCurrentText("Closed");
        QCOMPARE(songsToStartWith()->text(), QString("1 song"));
        QCOMPARE(grayed(), outside);
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 1 song"));
        QVERIFY(label("Starts with 1 song")->toolTip().split('\n').contains("Start with: Minuet of the Forest"));
    }

    // Whether a player can pick the "Songs" choice with the words given, and what its tooltip says.
    std::pair<bool, QString> songsChoice(const QString& words) const {
        const auto* model = qobject_cast<const QStandardItemModel*>(choice("Songs")->model());
        const QStandardItem* item = model->item(choice("Songs")->findText(words));
        return { item->isEnabled(), TipText(item->toolTip()) };
    }

    void songsOnDungeonRewardsWaitForWhatTheyNeed() {
        button("Settings…")->click();
        QCOMPARE(choice("Songs")->findText("Dungeon rewards"), 2);
        const std::pair<bool, QString> open{ true, "" };
        QCOMPARE(songsChoice("Dungeon rewards"),
                 std::pair(false, QString("Dungeon rewards can put a warp song where Queen Gohma leaves her Heart "
                                          "Container, so it needs \"Kokiri Forest\" at \"Open\" or \"Closed Deku\".")));
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        QCOMPARE(songsChoice("Dungeon rewards"), open);
        choice("Loose items")->setCurrentText("Vanilla");
        QCOMPARE(songsChoice("Dungeon rewards"),
                 std::pair(false, QString("Dungeon rewards puts songs where the bosses leave their Heart Containers, "
                                          "so it needs \"Loose items\" at \"Shuffled\".")));
        choice("Loose items")->setCurrentText("Shuffled");
        dungeon("Water Temple")->setChecked(false);
        QCOMPARE(songsChoice("Dungeon rewards"),
                 std::pair(false, QString("Dungeon rewards needs \"Water Temple\" among the \"Shuffled dungeons\": "
                                          "one of its songs is found there.")));
        dungeon("Water Temple")->setChecked(true);
        dungeon("Ice Cavern")->setChecked(false);
        QCOMPARE(songsChoice("Dungeon rewards"), open);
        // Taking away what the choice needs moves "Songs" back to its default.
        const std::vector<std::pair<std::function<void()>, std::function<void()>>> takenAndGiven = {
            { [&] { choice("Kokiri Forest")->setCurrentText("Closed"); },
              [&] { choice("Kokiri Forest")->setCurrentText("Closed Deku"); } },
            { [&] { choice("Loose items")->setCurrentText("Vanilla"); },
              [&] { choice("Loose items")->setCurrentText("Shuffled"); } },
            { [&] { dungeon("Great Deku Tree")->setChecked(false); },
              [&] { dungeon("Great Deku Tree")->setChecked(true); } },
        };
        for (const auto& [take, give] : takenAndGiven) {
            choice("Songs")->setCurrentText("Dungeon rewards");
            take();
            QCOMPARE(choice("Songs")->currentText(), QString("Shuffled among themselves"));
            give();
        }
        choice("Songs")->setCurrentText("Dungeon rewards");
        dialogButton("OK")->click();
        QVERIFY(shows("Ice Cavern not shuffled, forest exit open, songs where dungeons end"));
        QVERIFY(label("Ice Cavern not shuffled, forest exit open, songs where dungeons end")
                    ->toolTip()
                    .split('\n')
                    .contains("Songs: Dungeon rewards"));
    }

    void songsAnywhereWaitForAForestThatLetsYoungLinkBackIn() {
        button("Settings…")->click();
        QCOMPARE(choice("Songs")->findText("Anywhere"), 3);
        QCOMPARE(songsChoice("Anywhere"),
                 std::pair(false, QString("Anywhere can put a warp song inside the forest, so it needs \"Kokiri "
                                          "Forest\" at \"Open\" or \"Closed Deku\".")));
        choice("Kokiri Forest")->setCurrentText("Closed Deku");
        QCOMPARE(songsChoice("Anywhere"), std::pair(true, QString()));
        choice("Songs")->setCurrentText("Anywhere");
        choice("Kokiri Forest")->setCurrentText("Closed");
        QCOMPARE(choice("Songs")->currentText(), QString("Shuffled among themselves"));
        choice("Kokiri Forest")->setCurrentText("Open");
        choice("Songs")->setCurrentText("Anywhere");
        dialogButton("OK")->click();
        QVERIFY(shows("Forest open, songs anywhere"));
        QVERIFY(label("Forest open, songs anywhere")->toolTip().split('\n').contains("Songs: Anywhere"));
    }

    void theItemsListShowsNoTooltipWithoutWords() {
        button("Settings…")->click();
        itemsToStartWith()->click();
        QStringList tipped;
        for (QWidget* widget : startWithDialog()->findChildren<QWidget*>()) {
            if (!widget->toolTip().isEmpty() && (qobject_cast<QCheckBox*>(widget) || qobject_cast<QLabel*>(widget))) {
                tipped << widget->property("text").toString();
            }
        }
        QCOMPARE(tipped, (QStringList{ "Magic Beans", "Ruto's Letter", "Big Poe", "Weird Egg", "Zelda's Letter",
                                       "Biggoron Receipt", "Magic" }));
        closeStartWith("Cancel");
    }

    void oneSongToStartWithIsOneSong() {
        button("Settings…")->click();
        startWithSongs({ "Song of Storms" });
        QCOMPARE(songsToStartWith()->text(), QString("1 song"));
        QCOMPARE(itemsToStartWith()->text(), QString("None"));
        dialogButton("OK")->click();
        QVERIFY(shows("Starts with 1 song"));
    }

    void theGiftsListHasTheGroups() {
        button("Settings…")->click();
        listButton("Gifts")->click();
        QStringList names;
        for (QGroupBox* group : openList("Gifts")->findChildren<QGroupBox*>()) {
            names << group->title();
            for (QCheckBox* box : group->findChildren<QCheckBox*>()) {
                names << box->text();
            }
        }
        QCOMPARE(names, (QStringList{ "Gifts", "Minigames", "Characters", "House of Skulltula", "100 Gold Skulltulas",
                                      "Great Fairies", "Story gifts", "Gerudo Pass", "Malon's Egg", "Zelda's Letter",
                                      "Ocarinas", "Cows", "Biggoron Quest" }));
        QComboBox* scrubs = listRow("Gifts", "Deku Scrubs");
        QStringList choices;
        for (int index = 0; index < scrubs->count(); ++index) {
            choices << scrubs->itemText(index);
        }
        QCOMPARE(choices, (QStringList{ "Vanilla", "One Time Rewards" }));
        QStringList buttons;
        for (QPushButton* button : openList("Gifts")->findChildren<QPushButton*>()) {
            buttons << button->text();
        }
        buttons.sort();
        QCOMPARE(buttons, (QStringList{ "Cancel", "OK" }));
        closeList("Gifts", "Cancel");
    }

    void giftGroupsGoIntoTheSeed() {
        button("Settings…")->click();
        shuffleGifts({ "House of Skulltula", "Minigames", "Great Fairies", "Biggoron Quest", "Malon's Egg" });
        QCOMPARE(listButton("Gifts")->text(), QString("5 of 13 groups"));
        dialogButton("OK")->click();
        QVERIFY(shows("5 of 13 gift groups shuffled"));
        QVERIFY(label("5 of 13 gift groups shuffled")
                    ->toolTip()
                    .split('\n')
                    .contains("Gifts: Minigames, House of Skulltula, Great Fairies, Malon's Egg and Biggoron Quest"));

        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Gifts"].toArray(),
                 (QJsonArray{ "Minigames", "House of Skulltula", "Great Fairies", "Malon's Egg", "Biggoron Quest" }));
    }

    void theDekuScrubsChoiceGoesIntoTheSeed() {
        button("Settings…")->click();
        shuffleGifts({ "Characters" }, "One Time Rewards");
        QCOMPARE(listButton("Gifts")->text(), QString("2 of 13 groups"));
        dialogButton("OK")->click();
        QVERIFY(label("2 of 13 gift groups shuffled")
                    ->toolTip()
                    .split('\n')
                    .contains("Gifts: Characters and Deku Scrubs (One Time Rewards)"));
        button("Settings…")->click();
        listButton("Gifts")->click();
        QCOMPARE(listRow("Gifts", "Deku Scrubs")->currentText(), QString("One Time Rewards"));
        closeList("Gifts", "Cancel");
        dialogButton("OK")->click();

        QVERIFY(create("7"));
        const QJsonObject settings = ReadJson(library + "/7/spoiler.json")["settings"].toObject();
        QCOMPARE(settings["Gifts"].toArray(), (QJsonArray{ "Characters", "Deku Scrubs (One Time Rewards)" }));
    }

    void everyGiftGroupShowsAsGiftsShuffled() {
        button("Settings…")->click();
        listButton("Gifts")->click();
        for (QCheckBox* box : openList("Gifts")->findChildren<QCheckBox*>()) {
            box->setChecked(true);
        }
        listRow("Gifts", "Deku Scrubs")->setCurrentText("One Time Rewards");
        closeList("Gifts", "OK");
        QCOMPARE(listButton("Gifts")->text(), QString("All groups"));
        dialogButton("OK")->click();
        QVERIFY(shows("Gifts shuffled"));
        QVERIFY(label("Gifts shuffled")->toolTip().split('\n').contains("Gifts: All"));
    }

    void theHintsChoicesShareAGroup() {
        button("Settings…")->click();
        QCOMPARE(rows("Hints"), (QStringList{ "Gossip stones", "Hints from characters" }));
        QCOMPARE(choice("Hints from characters")->currentText(), QString("Give hints"));
        QStringList choices;
        for (int index = 0; index < choice("Hints from characters")->count(); ++index) {
            choices << choice("Hints from characters")->itemText(index);
        }
        QCOMPARE(choices, (QStringList{ "Give hints", "Vanilla" }));
    }

    void theLogicChoicesShareAGroup() {
        button("Settings…")->click();
        QCOMPARE(rows("Logic"), (QStringList{ "Lens of Truth", "All checks reachable" }));
        QCOMPARE(choice("All checks reachable")->currentText(), QString("Off"));
        QStringList choices;
        for (int index = 0; index < choice("All checks reachable")->count(); ++index) {
            choices << choice("All checks reachable")->itemText(index);
        }
        QCOMPARE(choices, (QStringList{ "Off", "On" }));
    }

    void ganonsBossKeyAnywhereInACastleLeftOutIsNotInTheSummary() {
        // A castle left out of the shuffle keeps the key in its chest, so the choice moves nothing. "Not needed" still
        // starts the game with the key.
        button("Settings…")->click();
        dungeon("Inside Ganondorf's Castle")->setChecked(false);
        choice("Ganon's boss key")->setCurrentText("Anywhere in the castle");
        dialogButton("OK")->click();
        QVERIFY(shows("Inside Ganondorf's Castle not shuffled"));
        QVERIFY(label("Inside Ganondorf's Castle not shuffled")
                    ->toolTip()
                    .split('\n')
                    .contains("Ganon's boss key: Anywhere in the castle"));
        button("Settings…")->click();
        choice("Ganon's boss key")->setCurrentText("Not needed");
        dialogButton("OK")->click();
        QVERIFY(shows("Inside Ganondorf's Castle not shuffled, Ganon's boss key not needed"));
    }

    void theSummaryNamesUpToThreeDungeonsLeftOut() {
        leaveOut({ "Water Temple" });
        QVERIFY(shows("Water Temple not shuffled"));
        leaveOut({ "Fire Temple" });
        QVERIFY(shows("Fire Temple and Water Temple not shuffled"));
        leaveOut({ "Shadow Temple" });
        QVERIFY(shows("Fire Temple, Water Temple and Shadow Temple not shuffled"));
        leaveOut({ "Great Deku Tree" });
        QVERIFY(shows("8 of 12 dungeons shuffled"));
    }

    void aChoiceShowsInTheSummary_data() {
        QTest::addColumn<QString>("setting");
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("summary");
        QTest::newRow("small keys") << "Small keys" << "Not needed" << "Small keys not needed";
        QTest::newRow("small keys in any dungeon") << "Small keys" << "Any dungeon" << "Small keys in any dungeon";
        QTest::newRow("small keys in the overworld") << "Small keys" << "Overworld" << "Small keys in the overworld";
        QTest::newRow("small keys anywhere") << "Small keys" << "Anywhere" << "Small keys anywhere";
        QTest::newRow("any small key fits any lock")
            << "Small keys" << "Any key fits any lock (experimental)" << "Any small key fits any lock";
        QTest::newRow("boss keys") << "Boss keys" << "Not needed" << "Boss keys not needed";
        QTest::newRow("boss keys in any dungeon") << "Boss keys" << "Any dungeon" << "Boss keys in any dungeon";
        QTest::newRow("boss keys in the overworld") << "Boss keys" << "Overworld" << "Boss keys in the overworld";
        QTest::newRow("boss keys anywhere") << "Boss keys" << "Anywhere" << "Boss keys anywhere";
        QTest::newRow("ganon's key in any dungeon")
            << "Ganon's boss key" << "Any dungeon" << "Ganon's boss key in any dungeon";
        QTest::newRow("ganon's key in the overworld")
            << "Ganon's boss key" << "Overworld" << "Ganon's boss key in the overworld";
        QTest::newRow("ganon's key anywhere") << "Ganon's boss key" << "Anywhere" << "Ganon's boss key anywhere";
        QTest::newRow("ganon's key in the castle") << "Ganon's boss key" << "Anywhere in the castle"
                                                    << "Ganon's boss key anywhere in the castle";
        QTest::newRow("ganon's key") << "Ganon's boss key" << "Not needed" << "Ganon's boss key not needed";
        QTest::newRow("forest exit") << "Kokiri Forest" << "Closed Deku" << "Forest exit open";
        QTest::newRow("forest") << "Kokiri Forest" << "Open" << "Forest open";
        QTest::newRow("door") << "Door of Time" << "Open" << "Door of Time open";
        QTest::newRow("door by the stones") << "Door of Time" << "Stones" << "Door by the stones";
        QTest::newRow("door by the song alone") << "Door of Time" << "Song only" << "Door by the song alone";
        QTest::newRow("one carpenter to free") << "Gerudo Fortress" << "Fast" << "One carpenter to free";
        QTest::newRow("carpenters free") << "Gerudo Fortress" << "Free" << "Carpenters free";
        QTest::newRow("bridge") << "Rainbow Bridge" << "Always open" << "Bridge always open";
        QTest::newRow("bridge after two dungeons")
            << "Rainbow Bridge" << "Vanilla" << "Bridge after Bongo Bongo and Twinrova";
        QTest::newRow("bridge by six medallions") << "Rainbow Bridge" << "Medallions" << "Bridge by six medallions";
        QTest::newRow("bridge by all nine rewards")
            << "Rainbow Bridge" << "Stones and medallions" << "Bridge by all nine rewards";
        QTest::newRow("trials") << "Ganon's trials" << "None" << "No trials";
        QTest::newRow("shops") << "Shop goods" << "Four per shop shuffled" << "Shop goods shuffled";
        QTest::newRow("shops at random") << "Shop goods" << "A random number per shop" << "Shop goods shuffled";
        QTest::newRow("dungeon skulltulas")
            << "Gold Skulltulas" << "In dungeons" << "Starts with 1 item, dungeon Gold Skulltulas shuffled";
        QTest::newRow("overworld skulltulas")
            << "Gold Skulltulas" << "In the overworld" << "Starts with 1 item, overworld Gold Skulltulas shuffled";
        QTest::newRow("skulltulas") << "Gold Skulltulas" << "All" << "Starts with 1 item, Gold Skulltulas shuffled";
        QTest::newRow("songs") << "Songs" << "Vanilla" << "Songs not shuffled";
        QTest::newRow("loose items") << "Loose items" << "Vanilla" << "Loose items not shuffled";
        QTest::newRow("kokiri sword") << "Kokiri Sword" << "Shuffled" << "Kokiri Sword shuffled";
        QTest::newRow("dungeon rewards") << "Dungeon rewards" << "Shuffled" << "Dungeon rewards shuffled";
        QTest::newRow("dungeon rewards vanilla") << "Dungeon rewards" << "Vanilla" << "Dungeon rewards not shuffled";
        QTest::newRow("maps") << "Maps and compasses" << "Given at the start"
                              << "Maps and compasses given at the start";
        QTest::newRow("maps in any dungeon")
            << "Maps and compasses" << "Any dungeon" << "Maps and compasses in any dungeon";
        QTest::newRow("maps in the overworld")
            << "Maps and compasses" << "Overworld" << "Maps and compasses in the overworld";
        QTest::newRow("maps anywhere") << "Maps and compasses" << "Anywhere" << "Maps and compasses anywhere";
        QTest::newRow("stones") << "Gossip stones" << "Vanilla" << "No gossip stone hints";
        QTest::newRow("characters") << "Hints from characters" << "Vanilla" << "No hints from characters";
        QTest::newRow("all checks") << "All checks reachable" << "On" << "All checks reachable";
    }

    void aChoiceShowsInTheSummary() {
        QFETCH(QString, setting);
        QFETCH(QString, value);
        QFETCH(QString, summary);
        button("Settings…")->click();
        choice(setting)->setCurrentText(value);
        QCOMPARE(choice(setting)->currentText(), value);
        dialogButton("OK")->click();
        QVERIFY(shows(summary));
        QVERIFY(label(summary)->toolTip().split('\n').contains(setting + ": " + value));
    }

    void longSettingsLeaveTheWindowWidth() {
        const int least = window->minimumSizeHint().width();
        const int width = window->width();
        chooseForestOutKeysInChestsLensNeverNeeded();
        choice("Maps and compasses")->setCurrentText("Vanilla");
        dialogButton("OK")->click();
        QVERIFY(shows("Forest Temple not shuffled, small keys in their own chests, maps and compasses in their own "
                      "chests, Lens never needed"));
        // The layout takes the new text into account once the window's events run.
        QCoreApplication::processEvents();
        QCOMPARE(window->minimumSizeHint().width(), least);
        QCOMPARE(window->width(), width);
    }

    void aSeedMadeBeforeASettingHasNoneOfIt() {
        // The settings of a seed made by Kaepora 0.1.0, whose log ends at the stones and has no gifts, songs, loose
        // items, dungeon rewards or hints from characters.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json",
              R"({"kaepora": "0.1.0", "seed": "OWL",
              "settings": {"Shuffled dungeons": ["Deku Tree", "Dodongo's Cavern",
              "Jabu-Jabu's Belly", "Forest Temple", "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple",
              "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground", "Ganon's Castle"],
              "Small and boss keys": "Anywhere in their dungeon", "Maps and compasses": "Anywhere in their dungeon",
              "Kokiri Forest": "Closed", "Rainbow Bridge": "After the Light Arrows", "Ganon's trials": "All six",
              "Shop goods": "Vanilla", "Lens of Truth": "Needed", "Gossip stones": "Give hints"}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(1), QStringList{ "Ganon's boss key anywhere in the castle, bridge after Bongo Bongo and "
                                         "Twinrova, opening movie played, player "
                                         "skippable scenes played, tutorial messages "
                                         "played, Saria's greeting played, no gifts shuffled, songs not shuffled, "
                                         "loose items not shuffled, dungeon rewards not shuffled, Kokiri Sword "
                                         "shuffled, no hints from characters" });
        const QStringList details = entry("OWL")->toolTip(1).split('\n');
        for (const QString line : { "Rainbow Bridge: Vanilla", "Gifts: Vanilla", "Songs: Vanilla",
                                    "Loose items: Vanilla", "Kokiri Sword: Shuffled", "Dungeon rewards: Vanilla",
                                    "All checks reachable: Off", "Hints from characters: Vanilla" }) {
            QVERIFY2(details.contains(line), qPrintable(line));
        }
        QVERIFY(shows("Default settings"));
    }

    void aSeedMadeBeforeTheOpeningSettingPlaysIt() {
        // The settings of a seed made by Kaepora 0.3.0 with its defaults.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json",
              R"({"kaepora": "0.3.0", "seed": "OWL",
              "settings": {"Shuffled dungeons": ["Deku Tree", "Dodongo's Cavern",
              "Jabu-Jabu's Belly", "Forest Temple", "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple",
              "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground", "Ganon's Castle"],
              "Small and boss keys": "Anywhere in their dungeon", "Maps and compasses": "Anywhere in their dungeon",
              "Kokiri Forest": "Closed", "Rainbow Bridge": "After the Light Arrows", "Ganon's trials": "All six",
              "Start with": [], "Shop goods": "Vanilla", "Gold Skulltulas": "Vanilla", "Gifts": "Vanilla",
              "Songs": "Vanilla", "Loose items": "Vanilla", "Dungeon rewards": "Vanilla", "Lens of Truth": "Needed",
              "Gossip stones": "Give hints", "Hints from characters": "Give hints"}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(1), QStringList{ "Ganon's boss key anywhere in the castle, bridge after Bongo Bongo and "
                                         "Twinrova, opening movie played, player "
                                         "skippable scenes played, tutorial messages "
                                         "played, Saria's greeting played, no gifts shuffled, songs not shuffled, "
                                         "loose items not shuffled, dungeon rewards not shuffled, Kokiri Sword "
                                         "shuffled" });
        QVERIFY(entry("OWL")->toolTip(1).split('\n').contains("Skip: None"));
    }

    void aSeedMadeBeforeTheCutscenesSettingPlaysThem() {
        // The settings of a seed made by Kaepora 0.4.0 with its defaults.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json",
              R"({"kaepora": "0.4.0", "seed": "OWL",
              "settings": {"Shuffled dungeons": ["Deku Tree", "Dodongo's Cavern",
              "Jabu-Jabu's Belly", "Forest Temple", "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple",
              "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground", "Ganon's Castle"],
              "Small and boss keys": "Anywhere in their dungeon", "Maps and compasses": "Anywhere in their dungeon",
              "Kokiri Forest": "Closed", "Rainbow Bridge": "After the Light Arrows", "Ganon's trials": "All six",
              "Opening": "Skipped", "Start with": [], "Shop goods": "Vanilla", "Gold Skulltulas": "Vanilla",
              "Gifts": "Vanilla", "Songs": "Vanilla", "Loose items": "Vanilla", "Dungeon rewards": "Vanilla",
              "Lens of Truth": "Needed", "Gossip stones": "Give hints", "Hints from characters": "Give hints"}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(1), QStringList{ "Ganon's boss key anywhere in the castle, bridge after Bongo Bongo and "
                                         "Twinrova, player skippable scenes played, "
                                         "tutorial messages played, Saria's greeting "
                                         "played, no gifts shuffled, songs not shuffled, loose items not shuffled, "
                                         "dungeon rewards not shuffled, Kokiri Sword shuffled" });
        QVERIFY(entry("OWL")->toolTip(1).split('\n').contains("Skip: Opening movie"));
    }

    void aSeedMadeBeforeTheSkipListSkipsWhatItsOpeningAndCutscenesSay() {
        // The settings of a seed made by Kaepora 0.6.0 with the opening played.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json",
              R"({"kaepora": "0.6.0", "seed": "OWL",
              "settings": {"Shuffled dungeons": ["Deku Tree", "Dodongo's Cavern",
              "Jabu-Jabu's Belly", "Forest Temple", "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple",
              "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground", "Ganon's Castle"],
              "Small and boss keys": "Anywhere in their dungeon", "Maps and compasses": "Anywhere in their dungeon",
              "Kokiri Forest": "Closed", "Rainbow Bridge": "After the Light Arrows", "Ganon's trials": "All six",
              "Opening": "Played", "Cutscenes": "Skipped", "Start with": [], "Shop goods": "Vanilla",
              "Gold Skulltulas": "Vanilla", "Gifts": [], "Songs": "Vanilla", "Loose items": "Vanilla",
              "Dungeon rewards": "Vanilla", "Lens of Truth": "Needed", "Gossip stones": "Give hints",
              "Hints from characters": "Give hints"}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(1), QStringList{ "Ganon's boss key anywhere in the castle, bridge after Bongo Bongo and "
                                         "Twinrova, opening movie played, "
                                         "tutorial messages played, Saria's greeting played, no "
                                         "gifts shuffled, songs not shuffled, loose items not shuffled, dungeon "
                                         "rewards not shuffled, Kokiri Sword shuffled" });
        QVERIFY(entry("OWL")->toolTip(1).split('\n').contains("Skip: Player skippable scenes"));
    }

    void aSeedOfAReleaseWithGiftsShuffledListsItsTwentyOneGifts() {
        // The settings of a seed made by Kaepora 0.2.0 with gifts shuffled. Every release from 0.2.0 to 0.5.0 wrote
        // "Shuffled" for the same 21 gift places: Characters, House of Skulltula, and Minigames without the six bigger
        // bags.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json",
              R"({"kaepora": "0.2.0", "seed": "OWL",
              "settings": {"Shuffled dungeons": ["Deku Tree", "Dodongo's Cavern",
              "Jabu-Jabu's Belly", "Forest Temple", "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple",
              "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground", "Ganon's Castle"],
              "Small and boss keys": "Anywhere in their dungeon", "Maps and compasses": "Anywhere in their dungeon",
              "Kokiri Forest": "Closed", "Rainbow Bridge": "After the Light Arrows", "Ganon's trials": "All six",
              "Shop goods": "Five per shop shuffled", "Shop prices": "Cheap", "Gold Skulltulas": "All",
              "Gifts": "Shuffled", "Songs": "Shuffled among themselves", "Loose items": "Shuffled",
              "Lens of Truth": "Needed", "Gossip stones": "Give hints", "Hints from characters": "Give hints"}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(1), QStringList{ "Ganon's boss key anywhere in the castle, bridge after Bongo Bongo and "
                                         "Twinrova, opening movie played, player "
                                         "skippable scenes played, tutorial messages "
                                         "played, Saria's greeting played, shop goods shuffled, Gold Skulltulas "
                                         "shuffled, 21 gifts shuffled, dungeon rewards not shuffled, Kokiri Sword "
                                         "shuffled" });
        QVERIFY(entry("OWL")->toolTip(1).split('\n').contains(
            "Gifts: Characters, House of Skulltula, and Minigames without the six bigger bags"));
    }

    void aSeedOfTheLastReleaseListsWhatItsDefaultsShuffled() {
        // The settings of a seed made by Kaepora 0.8.0 with its defaults, which shuffled the Kokiri Sword, moved
        // Ganon's boss key with the other keys, and shuffled the carpenters' rescue with the story gifts. JSON escapes
        // write an apostrophe and two parentheses, which moc pairs across a raw string, and ")\"" would end the string.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json",
              R"({"kaepora": "0.8.0", "seed": "OWL",
              "settings": {"Shuffled dungeons": ["Deku Tree", "Dodongo's Cavern",
              "Jabu-Jabu's Belly", "Forest Temple", "Fire Temple", "Water Temple", "Shadow Temple", "Spirit Temple",
              "Bottom of the Well", "Ice Cavern", "Gerudo Training Ground", "Ganon's Castle"],
              "Small and boss keys": "Anywhere in their dungeon", "Maps and compasses": "Anywhere in their dungeon",
              "Kokiri Forest": "Closed", "Door of Time": "Closed", "Rainbow Bridge": "Vanilla",
              "Ganon's trials": "All six", "Age": "Child", "Skip": ["Opening movie", "Player skippable scenes",
              "New area scenes", "Tutorial messages", "Saria\u0027s greeting"], "Start with": [],
              "Shop goods": "Vanilla", "Gold Skulltulas": "Vanilla", "Gifts": ["Minigames", "Characters",
              "House of Skulltula", "Great Fairies", "Story gifts", "Biggoron Quest",
              "Deku Scrubs \u0028One Time Rewards\u0029"],
              "Songs": "Shuffled among themselves", "Loose items": "Shuffled",
              "Dungeon rewards": "Shuffled among themselves", "Lens of Truth": "Needed", "Gossip stones": "Give hints",
              "Hints from characters": "Give hints"}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(1), QStringList{ "Ganon's boss key anywhere in the castle, bridge after Bongo Bongo and "
                                         "Twinrova, 8 of 13 gift groups shuffled, "
                                         "Kokiri Sword shuffled" });
        const QStringList details = entry("OWL")->toolTip(1).split('\n');
        QVERIFY(details.contains("Door of Time: Vanilla"));
        QVERIFY(details.contains("Gifts: All but 100 Gold Skulltulas, Malon's Egg, Zelda's Letter, Ocarinas and Cows"));
    }

    void aSeedWhoseSpoilerLogCannotBeReadIsListed() {
        // What an editor leaves when a letter is typed in front of the log and saved.
        QVERIFY(QDir().mkpath(library + "/OWL/romfs"));
        Write(library + "/OWL/spoiler.json", R"(d{"seed": "OWL", "settings": {}})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(listed(), QStringList{ "OWL" });
        QCOMPARE(listed(1), QStringList{ "Spoiler log cannot be read" });
    }

    void settingsAreRemembered() {
        chooseForestOutKeysInChestsLensNeverNeeded();
        dialogButton("OK")->click();
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("Forest Temple not shuffled, small keys in their own chests, Lens never needed"));
        button("Settings…")->click();
        QVERIFY(!dungeon("Forest Temple")->isChecked());
        QCOMPARE(choice("Small keys")->currentText(), QString("Vanilla"));
        QCOMPARE(choice("Maps and compasses")->currentText(), QString("Own dungeon"));
        QCOMPARE(choice("Lens of Truth")->currentText(), QString("Never needed"));
    }

    void rememberedSettingsWithGiftsShuffledTickEveryGroupOfTheirTime() {
        QSettings().setValue("seedSettings", R"({"Gifts": "Shuffled"})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("4 of 13 gift groups shuffled"));
        button("Settings…")->click();
        listButton("Gifts")->click();
        QStringList ticked;
        for (QCheckBox* box : openList("Gifts")->findChildren<QCheckBox*>()) {
            if (box->isChecked()) {
                ticked << box->text();
            }
        }
        QCOMPARE(ticked, (QStringList{ "Minigames", "Characters", "House of Skulltula", "Story gifts" }));
        QCOMPARE(listRow("Gifts", "Deku Scrubs")->currentText(), QString("Vanilla"));
        closeList("Gifts", "Cancel");
    }

    void rememberedSettingsFromBeforeTheSkipListKeepTheirChoices() {
        QSettings().setValue("seedSettings",
                             R"({"Opening": "Played", "Cutscenes": "Skipped", "Lens of Truth": "Never needed"})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("Opening movie played, Lens never needed"));
        button("Settings…")->click();
        QVERIFY(!skipBox("Opening movie")->isChecked());
        QVERIFY(skipBox("Player skippable scenes")->isChecked());
        QVERIFY(skipBox("Tutorial messages")->isChecked());
        QVERIFY(skipBox("Saria's greeting 😢")->isChecked());
    }

    void rememberedSettingsWithTheDoorClosedReadItAsVanilla() {
        QSettings().setValue("seedSettings", R"({"Door of Time": "Closed", "Lens of Truth": "Never needed"})");
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("Lens never needed"));
        button("Settings…")->click();
        QCOMPARE(choice("Door of Time")->currentText(), QString("Vanilla"));
    }

    void unreadableRememberedSettingsStartAsTheDefaults() {
        for (const QString saved : { "Lens never needed", "{\"Forest\": \"Open\"}" }) {
            QSettings().setValue("seedSettings", saved);
            window = std::make_unique<Window>(lichiiPort);
            window->show();
            QVERIFY2(shows("Default settings"), qPrintable(saved));
        }
    }

    void twoSeedsInARow() {
        QVERIFY(create("7"));
        QVERIFY(create("8"));
        QCOMPARE(listed(), (QStringList{ "8", "7" }));
        QTemporaryDir alone;
        for (const QString seed : { "7", "8" }) {
            QProcess make;
            make.start(qEnvironmentVariable("KAEPORA_MAKE_SEED"), { seed, game, alone.filePath(seed) });
            QVERIFY(make.waitForFinished(MakeTimeout));
            QCOMPARE(make.exitCode(), 0);
            QCOMPARE(FilesIn(library + "/" + seed), FilesIn(alone.filePath(seed)));
        }
    }

    void theWindowShowsTheVersionRunning() {
        QVERIFY(shows("Version " KAEPORA_VERSION));
    }

    void aNewerVersionShowsTheNotice() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        QVERIFY(shows("Kaepora 99.0.0 is out."));
        button("Download")->click();
        QCOMPARE(opened, QList<QUrl>{ QUrl(ReleasePage) });
        QCOMPARE(github.requests, 1);
    }

    void aNewerVersionAsksInAPopup() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        QMessageBox* popup = box();
        QVERIFY(popup != nullptr);
        QCOMPARE(popup->parent(), window.get());
        QCOMPARE(popup->text(), QString("Kaepora 99.0.0 is out. You have " KAEPORA_VERSION "."));
        QCOMPARE(buttonTexts(popup), (QStringList{ "Download", "Later" }));
    }

    void thePopupsDownloadOpensTheReleasePage() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        QVERIFY(box() != nullptr);
        answer("Download");
        QCOMPARE(opened, QList<QUrl>{ QUrl(ReleasePage) });
        QVERIFY(box() == nullptr);
    }

    // The box comes unasked, so a key meant for the window closes it: "Later" is its default and its escape button.
    void returnOrEscapeClosesThePopupWithoutDownloading_data() {
        QTest::addColumn<int>("key");
        QTest::newRow("Return") << int(Qt::Key_Return);
        QTest::newRow("Escape") << int(Qt::Key_Escape);
    }

    void returnOrEscapeClosesThePopupWithoutDownloading() {
        QFETCH(int, key);
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        QMessageBox* popup = box();
        QVERIFY(popup != nullptr);
        QPushButton* later = popup->defaultButton();
        QVERIFY(later != nullptr);
        QCOMPARE(later->text(), QString("Later"));
        QCOMPARE(popup->focusWidget(), later);
        QTest::keyClick(popup, Qt::Key(key));
        // On macOS Qt answers Escape with an animated click, which lets the button go 100 ms later.
        QTRY_VERIFY(box() == nullptr);
        QVERIFY(opened.isEmpty());
    }

    void laterLeavesTheNotice() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        QVERIFY(box() != nullptr);
        answer("Later");
        QVERIFY(box() == nullptr);
        QVERIFY(opened.isEmpty());
        QVERIFY(shows("Kaepora 99.0.0 is out."));
        button("Download")->click();
        QCOMPARE(opened, QList<QUrl>{ QUrl(ReleasePage) });
    }

    void thePopupComesOncePerOpen() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        QVERIFY(box() != nullptr);
        answer("Later");
        auto* check = checkBox("Check for new versions");
        check->click();
        QSignalSpy replies(window->findChild<QNetworkAccessManager*>(), &QNetworkAccessManager::finished);
        check->click();
        QVERIFY(replies.wait());
        QCOMPARE(github.requests, 2);
        QVERIFY(box() == nullptr);
    }

    void aFailedRequestOffersTheNewerVersionSaved_data() {
        QTest::addColumn<QByteArray>("answer");
        QTest::newRow("offline") << QByteArray();
        QTest::newRow("no release yet") << NotFound;
    }

    void aFailedRequestOffersTheNewerVersionSaved() {
        QFETCH(QByteArray, answer);
        QSettings().setValue("latestRelease", QString::fromUtf8(Latest("99.0.0")));
        QVERIFY(openAndAsk(answer));
        QVERIFY(box() != nullptr);
        QCOMPARE(box()->text(), QString("Kaepora 99.0.0 is out. You have " KAEPORA_VERSION "."));
    }

    void anUntickedBoxAsksNothingUntilTicked() {
        QSettings settings;
        settings.setValue("checkForNewVersions", false);
        settings.setValue("latestRelease", QString::fromUtf8(Latest("99.0.0")));
        github.answer = Ok(Latest("99.0.0"));
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QTest::qWait(NoRequestWait);
        QCOMPARE(github.requests, 0);
        QVERIFY(box() == nullptr);
        QVERIFY(button("Download") == nullptr);

        QSignalSpy replies(window->findChild<QNetworkAccessManager*>(), &QNetworkAccessManager::finished);
        checkBox("Check for new versions")->click();
        QVERIFY(replies.wait());
        QCOMPARE(github.requests, 1);
        QVERIFY(box() != nullptr);
    }

    void quietOutcomesShowNothing_data() {
        QTest::addColumn<QByteArray>("answer");
        QTest::newRow("offline") << QByteArray();
        QTest::newRow("no release yet") << NotFound;
        QTest::newRow("not JSON") << Ok("<!DOCTYPE html>");
        QTest::newRow("a version that is not a number") << Ok(Latest("v99.0.0"));
        QTest::newRow("a page on another site")
            << Ok(Latest("99.0.0", "https://example.com/Kaepora-HQ/kaepora/releases/tag/v99.0.0"));
        QTest::newRow("a page of another repository")
            << Ok(Latest("99.0.0", "https://github.com/someone/kaepora/releases/tag/v99.0.0"));
        QTest::newRow("a path out of the releases")
            << Ok(Latest("99.0.0", "https://github.com/Kaepora-HQ/kaepora/releases/tag/../../../someone/kaepora"));
        QTest::newRow("the version running") << Ok(Latest(KAEPORA_VERSION));
        QTest::newRow("an older version") << Ok(Latest("0.0.1"));
    }

    void quietOutcomesShowNothing() {
        QFETCH(QByteArray, answer);
        const QStringList quiet = texts();
        QVERIFY(openAndAsk(answer));
        QCOMPARE(texts(), quiet);
        QVERIFY(button("Download") == nullptr);
        QVERIFY(box() == nullptr);
    }

    void theBoxTurnsTheCheckOff() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        auto* check = checkBox("Check for new versions");
        QCOMPARE(check->text(), QString("Check for new versions"));
        QVERIFY(check->isChecked());
        check->click();
        QVERIFY(!shows("Kaepora 99.0.0 is out."));
        QVERIFY(button("Download") == nullptr);

        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(!checkBox("Check for new versions")->isChecked());
        QVERIFY(button("Download") == nullptr);
        QTest::qWait(NoRequestWait);
        QCOMPARE(github.requests, 1);
    }

    void everyOpenAsks() {
        QVERIFY(openAndAsk(NotFound));
        QVERIFY(openAndAsk(NotFound));
        QCOMPARE(github.requests, 2);
    }

    void aNewerVersionIsRememberedUntilItRuns() {
        QVERIFY(openAndAsk(Ok(Latest("99.0.0"))));
        github.answer = NotFound;
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(shows("Kaepora 99.0.0 is out."));

        QSettings().setValue("latestRelease", QString::fromUtf8(Latest(KAEPORA_VERSION)));
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(button("Download") == nullptr);
    }

    void untickingStopsARequestInFlight() {
        github.requested = [this] {
            // The offscreen platform warns when a window shows. From the request on, nothing may.
            QTest::failOnWarning();
            checkBox("Check for new versions")->click();
        };
        QVERIFY(openAndAsk(ToTheTag));
        QTest::qWait(NoRequestWait);
        QCOMPARE(github.requests, 1);
    }

    void theChecksButtonWaitsForASeedInUse() {
        QVERIFY(!button("Checks")->isEnabled());
        QCOMPARE(button("Checks")->toolTip(), "Use a seed to follow its checks.");
        putChecksInLibrary("7", "Kokiri Forest", { "KF Kokiri Sword Chest" });
        openWithSeedInUse("7");
        QVERIFY(button("Checks")->isEnabled());
        QCOMPARE(button("Checks")->toolTip(), "");
    }

    void aSeedMadeBeforeTheListOfChecksSaysSo() {
        putInLibrary("7", "0.1.0", {});
        openWithSeedInUse("7");
        button("Checks")->click();
        QVERIFY(box() != nullptr);
        QCOMPARE(box()->text(), "This seed was made by an older Kaepora, which kept no list of its checks. Make a new "
                                "seed to follow its checks.");
        QCOMPARE(checksList(), nullptr);
    }

    void theChecksFollowTheSeedInUseAndCloseWithoutOneOrWithTheWindow() {
        putChecksInLibrary("7", "Kokiri Forest", { "KF Kokiri Sword Chest" });
        putChecksInLibrary("8", "Lost Woods", { "LW Skull Kid" });
        openWithSeedInUse("7");
        button("Checks")->click();
        QVERIFY(checksList() != nullptr);
        QCOMPARE(checksAreas(), QStringList{ "Kokiri Forest" });
        button("Checks")->click();
        QCOMPARE(checksAreas(), QStringList{ "Kokiri Forest" });

        select("8");
        QVERIFY(use());
        QCOMPARE(checksAreas(), QStringList{ "Lost Woods" });
        button("Delete")->click();
        answer("Delete");
        QTRY_COMPARE(checksList(), nullptr);

        select("7");
        QVERIFY(use());
        button("Checks")->click();
        QVERIFY(checksList() != nullptr);
        window->close();
        QTRY_COMPARE(checksList(), nullptr);
    }

    // It reads the game through the channel of the program it was opened for, while the seed in use stays.
    void theChecksWindowClosesWhenPlayWithChanges() {
#ifdef Q_OS_MACOS
        QSKIP("Lichii is the one program on macOS");
#endif
        putChecksInLibrary("7", "Kokiri Forest", { "KF Kokiri Sword Chest" });
        openWithSeedInUse("7");
        button("Checks")->click();
        QVERIFY(checksList() != nullptr);
        pick("Fritchii");
        QVERIFY2(shows("Seed 7 is in use"), qPrintable(texts().join("\n")));
        QTRY_COMPARE(checksList(), nullptr);
    }

    void aReadSentForOneSeedNeverReachesTheNextSeedsList() {
        putChecksInLibrary("7", "Kokiri Forest", { "KF Kokiri Sword Chest" });
        putChecksInLibrary("8", "Lost Woods", { "LW Skull Kid", "LW Ocarina Memory Game" });
        FakeLichii lichii({ { MenuState.name, ValueType::Enum, Murmur3("None") },
                            { .name = Scene.name, .type = ValueType::String64, .text = "KokiriForest_Child" },
                            { "IsTreasureBoxOpen.1", ValueType::Bool, 0 } });
        lichiiPort = lichii.port;
        openWithSeedInUse("7");
        button("Checks")->click();
        QTRY_COMPARE(checksWindow()->findChild<QLabel*>()->text(), "0 of 1 checks taken");
        // Qt moves a window that would reopen past the screen's edge, and the window's first size follows the
        // system's fonts, so the window is left well inside the screen.
        const QRect screen = checksWindow()->screen()->availableGeometry();
        checksWindow()->setGeometry(
            QRect(screen.topLeft() + QPoint(screen.width(), screen.height()) / 8, screen.size() / 2));
        const QRect left = checksWindow()->geometry();
        // The chest opens and closes all the time, so each read of the game changes, and reads sent for seed 7 wait
        // while the window is held.
        std::atomic<bool> playing = true;
        std::thread chest([&] {
            for (quint32 open = 1; playing; open ^= 1) {
                lichii.set("IsTreasureBoxOpen.1", open);
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        });
        select("8");
        button("Use this seed")->click();
        QThread::msleep(1500);
        const bool used = QTest::qWaitFor([&] { return button("Use this seed")->isEnabled(); }, MakeTimeout);
        playing = false;
        chest.join();
        QVERIFY(used);
        QTRY_COMPARE(checksAreas(), QStringList{ "Lost Woods" });
        QCOMPARE(checksWindow()->geometry(), left);
    }

    void aGameFileWithoutPicturesOpensNoTracker() {
        const QString game = QDir::home().filePath("game.nup");
        Write(game, {});
        QSettings().setValue("gameFile", game);
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        button("Tracker")->click();
        QTRY_VERIFY(box() != nullptr);
        QVERIFY2(box()->text().endsWith("\n\nthe container ends early"), qPrintable(box()->text()));
        QCOMPARE(trackerWindow(), nullptr);
    }

    void theTrackerOpensOnceWithItsLineAndClosesWithTheWindow() {
        button("Tracker")->click();
        QLabel* line = label("The tracker is reading its pictures from the game file.");
        QVERIFY(line != nullptr && line->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(trackerWindow() != nullptr, MakeTimeout);
        const QPointer opened = qobject_cast<TrackerWindow*>(trackerWindow());
        emit opened->statusChanged("A sentence of the test's own.");
        QVERIFY(shows("A sentence of the test's own."));
        button("Tracker")->click();
        QVERIFY(shows("A sentence of the test's own."));

        opened->close();
        QTRY_VERIFY(opened.isNull());
        QVERIFY(!line->isVisible());

        button("Tracker")->click();
        QTRY_VERIFY_WITH_TIMEOUT(trackerWindow() != nullptr, MakeTimeout);
        window->close();
        QTRY_COMPARE(trackerWindow(), nullptr);
    }

    // A tracker reads through the channel of the program it was opened for.
    void theTrackerClosesWhenPlayWithChanges() {
#ifdef Q_OS_MACOS
        QSKIP("Lichii is the one program on macOS");
#endif
        button("Tracker")->click();
        QTRY_VERIFY_WITH_TIMEOUT(trackerWindow() != nullptr, MakeTimeout);
        pick("Fritchii");
        QTRY_COMPARE(trackerWindow(), nullptr);
    }

    void aBossMarkFillsItsCell() {
        button("Tracker")->click();
        QTRY_VERIFY_WITH_TIMEOUT(trackerWindow() != nullptr, MakeTimeout);
        const std::vector<CellView> cells = Tracker().cells();
        const auto gohma = std::ranges::find(cells, "Gohma", &CellView::name);
        QVERIFY(gohma != cells.end());
        const QRect box = TrackerBoxes({ .cell = 48, .background = {}, .hidden = {} }, cells)[gohma - cells.begin()];
        const QImage shot = trackerWindow()->grab(box).toImage();
        int drawn = 0;
        for (int x = 0; x < shot.width(); ++x) {
            for (int y = 0; y < shot.height(); ++y) {
                if (shot.pixel(x, y) != shot.pixel(0, 0)) {
                    ++drawn;
                    break;
                }
            }
        }
        QVERIFY2(drawn >= shot.width() * 3 / 4, qPrintable(QString("%1 of %2 columns").arg(drawn).arg(shot.width())));
    }

    void aTrackerOpenedBeforeTriforcesGameIsFoundClosesOnceItIs() {
#ifndef Q_OS_LINUX
        QSKIP("Triforce keeps its record on Windows in the registry, which here is the real one");
#endif
        QSettings().setValue("playWith", "Triforce");
        reopen();
        QVERIFY2(shows(NoTriforce), qPrintable(texts().join("\n")));
        button("Tracker")->click();
        QTRY_VERIFY_WITH_TIMEOUT(trackerWindow() != nullptr, MakeTimeout);
        buildTriforce(triforceGame());
        chooseInRow("Triforce (optional)", triforceProgram(triforceGame()));
        QVERIFY2(shows(triforceLine(triforceGame())), qPrintable(texts().join("\n")));
        QTRY_COMPARE(trackerWindow(), nullptr);
    }

    void theTrackerShowsTheRewardsWhileTheSeedInUseWaitsForThem() {
        SeedSettings stones;
        stones.doorOfTime = DoorOfTime::Stones;
        putInLibrary("7", KAEPORA_VERSION, stones);
        putInLibrary("8", KAEPORA_VERSION, {});
        openWithSeedInUse("7");
        button("Tracker")->click();
        QTRY_VERIFY_WITH_TIMEOUT(trackerWindow() != nullptr, MakeTimeout);
        const std::vector<CellView> cells = Tracker().cells();
        const auto gohma = std::ranges::find(cells, "Gohma", &CellView::name);
        const QPoint place =
            TrackerBoxes({ .cell = 48, .background = {}, .hidden = {} }, cells)[gohma - cells.begin()].center();
        const auto nameAt = [&] {
            QHelpEvent help(QEvent::ToolTip, place, trackerWindow()->mapToGlobal(place));
            QApplication::sendEvent(trackerWindow(), &help);
            return QToolTip::text();
        };
        QTRY_COMPARE(nameAt(), QString("Kokiri Emerald"));
        select("8");
        QVERIFY(use());
        QTRY_COMPARE(nameAt(), QString("Gohma"));
    }

    // On macOS the emulator is an app, a folder, and Play starts the program its Info.plist names.
    void playStartsLichiiWithItsDebugServerOn() {
#ifdef Q_OS_WIN
        QSKIP("A shell script stands in for Lichii");
#else
        const QString program = chooseAnEmulatorProgram();
        const QString given = QDir::home().filePath("given");
        Write(program, "#!/bin/sh\nprintf '%s\\n' \"$EDEN_NX2_DEBUG_SERVER\" \"$@\" > '" + given.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(program, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        const QString game = QDir::home().filePath("game.nup");
        Write(game, {});
        Write(mods + "/Kaepora/seed.txt", "7");
        QSettings().setValue("gameFile", game);
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(button("Play")->isEnabled());
        button("Play")->click();
        QTRY_COMPARE(QString::fromUtf8(Read(given)), QString("127.0.0.1:%1\n-g\n%2\n").arg(lichiiPort).arg(game));
#endif
    }

    // Every system runs this test, so each draws these colors. The hash reads its text four bytes at a time, and the
    // four texts end with each number of bytes left over.
    void aRandomColorComesFromTheSeedAndTheEntry() {
        QCOMPARE(Hex(RandomColor("6332265119", Entry("Link.KokiriTunic"))), QString("#a1fe16"));
        QCOMPARE(Hex(RandomColor("6332265119", Entry("Link.Hair"))), QString("#25a7aa"));
        QCOMPARE(Hex(RandomColor("7", Entry("Link.KokiriTunic"))), QString("#578cdf"));
        QCOMPARE(Hex(RandomColor("OWL", Entry("Link.Hair"))), QString("#696e08"));
    }

    // An effect's color is its light, and so is Navi's: at Random a seed gives a light its hue at full brightness, also
    // where the light takes the color of the entry it follows, and any other entry its color as drawn.
    void aLightsRandomColorIsAtFullBrightness() {
        QCOMPARE(std::ranges::count(ColorEntries(), "Navi.IdlePrimary", &ColorEntry::id), 1);
        const ColorChoices choices = EveryEntryAt(ColorChoice::Random);
        for (int seed = 1; seed <= 50; ++seed) {
            const std::map<std::string, Rgb> colors = SeedColors(choices, std::to_string(seed));
            for (const ColorEntry& entry : ColorEntries()) {
                const Rgb color = colors.at(entry.id);
                const uint32_t bits = Murmur3(std::format("{}/{}", seed, ColorSource(choices, entry).id));
                if (entry.light) {
                    QCOMPARE(std::max({ color.red, color.green, color.blue }), uint8_t(255));
                } else {
                    QCOMPARE(color, (Rgb{ uint8_t(bits), uint8_t(bits >> 8), uint8_t(bits >> 16) }));
                }
            }
        }
    }

    // Navi's glow beside Link follows her body, a light like it: at Random a seed gives the two one color at full
    // brightness; a color picked for her body goes to both; one picked for the glow stays its own.
    void naviBesideLinkFollowsHerBody() {
        const std::string body = "Navi.IdlePrimary";
        const std::string glow = "Navi.IdleSecondary";
        QCOMPARE(Entry(glow).follows, body);
        ColorChoices choices = EveryEntryAt(ColorChoice::Random);
        for (int seed = 1; seed <= 20; ++seed) {
            const std::map<std::string, Rgb> colors = SeedColors(choices, std::to_string(seed));
            const Rgb color = colors.at(body);
            QCOMPARE(colors.at(glow), color);
            QCOMPARE(std::max({ color.red, color.green, color.blue }), uint8_t(255));
        }
        const Rgb picked{ 0x20, 0x60, 0xff };
        choices.at(body) = { .choice = ColorChoice::Custom, .picked = picked };
        QCOMPARE(SeedColors(choices, "7").at(glow), picked);
        const Rgb own{ 0xff, 0x80, 0x00 };
        choices.at(glow) = { .choice = ColorChoice::Custom, .picked = own };
        const std::map<std::string, Rgb> colors = SeedColors(choices, "7");
        QCOMPARE(colors.at(glow), own);
        QCOMPARE(colors.at(body), picked);
    }

    // Every system runs this test, so each writes these tints for a seed with every effect at Random.
    void aSeedsEffectTintsAreTheSameOnEverySystem() {
        std::string written;
        for (const EffectColor& tint : EffectColors(SeedColors(EveryEntryAt(ColorChoice::Random), "6332265119"))) {
            written += std::format("{} {} {:08x} {:08x} {:08x}\n", tint.user, tint.effectSet,
                                   std::bit_cast<uint32_t>(tint.red), std::bit_cast<uint32_t>(tint.green),
                                   std::bit_cast<uint32_t>(tint.blue));
        }
        QCOMPARE(QString::fromStdString(written.substr(0, written.find('\n'))),
                 QString("Player Ply_Attack_Rotation_00 3d7c0000 3eb7c000 3f800000"));
        QCOMPARE(std::ranges::count(written, '\n'), 45);
        QCOMPARE(Murmur3(written), 946582664u);
    }

    // A tint is written in steps of 1/4096, so a channel may be off white by half a step.
    void aChosenWhiteDrawsEachCallWhite() {
        std::map<std::string, Rgb> white;
        for (const ColorEntry& entry : ColorEntries()) {
            if (!entry.effects.empty()) {
                white.emplace(entry.id, Rgb{ 255, 255, 255 });
            }
        }
        const std::vector<EffectColor> tints = EffectColors(white);
        auto tint = tints.begin();
        for (const ColorEntry& entry : ColorEntries()) {
            for (const EffectPart& part : entry.effects) {
                QCOMPARE(tint->effectSet, part.effectSet);
                const std::array drawn = { part.own[0] * tint->red, part.own[1] * tint->green,
                                           part.own[2] * tint->blue };
                for (const float channel : drawn) {
                    QVERIFY2(std::abs(channel - 1) <= 0.5f / 4096, std::format("{} {}", entry.id, channel).c_str());
                }
                ++tint;
            }
        }
        QVERIFY(tint == tints.end());
        for (const std::string_view id : { "Navi.NPCPrimary", "Navi.EnemyPrimary" }) {
            const auto entry = std::ranges::find(ColorEntries(), id, &ColorEntry::id);
            QVERIFY2(entry != ColorEntries().end(), id.data());
            const std::vector<EffectPart>& calls = entry->effects;
            QVERIFY2(std::ranges::any_of(calls, [&](const EffectPart& call) { return call.own != calls.front().own; }),
                     id.data());
        }
    }

    // Every system runs this test, so each writes these values for a seed with every material entry at Random.
    void aSeedsMaterialValuesAreTheSameOnEverySystem() {
        std::map<std::string, Rgb> colors;
        for (const ColorEntry& entry : ColorEntries()) {
            if (!entry.materials.empty()) {
                colors.emplace(entry.id, RandomColor("6332265119", entry));
            }
        }
        QCOMPARE(colors.size(), size_t(5));
        std::string written;
        for (const MaterialValue& value : MaterialValues(colors)) {
            written += std::format("{} {} {:016x} {:08x} {:08x} {:08x}\n", value.path, value.material, value.parameter,
                                   std::bit_cast<uint32_t>(value.rgb[0]), std::bit_cast<uint32_t>(value.rgb[1]),
                                   std::bit_cast<uint32_t>(value.rgb[2]));
        }
        QCOMPARE(QString::fromStdString(written.substr(0, written.find('\n'))),
                 QString("Model/Weapon_Sword_Master.Weapon_Sword_Master.bfres.zs Mt_Weapon_Sword_Master "
                         "68e131e72bcd91ad 3cae0000 3db80000 3ae00000"));
        QCOMPARE(std::ranges::count(written, '\n'), 48);
        QCOMPARE(Murmur3(written), 301743300u);
    }

    void aSeedsSwirlColorsAreTheSameOnEverySystem() {
        const SwirlColors swirls = SpinSwirlColors(SeedColors(EveryEntryAt(ColorChoice::Random), "6332265119"));
        QVERIFY(swirls.spin == (std::array{ 31 / 4096.0, 811 / 4096.0, 1.0 }));
        QVERIFY(swirls.improvedSpin == swirls.spin);
    }

    void aFollowerAtRandomTakesItsLeadersColor() {
        const std::string leader = "SpinAttack.Level1Secondary";
        const std::string follower = "SpinAttack.Level2Secondary";
        QCOMPARE(Entry(follower).follows, leader);
        ColorChoices choices = EveryEntryAt(ColorChoice::Random);
        for (int seed = 1; seed <= 50; ++seed) {
            const std::map<std::string, Rgb> colors = SeedColors(choices, std::to_string(seed));
            for (const ColorEntry& entry : ColorEntries()) {
                if (!entry.follows.empty()) {
                    QCOMPARE(colors.at(entry.id), colors.at(entry.follows));
                }
            }
        }
        // A lock keeps a choice from the window's buttons and leaves the color it takes.
        choices.at(follower).locked = true;
        QCOMPARE(SeedColors(choices, "7").at(follower), SeedColors(choices, "7").at(leader));
        const Rgb picked{ 0xc0, 0x30, 0x80 };
        choices.at(leader) = { .choice = ColorChoice::Custom, .picked = picked };
        QCOMPARE(SeedColors(choices, "7").at(follower), picked);
        choices.at(leader).choice = ColorChoice::Vanilla;
        const std::map<std::string, Rgb> colors = SeedColors(choices, "7");
        QVERIFY(!colors.contains(leader) && !colors.contains(follower));
    }

    void aFollowerWithAChoiceOfItsOwnKeepsIt() {
        const std::string leader = "SpinAttack.Level1Secondary";
        const std::string follower = "SpinAttack.Level2Secondary";
        ColorChoices choices = EveryEntryAt(ColorChoice::Random);
        const Rgb picked{ 0x12, 0x34, 0x56 };
        choices.at(follower) = { .choice = ColorChoice::Custom, .picked = picked };
        std::map<std::string, Rgb> colors = SeedColors(choices, "7");
        QCOMPARE(colors.at(follower), picked);
        QCOMPARE(colors.at(leader), RandomColor("7", Entry(leader)));
        choices.at(follower).choice = ColorChoice::Vanilla;
        colors = SeedColors(choices, "7");
        QVERIFY(!colors.contains(follower) && colors.contains(leader));
    }

    void aFollowersSwatchShowsTheColorItTakes() {
        QSettings().remove("colors");
        QSettings().setValue("colors/SpinAttack.Level1Secondary", "#c03080");
        openWithSeedInUse("7");
        QVERIFY(openColors());
        const ColorRow leader = showEntry(Entry("SpinAttack.Level1Secondary"));
        const ColorRow follower = showEntry(Entry("SpinAttack.Level2Secondary"));
        QCOMPARE(follower.choice->currentText(), QString("Random"));
        QCOMPARE(Shown(follower.swatch), QString("#c03080"));
        leader.choice->setCurrentText("Random");
        QCOMPARE(Shown(follower.swatch), Hex(RandomColor("7", Entry("SpinAttack.Level1Secondary"))));
        leader.choice->setCurrentText("Vanilla");
        QCOMPARE(Shown(follower.swatch), QString("?"));
    }

    // The choices a player kept name some entries alone. Each keeps its meaning, and an entry with none kept, as every
    // effect and every material entry may be, is Random.
    void aChoiceKeptByAnEarlierBuildKeepsItsMeaning() {
        QSettings().remove("colors");
        QSettings().setValue("colors/Link.Hair", "Vanilla");
        QSettings().setValue("colors/Swords.KokiriBlade", "#123456");
        QSettings().setValue("colors/Link.Boots", "Random");
        QSettings().setValue("colorLocks", QStringList{ "Link.Hair" });
        const ColorChoices choices = RememberedColors();
        QCOMPARE(choices.at("Link.Hair"), (EntryColor{ .choice = ColorChoice::Vanilla, .locked = true }));
        QCOMPARE(choices.at("Swords.KokiriBlade"),
                 (EntryColor{ .choice = ColorChoice::Custom, .picked = { 0x12, 0x34, 0x56 } }));
        QCOMPARE(choices.at("Link.Boots"), EntryColor{});
        for (const std::string_view id : { "Trails.KokiriSword", "Navi.IdlePrimary", "Navi.IdleSecondary",
                                           "Navi.NPCPrimary", "Navi.EnemyPrimary" }) {
            QVERIFY2(choices.contains(std::string(id)), id.data());
        }
        for (const ColorEntry& entry : ColorEntries()) {
            if (entry.parts.empty()) {
                QVERIFY2(choices.at(entry.id) == EntryColor{}, entry.id.c_str());
            }
        }
    }

    void everyEntryIsRandomUntilAChoiceIsKept() {
        QSettings().remove("colors");
        ColorChoices choices = RememberedColors();
        QCOMPARE(choices.size(), ColorEntries().size());
        for (const ColorEntry& entry : ColorEntries()) {
            QVERIFY2(choices.at(entry.id).choice == ColorChoice::Random, entry.id.c_str());
        }
        choices.at("Link.Hair").choice = ColorChoice::Vanilla;
        RememberColors(choices);
        QVERIFY(RememberedColors() == choices);
        const std::map<std::string, Rgb> colors = SeedColors(choices, "7");
        QCOMPARE(colors.size(), ColorEntries().size() - 1);
        QVERIFY(!colors.contains("Link.Hair"));
        QCOMPARE(Hex(colors.at("Link.KokiriTunic")), Hex(RandomColor("7", Entry("Link.KokiriTunic"))));
    }

    // In the mod in use, the first band of each entry of textures alone has the drawn color as its mean where no texel
    // of the band reaches white, and no channel above the drawn color's where lit texels do. A few such texels move the
    // mean less than the encoder does, so a band counts as reaching white from 1% of its texels. Seed 7 draws both
    // kinds.
    void aSeedInUseHoldsItsColorsUpToWhite() {
        const std::string seedText = "7";
        QVERIFY(randomizeAllColors());
        QVERIFY(create(QString::fromStdString(seedText)));
        const Files seed = FilesIn(library + "/" + QString::fromStdString(seedText) + "/romfs");
        QVERIFY(use());
        QVERIFY(box() == nullptr);
        const Files used = inUse();

        GameFile files(QFileInfo(game).filesystemFilePath());
        const auto read = [&](const ColorPart& part) {
            const std::string from = GameTexture(part.texture);
            const std::string original = Decompress(files.Read("Tex/" + from + ".bntx.zs"));
            return std::pair{
                from == part.texture ? original : RenameTexture(original, from, part.texture),
                Decompress(used.value(QString::fromStdString("Tex/" + part.texture + ".bntx.zs")).toStdString())
            };
        };
        const Band everyTexel{ .hue = { 0, 360 }, .saturation = { 0, 1 }, .value = { 0, 1 } };
        size_t reachWhite = 0;
        size_t holdTheColor = 0;
        QVERIFY(used.contains(QString::fromUtf8(EffectLinkPath)));
        for (const ColorEntry& entry : ColorEntries()) {
            if (entry.parts.empty()) {
                continue;
            }
            for (const ColorPart& part : entry.parts) {
                const auto [was, is] = read(part);
                QVERIFY2(is != was, part.texture.c_str());
            }
            if (!entry.materials.empty()) {
                continue;
            }
            const ColorPart& first = entry.parts.front();
            const auto [was, is] = read(first);
            const Picture game = ReadLevels(was, first.texture).front();
            // The written texels where the game's are in the band, each showing as much as the game's.
            Picture band = ReadLevels(is, first.texture).front();
            size_t shown = 0;
            size_t white = 0;
            for (size_t texel = 0; texel < band.rgba.size(); texel += 4) {
                const Rgb color{ uint8_t(game.rgba[texel]), uint8_t(game.rgba[texel + 1]),
                                 uint8_t(game.rgba[texel + 2]) };
                band.rgba[texel + 3] = InBand(first.band, color) ? game.rgba[texel + 3] : char(0);
                if (band.rgba[texel + 3] != 0) {
                    ++shown;
                    white += std::max({ uint8_t(band.rgba[texel]), uint8_t(band.rgba[texel + 1]),
                                        uint8_t(band.rgba[texel + 2]) }) >= 250;
                }
            }
            const Rgb mean = MeanColor(band, everyTexel);
            const Rgb color = RandomColor(seedText, entry);
            const QString seen = QString("%1: %2 for %3").arg(entry.id.c_str(), Hex(mean), Hex(color));
            if (white * 100 >= shown) {
                ++reachWhite;
                QVERIFY2(mean.red <= color.red + 4 && mean.green <= color.green + 4 && mean.blue <= color.blue + 4,
                         qPrintable(seen));
            } else {
                ++holdTheColor;
                QVERIFY2(Near(mean, color, 4), qPrintable(seen));
            }
        }
        QVERIFY(reachWhite > 0 && holdTheColor > 0);

        const std::string dictionary = Dictionary(files, "zs.zsdic");
        const std::string table = Decompress(used.value(QString::fromUtf8(SizeTablePath)).toStdString());
        const std::string texture = "Mt_Silver_Armor_Adult_Gauntlet_Silver_Alb";
        const std::string copy = "Mt_Silver_Armor_Adult_Gauntlet_SilGld_Alb";
        const QString gold = "Model/Armor_Adult_Gauntlet_Gold.Armor_Adult_Gauntlet_Gold.bfres.zs";
        QVERIFY2(used.contains(gold), qPrintable(gold));
        size_t copies = 0;
        for (const Material& material : ReadMaterials(Decompress(used.value(gold).toStdString(), dictionary))) {
            QVERIFY(std::ranges::count(material.textures, texture) == 0);
            copies += std::ranges::count(material.textures, copy);
        }
        QVERIFY2(copies > 0, qPrintable(gold));
        const std::string kept =
            Decompress(used.value(QString::fromStdString("Tex/" + copy + ".bntx.zs")).toStdString());
        QVERIFY(kept == RenameTexture(Decompress(files.Read("Tex/" + texture + ".bntx.zs")), texture, copy));
        const uint32_t key = Crc32("Tex/" + copy + ".bntx");
        bool row = false;
        for (uint32_t entry = 0; entry < ReadAt<uint32_t>(table, 0x0E); ++entry) {
            row |= ReadAt<uint32_t>(table, 0x16 + 8 * entry) == key &&
                   ReadAt<uint32_t>(table, 0x16 + 8 * entry + 4) == AlignUp(kept.size(), 32) + TextureOverhead;
        }
        QVERIFY2(row, copy.c_str());

        for (const auto& [path, data] : seed.asKeyValueRange()) {
            if (path != QString::fromUtf8(SizeTablePath) && path != QString::fromUtf8(ActorInfoPath)) {
                QVERIFY2(used.value(path) == data, qPrintable(path));
            }
        }
    }

    void eachSeedHasColorsOfItsOwnTheSameEachTime() {
        QVERIFY(randomizeAllColors());
        QVERIFY(create("7"));
        QVERIFY(create("8"));
        select("7");
        QVERIFY(use());
        const Files first = inUse();
        select("8");
        QVERIFY(use());
        const QString vest = "Tex/Mt_Vest_Player_Child_Alb.bntx.zs";
        QVERIFY(first.contains(vest) && inUse().contains(vest) && inUse().value(vest) != first.value(vest));
        select("7");
        QVERIFY(use());
        QVERIFY(inUse() == first);
    }

    void closingColorsWithAChangePutsTheSeedInUseAgain() {
        QVERIFY(create("7"));
        const Files seven = FilesIn(library + "/7/romfs");
        QVERIFY(use());
        QVERIFY(inUse() == seven);
        QVERIFY(randomizeAllColors());
        QVERIFY(QTest::qWaitFor([&] { return button("Use this seed")->isEnabled(); }, MakeTimeout));
        QVERIFY(inUse().contains("Tex/Mt_Vest_Player_Child_Alb.bntx.zs"));
        QCOMPARE(listed(), QStringList{ "7 (in use)" });
        QVERIFY(openColors());
        colorsButton("Reset all")->click();
        closeColors();
        QVERIFY(QTest::qWaitFor([&] { return button("Use this seed")->isEnabled(); }, MakeTimeout));
        QVERIFY(inUse() == seven);
    }

    void aMissingGameFileIsNamedWhenTheSeedTakesColors() {
        QVERIFY(create("7"));
        const QString gone = QDir::home().filePath("Games/Ocarina of Time.nup");
        QSettings().setValue("gameFile", gone);
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(randomizeAllColors());
        select("7");
        QVERIFY(use());
        QVERIFY(box() != nullptr);
        QCOMPARE(box()->text(), "The seed could not be put in the mods folder.\n\nThe game file could not be opened: " +
                                    gone + ". Choose the game file again.");
        box()->close();
        QVERIFY(shows("No seed in use"));
    }

    void aSeedPutInUseHoldsItsCustomColor() {
        QVERIFY(create("7"));
        QVERIFY(openColors());
        const ColorEntry& entry = ColorEntries().front();
        const ColorRow row = showEntry(entry);
        row.choice->setCurrentText("Custom");
        row.choose->click();
        auto* picker = colorsWindow()->findChild<QColorDialog*>();
        picker->setCurrentColor(QColor("#904060"));
        picker->accept();
        closeColors();
        QVERIFY(use());
        QVERIFY(box() == nullptr);

        GameFile files(QFileInfo(game).filesystemFilePath());
        const ColorPart& first = entry.parts.front();
        const std::string path = "Tex/" + first.texture + ".bntx.zs";
        const std::string was = Decompress(files.Read(path));
        const std::string is = Decompress(inUse().value(QString::fromStdString(path)).toStdString());
        const Rgb mean =
            WrittenMean(ReadLevels(was, first.texture).front(), ReadLevels(is, first.texture).front(), first.band);
        QVERIFY2(Near(mean, { 0x90, 0x40, 0x60 }, 4), qPrintable(Hex(mean)));
    }

    // The hilt's color reaches the blue of the Master Sword's sheath at the blue's strength against the hilt's
    // strongest value: their brightest channels in linear light, the blue's that of its mean. Each blue texel takes it
    // at its own brightness against that mean, and every other texel keeps the game's color. On the largest level the
    // encoder writes each block of 8 by 8 texels on its own: a block with no blue texel is written as an unchanged
    // redraw writes it, the steel clip's light blue-gray among them, no texel of a block with blue is farther from what
    // is asked than the redraw moves a texel of the game's, and the blue is as near what is asked, on the mean, as the
    // redraw keeps the game's blue.
    void aSeedPutInUseHoldsTheHiltsColorOnTheSheath() {
        ColorChoices choices = RememberedColors();
        choices.at("Swords.MasterHilt") = { .choice = ColorChoice::Custom, .picked = { 0xff, 0x80, 0x00 } };
        RememberColors(choices);
        QVERIFY(create("7"));
        QVERIFY(use());
        QVERIFY(box() == nullptr);

        const std::string texture = "Mt_Weapon_Sheath_Master_Alb";
        const QString path = QString::fromStdString("Tex/" + texture + ".bntx.zs");
        QVERIFY(inUse().contains(path));
        GameFile files(QFileInfo(game).filesystemFilePath());
        const std::string bntx = Decompress(files.Read(path.toStdString()));
        const Picture was = ReadLevels(bntx, texture).front();
        const Picture redrawn =
            ReadLevels(RecolorTexture(bntx, texture, [](Rgb texel) { return texel; }), texture).front();
        const Picture is = ReadLevels(Decompress(inUse().value(path).toStdString()), texture).front();
        const Band blue{ .hue = { 200, 260 }, .saturation = { 0.1f, 1 }, .value = { 0, 0.6f } };
        const auto texel = [](const Picture& picture, size_t at) {
            return Rgb{ uint8_t(picture.rgba[4 * at]), uint8_t(picture.rgba[4 * at + 1]),
                        uint8_t(picture.rgba[4 * at + 2]) };
        };
        const auto linear = [](Rgb color) {
            std::array<double, 3> channels{ color.red / 255.0, color.green / 255.0, color.blue / 255.0 };
            for (double& value : channels) {
                value = value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
            }
            return channels;
        };
        const auto luma = [](const std::array<double, 3>& color) {
            return 0.2126 * color[0] + 0.7152 * color[1] + 0.0722 * color[2];
        };
        const auto farthest = [](Rgb a, Rgb b) {
            return std::max({ std::abs(a.red - b.red), std::abs(a.green - b.green), std::abs(a.blue - b.blue) });
        };
        const size_t texels = size_t(was.width) * was.height;
        const auto block = [&](size_t at) { return at % was.width / 8 + at / was.width / 8 * ((was.width + 7) / 8); };

        for (const size_t x : { 238, 239 }) {
            for (const size_t y : { 168, 169, 170 }) {
                const size_t at = y * was.width + x;
                QCOMPARE(Hex(texel(was, at)), QString("#b2bdc8"));
                QCOMPARE(Hex(texel(is, at)), Hex(texel(redrawn, at)));
            }
        }

        std::array<double, 3> mean{};
        double shown = 0;
        std::vector<bool> withBlue(size_t((was.width + 7) / 8) * ((was.height + 7) / 8));
        int redrawMoves = 0;
        for (size_t at = 0; at < texels; ++at) {
            redrawMoves = std::max(redrawMoves, farthest(texel(redrawn, at), texel(was, at)));
            if (InBand(blue, texel(was, at))) {
                const double alpha = uint8_t(was.rgba[4 * at + 3]) / 255.0;
                const std::array<double, 3> color = linear(texel(was, at));
                for (size_t channel = 0; channel < mean.size(); ++channel) {
                    mean[channel] += color[channel] * alpha;
                }
                shown += alpha;
                withBlue[block(at)] = true;
            }
        }
        for (double& channel : mean) {
            channel /= shown;
        }
        float strongest = 0;
        for (const MaterialPart& value : Entry("Swords.MasterHilt").materials) {
            strongest = std::max(strongest, std::ranges::max(value.own));
        }
        const double strength = std::ranges::max(mean) / strongest;
        const std::array<double, 3> orange = linear({ 0xff, 0x80, 0x00 });

        const auto channelsOff = [](Rgb a, Rgb b) {
            return std::abs(a.red - b.red) + std::abs(a.green - b.green) + std::abs(a.blue - b.blue);
        };
        size_t unlikeTheRedraw = 0;
        int off = 0;
        std::array<double, 2> blueOff{};
        size_t blueChannels = 0;
        for (size_t at = 0; at < texels; ++at) {
            if (!withBlue[block(at)]) {
                unlikeTheRedraw += std::string_view(is.rgba).substr(4 * at, 4) !=
                                   std::string_view(redrawn.rgba).substr(4 * at, 4);
                continue;
            }
            const Rgb held = texel(was, at);
            if (!InBand(blue, held)) {
                off = std::max(off, farthest(texel(is, at), held));
                continue;
            }
            const double scale = strength * luma(linear(held)) / luma(mean);
            const auto lit = [&](size_t channel) { return float(std::min(1.0, orange[channel] * scale)); };
            const Rgb asked = Srgb({ lit(0), lit(1), lit(2) });
            off = std::max(off, farthest(texel(is, at), asked));
            blueOff[0] += channelsOff(texel(is, at), asked);
            blueOff[1] += channelsOff(texel(redrawn, at), held);
            blueChannels += 3;
        }
        QVERIFY2(unlikeTheRedraw == 0 && off <= redrawMoves && blueOff[0] <= blueOff[1],
                 qPrintable(QString("strength %1: %2 texels of blocks with no blue unlike the redraw; a texel of a "
                                    "block with blue off by %3 a channel where the redraw moves one by %4; the blue "
                                    "off by %5 a channel on the mean where the redraw moves it by %6")
                                .arg(strength)
                                .arg(unlikeTheRedraw)
                                .arg(off)
                                .arg(redrawMoves)
                                .arg(blueOff[0] / double(blueChannels))
                                .arg(blueOff[1] / double(blueChannels))));
    }

    void aColorFileTheSeedHoldsIsRefusedByName() {
        QVERIFY(randomizeAllColors());
        QVERIFY(create("7"));
        Write(library + "/7/romfs/Tex/Mt_Vest_Player_Child_Alb.bntx.zs", "the seed's own");
        QVERIFY(use());
        QVERIFY(box() != nullptr);
        QVERIFY2(box()->text().contains("Tex/Mt_Vest_Player_Child_Alb.bntx.zs"), qPrintable(box()->text()));
        box()->close();
        QVERIFY(!QFileInfo::exists(mods + "/Kaepora"));
        QVERIFY(shows("No seed in use"));
    }

    void colorsHaveAButtonInTheSeedRowAndALineUnderTheSettings() {
        openWithDefaultColors();
        QLayout* seedRow = windowField("Seed")->layout();
        QVERIFY(button("Colors…") != nullptr);
        QCOMPARE(seedRow->indexOf(button("Colors…")), seedRow->indexOf(button("Settings…")) + 1);
        auto* form = qobject_cast<QFormLayout*>(window->layout()->itemAt(0)->layout());
        int settingsRow = 0;
        int colorsRow = 0;
        QFormLayout::ItemRole role{};
        form->getItemPosition(form->indexOf(windowField("Settings")->widget()), &settingsRow, &role);
        QVERIFY(windowField("Colors") != nullptr);
        form->getItemPosition(form->indexOf(windowField("Colors")->widget()), &colorsRow, &role);
        QCOMPARE(colorsRow, settingsRow + 1);
        QCOMPARE(colorsLine(), QString("All random"));

        QVERIFY(openColors());
        QCOMPARE(colorsWindow()->windowTitle(), QString("Colors"));
    }

    void theColorsWindowListsTheGroupsAndEntriesOfTheList() {
        QVERIFY(openColors());
        advanced()->setChecked(true);
        // The order in which SoH's groups first appear in its cosmeticOptions.
        const QStringList groups{ "Link",   "Mirror Shield", "Swords", "Gloves", "Equipment", "Spin Attack",
                                  "Trails", "World",         "Navi",   "NPCs" };
        QCOMPARE(shownGroups(), groups);
        for (const QString& group : groups) {
            showGroup(group);
            QStringList names;
            for (const ColorEntry& entry : ColorEntries()) {
                if (QString::fromStdString(entry.group) == group) {
                    names << QString::fromStdString(entry.name);
                }
            }
            QCOMPARE(shownEntries(), names);
            for (const ColorRow& row : shownRows()) {
                QCOMPARE(row.choice->count(), 3);
                QCOMPARE(row.choice->itemText(0), QString("Vanilla"));
                QCOMPARE(row.choice->itemText(1), QString("Random"));
                QCOMPARE(row.choice->itemText(2), QString("Custom"));
                QCOMPARE(row.choose->text(), QString("Choose…"));
                QCOMPARE(row.lock->text(), QString("Lock"));
            }
        }

        showGroup(groups.front());
        QList<QWidget*> order{ colorGroups(), colorsButton("Random"), colorsButton("Reset") };
        for (const ColorRow& row : shownRows()) {
            order << row.choice << row.lock;
        }
        order << advanced() << colorsButton("Randomize all") << colorsButton("Reset all") << colorsButton("Close");
        QList<QWidget*> tabbed{ colorGroups() };
        for (QWidget* next = colorGroups()->nextInFocusChain(); next != colorGroups();
             next = next->nextInFocusChain()) {
            if (next->isVisible() && next->isEnabled() && (next->focusPolicy() & Qt::TabFocus) != 0) {
                tabbed << next;
            }
        }
        QCOMPARE(tabbed, order);
    }

    void everyColorStartsRandomAndUnlocked() {
        openWithDefaultColors();
        QVERIFY(openColors());
        QVERIFY(!advanced()->isChecked());
        for (const ColorEntry& entry : ColorEntries()) {
            const ColorRow row = showEntry(entry);
            QCOMPARE(row.choice->currentText(), QString("Random"));
            QVERIFY(!row.lock->isChecked());
            QVERIFY(!row.choose->isEnabled());
            QCOMPARE(Shown(row.swatch), QString("?"));
        }
        QVERIFY(std::ranges::none_of(texts(), [](const QString& text) { return text.startsWith("Random colors of"); }));
        QVERIFY(!shows(TakesTheChoices));
    }

    void aNewNumberInTheSeedBoxClearsTheSelectionAndTheWindowShowsIt() {
        listSeed("8");
        openWithDefaultColors();
        select("8");
        button("Random")->click();
        const QString number = seedBox()->text();
        QVERIFY(list()->currentItem() == nullptr);
        QVERIFY(list()->selectedItems().isEmpty());
        QVERIFY(openColors());
        QVERIFY(shows("Random colors of seed " + number + "."));
        QVERIFY(showsTheDrawOf(number));
        closeColors();

        select("8");
        QTest::keyClicks(seedBox(), "9");
        QVERIFY(list()->currentItem() == nullptr);
        QVERIFY(list()->selectedItems().isEmpty());
    }

    void aRowSelectedShowsItsSeedsDraw() {
        listSeed("8");
        openWithDefaultColors();
        button("Random")->click();
        select("8");
        QVERIFY(openColors());
        QVERIFY(shows("Random colors of seed 8."));
        QVERIFY(showsTheDrawOf("8"));
    }

    void withNoRowAndNoNumberTheWindowShowsTheSeedInUse() {
        QSettings().remove("colors");
        openWithSeedInUse("7");
        QVERIFY(openColors());
        QVERIFY(shows("Random colors of seed 7."));
        QVERIFY(showsTheDrawOf("7"));
    }

    void theLineSaysTheSeedInUseTakesTheChoicesWhileAnotherSeedShows() {
        listSeed("8");
        QSettings().remove("colors");
        openWithSeedInUse("7");
        select("8");
        QVERIFY(openColors());
        QVERIFY(shows("Random colors of seed 8."));
        QVERIFY(shows(TakesTheChoices));
        colorsButton("Reset all")->click();
        QVERIFY(!shows(TakesTheChoices));
    }

    void eachChoiceShowsItsColorWithTheRowsKeepingTheirHeight() {
        QSettings().remove("gameFile");
        QSettings().remove("colors");
        openWithSeedInUse("7");
        QVERIFY(openColors());
        const ColorEntry& entry = ColorEntries().front();
        const ColorRow row = showEntry(entry);
        const QList<QRect> places{ row.swatch->geometry(), row.name->geometry(), row.choice->geometry(),
                                   row.choose->geometry(), row.lock->geometry() };
        const auto inPlace = [&] {
            return QList<QRect>{ row.swatch->geometry(), row.name->geometry(), row.choice->geometry(),
                                 row.choose->geometry(), row.lock->geometry() } == places;
        };
        const QString drawn = Hex(RandomColor("7", entry));
        QCOMPARE(Shown(row.swatch), drawn);

        row.choice->setCurrentText("Custom");
        QVERIFY(row.choose->isEnabled());
        QCOMPARE(Shown(row.swatch), drawn);
        QVERIFY(inPlace());
        QCOMPARE(RememberedColors().at(entry.id),
                 (EntryColor{ .choice = ColorChoice::Custom, .picked = RandomColor("7", entry) }));

        row.choice->setCurrentText("Vanilla");
        QVERIFY(!row.choose->isEnabled());
        QCOMPARE(Shown(row.swatch), QString("?"));
        QVERIFY(inPlace());
        QCOMPARE(RememberedColors().at(entry.id).choice, ColorChoice::Vanilla);

        row.choice->setCurrentText("Random");
        QCOMPARE(Shown(row.swatch), drawn);
        QVERIFY(inPlace());
        QCOMPARE(RememberedColors().at(entry.id).choice, ColorChoice::Random);
    }

    // init has every entry at Vanilla. The window opens before the game's colors are read, and they fill it after.
    void aVanillaSwatchShowsTheGamesColor() {
        QVERIFY(openColors());
        const ColorRow first = showEntry(ColorEntries().front());
        QCOMPARE(Shown(first.swatch), QString("?"));
        QVERIFY(QTest::qWaitFor([&] { return Shown(first.swatch) != "?"; }, MakeTimeout));
        GameFile file(QFileInfo(game).filesystemFilePath());
        const std::string dictionary = Dictionary(file, "zs.zsdic");
        for (const ColorEntry& entry : ColorEntries()) {
            const ColorRow row = showEntry(entry);
            if (!entry.effects.empty()) {
                QCOMPARE(Shown(row.swatch), Hex(Srgb(entry.effects.front().own)));
                continue;
            }
            if (!entry.materials.empty()) {
                std::array<float, 3> strongest{};
                for (const MaterialPart& part : entry.materials) {
                    const std::vector<Material> materials =
                        ReadMaterials(Decompress(file.Read("Model/" + part.model + ".bfres.zs"), dictionary));
                    const auto value =
                        std::ranges::find(materials, part.material, &Material::name)->parameters.at(part.parameter);
                    if (std::max({ value[0], value[1], value[2] }) > std::ranges::max(strongest)) {
                        strongest = { value[0], value[1], value[2] };
                    }
                }
                QCOMPARE(Shown(row.swatch), Hex(Srgb(strongest)));
                continue;
            }
            const ColorPart& part = entry.parts.front();
            const Picture picture =
                ReadLevels(Decompress(file.Read("Tex/" + part.texture + ".bntx.zs")), part.texture).front();
            QCOMPARE(Shown(row.swatch), Hex(MeanColor(picture, part.band)));
        }
    }

    void oneRowColorsTheHiltAndTheSheath() {
        QVERIFY(openColors());
        QCOMPARE(showEntry(Entry("Swords.MasterHilt")).name->text(), QString("Master Sword Hilt and Sheath"));
    }

    void aCustomColorIsPickedWithQtsColorDialog() {
        QVERIFY(openColors());
        const ColorEntry& entry = ColorEntries().front();
        const ColorRow row = showEntry(entry);
        row.choice->setCurrentText("Custom");
        row.choose->click();
        auto* picker = colorsWindow()->findChild<QColorDialog*>();
        QVERIFY(picker != nullptr && picker->isVisible());
        picker->setCurrentColor(QColor("#c03080"));
        picker->accept();
        QCOMPARE(Shown(row.swatch), QString("#c03080"));
        QCOMPARE(RememberedColors().at(entry.id),
                 (EntryColor{ .choice = ColorChoice::Custom, .picked = { 0xc0, 0x30, 0x80 } }));
        QCOMPARE(SeedColors(RememberedColors(), "7").at(entry.id), (Rgb{ 0xc0, 0x30, 0x80 }));
    }

    void aLockedEntryIsPassedOverByEachButton() {
        openWithDefaultColors();
        QVERIFY(openColors());
        const ColorEntry& locked = ColorEntries().front();
        const QString group = QString::fromStdString(locked.group);
        showEntry(locked).lock->setChecked(true);
        const auto expect = [&](ColorChoice reached, ColorChoice kept) {
            for (const ColorEntry& entry : ColorEntries()) {
                const ColorChoice choice = RememberedColors().at(entry.id).choice;
                if (&entry == &locked) {
                    QCOMPARE(choice, kept);
                    QCOMPARE(showEntry(entry).choice->currentText(),
                             QString(kept == ColorChoice::Random ? "Random" : "Vanilla"));
                } else if (entry.group == locked.group) {
                    QCOMPARE(choice, reached);
                }
            }
        };

        colorsButton("Reset all")->click();
        expect(ColorChoice::Vanilla, ColorChoice::Random);

        showEntry(locked).choice->setCurrentText("Vanilla");
        colorsButton("Randomize all")->click();
        expect(ColorChoice::Random, ColorChoice::Vanilla);

        showEntry(locked).choice->setCurrentText("Random");
        showGroup(group);
        colorsButton("Reset")->click();
        expect(ColorChoice::Vanilla, ColorChoice::Random);

        showEntry(locked).choice->setCurrentText("Vanilla");
        showGroup(group);
        colorsButton("Random")->click();
        expect(ColorChoice::Random, ColorChoice::Vanilla);
        QVERIFY(RememberedColors().at(locked.id).locked);
    }

    // With "Advanced" off, each button that sets every part of the window, or of the group Navi, reaches Navi's glow
    // beside Link with her body, so a seed gives her one color.
    void eachButtonKeepsNaviOneColor() {
        openWithDefaultColors();
        QVERIFY(openColors());
        QVERIFY(!advanced()->isChecked());
        const auto oneColor = [] {
            const std::map<std::string, Rgb> colors = SeedColors(RememberedColors(), "7");
            return colors.contains("Navi.IdlePrimary") && colors.contains("Navi.IdleSecondary") &&
                   colors.at("Navi.IdlePrimary") == colors.at("Navi.IdleSecondary");
        };
        colorsButton("Reset all")->click();
        colorsButton("Randomize all")->click();
        QVERIFY(oneColor());
        showGroup("Navi");
        colorsButton("Reset")->click();
        colorsButton("Random")->click();
        QVERIFY(oneColor());
    }

    void advancedShowsSohsAdvancedEntries() {
        openWithDefaultColors();
        QVERIFY(openColors());
        QVERIFY(!advanced()->isChecked());
        QStringList groups;
        for (const ColorEntry& entry : ColorEntries()) {
            if (!entry.advanced && !groups.contains(QString::fromStdString(entry.group))) {
                groups << QString::fromStdString(entry.group);
            }
        }
        QCOMPARE(shownGroups(), groups);
        for (const QString& group : groups) {
            showGroup(group);
            QStringList names;
            for (const ColorEntry& entry : ColorEntries()) {
                if (QString::fromStdString(entry.group) == group && !entry.advanced) {
                    names << QString::fromStdString(entry.name);
                }
            }
            QCOMPARE(shownEntries(), names);
        }

        // As in SoH, "Reset all" reaches an entry it hides and "Randomize all" passes over it.
        colorsButton("Reset all")->click();
        for (const ColorEntry& entry : ColorEntries()) {
            QCOMPARE(RememberedColors().at(entry.id).choice, ColorChoice::Vanilla);
        }
        colorsButton("Randomize all")->click();
        for (const ColorEntry& entry : ColorEntries()) {
            QCOMPARE(RememberedColors().at(entry.id).choice,
                     entry.advanced ? ColorChoice::Vanilla : ColorChoice::Random);
        }

        advanced()->setChecked(true);
        closeColors();
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QVERIFY(openColors());
        QVERIFY(advanced()->isChecked());
        for (const ColorEntry& entry : ColorEntries()) {
            showGroup(QString::fromStdString(entry.group));
            QVERIFY(colorRow(entry).choice != nullptr);
        }
    }

    void theColorsLineSaysWhatIsChosen() {
        openWithDefaultColors();
        QCOMPARE(colorsLine(), QString("All random"));
        QVERIFY(openColors());
        colorsButton("Reset all")->click();
        QCOMPARE(colorsLine(), QString("All vanilla"));
        showEntry(ColorEntries()[0]).choice->setCurrentText("Custom");
        QCOMPARE(colorsLine(), QString("1 picked, the rest vanilla"));
        showEntry(ColorEntries()[1]).choice->setCurrentText("Random");
        QCOMPARE(colorsLine(), QString(ColorEntries().size() == 2 ? "1 picked, the rest random"
                                                            : "1 picked, 1 random, the rest vanilla"));
    }

    void colorChoicesAreRemembered() {
        openWithDefaultColors();
        QVERIFY(openColors());
        const ColorEntry& picked = ColorEntries()[0];
        const ColorEntry& vanilla = ColorEntries()[1];
        showEntry(picked).choice->setCurrentText("Custom");
        showEntry(picked).choose->click();
        auto* picker = colorsWindow()->findChild<QColorDialog*>();
        picker->setCurrentColor(QColor("#c03080"));
        picker->accept();
        showEntry(picked).lock->setChecked(true);
        showEntry(vanilla).choice->setCurrentText("Vanilla");
        closeColors();

        window = std::make_unique<Window>(lichiiPort);
        window->show();
        QCOMPARE(colorsLine(),
                 ColorEntries().size() == 2
                     ? QString("1 picked, the rest vanilla")
                     : QString("1 picked, %1 random, the rest vanilla").arg(ColorEntries().size() - 2));
        QVERIFY(openColors());
        QCOMPARE(showEntry(picked).choice->currentText(), QString("Custom"));
        QCOMPARE(Shown(showEntry(picked).swatch), QString("#c03080"));
        QVERIFY(showEntry(picked).lock->isChecked());
        QCOMPARE(showEntry(vanilla).choice->currentText(), QString("Vanilla"));
        QVERIFY(!showEntry(vanilla).lock->isChecked());
    }

    // A seed put in use by a release holds no colors, while every entry reads Random.
    void aCloseWritesTheColorsShownOnlyWhenTheSeedInUseLacksThem() {
        QVERIFY(create("7"));
        QVERIFY(use());
        QVERIFY(inUse() == FilesIn(library + "/7/romfs"));
        openWithDefaultColors();
        QCOMPARE(colorsLine(), QString("All random (seed 7 does not have them yet)"));
        QVERIFY(openColors());
        QVERIFY(shows(TakesTheChoices));
        closeColors();
        QVERIFY(QTest::qWaitFor([&] { return button("Colors…")->isEnabled(); }, MakeTimeout));
        QVERIFY(inUse().contains("Tex/Mt_Vest_Player_Child_Alb.bntx.zs"));
        QCOMPARE(colorsLine(), QString("All random"));
        const Files colored = inUse();

        QVERIFY(openColors());
        QVERIFY(!shows(TakesTheChoices));
        closeColors();
        QVERIFY(!shows("Putting the seed in use…"));
        QVERIFY(inUse() == colored);
    }

    void theColorsLineSaysWhenTheSeedInUseDoesNotHaveThem() {
        QSettings().remove("colors");
        openWithSeedInUse("7");
        QCOMPARE(colorsLine(), QString("All random (seed 7 does not have them yet)"));
        QVERIFY(openColors());
        colorsButton("Reset all")->click();
        QCOMPARE(colorsLine(), QString("All vanilla"));
    }

    void theLineShowsWhileTheSeedInUseLacksTheColorsShown() {
        openWithSeedInUse("7");
        QVERIFY(openColors());
        QVERIFY(!shows(TakesTheChoices));
        const ColorRow row = showEntry(ColorEntries().front());
        row.choice->setCurrentText("Random");
        QVERIFY(shows(TakesTheChoices));
        row.choice->setCurrentText("Vanilla");
        QVERIFY(!shows(TakesTheChoices));
    }

    // A player's press goes through the window it is in, which the Colors window blocks while it is open.
    void aPressBehindTheColorsWindowStartsNoSecondPut() {
        QVERIFY(create("7"));
        openWithDefaultColors();
        select("7");
        QVERIFY(use());
        window = std::make_unique<Window>(lichiiPort);
        window->show();
        select("7");
        button("Colors…")->click();
        QPushButton* use = button("Use this seed");
        QTest::mouseClick(window->windowHandle(), Qt::LeftButton, {}, use->mapTo(window.get(), use->rect().center()));
        QVERIFY(!shows("Putting the seed in use…"));
        QVERIFY(QTest::qWaitFor([&] { return colorsWindow() != nullptr; }, MakeTimeout));
        colorsButton("Reset all")->click();
        closeColors();
        QVERIFY(QTest::qWaitFor([&] { return button("Colors…")->isEnabled(); }, MakeTimeout));
        QVERIFY(inUse() == FilesIn(library + "/7/romfs"));
        QCOMPARE(listed(), QStringList{ "7 (in use)" });
    }

    void theWindowOpensWhenTheGamesColorsCannotBeRead() {
        const QString notAGame = QFileInfo(mods).path() + "/Not a game.nup";
        Write(notAGame, "not a game");
        QSettings().setValue("gameFile", notAGame);
        openWithDefaultColors();
        QVERIFY(openColors());
        QVERIFY(QTest::qWaitFor(
            [&] {
                return std::ranges::any_of(texts(), [](const QString& text) {
                    return text.startsWith("The game's colors could not be read from the game file.");
                });
            },
            MakeTimeout));
        const ColorRow row = showEntry(ColorEntries().front());
        row.choice->setCurrentText("Vanilla");
        QCOMPARE(Shown(row.swatch), QString("?"));
    }
};

int main(int argc, char** argv) {
    // Qt's test mode keeps the app data and the settings under $HOME/.qttest, so HOME is a temporary folder.
    QTemporaryDir home;
    if (!home.isValid()) {
        return 1;
    }
    qputenv("HOME", home.path().toUtf8());
    // On macOS Qt asks the system for the user's folders, and the system reads its home from CFFIXED_USER_HOME.
    qputenv("CFFIXED_USER_HOME", home.path().toUtf8());
    QStandardPaths::setTestModeEnabled(true);
    // Test mode does not move the Windows registry, so the settings go to a file in the temporary folder. The
    // emulators' and Longshot's data and settings are looked for there too: in APPDATA and LOCALAPPDATA on Windows,
    // and under HOME elsewhere.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home.path());
    qputenv("APPDATA", (home.path() + "/AppData/Roaming").toUtf8());
    qputenv("LOCALAPPDATA", (home.path() + "/AppData/Local").toUtf8());
    qputenv("KAEPORA_LONGSHOT_ANSWERS", (home.path() + "/longshot-answers").toUtf8());
    qunsetenv("XDG_DATA_HOME");
    qunsetenv("XDG_CONFIG_HOME");
    QApplication app(argc, argv);
    QApplication::setOrganizationName("kaepora");
    QApplication::setApplicationName("kaepora");
    WindowTest test(home.path());
    return QTest::qExec(&test, argc, argv);
}

#include "window_test.moc"
