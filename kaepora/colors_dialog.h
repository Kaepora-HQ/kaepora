#pragma once

#include "color_choices.h"

#include <QDialog>
#include <QString>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;

// "All picked", "All random" or "All vanilla", or how many entries are picked, random and vanilla, as "2 picked,
// 1 random, the rest vanilla".
QString ColorsSummary(const ColorChoices& choices);

// The seed in use, and the colors its mod holds.
struct SeedInUse {
    QString seed;
    std::map<std::string, Rgb> held;
};

// The Colors window, over the main window. A swatch shows the color its entry takes from its color source: at Random
// the source's draw of the seed shown, named at the top, and at Vanilla "?" until the game's colors are shown. While
// the seed in use does not hold what the choices give it, a line says it takes them when the window closes. Each change
// calls changed with the choices the window shows.
class ColorsWindow final : public QDialog {
public:
    ColorsWindow(QWidget* window, ColorChoices chosen, const QString& seedShown, std::optional<SeedInUse> seedInUse,
                 std::function<void(const ColorChoices&)> onChange);

    void showGameColors(const std::map<std::string, Rgb>& colors);
    void showGameColorsError(const QString& error);

private:
    struct Row {
        const ColorEntry* entry;
        QLabel* swatch;
        QLabel* name;
        QComboBox* choice;
        QPushButton* reroll;
        QPushButton* choose;
        QCheckBox* lock;
    };

    bool shown(const ColorEntry& entry) const;
    std::optional<Rgb> shownColor(const ColorEntry& entry) const;
    void showRow(const Row& row) const;
    void showChoices();
    void showAdvanced();
    void change(const ColorEntry& entry, const EntryColor& color);
    void setEach(ColorChoice choice, std::optional<std::string_view> group = std::nullopt);

    ColorChoices choices;
    std::map<std::string, Rgb> gameColors;
    const std::string seed;
    const std::optional<SeedInUse> inUse;
    const std::function<void(const ColorChoices&)> changed;
    std::vector<Row> rows;
    QListWidget* groups;
    QCheckBox* advanced;
    QLabel* takes;
    QLabel* unread;
};
