#include "color_choices.h"

#include <QSettings>

constexpr char ChoicesKey[] = "colors/";
constexpr char VanillaWord[] = "Vanilla";
constexpr char RandomWord[] = "Random";

static QString Key(const ColorEntry& entry) {
    return ChoicesKey + QString::fromStdString(entry.id);
}

ColorChoices RememberedColors() {
    const QSettings settings;
    ColorChoices choices;
    for (const ColorEntry& entry : ColorEntries()) {
        choices[entry.id] =
            settings.value(Key(entry)).toString() == VanillaWord ? ColorChoice::Vanilla : ColorChoice::Random;
    }
    return choices;
}

void RememberColors(const ColorChoices& choices) {
    QSettings settings;
    for (const ColorEntry& entry : ColorEntries()) {
        settings.setValue(Key(entry), choices.at(entry.id) == ColorChoice::Vanilla ? VanillaWord : RandomWord);
    }
}

std::map<std::string, Rgb> SeedColors(const ColorChoices& choices, std::string_view seed) {
    std::map<std::string, Rgb> colors;
    for (const auto& [entry, choice] : choices) {
        if (choice == ColorChoice::Random) {
            colors.emplace(entry, RandomColor(seed, entry));
        }
    }
    return colors;
}
