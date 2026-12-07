#pragma once

#include "checks.h"
#include "generator/seed_settings.h"
#include "pictures.h"

#include <QPointer>
#include <QWidget>

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

class ChecksWindow;
class ColorsWindow;
class QFileInfo;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QThread;
class QTreeWidget;
class TrackerWindow;
enum class CellGroup;

class Window : public QWidget {
public:
    // The trackers read the game through Lichii's debug server on this port, and Play starts Lichii with it.
    explicit Window(quint16 port);
    ~Window() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QLineEdit* addPathRow(QFormLayout* form, const QString& label, const QString& key,
                          bool (QFileInfo::*valid)() const, const std::function<QString()>& choose);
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
    const QString library;             // holds a folder for each seed made
    QString inUse;                     // the seed in the mods folder, as of the last refresh
    std::set<CellGroup> trackerGroups; // the groups the seed in use asks the tracker to show, as of the last refresh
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
    QLineEdit* modsFolder;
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
