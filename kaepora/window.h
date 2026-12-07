#pragma once

#include "checks.h"
#include "game_values.h"
#include "generator/seed_settings.h"
#include "longshot.h"
#include "pictures.h"

#include <QPointer>
#include <QWidget>

#include <functional>
#include <map>
#include <optional>
#include <string>

class ChecksWindow;
class ColorsWindow;
struct ModsFolder;
struct Program;
class QComboBox;
class QFileInfo;
class QFormLayout;
class QLabel;
class QLayout;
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
    QLayout* addPathRow(QFormLayout* form, QLineEdit* field, const QString& label, const QString& key,
                        bool (QFileInfo::*valid)() const, const std::function<QString()>& choose);
    void keepPath(QLineEdit* field, const QString& key, const QString& path);
    void showPlayWith();
    const Program& programChosen() const;
    GameChannel channel() const;
    const LongshotFound* longshotFound() const;
    QString modsFolderInUse() const;
    QString modsFolderInWords() const;
    void askLongshot();
    QString findTriforce() const;
    void showProgram();
    QString showFolderNote(const QString& name, const ModsFolder& chosen);
    QString showLongshotNote();
    QString showTriforceNote() const;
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
    void removeFromLongshot(const LongshotFound& longshot, const QString& folder);
    void play();
    void openTracker();
    void closeTrackers();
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
    QThread* askingLongshot = nullptr;
    QThread* removing = nullptr;
    bool askLongshotAgain = false;
    std::optional<Longshot> longshotAnswer;
    // Longshot says the build is due until it has built the game, which Play starts.
    bool buildStarted = false;
    QString triforceFolder;
    QPointer<TrackerWindow> tracker;
    QPointer<ChecksWindow> checks;
    QString checksSeed; // the seed whose checks the checks window follows
    SeedSettings newSeedSettings;

    QFormLayout* form;
    QLineEdit* gameFile;
    QComboBox* playWith;
    QLineEdit* modsFolder;
    QLayout* modsFolderRow;
    QWidget* modsFolderNote;
    QLabel* modsFolderLine;
    QPushButton* useEmulatorsFolder;
    QPushButton* acceptInLongshot;
    QLineEdit* emulator;
    QLayout* emulatorRow;
    QLineEdit* longshotProgram;
    QLayout* longshotRow;
    QLineEdit* triforceProgram;
    QLayout* triforceRow;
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
