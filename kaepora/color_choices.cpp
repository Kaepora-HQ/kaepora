#include "color_choices.h"

#include <QColor>
#include <QSettings>
#include <QStringList>

#include <algorithm>

constexpr char ChoicesKey[] = "colors/";
constexpr char LocksKey[] = "colorLocks";
constexpr char DrawsKey[] = "colorDraws/";
constexpr char VanillaWord[] = "Vanilla";
constexpr char RandomWord[] = "Random";

static QString Key(const ColorEntry& entry) {
    return ChoicesKey + QString::fromStdString(entry.id);
}

static QString DrawKey(const ColorEntry& entry) {
    return DrawsKey + QString::fromStdString(entry.id);
}

ColorChoices RememberedColors() {
    const QSettings settings;
    const QStringList locked = settings.value(LocksKey).toStringList();
    ColorChoices choices;
    for (const ColorEntry& entry : ColorEntries()) {
        EntryColor& color = choices[entry.id];
        const QString kept = settings.value(Key(entry)).toString();
        if (kept == VanillaWord) {
            color.choice = ColorChoice::Vanilla;
        } else if (const QColor picked = QColor::fromString(kept); kept.startsWith('#') && picked.isValid()) {
            color.choice = ColorChoice::Custom;
            color.picked = { uint8_t(picked.red()), uint8_t(picked.green()), uint8_t(picked.blue()) };
        }
        color.locked = locked.contains(QString::fromStdString(entry.id));
        color.draw = settings.value(DrawKey(entry)).toUInt();
    }
    return choices;
}

void RememberColors(const ColorChoices& choices) {
    QSettings settings;
    QStringList locked;
    for (const ColorEntry& entry : ColorEntries()) {
        const EntryColor& color = choices.at(entry.id);
        const auto [red, green, blue] = color.picked;
        settings.setValue(Key(entry), color.choice == ColorChoice::Vanilla  ? VanillaWord
                                      : color.choice == ColorChoice::Random ? RandomWord
                                                                            : QColor(red, green, blue).name());
        settings.setValue(DrawKey(entry), color.draw);
        if (color.locked) {
            locked << QString::fromStdString(entry.id);
        }
    }
    settings.setValue(LocksKey, locked);
}

const ColorEntry& ColorSource(const ColorChoices& choices, const ColorEntry& entry) {
    if (entry.follows.empty() || choices.at(entry.id).choice != ColorChoice::Random) {
        return entry;
    }
    return *std::ranges::find(ColorEntries(), entry.follows, &ColorEntry::id);
}

std::map<std::string, Rgb> SeedColors(const ColorChoices& choices, std::string_view seed) {
    std::map<std::string, Rgb> colors;
    for (const ColorEntry& entry : ColorEntries()) {
        const ColorEntry& source = ColorSource(choices, entry);
        const EntryColor& color = choices.at(source.id);
        if (color.choice == ColorChoice::Random) {
            colors.emplace(entry.id, RandomColor(seed, source, color.draw));
        } else if (color.choice == ColorChoice::Custom) {
            colors.emplace(entry.id, color.picked);
        }
    }
    return colors;
}
