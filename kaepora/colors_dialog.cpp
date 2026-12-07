#include "colors_dialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringList>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

constexpr char AdvancedKey[] = "colorsAdvanced";
constexpr char NoColor[] = "?";
constexpr std::pair<ColorChoice, const char*> ChoiceWords[] = { { ColorChoice::Vanilla, "Vanilla" },
                                                                 { ColorChoice::Random, "Random" },
                                                                 { ColorChoice::Custom, "Custom" } };

QString ColorsSummary(const ColorChoices& choices) {
    constexpr std::pair<ColorChoice, const char*> Kinds[] = {
        { ColorChoice::Custom, "picked" }, { ColorChoice::Random, "random" }, { ColorChoice::Vanilla, "vanilla" }
    };
    QStringList counted;
    QString last;
    for (const auto& [kind, word] : Kinds) {
        if (const auto count = std::ranges::count(std::views::values(choices), kind, &EntryColor::choice)) {
            counted << QString("%1 %2").arg(count).arg(word);
            last = word;
        }
    }
    if (counted.size() == 1) {
        return "All " + last;
    }
    counted.back() = "the rest " + last;
    return counted.join(", ");
}

ColorsWindow::ColorsWindow(QWidget* window, ColorChoices chosen, const QString& seedShown,
                           std::optional<SeedInUse> seedInUse, std::function<void(const ColorChoices&)> onChange)
    : QDialog(window), choices(std::move(chosen)), seed(seedShown.toStdString()), inUse(std::move(seedInUse)),
      changed(std::move(onChange)), groups(new QListWidget), advanced(new QCheckBox("Advanced")), takes(new QLabel),
      unread(new QLabel) {
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("Colors");
    groups->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    groups->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Expanding);

    auto* pages = new QStackedWidget;
    std::vector<std::string> names;
    for (const ColorEntry& entry : ColorEntries()) {
        if (std::ranges::find(names, entry.group) == names.end()) {
            names.push_back(entry.group);
        }
    }
    for (const std::string& group : names) {
        groups->addItem(QString::fromStdString(group));
        auto* random = new QPushButton("Random");
        random->setToolTip(
            "Sets this group's parts to Random and draws a new color for each. A locked part keeps its choice.");
        auto* reset = new QPushButton("Reset");
        connect(random, &QPushButton::clicked, this, [this, group] { setEach(ColorChoice::Random, group); });
        connect(reset, &QPushButton::clicked, this, [this, group] { setEach(ColorChoice::Vanilla, group); });
        auto* header = new QHBoxLayout;
        header->addStretch();
        header->addWidget(random);
        header->addWidget(reset);

        auto* entries = new QWidget;
        auto* grid = new QGridLayout(entries);
        grid->setContentsMargins({});
        grid->setColumnStretch(1, 1);
        for (const ColorEntry& entry : ColorEntries()) {
            if (entry.group != group) {
                continue;
            }
            const Row row{ &entry,
                           new QLabel,
                           new QLabel(QString::fromStdString(entry.name)),
                           new QComboBox,
                           new QPushButton("Reroll"),
                           new QPushButton("Choose…"),
                           new QCheckBox("Lock") };
            const int height = row.choice->sizeHint().height();
            row.swatch->setFixedSize(2 * height, height);
            row.swatch->setFrameShape(QFrame::Box);
            row.swatch->setAlignment(Qt::AlignCenter);
            row.name->setBuddy(row.choice);
            row.reroll->setToolTip("Draws another random color for this part.");
            for (const auto& [choice, words] : ChoiceWords) {
                row.choice->addItem(words, int(choice));
            }
            const int place = grid->rowCount();
            grid->addWidget(row.swatch, place, 0);
            grid->addWidget(row.name, place, 1);
            grid->addWidget(row.choice, place, 2);
            grid->addWidget(row.reroll, place, 3);
            grid->addWidget(row.choose, place, 4);
            grid->addWidget(row.lock, place, 5);

            connect(row.choice, &QComboBox::currentIndexChanged, this, [this, &entry, box = row.choice] {
                EntryColor color = choices.at(entry.id);
                const std::optional<Rgb> swatch = shownColor(entry);
                color.choice = ColorChoice(box->currentData().toInt());
                if (color.choice == ColorChoice::Custom) {
                    color.picked = swatch.value_or(color.picked);
                }
                change(entry, color);
            });
            connect(row.reroll, &QPushButton::clicked, this, [this, &entry] {
                const ColorEntry& source = ColorSource(choices, entry);
                EntryColor color = choices.at(source.id);
                ++color.draw;
                change(source, color);
            });
            connect(row.choose, &QPushButton::clicked, this, [this, &entry] {
                const auto [red, green, blue] = choices.at(entry.id).picked;
                auto* picker = new QColorDialog(QColor(red, green, blue), this);
                picker->setAttribute(Qt::WA_DeleteOnClose);
                connect(picker, &QColorDialog::colorSelected, this, [this, &entry](const QColor& picked) {
                    EntryColor color = choices.at(entry.id);
                    color.picked = { uint8_t(picked.red()), uint8_t(picked.green()), uint8_t(picked.blue()) };
                    change(entry, color);
                });
                picker->open();
            });
            connect(row.lock, &QCheckBox::toggled, this, [this, &entry](bool locked) {
                EntryColor color = choices.at(entry.id);
                color.locked = locked;
                change(entry, color);
            });
            rows.push_back(row);
        }

        auto* page = new QGroupBox(QString::fromStdString(group));
        auto* column = new QVBoxLayout(page);
        column->addLayout(header);
        column->addWidget(entries);
        column->addStretch();
        pages->addWidget(page);
    }
    connect(groups, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);

    auto* randomizeAll = new QPushButton("Randomize all");
    randomizeAll->setToolTip(
        "Sets every part to Random and draws a new color for each. A locked part keeps its choice.");
    auto* resetAll = new QPushButton("Reset all");
    auto* close = new QPushButton("Close");
    close->setDefault(true);
    connect(randomizeAll, &QPushButton::clicked, this, [this] { setEach(ColorChoice::Random); });
    connect(resetAll, &QPushButton::clicked, this, [this] { setEach(ColorChoice::Vanilla); });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    advanced->setChecked(QSettings().value(AdvancedKey).toBool());
    connect(advanced, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(AdvancedKey, on);
        showAdvanced();
    });
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(advanced);
    bottom->addStretch();
    bottom->addWidget(randomizeAll);
    bottom->addWidget(resetAll);
    bottom->addWidget(close);
    auto* columns = new QHBoxLayout;
    columns->addWidget(groups);
    columns->addWidget(pages, 1);
    // With a seed in use, the line keeps its room while hidden, so the rows stay in place as it comes and goes.
    if (inUse) {
        takes->setText(QString("Seed %1 is in use and takes these choices when this window closes. Restart the game "
                               "if it is running.")
                           .arg(inUse->seed));
    }
    QSizePolicy kept = takes->sizePolicy();
    kept.setRetainSizeWhenHidden(inUse.has_value());
    takes->setSizePolicy(kept);
    takes->setWordWrap(true);
    unread->setWordWrap(true);
    unread->hide();
    auto* layout = new QVBoxLayout(this);
    if (!seedShown.isEmpty()) {
        layout->addWidget(new QLabel(QString("Random colors of seed %1.").arg(seedShown)));
    }
    layout->addLayout(columns);
    layout->addWidget(unread);
    layout->addWidget(takes);
    layout->addLayout(bottom);
    groups->setCurrentRow(0);
    showAdvanced();
    showChoices();
}

void ColorsWindow::showGameColors(const std::map<std::string, Rgb>& colors) {
    gameColors = colors;
    showChoices();
}

void ColorsWindow::showGameColorsError(const QString& error) {
    unread->setText("The game's colors could not be read from the game file.\n" + error);
    unread->show();
}

bool ColorsWindow::shown(const ColorEntry& entry) const {
    return advanced->isChecked() || !entry.advanced;
}

std::optional<Rgb> ColorsWindow::shownColor(const ColorEntry& entry) const {
    const ColorEntry& source = ColorSource(choices, entry);
    const EntryColor& color = choices.at(source.id);
    switch (color.choice) {
    case ColorChoice::Vanilla:
        if (const auto game = gameColors.find(entry.id); game != gameColors.end()) {
            return game->second;
        }
        return std::nullopt;
    case ColorChoice::Random:
        return seed.empty() ? std::nullopt : std::optional(RandomColor(seed, source, color.draw));
    case ColorChoice::Custom:
        return color.picked;
    }
    return std::nullopt;
}

void ColorsWindow::showRow(const Row& row) const {
    const EntryColor& color = choices.at(row.entry->id);
    {
        const QSignalBlocker choiceBlocker(row.choice);
        const QSignalBlocker lockBlocker(row.lock);
        row.choice->setCurrentIndex(row.choice->findData(int(color.choice)));
        row.lock->setChecked(color.locked);
    }
    row.reroll->setEnabled(!seed.empty() &&
                           choices.at(ColorSource(choices, *row.entry).id).choice == ColorChoice::Random);
    row.choose->setEnabled(color.choice == ColorChoice::Custom);
    if (const std::optional<Rgb> shown = shownColor(*row.entry)) {
        const QColor fill(shown->red, shown->green, shown->blue);
        QPalette palette = row.swatch->palette();
        palette.setColor(QPalette::Window, fill);
        row.swatch->setPalette(palette);
        row.swatch->setAutoFillBackground(true);
        row.swatch->clear();
    } else {
        row.swatch->setAutoFillBackground(false);
        row.swatch->setText(NoColor);
    }
}

void ColorsWindow::showAdvanced() {
    for (const Row& row : rows) {
        for (QWidget* control :
             std::initializer_list<QWidget*>{ row.swatch, row.name, row.choice, row.reroll, row.choose, row.lock }) {
            control->setVisible(shown(*row.entry));
        }
    }
    for (int place = 0; place < groups->count(); ++place) {
        QListWidgetItem* group = groups->item(place);
        group->setHidden(std::ranges::none_of(rows, [&](const Row& row) {
            return row.entry->group == group->text().toStdString() && shown(*row.entry);
        }));
    }
    for (int place = 0; groups->currentItem()->isHidden(); ++place) {
        groups->setCurrentRow(place);
    }
}

// Each row, and the line while the seed in use does not hold what the choices give it.
void ColorsWindow::showChoices() {
    for (const Row& row : rows) {
        showRow(row);
    }
    takes->setVisible(inUse && SeedColors(choices, inUse->seed.toStdString()) != inUse->held);
}

void ColorsWindow::change(const ColorEntry& entry, const EntryColor& color) {
    choices.at(entry.id) = color;
    changed(choices);
    showChoices();
}

void ColorsWindow::setEach(ColorChoice choice, std::optional<std::string_view> group) {
    for (const Row& row : rows) {
        EntryColor& color = choices.at(row.entry->id);
        if ((group && row.entry->group != *group) || color.locked) {
            continue;
        }
        // As in SoH's editor, Random leaves the choice of an entry that "Advanced" hides, and Reset reaches it.
        if (choice == ColorChoice::Vanilla || shown(*row.entry)) {
            color.choice = choice;
        }
        if (choice == ColorChoice::Random && color.choice == ColorChoice::Random) {
            ++color.draw;
        }
    }
    changed(choices);
    showChoices();
}
