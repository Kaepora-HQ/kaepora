#pragma once

#include "checks.h"
#include "generator/seed_settings.h"
#include "pictures.h"

#include <QPointer>
#include <QWidget>

#include <functional>
#include <map>
#include <optional>
#include <string>

class ChecksWindow;
class ColorsWindow;
struct Emulator;
class QComboBox;
class QFileInfo;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QThread;
class QTreeWidget;
class TrackerWindow;
enum class QuestGroup;

class Window : public QWidget {
public:
    // The trackers read the game through the emulator's debug server on this port. Play starts the emulator with it.
    explicit Window(quint16 port);
    ~Window() override;

protected:
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    QLineEdit* addPathRow(QFormLayout* form, const QString& label, const QString& key,
                          bool (QFileInfo::*valid)() const, const std::function<QString()>& choose);
    void keepPath(QLineEdit* field, const QString& key, const QString& path);
    void showPlayWith();
    const Emulator& emulatorChosen() const;
    void showModsFolder();
    void chooseSettings();
    void setNewSeedSettings(const SeedSettings& settings);
    void showSettings();
    void pasteSeedCode();
    void createSeed();
    void useSeed();
    void putInUse(const QString& seed);
    void chooseColors();
    void showColors();
    std::map<std::string, Rgb> heldColors() const;
    void openSpoilerLog();
    void deleteSeed();
    void play();
    void openTracker();
    void openChecks();
    std::optional<Checks> checksInUse();
    void showChecks(Checks listed);
    void refresh(QString select = {});
    void updateButtons();
    QString seedNamedBy(const char* fileName) const;

    const quint16 port;
    const QString library; // holds a folder for each seed made
    QString inUse;         // the seed in the mods folder, as of the last refresh
    QuestGroup questGroup; // the tracker's quest group for the seed in use, as of the last refresh
    QThread* making = nullptr;
    QThread* putting = nullptr;
    QThread* readingColors = nullptr;
    std::map<std::string, Rgb> gameColors;
    QString gameColorsFile;
    QPointer<ColorsWindow> colorsWindow;
    QThread* readingPictures = nullptr;
    QPointer<TrackerWindow> tracker;
    QPointer<ChecksWindow> checks;
    QString checksSeed; // the seed whose checks the checks window follows
    SeedSettings newSeedSettings;

    QLineEdit* gameFile;
    QComboBox* playWith;
    QLineEdit* modsFolder;
    QWidget* modsFolderNote;
    QLabel* modsFolderLine;
    QPushButton* useEmulatorsFolder;
    QLineEdit* emulator;
    QLineEdit* seedField;
    QPushButton* createButton;
    QLabel* settingsSummary;
    QPushButton* colorsButton;
    QLabel* colorsSummary;
    QTreeWidget* seeds;
    QPushButton* useButton;
    QPushButton* spoilerButton;
    QPushButton* codeButton;
    QPushButton* deleteButton;
    QPushButton* playButton;
    QPushButton* trackerButton;
    QPushButton* checksButton;
    QLabel* status;
    QLabel* trackerStatus;
};
