#include "window.h"

#include "checks_window.h"
#include "color_choices.h"
#include "colors.h"
#include "colors_dialog.h"
#include "emulators.h"
#include "game_file.h"
#include "game_values.h"
#include "generator/overloaded.h"
#include "generator/seed_code.h"
#include "generator/setup.h"
#include "mod.h"
#include "new_version.h"
#include "pictures.h"
#include "seed.h"
#include "settings_dialog.h"
#include "tracker_page.h"
#include "tracker_window.h"
#include "version.h"

#include <QBitmap>
#include <QClipboard>
#include <QColor>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDirListing>
#include <QFileDialog>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegion>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QThread>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#endif

#include <algorithm>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

// SoH's seed field takes letters and digits. A seed names its folder in the library, and a folder name holds at most
// 255 bytes.
constexpr char SeedPattern[] = "[A-Za-z0-9]{1,255}";

// The file in the Kaepora folder that names the seed in use. It has its first name while the seed is copied in, so a
// copy that was cut short never counts as in use.
constexpr char CopyingFile[] = "seed.copying";
constexpr char SeedFile[] = "seed.txt";
// The file beside the seed file that lists the colors written into the seed, a line for each entry: its id and its
// color as #rrggbb. A folder without it holds no colors, as a release wrote them.
constexpr char ColorsFile[] = "colors.txt";

constexpr char GameFileKey[] = "gameFile";
constexpr char PlayWithKey[] = "playWith";
constexpr char ModsFolderKey[] = "modsFolder";
constexpr char EmulatorKey[] = "emulator";
constexpr char SettingsKey[] = "seedSettings";

static bool IsSeed(const QString& text) {
    static const QRegularExpression pattern(QRegularExpression::anchoredPattern(SeedPattern));
    return pattern.match(text).hasMatch();
}

#ifdef Q_OS_MACOS
// On macOS the emulator is an app, which is a folder, and the program it starts is the one its Info.plist names.
bool (QFileInfo::*const IsEmulator)() const = &QFileInfo::isBundle;

// Empty when the app is gone.
static QString Program(const QString& app) {
    QString program;
    const CFURLRef url = QUrl::fromLocalFile(app).toCFURL();
    if (const CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, url)) {
        if (const CFURLRef executable = CFBundleCopyExecutableURL(bundle)) {
            // The program's URL is relative to the app's folder of programs.
            const CFURLRef absolute = CFURLCopyAbsoluteURL(executable);
            program = QUrl::fromCFURL(absolute).toLocalFile();
            CFRelease(absolute);
            CFRelease(executable);
        }
        CFRelease(bundle);
    }
    CFRelease(url);
    return program;
}
#else
bool (QFileInfo::*const IsEmulator)() const = &QFileInfo::isFile;

static QString Program(const QString& emulator) {
    return emulator;
}
#endif

static std::filesystem::path Path(const QString& path) {
    return QFileInfo(path).filesystemFilePath();
}

static std::string ReadText(const QString& path) {
    std::ifstream file(Path(path), std::ios::binary);
    if (!file) {
        throw std::runtime_error(QDir::toNativeSeparators(path).toStdString() + " could not be read.");
    }
    return { std::istreambuf_iterator<char>(file), {} };
}

// The checks of the seed in the folder, or none for a seed made by a release that kept no list of them.
static std::optional<Checks> ChecksOf(const QString& folder) {
    if (!QFileInfo::exists(folder + "/checks.json")) {
        return std::nullopt;
    }
    return Checks(ReadText(folder + "/checks.json"), ReadText(folder + "/spoiler.json"));
}

// MakeSeed writes the spoiler log last, so a folder without one is not a whole seed.
static bool IsWholeSeed(const QFileInfo& folder) {
    return IsSeed(folder.fileName()) && QFileInfo(folder.filePath() + "/romfs").isDir() &&
           QFileInfo(folder.filePath() + "/spoiler.json").isFile();
}

// The seed's folder in the library, as the list found it.
static QString FolderOf(const QTreeWidgetItem* item) {
    return item->data(0, Qt::UserRole).toString();
}

constexpr int CodeRole = Qt::UserRole + 1;
static QString CodeOf(const QTreeWidgetItem* item) {
    return item->data(0, CodeRole).toString();
}

static QString SeedOf(const QTreeWidgetItem* item) {
    return QFileInfo(FolderOf(item)).fileName();
}

constexpr char BossMark[] = "MapIconBoss_01";

static QHash<QString, QImage> TrackerPictures(const std::filesystem::path& nup) {
    GameFile game(nup);
    QHash<QString, QImage> images;
    for (const auto& [name, picture] : ReadPictures(game, Tracker().pictures())) {
        images.insert(QString::fromStdString(name),
                      QImage(reinterpret_cast<const uchar*>(picture.rgba.data()), int(picture.width),
                             int(picture.height), QImage::Format_RGBA8888)
                          .convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    // The map's boss mark stands in the middle of a picture made for the map, so the tracker cuts it to its drawn part.
    QImage& mark = images[BossMark];
    mark = mark.copy(QRegion(QBitmap::fromImage(mark.createAlphaMask())).boundingRect());
    return images;
}

struct LoggedSettings {
    SeedSettings settings;
    LoggedGifts gifts;
    std::string version;
};

// A seed's settings as its spoiler log holds them. A setting a log leaves out is one its release did not have, so the
// seed has it as the game does. The table names each setting some release lacked whose default is not the game's own.
// A log without "Kokiri Sword" is of a release that shuffled the sword and moved Ganon's boss key with the other keys,
// and whose story gifts, where it had them, held the carpenters' rescue.
// A log that leaves out "Skip" is of a seed whose mod skips only what its "Opening" and "Cutscenes" say it skips.
static LoggedSettings SettingsOf(const QString& folder) {
    const nlohmann::json log = nlohmann::json::parse(std::ifstream(Path(folder + "/spoiler.json")));
    nlohmann::json logged = log.at("settings");
    const bool beforeTheSwordSetting = !logged.contains(std::string(KokiriSwordSetting));
    const nlohmann::json asTheGameIs = {
        { HintsFromCharactersSetting, Words(HintsFromCharactersChoices, HintsFromCharacters::Vanilla) },
        { GiftsSetting, nlohmann::json::array() },
        { SongsSetting, Words(SongsChoices, Songs::Vanilla) },
        { LooseItemsSetting, Words(LooseItemsChoices, LooseItems::Vanilla) },
        { RewardsSetting, Words(RewardsChoices, Rewards::Vanilla) },
    };
    for (const auto& [setting, value] : asTheGameIs.items()) {
        logged.emplace(setting, value);
    }
    SeedSettings settings = ParseSeedSettings(logged);
    if (beforeTheSwordSetting) {
        settings.kokiriSword = KokiriSword::Shuffled;
        settings.ganonsBossKey = settings.bossKeys;
        if (std::ranges::find(settings.gifts, StoryGiftsGroup, &GiftGroup::name) != settings.gifts.end()) {
            settings.gifts.insert(*std::ranges::find(GiftGroups, GerudoPassGroup, &GiftGroup::name));
        }
    }
    if (!logged.contains(std::string(SkipSetting))) {
        std::erase_if(settings.skips, [&](Skip skip) {
            const auto released =
                std::ranges::find(ReleasedSkipSettings, skip, &std::pair<std::string_view, Skip>::second);
            return released == std::end(ReleasedSkipSettings) || !logged.contains(std::string(released->first));
        });
    }
    return { settings,
             logged.at(std::string(GiftsSetting)) == "Shuffled" ? LoggedGifts::ShuffledByARelease
                                                                : LoggedGifts::AsGroups,
             log.at("kaepora").get<std::string>() };
}

static QuestGroup QuestGroupOf(const SeedSettings& settings) {
    return RewardsAwaited(settings.doorOfTime).empty() && RewardsAwaited(settings.bridge).empty() ? QuestGroup::Bosses
                                                                                                  : QuestGroup::Rewards;
}

static bool IsTheGame(const QString& folder, const SeedSettings& settings) {
    try {
        const LoggedSettings made = SettingsOf(folder);
        return made.version == KAEPORA_VERSION && made.settings == settings;
    } catch (const std::exception&) {
        return false;
    }
}

// The settings the window remembers between runs, or the defaults when there are none it can read.
static SeedSettings RememberedSettings() {
    try {
        return ParseSeedSettings(nlohmann::json::parse(QSettings().value(SettingsKey).toByteArray()));
    } catch (const std::exception&) {
        return {};
    }
}

namespace {
// Seed text ignores case, so the field shows it as the generator reads it, in upper case.
class UpperCaseSeedValidator : public QRegularExpressionValidator {
public:
    using QRegularExpressionValidator::QRegularExpressionValidator;

    State validate(QString& input, int& pos) const override {
        for (QChar& c : input) {
            if (c >= u'a' && c <= u'z') {
                c = c.toUpper();
            }
        }
        return QRegularExpressionValidator::validate(input, pos);
    }
};

class ElidedLabel : public QLabel {
public:
    ElidedLabel() {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const QRect area = contentsRect();
        style()->drawItemText(&painter, area, alignment(), palette(), isEnabled(),
                              fontMetrics().elidedText(text(), Qt::ElideRight, area.width()), foregroundRole());
    }
};
}

// Message boxes open window-modal and return at once, so the window's events go on while one is open.
static void Tell(QWidget* window, QMessageBox::Icon icon, const QString& text) {
    auto* box = new QMessageBox(icon, "Kaepora", text, QMessageBox::Ok, window);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

static void Ask(QWidget* window, const QString& question, const QString& action, const std::function<void()>& then) {
    auto* box = new QMessageBox(QMessageBox::Question, "Kaepora", question, QMessageBox::Cancel, window);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QObject::connect(box->addButton(action, QMessageBox::AcceptRole), &QPushButton::clicked, window, then);
    box->open();
}

Window::Window(quint16 port)
    : port(port), library(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/kaepora/seeds") {
    setWindowTitle("Kaepora");
    auto* form = new QFormLayout;
    // The Mac's style keeps a form's fields at their size hint, which leaves a wide window empty at both sides.
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    gameFile = addPathRow(form, "Game file", GameFileKey, &QFileInfo::isFile, [this] {
        return QFileDialog::getOpenFileName(this, "Choose the game file", {}, "Game file (*.nup)");
    });
    playWith = new QComboBox;
    for (const Emulator& one : Emulators()) {
        playWith->addItem(one.name);
    }
    showPlayWith();
    playWith->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    form->addRow("Play with", playWith);
    modsFolder = addPathRow(form, "Mods folder", ModsFolderKey, &QFileInfo::isDir,
                            [this] { return QFileDialog::getExistingDirectory(this, "Choose the mods folder"); });
    if (modsFolder->text().isEmpty()) {
        modsFolder->setText(emulatorChosen().modsFolder());
    }
    modsFolderLine = new QLabel;
    modsFolderLine->setWordWrap(true);
    useEmulatorsFolder = new QPushButton;
    modsFolderNote = new QWidget;
    auto* note = new QHBoxLayout(modsFolderNote);
    note->setContentsMargins({});
    note->addWidget(modsFolderLine, 1);
    note->addWidget(useEmulatorsFolder);
    form->addRow(modsFolderNote);
    emulator = addPathRow(form, "Emulator (optional)", EmulatorKey, IsEmulator,
                          [this] { return QFileDialog::getOpenFileName(this, "Choose the emulator"); });

    seedField = new QLineEdit;
    seedField->setValidator(new UpperCaseSeedValidator(QRegularExpression(SeedPattern), seedField));
    auto* random = new QPushButton("Random");
    auto* pasteButton = new QPushButton("Paste seed code");
    auto* settingsButton = new QPushButton("Settings…");
    colorsButton = new QPushButton("Colors…");
    createButton = new QPushButton("Create seed");
    auto* seedRow = new QHBoxLayout;
    seedRow->addWidget(seedField);
    seedRow->addWidget(random);
    seedRow->addWidget(pasteButton);
    seedRow->addWidget(settingsButton);
    seedRow->addWidget(colorsButton);
    seedRow->addWidget(createButton);
    form->addRow("Seed", seedRow);
    newSeedSettings = RememberedSettings();
    settingsSummary = new ElidedLabel;
    showSettings();
    form->addRow("Settings", settingsSummary);
    colorsSummary = new ElidedLabel;
    form->addRow("Colors", colorsSummary);

    seeds = new QTreeWidget;
    seeds->setColumnCount(2);
    seeds->setHeaderHidden(true);
    seeds->setRootIsDecorated(false);
    useButton = new QPushButton("Use this seed");
    spoilerButton = new QPushButton("Open spoiler log");
    codeButton = new QPushButton("Copy seed code");
    deleteButton = new QPushButton("Delete");
    playButton = new QPushButton("Play");
    trackerButton = new QPushButton("Tracker");
    checksButton = new QPushButton("Checks");
    auto* seedButtons = new QVBoxLayout;
    for (QPushButton* button :
         { useButton, spoilerButton, codeButton, deleteButton, playButton, trackerButton, checksButton }) {
        seedButtons->addWidget(button);
    }
    seedButtons->addStretch();
    auto* seedList = new QHBoxLayout;
    seedList->addWidget(seeds);
    seedList->addLayout(seedButtons);
    form->addRow("Seeds", seedList);

    status = new QLabel;
    trackerStatus = new QLabel;
    trackerStatus->hide();
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(status);
    layout->addWidget(trackerStatus);
    layout->addWidget(NewVersionRow());

    // The seed touched last is the current one: a number in the seed box clears the list's selection.
    connect(seedField, &QLineEdit::textChanged, this, [this] {
        seeds->selectionModel()->clear();
        updateButtons();
    });
    connect(random, &QPushButton::clicked, this, [this] {
        QString seed;
        for (int i = 0; i < 10; ++i) {
            seed += QChar('0' + QRandomGenerator::global()->bounded(10));
        }
        seedField->setText(seed);
    });
    connect(playWith, &QComboBox::activated, this,
            [this] { QSettings().setValue(PlayWithKey, playWith->currentText()); });
    connect(playWith, &QComboBox::currentIndexChanged, this, &Window::showModsFolder);
    connect(useEmulatorsFolder, &QPushButton::clicked, this, [this] {
        const QString seed = inUse;
        keepPath(modsFolder, ModsFolderKey, emulatorChosen().modsFolder());
        if (!seed.isEmpty()) {
            putInUse(seed);
        }
    });
    connect(pasteButton, &QPushButton::clicked, this, &Window::pasteSeedCode);
    connect(settingsButton, &QPushButton::clicked, this, &Window::chooseSettings);
    connect(colorsButton, &QPushButton::clicked, this, &Window::chooseColors);
    connect(createButton, &QPushButton::clicked, this, &Window::createSeed);
    connect(seeds, &QTreeWidget::currentItemChanged, this, &Window::updateButtons);
    connect(useButton, &QPushButton::clicked, this, &Window::useSeed);
    connect(spoilerButton, &QPushButton::clicked, this, &Window::openSpoilerLog);
    connect(codeButton, &QPushButton::clicked, this,
            [this] { QGuiApplication::clipboard()->setText(CodeOf(seeds->currentItem())); });
    connect(deleteButton, &QPushButton::clicked, this, &Window::deleteSeed);
    connect(playButton, &QPushButton::clicked, this, &Window::play);
    connect(trackerButton, &QPushButton::clicked, this, &Window::openTracker);
    connect(checksButton, &QPushButton::clicked, this, &Window::openChecks);
    refresh();
}

// The threads write into the library and the mods folder, so the window waits for them rather than leave half a seed
// behind.
Window::~Window() {
    if (making != nullptr) {
        making->wait();
    }
    if (putting != nullptr) {
        putting->wait();
    }
    if (readingColors != nullptr) {
        readingColors->wait();
    }
    if (readingPictures != nullptr) {
        readingPictures->wait();
    }
    delete tracker;
    delete checks;
}

// The player turns a mod on in the emulator, so the window reads the emulator's settings again when it comes back.
void Window::changeEvent(QEvent* event) {
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        showModsFolder();
    }
    QWidget::changeEvent(event);
}

// The tracker and the checks window close with the window, so Kaepora ends when its window closes.
void Window::closeEvent(QCloseEvent* event) {
    if (tracker != nullptr) {
        tracker->close();
    }
    if (checks != nullptr) {
        checks->close();
    }
    QWidget::closeEvent(event);
}

// A row with a read-only path, from the settings under the key, and a button that asks for another with the dialog
// the function opens. A path that is not what valid asks for counts as none.
QLineEdit* Window::addPathRow(QFormLayout* form, const QString& label, const QString& key,
                              bool (QFileInfo::*valid)() const, const std::function<QString()>& choose) {
    auto* field = new QLineEdit;
    field->setReadOnly(true);
    if (const QString saved = QSettings().value(key).toString(); (QFileInfo(saved).*valid)()) {
        field->setText(saved);
    }
    auto* button = new QPushButton("Choose…");
    connect(button, &QPushButton::clicked, this, [this, key, valid, choose, field] {
        if (const QString path = choose(); (QFileInfo(path).*valid)()) {
            keepPath(field, key, path);
        }
    });
    auto* row = new QHBoxLayout;
    row->addWidget(field);
    row->addWidget(button);
    form->addRow(label, row);
    return field;
}

void Window::keepPath(QLineEdit* field, const QString& key, const QString& path) {
    QSettings().setValue(key, path);
    field->setText(path);
    showPlayWith();
    refresh();
}

// The emulator the player picked. Until they pick one, the one the kept program and mods folder point to.
void Window::showPlayWith() {
    const QSettings settings;
    if (settings.contains(PlayWithKey)) {
        playWith->setCurrentText(settings.value(PlayWithKey).toString());
        return;
    }
    playWith->setCurrentText(
        EmulatorOfClues(settings.value(EmulatorKey).toString(), settings.value(ModsFolderKey).toString()).name);
}

const Emulator& Window::emulatorChosen() const {
    return Emulators()[playWith->currentIndex()];
}

void Window::showModsFolder() {
    const Emulator& chosen = emulatorChosen();
    const QString folder = modsFolder->text();
    const QString own = chosen.modsFolder();
    const auto owner = std::ranges::find_if(Emulators(), [&](const Emulator& one) { return one.isModsFolder(folder); });
    const QString notLoaded =
        owner != Emulators().end() && owner->name != chosen.name
            ? QString("This is %1's mods folder. %2 does not load mods from it").arg(owner->name, chosen.name)
        : !folder.isEmpty() && !IsNamedForTheGame(folder)
            ? QString("%1 does not load this game's mods from this folder").arg(chosen.name)
            : QString();
    const QString find = QString("In %1, right-click the game and choose %2").arg(chosen.name, chosen.modsMenu);
    QString line;
    if (folder.isEmpty()) {
        line = QString("Choose the folder %1 loads this game's mods from. %2.").arg(chosen.name, find);
    } else if (!notLoaded.isEmpty()) {
        line = notLoaded + ", so the game will not be randomized." +
               (own.isEmpty() ? " " + find + ", then choose that folder here." : QString());
    } else if (!inUse.isEmpty() && chosen.isModsFolder(folder) && chosen.modSwitch &&
               chosen.modSwitch->keepsKaeporaOff()) {
        line = QString("%1 starts a new mod switched off, so the game is not randomized yet. With the game closed, "
                       "right-click it in %1, choose %2, turn on %3, and click OK. If %1 shows no game, click its %4 "
                       "button and choose the folder that holds the game file first.")
                   .arg(chosen.name, chosen.modSwitch->settingsMenu, ModName, chosen.modSwitch->addGames);
    }
    modsFolderLine->setText(line);
    modsFolderNote->setVisible(!line.isEmpty());
    useEmulatorsFolder->setText(QString("Use %1's folder").arg(chosen.name));
    useEmulatorsFolder->setVisible(!own.isEmpty() && (folder.isEmpty() || !notLoaded.isEmpty()));
}

void Window::chooseSettings() {
    ChooseSettings(this, newSeedSettings, [this](const SeedSettings& chosen) { setNewSeedSettings(chosen); });
}

void Window::setNewSeedSettings(const SeedSettings& settings) {
    newSeedSettings = settings;
    QSettings().setValue(SettingsKey, QString::fromStdString(ToJson(newSeedSettings).dump()));
    showSettings();
}

void Window::showSettings() {
    settingsSummary->setText(Summary(newSeedSettings));
    settingsSummary->setToolTip(Details(newSeedSettings));
}

void Window::pasteSeedCode() {
    std::visit(Overloaded{ [this](const SharedSeed& shared) {
                               seedField->setText(QString::fromStdString(shared.seed));
                               setNewSeedSettings(shared.settings);
                           },
                           [this](const FromAnotherVersion& other) {
                               Tell(this, QMessageBox::Information,
                                    QString("This seed code is from Kaepora %1, and this is Kaepora %2. The same seed "
                                            "can be a different game in another version, so both players need the "
                                            "same version.")
                                        .arg(other.version, QString(KAEPORA_VERSION)));
                           },
                           [this](Unreadable) {
                               Tell(this, QMessageBox::Warning,
                                    "What you copied is not a seed code that Kaepora can read. Copy the whole code "
                                    "and click Paste seed code again.");
                           } },
               ParseSeedCode(QGuiApplication::clipboard()->text().trimmed().toStdString()));
}

void Window::createSeed() {
    const QString seed = seedField->text();
    const std::filesystem::path nup = Path(gameFile->text());
    const QFileInfo inLibrary(QDir(library).filePath(seed));
    if (IsWholeSeed(inLibrary)) {
        Tell(this, QMessageBox::Information,
             (IsTheGame(inLibrary.filePath(), newSeedSettings)
                  ? QString("A seed named %1 is already in the list. Type another seed, or use that one.")
                  : QString("A seed named %1 is already in the list, with other settings or from another version "
                            "of Kaepora. Delete it to create this one."))
                 .arg(seed));
        return;
    }
    const std::filesystem::path folder = inLibrary.filesystemFilePath();
    // What is left here is part of a seed that was cut short while this program made it, in its own library.
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    auto error = std::make_shared<QString>();
    making = QThread::create([seed, settings = newSeedSettings, nup, folder, error] {
        try {
            MakeSeed(seed.toStdString(), settings, nup, folder);
        } catch (const std::exception& e) {
            *error = QString::fromUtf8(e.what());
        }
    });
    making->setParent(this);
    connect(making, &QThread::finished, this, [this, seed, error] {
        making->deleteLater();
        making = nullptr;
        if (!error->isEmpty()) {
            Tell(this, QMessageBox::Critical, "The seed could not be created.\n\n" + *error);
        }
        refresh(error->isEmpty() ? seed : QString());
    });
    making->start();
    refresh();
}

void Window::useSeed() {
    putInUse(SeedOf(seeds->currentItem()));
}

// Copies the seed's mod into the mods folder and writes the colors the window keeps into the copy, while the window
// goes on.
void Window::putInUse(const QString& seed) {
    const QString folder = QDir(library).filePath(seed);
    const QDir mods(modsFolder->text());
    const QString kaepora = mods.filePath(ModName);
    if (QFileInfo::exists(kaepora) && seedNamedBy(SeedFile).isEmpty() && seedNamedBy(CopyingFile).isEmpty()) {
        Tell(this, QMessageBox::Warning,
             QString("The mods folder holds a folder named %1 that this program did not make. Move it out of the "
                     "mods folder, then use the seed again.")
                 .arg(ModName));
        return;
    }
    const std::map<std::string, Rgb> colors = SeedColors(RememberedColors(), seed.toStdString());
    // The field is empty when the game file the window keeps was gone at its start, so the words name the kept path.
    const QString game = QSettings().value(GameFileKey).toString();
    if (!colors.empty() && !QFileInfo(gameFile->text()).isReadable()) {
        Tell(this, QMessageBox::Critical,
             QString("The seed could not be put in the mods folder.\n\nThe game file could not be opened: %1. Choose "
                     "the game file again.")
                 .arg(game));
        return;
    }
    const std::filesystem::path target = Path(kaepora);
    auto error = std::make_shared<QString>();
    putting = QThread::create([seed, folder, target, nup = Path(gameFile->text()), colors, error] {
        try {
            // The folder is gone or holds the file naming a seed, checked above, so this program made it.
            std::filesystem::remove_all(target);
            WriteFile(target / CopyingFile, seed.toStdString());
            std::filesystem::copy(Path(folder + "/romfs"), target / "romfs", std::filesystem::copy_options::recursive);
            // A seed that skips no scene has no program patch, so no exefs folder.
            if (const std::filesystem::path exefs = Path(folder + "/exefs"); std::filesystem::exists(exefs)) {
                std::filesystem::copy(exefs, target / "exefs", std::filesystem::copy_options::recursive);
            }
            WriteColors(nup, colors, target);
            if (!colors.empty()) {
                std::string held;
                for (const auto& [entry, color] : colors) {
                    held += std::format("{} #{:02x}{:02x}{:02x}\n", entry, color.red, color.green, color.blue);
                }
                WriteFile(target / ColorsFile, held);
            }
            std::filesystem::rename(target / CopyingFile, target / SeedFile);
        } catch (const std::exception& e) {
            // Part of a seed would change some of its files and not others. The folder is this call's.
            std::error_code ignored;
            std::filesystem::remove_all(target, ignored);
            *error = QString::fromUtf8(e.what());
        }
    });
    putting->setParent(this);
    connect(putting, &QThread::finished, this, [this, mods, kaepora, error] {
        putting->deleteLater();
        putting = nullptr;
        if (!error->isEmpty()) {
            refresh();
            Tell(this, QMessageBox::Critical, "The seed could not be put in the mods folder.\n\n" + *error);
            return;
        }
        // A folder the window filled in is kept once a seed is in use there, so the emulator played with stays when
        // another one first runs on this computer.
        keepPath(modsFolder, ModsFolderKey, mods.path());

        // Each folder in the mods folder replaces the game's files it holds, so two that hold the same file conflict.
        const QDir romfs(kaepora + "/romfs");
        QStringList files;
        for (const auto& file : QDirListing(romfs.path(), QDirListing::IteratorFlag::FilesOnly |
                                                              QDirListing::IteratorFlag::Recursive)) {
            files << romfs.relativeFilePath(file.filePath());
        }
        QStringList others;
        for (const QFileInfo& mod : mods.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            if (mod.fileName() != ModName && std::ranges::any_of(files, [&](const QString& file) {
                    return QFileInfo::exists(mod.filePath() + "/romfs/" + file);
                })) {
                others << mod.fileName();
            }
        }
        if (!others.isEmpty()) {
            Tell(this, QMessageBox::Warning,
                 "These folders in the mods folder change the same files as the seed:\n\n" + others.join('\n') +
                     "\n\nThe game may load their files in place of the seed's. Move them out of the mods folder "
                     "before you play.");
        }
    });
    putting->start();
    refresh();
}

// The window shows the draw of the current seed: the row selected, else the number in the seed box, else the seed in
// use. It opens at once, so nothing behind it can be pressed while it is open. The game's colors are read on a thread,
// and the result for the last game file read is kept.
void Window::chooseColors() {
    const QString seed = seeds->currentItem() != nullptr ? SeedOf(seeds->currentItem())
                         : seedField->hasAcceptableInput() ? seedField->text()
                                                           : inUse;
    const auto seedInUse = inUse.isEmpty() ? std::nullopt : std::optional(SeedInUse{ inUse, heldColors() });
    colorsWindow = new ColorsWindow(this, RememberedColors(), seed, seedInUse, [this](const ColorChoices& chosen) {
        RememberColors(chosen);
        showColors();
    });
    connect(colorsWindow, &QDialog::finished, this, [this] {
        if (!inUse.isEmpty() && SeedColors(RememberedColors(), inUse.toStdString()) != heldColors()) {
            putInUse(inUse);
        }
    });
    colorsWindow->open();
    if (gameFile->text() == gameColorsFile) {
        colorsWindow->showGameColors(gameColors);
        return;
    }
    if (readingColors != nullptr) {
        return;
    }
    const QString file = gameFile->text();
    auto colors = std::make_shared<std::map<std::string, Rgb>>();
    auto error = std::make_shared<QString>();
    readingColors = QThread::create([nup = Path(file), colors, error] {
        try {
            *colors = GameColors(nup);
        } catch (const std::exception& e) {
            *error = QString::fromUtf8(e.what());
        }
    });
    readingColors->setParent(this);
    connect(readingColors, &QThread::finished, this, [this, file, colors, error] {
        readingColors->deleteLater();
        readingColors = nullptr;
        if (!error->isEmpty()) {
            if (colorsWindow != nullptr) {
                colorsWindow->showGameColorsError(*error);
            }
            return;
        }
        gameColors = std::move(*colors);
        gameColorsFile = file;
        if (colorsWindow != nullptr && gameFile->text() == file) {
            colorsWindow->showGameColors(gameColors);
        }
    });
    readingColors->start();
}

// The colors the seed in use holds, as the file beside it lists them.
std::map<std::string, Rgb> Window::heldColors() const {
    std::map<std::string, Rgb> held;
    QFile file(QDir(modsFolder->text()).filePath(QString(ModName) + "/" + ColorsFile));
    if (!file.open(QIODevice::ReadOnly)) {
        return held;
    }
    for (const QByteArray& line : file.readAll().split('\n')) {
        const QList<QByteArray> fields = line.split(' ');
        if (const QColor color = QColor::fromString(fields.back()); fields.size() == 2 && color.isValid()) {
            held[fields.front().toStdString()] = { uint8_t(color.red()), uint8_t(color.green()),
                                                   uint8_t(color.blue()) };
        }
    }
    return held;
}

// While the seed in use does not hold what the choices give it, the line says so.
void Window::showColors() {
    const ColorChoices choices = RememberedColors();
    QString line = ColorsSummary(choices);
    if (!inUse.isEmpty() && SeedColors(choices, inUse.toStdString()) != heldColors()) {
        line += QString(" (seed %1 does not have them yet)").arg(inUse);
    }
    colorsSummary->setText(line);
}

void Window::openSpoilerLog() {
    const QString folder = FolderOf(seeds->currentItem());
    const QString log = folder + "/spoiler.json";
    Ask(this, "The spoiler log shows where every shuffled item is. Open it?", "Open spoiler log", [this, folder, log] {
        if (QDesktopServices::openUrl(QUrl::fromLocalFile(log))) {
            return;
        }
        if (QDesktopServices::openUrl(QUrl::fromLocalFile(folder))) {
            Tell(this, QMessageBox::Information,
                 "No program on this computer is set to open the spoiler log, so Kaepora opened its folder. Open "
                 "spoiler.json there with a text editor.");
        } else {
            Tell(this, QMessageBox::Warning,
                 "No program opened the spoiler log. It is this file: " + QDir::toNativeSeparators(log));
        }
    });
}

void Window::deleteSeed() {
    const QString seed = SeedOf(seeds->currentItem());
    const QString folder = FolderOf(seeds->currentItem());
    QString question = "Delete seed " + seed + "?";
    if (seed == seedNamedBy(SeedFile)) {
        question += "\n\nIt is the seed in use, so it is also removed from the mods folder.";
    }
    Ask(this, question, "Delete", [this, seed, folder] {
        try {
            // Removes only the library folder the list found for this seed, and the mods folder's Kaepora folder
            // while the file in it names this seed: folders this program made.
            if (seedNamedBy(SeedFile) == seed) {
                std::filesystem::remove_all(Path(QDir(modsFolder->text()).filePath(ModName)));
            }
            std::filesystem::remove_all(Path(folder));
        } catch (const std::exception& e) {
            Tell(this, QMessageBox::Critical, "The seed could not be deleted.\n\n" + QString::fromUtf8(e.what()));
        }
        refresh();
    });
}

void Window::play() {
    QProcess game;
    game.setProgram(Program(emulator->text()));
    game.setArguments({ "-g", gameFile->text() });
    // The tracker reads the game through the emulator's debug server, which listens only when this names its port.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("EDEN_NX2_DEBUG_SERVER", QString("127.0.0.1:%1").arg(port));
    game.setProcessEnvironment(environment);
    if (!game.startDetached()) {
        Tell(this, QMessageBox::Critical, "The emulator did not start.");
    }
}

void Window::openTracker() {
    if (tracker != nullptr) {
        tracker->showNormal();
        tracker->raise();
        tracker->activateWindow();
        return;
    }
    auto pictures = std::make_shared<QHash<QString, QImage>>();
    auto error = std::make_shared<QString>();
    readingPictures = QThread::create([nup = Path(gameFile->text()), pictures, error] {
        try {
            *pictures = TrackerPictures(nup);
        } catch (const std::exception& e) {
            *error = QString::fromUtf8(e.what());
        }
    });
    readingPictures->setParent(this);
    connect(readingPictures, &QThread::finished, this, [this, pictures, error] {
        readingPictures->deleteLater();
        readingPictures = nullptr;
        updateButtons();
        if (!error->isEmpty()) {
            trackerStatus->hide();
            Tell(this, QMessageBox::Critical,
                 "The tracker could not read its pictures from the game file.\n\n" + *error);
            return;
        }
        trackerStatus->clear();
        tracker = new TrackerWindow(DebugServer{ port }, emulatorChosen().name, TrackerPagePort, std::move(*pictures));
        tracker->setQuestGroup(questGroup);
        tracker->setAttribute(Qt::WA_DeleteOnClose);
        connect(tracker, &TrackerWindow::statusChanged, trackerStatus, &QLabel::setText);
        connect(tracker, &QObject::destroyed, trackerStatus, &QLabel::hide);
        tracker->show();
    });
    trackerStatus->setText("The tracker is reading its pictures from the game file.");
    trackerStatus->show();
    readingPictures->start();
    updateButtons();
}

void Window::openChecks() {
    if (checks != nullptr) {
        checks->showNormal();
        checks->raise();
        checks->activateWindow();
        return;
    }
    if (std::optional<Checks> listed = checksInUse()) {
        showChecks(std::move(*listed));
    }
}

// A checks window follows one seed, the seed in use as it opens. It takes the place on screen the last one left.
void Window::showChecks(Checks listed) {
    checksSeed = inUse;
    checks = new ChecksWindow(DebugServer{ port }, emulatorChosen().name, std::move(listed));
    checks->setAttribute(Qt::WA_DeleteOnClose);
    checks->show();
}

// The checks of the seed in use, or none, once the player is told why.
std::optional<Checks> Window::checksInUse() {
    try {
        if (std::optional<Checks> listed = ChecksOf(QDir(library).filePath(inUse))) {
            return listed;
        }
        Tell(this, QMessageBox::Information,
             "This seed was made by an older Kaepora, which kept no list of its checks. Make a new seed to follow its "
             "checks.");
    } catch (const std::exception& e) { Tell(this, QMessageBox::Critical, QString::fromUtf8(e.what())); }
    return std::nullopt;
}

// Lists the library and reads which seed the mods folder holds. The selection stays, or moves to the seed given.
void Window::refresh(QString select) {
    if (select.isEmpty() && seeds->currentItem() != nullptr) {
        select = SeedOf(seeds->currentItem());
    }
    if (putting == nullptr && !seedNamedBy(CopyingFile).isEmpty()) {
        // A copy that was cut short left part of a seed where the game loads it. The file shows this program made it.
        std::error_code ignored;
        std::filesystem::remove_all(Path(QDir(modsFolder->text()).filePath(ModName)), ignored);
    }
    inUse = seedNamedBy(SeedFile);
    questGroup = QuestGroup::Bosses;
    showModsFolder();
    showColors();
    seeds->clear();
    for (const QFileInfo& folder : QDir(library).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Time)) {
        const QString seed = folder.fileName();
        if (!IsWholeSeed(folder)) {
            continue;
        }
        auto* item = new QTreeWidgetItem(seeds, { seed == inUse ? seed + " (in use)" : seed });
        try {
            const LoggedSettings made = SettingsOf(folder.filePath());
            if (seed == inUse) {
                questGroup = QuestGroupOf(made.settings);
            }
            item->setText(1, Summary(made.settings, made.gifts));
            item->setToolTip(1, Details(made.settings, made.gifts));
            if (made.version == KAEPORA_VERSION) {
                item->setData(0, CodeRole, QString::fromStdString(ToSeedCode(seed.toStdString(), made.settings)));
            }
        } catch (const std::exception& e) {
            item->setText(1, "Spoiler log cannot be read");
            item->setToolTip(1, QString::fromUtf8(e.what()));
        }
        item->setData(0, Qt::UserRole, folder.absoluteFilePath());
        if (seed == select) {
            seeds->setCurrentItem(item);
        }
    }
    if (tracker != nullptr) {
        tracker->setQuestGroup(questGroup);
    }
    // While a seed is put in use, the mods folder holds none.
    if (checks != nullptr && putting == nullptr && inUse != checksSeed) {
        checks->close();
        checks = nullptr;
        if (std::optional<Checks> listed = inUse.isEmpty() ? std::nullopt : checksInUse()) {
            showChecks(std::move(*listed));
        }
    }
    seeds->resizeColumnToContents(0);
    seeds->setColumnWidth(0, seeds->columnWidth(0) + seeds->fontMetrics().horizontalAdvance("MM"));
    status->setText(making != nullptr    ? "Creating seed…"
                    : putting != nullptr ? "Putting the seed in use…"
                    : inUse.isEmpty()    ? "No seed in use"
                                         : "Seed " + inUse + " is in use");
    updateButtons();
}

void Window::updateButtons() {
    const bool selected = seeds->currentItem() != nullptr;
    createButton->setEnabled(making == nullptr && !gameFile->text().isEmpty() && seedField->hasAcceptableInput());
    useButton->setEnabled(selected && !modsFolder->text().isEmpty() && putting == nullptr);
    spoilerButton->setEnabled(selected);
    const bool coded = selected && !CodeOf(seeds->currentItem()).isEmpty();
    codeButton->setEnabled(coded);
    codeButton->setToolTip(selected && !coded ? "Only a seed made by this version of Kaepora has a seed code."
                                              : QString());
    deleteButton->setEnabled(selected && putting == nullptr);
    playButton->setEnabled(!emulator->text().isEmpty() && !gameFile->text().isEmpty() && !inUse.isEmpty() &&
                           putting == nullptr);
    colorsButton->setEnabled(putting == nullptr);
    useEmulatorsFolder->setEnabled(putting == nullptr);
    trackerButton->setEnabled(readingPictures == nullptr && !gameFile->text().isEmpty());
    checksButton->setEnabled(!inUse.isEmpty());
    checksButton->setToolTip(inUse.isEmpty() ? "Use a seed to follow its checks." : QString());
}

// The seed named by the file of this name in the mods folder's Kaepora folder. Empty when there is none. A folder with
// neither file is one this program did not make.
QString Window::seedNamedBy(const char* fileName) const {
    if (modsFolder->text().isEmpty()) {
        return {};
    }
    QFile file(QDir(modsFolder->text()).filePath(QString(ModName) + "/" + fileName));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QString seed = QString::fromUtf8(file.readAll());
    return IsSeed(seed) ? seed : QString();
}
