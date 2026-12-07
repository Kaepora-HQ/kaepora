#include "settings_dialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStringList>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <ranges>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

constexpr qsizetype NamedDungeons = 3;

static QString Listed(QStringList names) {
    const QString last = names.takeLast();
    return names.isEmpty() ? last : names.join(", ") + " and " + last;
}

// "None", "1 item" or "2 items".
static QString Counted(size_t count, const QString& thing) {
    return count == 0 ? "None" : count == 1 ? "1 " + thing : QString("%1 %2s").arg(count).arg(thing);
}

static size_t StartedIn(std::span<const StartStep> list, const std::set<StartStep>& started) {
    return std::ranges::count_if(started,
                                 [&](const StartStep& step) { return std::ranges::find(list, step) != list.end(); });
}

// The rows of the "Gifts" list, each a group whole or by one of its choices.
static size_t GiftRows() {
    std::set<std::string_view> rows;
    for (const GiftGroup& group : GiftGroups) {
        rows.insert(group.row);
    }
    return rows.size();
}

static QString CountedGroups(size_t groups) {
    if (groups == 0) {
        return "Vanilla";
    }
    return groups == GiftRows() ? "All groups" : QString("%1 of %2 groups").arg(groups).arg(GiftRows());
}

static std::pair<QStringList, QStringList> ShuffledAndLeftOut(const SeedSettings& settings) {
    std::pair<QStringList, QStringList> names;
    for (const Dungeon& dungeon : Dungeons) {
        (settings.shuffledDungeons.contains(dungeon) ? names.first : names.second) << QString::fromUtf8(Name(dungeon));
    }
    return names;
}

// The names of the groups shuffled, and the rows left out.
static std::pair<QStringList, QStringList> GiftGroupsShuffledAndLeftOut(const SeedSettings& settings) {
    std::set<std::string_view> rows;
    for (const GiftGroup& group : settings.gifts) {
        rows.insert(group.row);
    }
    std::pair<QStringList, QStringList> names;
    for (const GiftGroup& group : GiftGroups) {
        if (settings.gifts.contains(group)) {
            names.first << QString::fromUtf8(group.name);
        } else if (rows.insert(group.row).second) {
            names.second << QString::fromUtf8(group.row);
        }
    }
    return names;
}

static QString SkipName(Skip skip) {
    return QString::fromUtf8(Words(SkipChoices, skip));
}

static QString SkipBox(Skip skip) {
    return skip == Skip::SariasGreeting ? SkipName(skip) + " 😢" : SkipName(skip);
}

// What the summary says of a dungeon item that may leave its dungeon.
static const std::map<DungeonItems, QString> PlacesAway = {
    { DungeonItems::AnyDungeon, "in any dungeon" },
    { DungeonItems::Overworld, "in the overworld" },
    { DungeonItems::Anywhere, "anywhere" },
};

QString Summary(const SeedSettings& settings, LoggedGifts gifts) {
    if (settings == SeedSettings{}) {
        return "Default settings";
    }
    QStringList changed;
    if (const auto [shuffled, leftOut] = ShuffledAndLeftOut(settings); leftOut.size() > NamedDungeons) {
        changed << QString("%1 of %2 dungeons shuffled").arg(shuffled.size()).arg(std::size(Dungeons));
    } else if (!leftOut.isEmpty()) {
        changed << Listed(leftOut) + " not shuffled";
    }
    if (settings.smallKeys == DungeonItems::Vanilla) {
        changed << "small keys in their own chests";
    } else if (const auto away = PlacesAway.find(settings.smallKeys); away != PlacesAway.end()) {
        changed << "small keys " + away->second;
    } else if (settings.smallKeys == DungeonItems::AnyKeyFitsAnyLock) {
        changed << "any small key fits any lock";
    } else if (settings.smallKeys == DungeonItems::GivenAtTheStart) {
        changed << "small keys not needed";
    }
    if (settings.bossKeys == DungeonItems::Vanilla) {
        changed << "boss keys in their own chests";
    } else if (const auto away = PlacesAway.find(settings.bossKeys); away != PlacesAway.end()) {
        changed << "boss keys " + away->second;
    } else if (settings.bossKeys == DungeonItems::GivenAtTheStart) {
        changed << "boss keys not needed";
    }
    // Ganon's Castle left out of the shuffle keeps its chests, the key's among them.
    const bool castleShuffled =
        settings.shuffledDungeons.contains(*std::ranges::find(Dungeons, "InsideGanonCastle", &Dungeon::folder));
    if (settings.ganonsBossKey == DungeonItems::OwnDungeon && castleShuffled) {
        changed << "Ganon's boss key anywhere in the castle";
    } else if (const auto away = PlacesAway.find(settings.ganonsBossKey); away != PlacesAway.end() && castleShuffled) {
        changed << "Ganon's boss key " + away->second;
    } else if (settings.ganonsBossKey == DungeonItems::GivenAtTheStart) {
        changed << "Ganon's boss key not needed";
    }
    if (settings.mapsAndCompasses == DungeonItems::Vanilla) {
        changed << "maps and compasses in their own chests";
    } else if (const auto away = PlacesAway.find(settings.mapsAndCompasses); away != PlacesAway.end()) {
        changed << "maps and compasses " + away->second;
    } else if (settings.mapsAndCompasses == DungeonItems::GivenAtTheStart) {
        changed << "maps and compasses given at the start";
    }
    if (settings.forest == Forest::ClosedDeku) {
        changed << "forest exit open";
    } else if (settings.forest == Forest::Open) {
        changed << "forest open";
    }
    if (settings.doorOfTime == DoorOfTime::Stones) {
        changed << "door by the stones";
    } else if (settings.doorOfTime == DoorOfTime::SongOnly) {
        changed << "door by the song alone";
    } else if (settings.doorOfTime == DoorOfTime::Open) {
        changed << "Door of Time open";
    }
    if (settings.gerudoFortress == GerudoFortress::Fast) {
        changed << "one carpenter to free";
    } else if (settings.gerudoFortress == GerudoFortress::Free) {
        changed << "carpenters free";
    }
    if (settings.bridge == Bridge::Vanilla) {
        changed << "bridge after Bongo Bongo and Twinrova";
    } else if (settings.bridge == Bridge::Medallions) {
        changed << "bridge by six medallions";
    } else if (settings.bridge == Bridge::StonesAndMedallions) {
        changed << "bridge by all nine rewards";
    } else if (settings.bridge == Bridge::AlwaysOpen) {
        changed << "bridge always open";
    }
    if (settings.trials == Trials::None) {
        changed << "no trials";
    }
    if (settings.age == Age::Adult) {
        changed << "starts as an adult";
    } else if (settings.age == Age::Random) {
        changed << "random age";
    }
    for (const Skip skip : std::views::keys(SkipChoices)) {
        if (!settings.skips.contains(skip)) {
            QString name = SkipName(skip);
            if (skip != Skip::SariasGreeting) {
                name[0] = name[0].toLower();
            }
            changed << name + " played";
        }
    }
    QStringList started;
    if (const size_t items = StartedIn(StartItems, settings.startWith)) {
        started << Counted(items, "item");
    }
    if (const size_t songs = StartedIn(StartSongs, settings.startWith)) {
        started << Counted(songs, "song");
    }
    if (settings.hearts != SeedSettings{}.hearts) {
        started << Counted(size_t(settings.hearts), "heart");
    }
    if (settings.tokens != SeedSettings{}.tokens) {
        started << Counted(size_t(settings.tokens), "token");
    }
    if (!started.isEmpty()) {
        changed << "starts with " + Listed(started);
    }
    if (settings.shops) {
        changed << "shop goods shuffled";
    }
    if (settings.skulltulas == Skulltulas::InDungeons) {
        changed << "dungeon Gold Skulltulas shuffled";
    } else if (settings.skulltulas == Skulltulas::InTheOverworld) {
        changed << "overworld Gold Skulltulas shuffled";
    } else if (settings.skulltulas == Skulltulas::All) {
        changed << "Gold Skulltulas shuffled";
    }
    if (gifts == LoggedGifts::ShuffledByARelease) {
        changed << "21 gifts shuffled";
    } else if (settings.gifts.empty()) {
        changed << "no gifts shuffled";
    } else if (settings.gifts.size() == GiftRows()) {
        changed << "gifts shuffled";
    } else if (settings.gifts != DefaultGifts()) {
        changed << QString("%1 of %2 gift groups shuffled").arg(settings.gifts.size()).arg(GiftRows());
    }
    if (settings.songs == Songs::Vanilla) {
        changed << "songs not shuffled";
    } else if (settings.songs == Songs::DungeonRewards) {
        changed << "songs where dungeons end";
    } else if (settings.songs == Songs::Anywhere) {
        changed << "songs anywhere";
    }
    if (settings.looseItems == LooseItems::Vanilla) {
        changed << "loose items not shuffled";
    }
    if (settings.rewards == Rewards::Vanilla) {
        changed << "dungeon rewards not shuffled";
    } else if (settings.rewards == Rewards::Shuffled) {
        changed << "dungeon rewards shuffled";
    }
    if (settings.kokiriSword == KokiriSword::Shuffled) {
        changed << "Kokiri Sword shuffled";
    }
    if (settings.lens == Lens::NeverNeeded) {
        changed << "Lens never needed";
    }
    if (settings.allChecksReachable == AllChecksReachable::On) {
        changed << "all checks reachable";
    }
    if (settings.gossipStones == GossipStones::Vanilla) {
        changed << "no gossip stone hints";
    }
    if (settings.hintsFromCharacters == HintsFromCharacters::Vanilla) {
        changed << "no hints from characters";
    }
    QString summary = changed.join(", ");
    summary[0] = summary[0].toUpper();
    return summary;
}

static QString Line(std::string_view setting, const QString& value) {
    return QString::fromUtf8(setting) + ": " + value;
}

static QString Chosen(const std::pair<QStringList, QStringList>& shuffledAndLeftOut) {
    const auto& [shuffled, leftOut] = shuffledAndLeftOut;
    if (leftOut.isEmpty()) {
        return "All";
    }
    if (shuffled.isEmpty()) {
        return "None";
    }
    return shuffled.size() < leftOut.size() ? Listed(shuffled) : "All but " + Listed(leftOut);
}

static QString StartWith(const SeedSettings& settings) {
    QStringList names;
    for (const StartStep& item : StartWithInOrder(settings)) {
        names << QString::fromUtf8(item.name);
    }
    return names.isEmpty() ? "None" : Listed(names);
}

static QString Skipped(const SeedSettings& settings) {
    QStringList names;
    for (const Skip skip : std::views::keys(SkipChoices)) {
        if (settings.skips.contains(skip)) {
            names << SkipName(skip);
        }
    }
    return names.isEmpty() ? "None" : Listed(names);
}

static QString ShopPricesDetail(const ShopPrices& prices) {
    if (const auto* one = std::get_if<OnePrice>(&prices)) {
        return QString("One price of %1 rupees").arg(one->price);
    }
    if (const auto* between = std::get_if<PricesBetween>(&prices)) {
        return QString("Between %1 and %2 rupees").arg(between->lowest).arg(between->highest);
    }
    return QString::fromUtf8(ShopPricesChoice(prices).second);
}

static QString GiftsDetail(const SeedSettings& settings, LoggedGifts gifts) {
    if (gifts == LoggedGifts::ShuffledByARelease) {
        return "Characters, House of Skulltula, and Minigames without the six bigger bags";
    }
    return settings.gifts.empty() ? "Vanilla" : Chosen(GiftGroupsShuffledAndLeftOut(settings));
}

QString Details(const SeedSettings& settings, LoggedGifts gifts) {
    QStringList lines{ Line(ShuffledDungeonsSetting, Chosen(ShuffledAndLeftOut(settings))),
                        Line(SmallKeysSetting, QString::fromUtf8(Words(SmallKeysChoices, settings.smallKeys))),
                        Line(BossKeysSetting, QString::fromUtf8(Words(BossKeysChoices, settings.bossKeys))),
                        Line(GanonsBossKeySetting,
                             QString::fromUtf8(Words(GanonsBossKeyChoices, settings.ganonsBossKey))),
                        Line(MapsAndCompassesSetting,
                             QString::fromUtf8(Words(MapsAndCompassesChoices, settings.mapsAndCompasses))),
                        Line(ForestSetting, QString::fromUtf8(Words(ForestChoices, settings.forest))),
                        Line(DoorOfTimeSetting, QString::fromUtf8(Words(DoorOfTimeChoices, settings.doorOfTime))),
                        Line(GerudoFortressSetting,
                             QString::fromUtf8(Words(GerudoFortressChoices, settings.gerudoFortress))),
                        Line(BridgeSetting, QString::fromUtf8(Words(BridgeChoices, settings.bridge))),
                        Line(TrialsSetting, QString::fromUtf8(Words(TrialsChoices, settings.trials))),
                        Line(AgeSetting, QString::fromUtf8(Words(AgeChoices, settings.age))),
                        Line(SkipSetting, Skipped(settings)),
                        Line(StartWithSetting, StartWith(settings)),
                        Line(HeartsSetting, QString::number(settings.hearts)),
                        Line(TokensSetting, QString::number(settings.tokens)),
                        Line(ShopsSetting, QString::fromUtf8(ShopsWords(settings.shops))) };
    if (ShopPricesApply(settings.shops)) {
        lines << Line(ShopPricesSetting, ShopPricesDetail(settings.shops->prices));
    }
    lines << Line(SkulltulasSetting, QString::fromUtf8(Words(SkulltulasChoices, settings.skulltulas)))
          << Line(GiftsSetting, GiftsDetail(settings, gifts))
          << Line(SongsSetting, QString::fromUtf8(Words(SongsChoices, settings.songs)))
          << Line(LooseItemsSetting, QString::fromUtf8(Words(LooseItemsChoices, settings.looseItems)))
          << Line(RewardsSetting, QString::fromUtf8(Words(RewardsChoices, settings.rewards)))
          << Line(KokiriSwordSetting, QString::fromUtf8(Words(KokiriSwordChoices, settings.kokiriSword)))
          << Line(LensSetting, QString::fromUtf8(Words(LensChoices, settings.lens)))
          << Line(AllChecksReachableSetting,
                  QString::fromUtf8(Words(AllChecksReachableChoices, settings.allChecksReachable)))
          << Line(GossipStonesSetting, QString::fromUtf8(Words(GossipStonesChoices, settings.gossipStones)))
          << Line(HintsFromCharactersSetting,
                  QString::fromUtf8(Words(HintsFromCharactersChoices, settings.hintsFromCharacters)));
    return lines.join('\n');
}

// Each group lays out its own labels. They all take the widest one's width, so the groups' choices start in line.
static void AlignLabels(std::initializer_list<QFormLayout*> forms) {
    std::vector<QWidget*> labels;
    int width = 0;
    for (QFormLayout* form : forms) {
        for (int row = 0; row < form->rowCount(); ++row) {
            QWidget* label = form->itemAt(row, QFormLayout::LabelRole)->widget();
            labels.push_back(label);
            width = std::max(width, label->sizeHint().width());
        }
    }
    for (QWidget* label : labels) {
        label->setMinimumWidth(width);
    }
}

namespace {
// QScrollArea caps its size hint at 36 by 24 times its font's height. It scrolls a newly focused control into view
// only when Tab moves focus between two controls inside it.
class WholeScrollArea final : public QScrollArea {
public:
    explicit WholeScrollArea(QWidget* whole) {
        setFrameShape(QFrame::NoFrame);
        setFocusPolicy(Qt::NoFocus);
        setWidgetResizable(true);
        setWidget(whole);
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) { ensureWidgetVisible(now); });
    }

    QSize sizeHint() const override {
        return widget()->sizeHint();
    }
};
} // namespace

// A paragraph of a tooltip. One that explains a choice starts with the choice's words.
struct Paragraph {
    QString choice;
    QString text;
};

// A tooltip's lines hold about this many characters of text.
constexpr int TipCharactersPerLine = 65;
constexpr int TipParagraphGap = 4; // pixels

// A tooltip that wraps at a set width, a paragraph apiece, with a choice's words in bold. Qt sizes a tooltip to its
// text, so a table of one cell sets the width.
static QString Tip(const QList<Paragraph>& paragraphs) {
    QStringList blocks;
    for (const auto& [choice, text] : paragraphs) {
        blocks << (choice.isEmpty() ? QString() : "<b>" + choice.toHtmlEscaped() + "</b>: ") + text.toHtmlEscaped();
    }
    const int width = QFontMetrics(QToolTip::font()).horizontalAdvance(u'x') * TipCharactersPerLine;
    return QString("<table width=\"%1\" cellspacing=\"0\"><tr><td><p style=\"margin-top: 0; margin-bottom: 0\">")
               .arg(width) +
           blocks.join(QString("</p><p style=\"margin-top: %1px; margin-bottom: 0\">").arg(TipParagraphGap)) +
           "</p></td></tr></table>";
}

// A paragraph for each of a setting's choices, in the choices' order: the choice's words and what it does.
template <typename Value, size_t Size>
static QList<Paragraph> Explained(const std::pair<Value, std::string_view> (&choices)[Size],
                                  const std::pair<Value, const char*> (&does)[Size]) {
    QList<Paragraph> paragraphs;
    for (const auto& [value, words] : choices) {
        paragraphs << Paragraph{ QString::fromUtf8(words),
                                 std::ranges::find(does, value, &std::pair<Value, const char*>::first)->second };
    }
    return paragraphs;
}

// A row whose label and control both explain it.
static void AddRow(QFormLayout* form, std::string_view setting, QWidget* control, const QList<Paragraph>& paragraphs) {
    form->addRow(QString::fromUtf8(setting), control);
    const QString tip = Tip(paragraphs);
    form->labelForField(control)->setToolTip(tip);
    control->setToolTip(tip);
}

template <typename Value, size_t Size>
static QComboBox* Choice(const std::pair<Value, std::string_view> (&choices)[Size]) {
    auto* box = new QComboBox;
    for (const auto& [value, words] : choices) {
        box->addItem(QString::fromUtf8(words), static_cast<int>(value));
    }
    return box;
}

static int RoundedPrice(int price) {
    return (price + ShopPriceStep / 2) / ShopPriceStep * ShopPriceStep;
}

// A box for a price SoH can set. A typed price goes to the nearest step. The box takes its row's height, so showing it
// leaves the groups as tall as they were.
static QSpinBox* PriceBox(const QString& name) {
    auto* box = new QSpinBox;
    box->setSizePolicy(QSizePolicy(QSizePolicy::Minimum, QSizePolicy::Ignored, QSizePolicy::SpinBox));
    box->setRange(0, MostShopPrice);
    box->setSingleStep(ShopPriceStep);
    box->setAccessibleName(name);
    QObject::connect(box, &QSpinBox::editingFinished, box, [box] { box->setValue(RoundedPrice(box->value())); });
    return box;
}

template <typename Value>
static void Select(QComboBox* box, Value value) {
    box->setCurrentIndex(box->findData(static_cast<int>(value)));
}

template <typename Value>
static Value Selected(const QComboBox* box) {
    return static_cast<Value>(box->currentData().toInt());
}

static QSpinBox* NumberBox(std::string_view setting, StartCount count) {
    auto* box = new QSpinBox;
    box->setRange(count.least, count.most);
    box->setAccessibleName(QString::fromUtf8(setting));
    return box;
}

static void OpenList(QWidget* settingsDialog, std::string_view setting, const QString& title, QLayout* choices,
                     const std::function<void()>& accepted) {
    auto* dialog = new QDialog(settingsDialog);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QString::fromUtf8(setting));
    auto* group = new QGroupBox(title);
    group->setLayout(choices);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Ok);
    auto* layout = new QVBoxLayout(dialog);
    layout->addWidget(group);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [=] {
        accepted();
        dialog->accept();
    });
    dialog->open();
}

constexpr int MostBoxesInAColumn = 17;

// A list in a dialog: a box for each entry of a row of one choice, and for a row of several choices, a choice among
// them that starts at the words for none. With about, each entry that has words explains itself. With allowed, the box
// of an entry it refuses is unticked and grayed.
template <typename Entry>
static void ChooseInList(QWidget* settingsDialog, std::string_view setting, const QString& title,
                         std::span<const Entry> entries, std::string_view Entry::* row, const QString& none,
                         const std::set<Entry>& chosen, const std::function<void(const std::set<Entry>&)>& done,
                         std::string_view Entry::* about = nullptr,
                         const std::function<bool(const Entry&)>& allowed = nullptr) {
    std::vector<std::pair<Entry, QCheckBox*>> boxes;
    std::vector<QComboBox*> rows;
    std::string_view rowName;
    QList<Paragraph> rowExplained;
    auto* form = new QFormLayout;
    for (const Entry& entry : entries) {
        const std::string_view words = about != nullptr ? entry.*about : std::string_view();
        if (entry.choice.empty()) {
            auto* box = new QCheckBox(QString::fromUtf8(entry.name));
            if (!words.empty()) {
                box->setToolTip(Tip({ { .text = QString::fromUtf8(entry.name) + ": " + QString::fromUtf8(words) } }));
            }
            box->setChecked(chosen.contains(entry));
            if (allowed && !allowed(entry)) {
                box->setChecked(false);
                box->setEnabled(false);
            }
            boxes.emplace_back(entry, box);
            continue;
        }
        if (entry.*row != rowName) {
            rowName = entry.*row;
            rows.push_back(new QComboBox);
            rows.back()->addItem(none);
            form->addRow(QString::fromUtf8(rowName), rows.back());
            rowExplained.clear();
        }
        rows.back()->addItem(QString::fromUtf8(entry.choice), int(&entry - entries.data()));
        if (!words.empty()) {
            rowExplained << Paragraph{ .text = QString::fromUtf8(rowName) + ", " + QString::fromUtf8(entry.choice) +
                                               ": " + QString::fromUtf8(words) };
            for (QWidget* widget : std::initializer_list<QWidget*>{ form->labelForField(rows.back()), rows.back() }) {
                widget->setToolTip(Tip(rowExplained));
            }
        }
        if (chosen.contains(entry)) {
            rows.back()->setCurrentIndex(rows.back()->count() - 1);
        }
    }
    auto* grid = new QGridLayout;
    const int count = int(boxes.size());
    const int columnCount = std::max(1, (count + MostBoxesInAColumn - 1) / MostBoxesInAColumn);
    const int height = (count + columnCount - 1) / columnCount;
    for (int index = 0; index < count; ++index) {
        grid->addWidget(boxes[index].second, index % height, index / height);
    }
    grid->setRowStretch(height, 1);
    auto* columns = new QHBoxLayout;
    columns->addLayout(grid);
    columns->addLayout(form);
    OpenList(settingsDialog, setting, title, columns, [=] {
        std::set<Entry> picked;
        for (const auto& [entry, box] : boxes) {
            if (box->isChecked()) {
                picked.insert(entry);
            }
        }
        for (const QComboBox* box : rows) {
            if (box->currentIndex() > 0) {
                picked.insert(entries[box->currentData().toInt()]);
            }
        }
        done(picked);
    });
}

void ChooseSettings(QWidget* window, const SeedSettings& settings,
                    const std::function<void(const SeedSettings&)>& chosen) {
    auto* dialog = new QDialog(window);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Seed settings");

    const QString shuffledDungeons =
        Tip({ { .text = "The dungeons whose items join the shuffle. An unticked dungeon keeps the game's items in its "
                        "chests, its Gold Skulltulas, its loose items and its boss's reward." } });
    std::vector<std::pair<Dungeon, QCheckBox*>> dungeons;
    auto* checklist = new QGridLayout;
    const int rows = static_cast<int>(std::size(Dungeons) + 1) / 2;
    for (const Dungeon& dungeon : Dungeons) {
        auto* box = new QCheckBox(QString::fromUtf8(Name(dungeon)));
        box->setToolTip(shuffledDungeons);
        const int index = static_cast<int>(dungeons.size());
        checklist->addWidget(box, index % rows, index / rows);
        dungeons.emplace_back(dungeon, box);
    }
    QComboBox* smallKeys = Choice(SmallKeysChoices);
    QComboBox* bossKeys = Choice(BossKeysChoices);
    QComboBox* ganonsBossKey = Choice(GanonsBossKeyChoices);
    QComboBox* mapsAndCompasses = Choice(MapsAndCompassesChoices);
    auto* dungeonForm = new QFormLayout;
    dungeonForm->addRow(QString::fromUtf8(ShuffledDungeonsSetting), checklist);
    dungeonForm->labelForField(checklist)->setToolTip(shuffledDungeons);
    AddRow(dungeonForm, SmallKeysSetting, smallKeys,
           Explained(SmallKeysChoices,
                     { { DungeonItems::Vanilla, "each key is where the game has it." },
                       { DungeonItems::OwnDungeon, "each key is somewhere in its own dungeon." },
                       { DungeonItems::AnyDungeon, "each is in a dungeon, not always its own." },
                       { DungeonItems::Overworld, "each is outside every dungeon." },
                       { DungeonItems::Anywhere, "each is in a dungeon or outside one." },
                       { DungeonItems::AnyKeyFitsAnyLock,
                         "the keys lie as at Anywhere, and there is one kind of small key. Any key opens a locked "
                         "door in any dungeon, or a cell in Gerudo Fortress. You start with two spare keys, and the map "
                         "of every dungeon with locked doors shows the keys you hold." },
                       { DungeonItems::GivenAtTheStart, "every small-key door starts unlocked." } })
               << Paragraph{ .text = "A small key that can be outside its dungeon is named for it, as the Forest "
                                     "Temple Small Key, unless any key fits any lock." }
               << Paragraph{ .text = "Any key fits any lock is at your own risk. The seed promises keys enough for the "
                                     "doors it needs, not for every door you open, and a key spent is gone for good. "
                                     "In about one seed in six, opening doors you do not need yet can leave you, late "
                                     "in the seed, at a door you need with no key left, most often one key short." });
    AddRow(dungeonForm, BossKeysSetting, bossKeys,
           Explained(BossKeysChoices,
                     { { DungeonItems::Vanilla, "each boss key is where the game has it." },
                       { DungeonItems::OwnDungeon, "each boss key is somewhere in its own dungeon." },
                       { DungeonItems::AnyDungeon, "each is in a dungeon, not always its own." },
                       { DungeonItems::Overworld, "each is outside every dungeon." },
                       { DungeonItems::Anywhere, "each is in a dungeon or outside one." },
                       { DungeonItems::GivenAtTheStart, "you start with every boss key but Ganon's in hand." } })
               << Paragraph{ .text = "A boss key that can be outside its dungeon is named for it, as the Forest Temple "
                                     "Boss Key. Ganon's boss key has a row of its own." });
    AddRow(dungeonForm, GanonsBossKeySetting, ganonsBossKey,
           Explained(GanonsBossKeyChoices,
                     { { DungeonItems::Vanilla, "the key is where the game has it." },
                       { DungeonItems::OwnDungeon, "the key is somewhere in Ganondorf's Castle." },
                       { DungeonItems::AnyDungeon, "the key is in a dungeon, not always the castle." },
                       { DungeonItems::Overworld, "the key is outside every dungeon." },
                       { DungeonItems::Anywhere, "the key is in a dungeon or outside one." },
                       { DungeonItems::GivenAtTheStart, "you start with the key in hand." } })
               << Paragraph{ .text = "A key that can be outside the castle is named for it, as Ganondorf's Castle Boss "
                                     "Key." });
    AddRow(dungeonForm, MapsAndCompassesSetting, mapsAndCompasses,
           Explained(MapsAndCompassesChoices,
                     { { DungeonItems::Vanilla, "each is in the chest the game keeps it in." },
                       { DungeonItems::OwnDungeon, "each map and compass is somewhere in its own dungeon." },
                       { DungeonItems::AnyDungeon, "each is in a dungeon, not always its own." },
                       { DungeonItems::Overworld, "each is outside every dungeon." },
                       { DungeonItems::Anywhere, "each is in a dungeon or outside one." },
                       { DungeonItems::GivenAtTheStart, "you start with every map and compass." } })
               << Paragraph{ .text = "A map or compass that can be outside its dungeon is named for it, as the Forest "
                                     "Temple Map." });
    auto* dungeonGroup = new QGroupBox("Dungeons");
    dungeonGroup->setLayout(dungeonForm);

    QComboBox* shops = Choice(ShopCountChoices);
    shops->insertItem(0, QString::fromUtf8(VanillaShops));
    auto* shopPrices = new QComboBox;
    for (const std::string_view words : std::views::values(ShopPricesChoices)) {
        shopPrices->addItem(QString::fromUtf8(words));
    }
    QSpinBox* shopPrice = PriceBox("Shop price");
    QSpinBox* lowestShopPrice = PriceBox("Lowest shop price");
    QSpinBox* highestShopPrice = PriceBox("Highest shop price");
    auto* priceTo = new QLabel("to");
    auto* shopPricesRow = new QHBoxLayout;
    // The choice takes the width the numbers leave, so the row ends where every other row does.
    shopPricesRow->addWidget(shopPrices, 1);
    shopPricesRow->addWidget(shopPrice);
    shopPricesRow->addWidget(lowestShopPrice);
    shopPricesRow->addWidget(priceTo);
    shopPricesRow->addWidget(highestShopPrice);
    auto* shopPricesLabel = new QLabel(QString::fromUtf8(ShopPricesSetting));
    shopPricesLabel->setBuddy(shopPrices);
    QComboBox* skulltulas = Choice(SkulltulasChoices);
    auto gifts = std::make_shared<std::set<GiftGroup>>();
    auto* giftGroups = new QPushButton;
    const auto showGifts = [=](const std::set<GiftGroup>& shown) {
        *gifts = shown;
        giftGroups->setText(CountedGroups(shown.size()));
    };
    QComboBox* songs = Choice(SongsChoices);
    QComboBox* looseItems = Choice(LooseItemsChoices);
    QComboBox* kokiriSword = Choice(KokiriSwordChoices);
    QComboBox* rewards = Choice(RewardsChoices);
    auto* shuffleForm = new QFormLayout;
    AddRow(
        shuffleForm, ShopsSetting, shops,
        QList<Paragraph>{ { QString::fromUtf8(VanillaShops), "shops sell what they always sold." } } +
            Explained(
                ShopCountChoices,
                { { ShopCount::AmongTheShops, "the shops' goods move between shops. No shelf sells a shuffled item." },
                  { ShopCount::OnePerShop, "one shelf in each shop sells shuffled items, such as the Longshot." },
                  { ShopCount::TwoPerShop, "two shelves in each shop sell shuffled items, such as the Longshot." },
                  { ShopCount::ThreePerShop, "three shelves in each shop sell shuffled items, such as the Longshot." },
                  { ShopCount::FourPerShop, "four shelves in each shop sell shuffled items, such as the Longshot." },
                  { ShopCount::FivePerShop, "five shelves in each shop sell shuffled items, such as the Longshot." },
                  { ShopCount::SixPerShop, "six shelves in each shop sell shuffled items, such as the Longshot." },
                  { ShopCount::SevenPerShop, "seven shelves in each shop sell shuffled items, such as the Longshot." },
                  { ShopCount::RandomPerShop, "each shop gets one to seven shuffled shelves." } }));
    shuffleForm->addRow(shopPricesLabel, shopPricesRow);
    const QString prices =
        Tip(Explained(ShopPricesChoices,
                      { { VanillaPrices{}, "each shuffled shelf keeps its own price." },
                        { CheapPrices{}, "each shuffled shelf costs up to 95 rupees." },
                        { BalancedPrices{}, "each shuffled shelf costs up to 295 rupees." },
                        { OnePrice{}, "every shuffled shelf costs the price you type." },
                        { PricesBetween{}, "each shuffled shelf costs something between the two prices you type." } })
            << Paragraph{ .text = "A seed never asks for more than your wallet holds when you get there." });
    for (QWidget* widget :
         std::initializer_list<QWidget*>{ shopPricesLabel, shopPrices, shopPrice, lowestShopPrice, highestShopPrice }) {
        widget->setToolTip(prices);
    }
    AddRow(shuffleForm, SkulltulasSetting, skulltulas,
           Explained(
               SkulltulasChoices,
               { { Skulltulas::Vanilla, "every Gold Skulltula gives its token." },
                 { Skulltulas::InDungeons,
                   "the Gold Skulltulas in dungeons give shuffled items, and their tokens join the shuffle." },
                 { Skulltulas::InTheOverworld, "the Gold Skulltulas outside dungeons give shuffled items, and "
                                               "their tokens join the shuffle." },
                 { Skulltulas::All, "every Gold Skulltula gives a shuffled item, and the tokens join the shuffle." } })
               << Paragraph{ .text = "A shuffled Gold Skulltula still drops a gold token. Its window names what "
                                     "you got." }
               << Paragraph{ .text = "Moving from Vanilla to a shuffled choice also ticks the Echo Gem under Items, "
                                     "so a new game starts with it. You can untick it there." });
    AddRow(shuffleForm, GiftsSetting, giftGroups,
           { { .text = "What characters and minigames hand you. A ticked group joins the shuffle. An unticked group "
                       "gives what "
                       "the game gives." } });
    AddRow(shuffleForm, SongsSetting, songs,
           Explained(SongsChoices, { { Songs::Vanilla, "every song is where the game has it." },
                                     { Songs::ShuffledAmongThemselves,
                                       "the twelve songs swap places among the places that teach one. For each song "
                                       "you start with, one place skips its lesson and hands you an item." },
                                     { Songs::DungeonRewards,
                                       "the twelve songs are found where dungeons end, where the eight bosses leave "
                                       "their Heart Containers, in the Lens of Truth's chest at the bottom of the "
                                       "well, in the last chest of the Gerudo Proving Grounds' maze, from Sheik in "
                                       "the Ice Cavern and from Impa. No lesson plays. A song is handed over like any "
                                       "item, and the other places that teach a song hand you an item." },
                                     { Songs::Anywhere,
                                       "the twelve songs are shuffled with the other items, wherever a seed puts "
                                       "one. No lesson plays. A song is handed over like any item, and a place that "
                                       "teaches a song hands you whatever the seed put there." } }));
    AddRow(shuffleForm, LooseItemsSetting, looseItems,
           Explained(LooseItemsChoices,
                     { { LooseItems::Vanilla, "everything that lies in the open is as the game has it." },
                       { LooseItems::Shuffled,
                         "what lies in the open joins the shuffle: Pieces of Heart, the bosses' Heart Containers, the "
                         "Fire Arrow, the bottle in Lake Hylia, and two loose small keys. It keeps its look. Its "
                         "window names what you got." } }));
    AddRow(shuffleForm, RewardsSetting, rewards,
           Explained(RewardsChoices,
                     { { Rewards::Vanilla, "each boss gives its own stone or medallion." },
                       { Rewards::ShuffledAmongThemselves,
                         "the eight bosses and Rauru give the nine stones and medallions in a new order." },
                       { Rewards::Shuffled, "the nine join the shuffle with everything else. A boss can give the "
                                            "Hookshot, and a medallion can be in a chest." } })
               << Paragraph{ .text = "Stones and medallions open nothing unless the Door of Time or the Rainbow Bridge "
                                     "asks for them. Other doors and scenes wait for the bosses." });
    AddRow(shuffleForm, KokiriSwordSetting, kokiriSword,
           Explained(KokiriSwordChoices,
                     { { KokiriSword::Vanilla,
                         "the Kokiri Sword is where the game has it, in its chest in Kokiri Forest." },
                       { KokiriSword::Shuffled,
                         "the Kokiri Sword joins the shuffle, and its chest holds one of the seed's items." } }));
    auto* shuffleGroup = new QGroupBox("Shuffle");
    shuffleGroup->setLayout(shuffleForm);

    QComboBox* forest = Choice(ForestChoices);
    QComboBox* doorOfTime = Choice(DoorOfTimeChoices);
    QComboBox* gerudoFortress = Choice(GerudoFortressChoices);
    QComboBox* bridge = Choice(BridgeChoices);
    QComboBox* trials = Choice(TrialsChoices);
    auto* worldForm = new QFormLayout;
    AddRow(worldForm, ForestSetting, forest,
           Explained(ForestChoices,
                     { { Forest::Closed, "as in the game. Mido wants a sword and a shield before you reach the Great "
                                         "Deku Tree, and the way out of the forest opens after the Great Deku Tree." },
                       { Forest::ClosedDeku, "the way out of the forest is open from the start. Mido still wants a "
                                             "sword and a shield before you reach the Great Deku Tree." },
                       { Forest::Open, "both are open from the start." } }));
    AddRow(worldForm, DoorOfTimeSetting, doorOfTime,
           Explained(DoorOfTimeChoices,
                     { { DoorOfTime::Vanilla, "the door opens when you play the Song of Time at the altar, once "
                                              "Zelda has met you at the castle's moat. She comes after you beat King "
                                              "Dodongo and Barinade. The stones do not count." },
                       { DoorOfTime::Stones, "the door opens when you play the Song of Time at the altar, once Zelda "
                                             "has met you at the castle's moat, which she does when you hold all "
                                             "three Spiritual Stones." },
                       { DoorOfTime::SongOnly, "the door opens when you play the Song of Time at the altar, and "
                                               "asks for nothing else." },
                       { DoorOfTime::Open, "the door stands open from the start, so you can draw the Master Sword and "
                                           "grow up at any time." } }));
    AddRow(worldForm, GerudoFortressSetting, gerudoFortress,
           Explained(GerudoFortressChoices,
                     { { GerudoFortress::Vanilla, "as in the game. The Gerudo hold four carpenters and catch you "
                                                  "until you hold the Gerudo Pass. Freeing all four hands you the "
                                                  "pass, unless Gerudo Pass is among the Gifts." },
                       { GerudoFortress::Fast, "three carpenters are free from the start. You free the last one." },
                       { GerudoFortress::Free, "all four are free from the start, and the bridge in Gerudo Valley is "
                                               "mended. You start with the Gerudo Pass, so the Gerudo let you pass. "
                                               "If Gerudo Pass is among the Gifts, the pass is shuffled and they "
                                               "catch you until you hold it." } }));
    AddRow(worldForm, BridgeSetting, bridge,
           Explained(BridgeChoices,
                     { { Bridge::Vanilla, "the bridge appears once Zelda has met you in the Temple of Time as an "
                                          "adult. She comes after you beat Bongo Bongo and Twinrova. The medallions "
                                          "and the Light Arrows do not count." },
                       { Bridge::AllDungeons, "the bridge appears once Zelda has met you in the Temple of Time as an "
                                              "adult, which she does only after you have beaten all eight dungeon "
                                              "bosses." },
                       { Bridge::Medallions, "the bridge appears once Zelda has met you in the Temple of Time as an "
                                             "adult, which she does only when you hold all six medallions. Sheik's "
                                             "lessons at the Temple of Time and in Kakariko wait for their "
                                             "medallions too." },
                       { Bridge::StonesAndMedallions,
                         "the bridge appears once Zelda has met you in the Temple of Time as an adult, which she does "
                         "only when you hold all three Spiritual Stones and all six medallions. Sheik's lessons at the "
                         "Temple of Time and in Kakariko wait for their medallions too." },
                       { Bridge::AlwaysOpen, "the bridge stands from the start." } }));
    AddRow(worldForm, TrialsSetting, trials,
           Explained(TrialsChoices, { { Trials::AllSix,
                                        "you clear the six trials to take down the barrier around Ganondorf's tower." },
                                      { Trials::None, "there is no barrier." } }));
    auto* worldGroup = new QGroupBox("World");
    worldGroup->setLayout(worldForm);

    // What the buttons count and the lists open with. Each list picks its own steps and keeps the other's.
    auto startWith = std::make_shared<std::set<StartStep>>();
    auto* items = new QPushButton;
    auto* startSongs = new QPushButton;
    const auto showStartWith = [=](const std::set<StartStep>& shown) {
        *startWith = shown;
        items->setText(Counted(StartedIn(StartItems, shown), "item"));
        startSongs->setText(Counted(StartedIn(StartSongs, shown), "song"));
    };
    const auto chooseIn = [=](std::span<const StartStep> list, const QString& title) {
        ChooseInList<StartStep>(
            dialog, StartWithSetting, title, list, &StartStep::item, "None", *startWith,
            [=](const std::set<StartStep>& picked) {
                std::set<StartStep> shown = picked;
                std::ranges::copy_if(*startWith, std::inserter(shown, shown.end()), [&](const StartStep& step) {
                    return std::ranges::find(list, step) == list.end();
                });
                showStartWith(shown);
            },
            &StartStep::about,
            [=](const StartStep& step) {
                SeedSettings shown;
                shown.forest = Selected<Forest>(forest);
                shown.gifts = *gifts;
                return CanStartWith(shown, step);
            });
    };
    QObject::connect(items, &QPushButton::clicked, dialog, [=] { chooseIn(StartItems, "Items"); });
    QObject::connect(startSongs, &QPushButton::clicked, dialog, [=] { chooseIn(StartSongs, "Songs"); });
    QComboBox* age = Choice(AgeChoices);
    const QList<Paragraph> skipped = Explained(
        SkipChoices,
        { { Skip::OpeningMovie, "the narrated movie and Navi waking Link. A new game starts in Link's house. An adult "
                                "start has no opening, so this box stays checked for one." },
          { Skip::SkippableScenes, "every scene the game lets you skip ends the moment it starts." },
          { Skip::TutorialMessages,
            "the lessons the game stops you for, such as targeting and the shield at the Kokiri Shop." },
          { Skip::SariasGreeting, "Saria's welcome outside Link's house. An adult start has no greeting from Saria, so "
                                  "this box stays checked for one." } });
    std::vector<std::pair<Skip, QCheckBox*>> skips;
    auto* skipList = new QVBoxLayout;
    for (const Skip skip : std::views::keys(SkipChoices)) {
        skips.emplace_back(skip, new QCheckBox(SkipBox(skip)));
        const Paragraph& explained = skipped[std::ssize(skips) - 1];
        skips.back().second->setToolTip(Tip({ { .text = explained.choice + ": " + explained.text } }));
        skipList->addWidget(skips.back().second);
    }
    QCheckBox* openingMovie = skips.front().second;
    QCheckBox* sariasGreeting = skips.back().second;
    auto* startForm = new QFormLayout;
    AddRow(startForm, AgeSetting, age,
           Explained(AgeChoices,
                     { { Age::Child, "a new game starts in Link's house, as in the game." },
                       { Age::Adult, "a new game starts at the Master Sword's pedestal in the Temple of Time, with the "
                                     "Master Sword and what the Sage of Light gives. Put the sword back to become a "
                                     "child." },
                       { Age::Random, "the seed picks a child or an adult, and the spoiler log says which." } })
               << Paragraph{ .text = "An adult start needs the Door of Time open and Kokiri Forest not Closed." });
    startForm->addRow(QString::fromUtf8(SkipSetting), skipList);
    startForm->labelForField(skipList)->setToolTip(
        Tip({ { .text = "Parts of the game a seed leaves out. Uncheck a box to keep that part." } }));
    AddRow(
        startForm, "Items", items,
        { { .text =
                "Items every new game of this seed starts with. Each leaves the shuffle, and a small prize takes its "
                "place." } });
    AddRow(startForm, "Songs", startSongs,
           { { .text = "Songs every new game of this seed starts knowing. You still need an ocarina to play them. With "
                       "the songs shuffled, for each song you start with, one place that would hold a song hands you "
                       "one of the seed's items instead." } });
    QSpinBox* hearts = NumberBox(HeartsSetting, StartHearts);
    AddRow(
        startForm, HeartsSetting, hearts,
        { { .text = "The hearts every new game of this seed starts with. The game starts with three. Heart Containers "
                    "and Pieces of Heart add to them as usual. With more than three, the seed hides that many fewer "
                    "hearts, so it still holds 20 in all." } });
    QSpinBox* tokens = NumberBox(TokensSetting, StartTokens);
    AddRow(startForm, TokensSetting, tokens,
           { { .text = "The Gold Skulltula tokens every new game of this seed starts with. They count at the House of "
                       "Skulltula as the tokens you collect do. With Gold Skulltulas shuffled, the seed hides one "
                       "fewer token for each one you start with." } });
    auto* startGroup = new QGroupBox("Start");
    startGroup->setLayout(startForm);

    QComboBox* lens = Choice(LensChoices);
    auto* logicForm = new QFormLayout;
    AddRow(logicForm, LensSetting, lens,
           Explained(LensChoices,
                     { { Lens::Needed, "a seed may ask you to find the Lens before you cross what you cannot see." },
                       { Lens::NeverNeeded,
                         "no seed waits for the Lens. You may have to cross hidden paths without it." } }));
    QComboBox* allChecksReachable = Choice(AllChecksReachableChoices);
    AddRow(logicForm, AllChecksReachableSetting, allChecksReachable,
           Explained(AllChecksReachableChoices,
                     { { AllChecksReachable::Off, "a seed promises only that it can be finished. An item you do not "
                                                  "need may lie where you cannot get it." },
                       { AllChecksReachable::On, "every item of the seed can be had." } }));
    auto* logicGroup = new QGroupBox("Logic");
    logicGroup->setLayout(logicForm);

    QComboBox* gossipStones = Choice(GossipStonesChoices);
    QComboBox* hintsFromCharacters = Choice(HintsFromCharactersChoices);
    auto* hintsForm = new QFormLayout;
    AddRow(hintsForm, GossipStonesSetting, gossipStones,
           Explained(GossipStonesChoices,
                     { { GossipStones::GiveHints,
                         "stones speak without the Mask of Truth and tell you true things about your seed." },
                       { GossipStones::Vanilla, "stones say the game's rumors and ask for the mask." } }));
    AddRow(hintsForm, HintsFromCharactersSetting, hintsFromCharacters,
           Explained(HintsFromCharactersChoices,
                     { { HintsFromCharacters::GiveHints, "Mido tells you where he hid the Kokiri Sword and where to "
                                                         "buy a Deku Shield whenever you talk to him, and others tell "
                                                         "you what their own prizes are." },
                       { HintsFromCharacters::Vanilla, "no character gives a hint." } }));
    auto* hintsGroup = new QGroupBox("Hints");
    hintsGroup->setLayout(hintsForm);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Cancel |
                                         QDialogButtonBox::Ok);
    QPushButton* defaults = buttons->button(QDialogButtonBox::RestoreDefaults);
    defaults->setText("Defaults");

    // Prices wait for shop slots to be shuffled, and a number shows only while its choice is picked.
    const auto showPrices = [=] {
        const bool shuffled = shops->currentIndex() != 0 && Selected<ShopCount>(shops) != ShopCount::AmongTheShops;
        const ShopPrices& prices = ShopPricesChoices[shopPrices->currentIndex()].first;
        shopPrices->setEnabled(shuffled);
        shopPrice->setVisible(shuffled && std::holds_alternative<OnePrice>(prices));
        for (QWidget* range : std::initializer_list<QWidget*>{ lowestShopPrice, priceTo, highestShopPrice }) {
            range->setVisible(shuffled && std::holds_alternative<PricesBetween>(prices));
        }
    };
    QObject::connect(shops, &QComboBox::currentIndexChanged, dialog, showPrices);
    QObject::connect(shopPrices, &QComboBox::currentIndexChanged, dialog, showPrices);

    // A child starts unless the door and the forest let an adult start, and an adult start has no opening and no
    // greeting from Saria. A grayed choice shows what the seed takes, and its tooltip says why. A "Closed" forest
    // starts no warp song that lands outside it, so closing the forest drops one.
    const auto showStart = [=] {
        SeedSettings shown;
        shown.doorOfTime = Selected<DoorOfTime>(doorOfTime);
        shown.forest = Selected<Forest>(forest);
        shown.gifts = *gifts;
        const bool child = !AnAdultCanStart(shown);
        if (child) {
            Select(age, Age::Child);
        }
        age->setEnabled(!child);
        const bool adult = Selected<Age>(age) == Age::Adult;
        for (QCheckBox* box : { openingMovie, sariasGreeting }) {
            if (adult) {
                box->setChecked(true);
            }
            box->setEnabled(!adult);
        }
        std::set<StartStep> kept;
        std::ranges::copy_if(*startWith, std::inserter(kept, kept.end()),
                             [&](const StartStep& step) { return CanStartWith(shown, step); });
        if (kept != *startWith) {
            showStartWith(kept);
        }
    };
    for (QComboBox* box : { doorOfTime, forest, age }) {
        QObject::connect(box, &QComboBox::currentIndexChanged, dialog, showStart);
    }

    // Shuffled Gold Skulltulas start with the Echo Gem unless the player unticks it. Only a move between "Vanilla" and
    // a shuffled choice changes the tick, and the move back unticks only a gem the move there ticked.
    auto skulltulasShuffled = std::make_shared<bool>();
    auto echoGemTicked = std::make_shared<bool>();
    QObject::connect(skulltulas, &QComboBox::currentIndexChanged, dialog, [=] {
        const bool shuffled = Selected<Skulltulas>(skulltulas) != Skulltulas::Vanilla;
        if (shuffled == *skulltulasShuffled) {
            return;
        }
        *skulltulasShuffled = shuffled;
        const StartStep& echoGem = *std::ranges::find(StartItems, "Echo Gem", &StartStep::item);
        std::set<StartStep> shown = *startWith;
        if (shuffled) {
            *echoGemTicked = shown.insert(echoGem).second;
        } else if (std::exchange(*echoGemTicked, false)) {
            shown.erase(echoGem);
        }
        showStartWith(shown);
    });

    const auto ticked = [=] {
        std::set<Dungeon> shuffled;
        for (const auto& [dungeon, box] : dungeons) {
            if (box->isChecked()) {
                shuffled.insert(dungeon);
            }
        }
        return shuffled;
    };
    // A grayed choice of "Songs" says why in its tooltip, and taking away what a choice needs moves "Songs" back to its
    // default.
    const auto showSongs = [=] {
        SeedSettings shown;
        shown.forest = Selected<Forest>(forest);
        shown.looseItems = Selected<LooseItems>(looseItems);
        shown.shuffledDungeons = ticked();
        for (const Songs songsChoice : std::views::keys(SongsChoices)) {
            shown.songs = songsChoice;
            const std::optional<std::string> refusal = SongsRefusal(shown);
            QStandardItem* choice = qobject_cast<QStandardItemModel*>(songs->model())
                                        ->item(songs->findData(static_cast<int>(songsChoice)));
            choice->setEnabled(!refusal);
            if (!refusal) {
                choice->setToolTip({});
                continue;
            }
            choice->setToolTip(Tip({ { .text = QString::fromStdString(*refusal) + "." } }));
            if (Selected<Songs>(songs) == songsChoice) {
                Select(songs, SeedSettings{}.songs);
            }
        }
    };
    for (QComboBox* box : { forest, looseItems }) {
        QObject::connect(box, &QComboBox::currentIndexChanged, dialog, showSongs);
    }
    for (QCheckBox* box : std::views::values(dungeons)) {
        QObject::connect(box, &QCheckBox::toggled, dialog, showSongs);
    }
    QObject::connect(giftGroups, &QPushButton::clicked, dialog, [=] {
        ChooseInList<GiftGroup>(
            dialog, GiftsSetting, "Gifts", GiftGroups, &GiftGroup::row, "Vanilla", *gifts,
            [=](const std::set<GiftGroup>& picked) {
                showGifts(picked);
                showStart();
            },
            &GiftGroup::about);
    });

    const auto show = [=](const SeedSettings& shown) {
        for (const auto& [dungeon, box] : dungeons) {
            box->setChecked(shown.shuffledDungeons.contains(dungeon));
        }
        Select(smallKeys, shown.smallKeys);
        Select(bossKeys, shown.bossKeys);
        Select(ganonsBossKey, shown.ganonsBossKey);
        Select(mapsAndCompasses, shown.mapsAndCompasses);
        Select(forest, shown.forest);
        Select(doorOfTime, shown.doorOfTime);
        Select(gerudoFortress, shown.gerudoFortress);
        Select(bridge, shown.bridge);
        Select(trials, shown.trials);
        Select(age, shown.age);
        for (const auto& [skip, box] : skips) {
            box->setChecked(shown.skips.contains(skip));
        }
        showStartWith(shown.startWith);
        hearts->setValue(shown.hearts);
        tokens->setValue(shown.tokens);
        shops->setCurrentIndex(shown.shops ? shops->findData(static_cast<int>(shown.shops->count)) : 0);
        const ShopPrices prices = shown.shops ? shown.shops->prices : DefaultShopPrices;
        shopPrices->setCurrentIndex(static_cast<int>(&ShopPricesChoice(prices) - std::begin(ShopPricesChoices)));
        const auto* one = std::get_if<OnePrice>(&prices);
        shopPrice->setValue(one ? one->price : OnePrice{}.price);
        const auto* between = std::get_if<PricesBetween>(&prices);
        const PricesBetween range = between ? *between : PricesBetween{};
        lowestShopPrice->setValue(range.lowest);
        highestShopPrice->setValue(range.highest);
        showPrices();
        // Settings shown as they were keep their items to start with.
        *skulltulasShuffled = shown.skulltulas != Skulltulas::Vanilla;
        *echoGemTicked = false;
        Select(skulltulas, shown.skulltulas);
        showGifts(shown.gifts);
        Select(songs, shown.songs);
        Select(looseItems, shown.looseItems);
        Select(kokiriSword, shown.kokiriSword);
        Select(rewards, shown.rewards);
        Select(lens, shown.lens);
        Select(allChecksReachable, shown.allChecksReachable);
        Select(gossipStones, shown.gossipStones);
        Select(hintsFromCharacters, shown.hintsFromCharacters);
        showStart();
        showSongs();
    };
    show(settings);

    QObject::connect(defaults, &QPushButton::clicked, dialog, [show] { show(SeedSettings{}); });
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [=] {
        SeedSettings shown;
        shown.shuffledDungeons = ticked();
        shown.smallKeys = Selected<DungeonItems>(smallKeys);
        shown.bossKeys = Selected<DungeonItems>(bossKeys);
        shown.ganonsBossKey = Selected<DungeonItems>(ganonsBossKey);
        shown.mapsAndCompasses = Selected<DungeonItems>(mapsAndCompasses);
        shown.forest = Selected<Forest>(forest);
        shown.doorOfTime = Selected<DoorOfTime>(doorOfTime);
        shown.gerudoFortress = Selected<GerudoFortress>(gerudoFortress);
        shown.bridge = Selected<Bridge>(bridge);
        shown.trials = Selected<Trials>(trials);
        shown.age = Selected<Age>(age);
        shown.skips.clear();
        for (const auto& [skip, box] : skips) {
            if (box->isChecked()) {
                shown.skips.insert(skip);
            }
        }
        shown.startWith = *startWith;
        shown.hearts = hearts->value();
        shown.tokens = tokens->value();
        if (shops->currentIndex() != 0) {
            shown.shops = ShuffledShops{ Selected<ShopCount>(shops) };
        }
        if (ShopPricesApply(shown.shops)) {
            ShopPrices& prices = shown.shops->prices;
            prices = ShopPricesChoices[shopPrices->currentIndex()].first;
            if (auto* one = std::get_if<OnePrice>(&prices)) {
                one->price = RoundedPrice(shopPrice->value());
            }
            if (auto* between = std::get_if<PricesBetween>(&prices)) {
                // Two prices are a range in either order.
                const auto [lowest, highest] =
                    std::minmax({ RoundedPrice(lowestShopPrice->value()), RoundedPrice(highestShopPrice->value()) });
                *between = { lowest, highest };
            }
        }
        shown.skulltulas = Selected<Skulltulas>(skulltulas);
        shown.gifts = *gifts;
        shown.songs = Selected<Songs>(songs);
        shown.looseItems = Selected<LooseItems>(looseItems);
        shown.kokiriSword = Selected<KokiriSword>(kokiriSword);
        shown.rewards = Selected<Rewards>(rewards);
        shown.lens = Selected<Lens>(lens);
        shown.allChecksReachable = Selected<AllChecksReachable>(allChecksReachable);
        shown.gossipStones = Selected<GossipStones>(gossipStones);
        shown.hintsFromCharacters = Selected<HintsFromCharacters>(hintsFromCharacters);
        chosen(shown);
        dialog->accept();
    });

    // Qt keeps a row's cached size hint when a price box in it hides before the window first shows, so the groups go
    // into the scroll area only after show(settings).
    auto* left = new QVBoxLayout;
    left->addWidget(dungeonGroup);
    left->addWidget(shuffleGroup);
    left->addStretch();
    AlignLabels({ dungeonForm, shuffleForm });
    auto* right = new QVBoxLayout;
    right->addWidget(worldGroup);
    right->addWidget(startGroup);
    right->addWidget(logicGroup);
    right->addWidget(hintsGroup);
    right->addStretch();
    AlignLabels({ worldForm, startForm, logicForm, hintsForm });
    auto* groups = new QWidget;
    auto* columns = new QHBoxLayout(groups);
    columns->setContentsMargins({});
    columns->addLayout(left);
    columns->addLayout(right);
    auto* scroll = new WholeScrollArea(groups);

    auto* layout = new QVBoxLayout(dialog);
    layout->addWidget(scroll);
    layout->addWidget(buttons);

    dialog->ensurePolished();
    const QSize room = window->screen()->availableSize() - (window->frameGeometry().size() - window->size());
    QSize size = dialog->sizeHint();
    if (size.height() > room.height()) {
        size.rwidth() += scroll->verticalScrollBar()->sizeHint().width();
    }
    dialog->resize(size.boundedTo(room));
    dialog->open();
}
