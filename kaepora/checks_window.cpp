#include "checks_window.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <vector>

constexpr char Waiting[] = "Waiting for a game to start.";
constexpr char NotThisSeed[] = "The game that is running was not started with this seed. Start it with Play.";

constexpr char HideTakenKey[] = "checks/hideTaken";
constexpr char FollowLinkKey[] = "checks/followLink";
constexpr char PlaceKey[] = "checks/place";

static std::vector<int> CurrentOf(const std::vector<AreaView>& areas) {
    std::vector<int> current;
    for (size_t at = 0; at < areas.size(); ++at) {
        if (areas[at].current) {
            current.push_back(int(at));
        }
    }
    return current;
}

static void Dim(QTreeWidgetItem* row, bool dimmed) {
    const QBrush brush = dimmed ? row->treeWidget()->palette().brush(QPalette::Disabled, QPalette::Text) : QBrush();
    row->setForeground(0, brush);
    row->setForeground(1, brush);
}

ChecksWindow::ChecksWindow(const GameChannel& channel, const QString& program, Checks checks)
    : checks(std::move(checks)), areas(this->checks.areas()), status(new QLabel(Waiting)), search(new QLineEdit),
      hideTaken(new QCheckBox("Hide taken")), followLinkBox(new QCheckBox("Follow Link")), tree(new QTreeWidget),
      watch(channel, program, this->checks.values()) {
    setWindowTitle("Kaepora Checks");
    const QSettings settings;
    search->setPlaceholderText("Search places and items");
    search->setClearButtonEnabled(true);
    hideTaken->setChecked(settings.value(HideTakenKey).toBool());
    followLinkBox->setChecked(settings.value(FollowLinkKey, true).toBool());
    status->setWordWrap(true);
    tree->setColumnCount(2);
    tree->setHeaderHidden(true);
    tree->setUniformRowHeights(true);
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    auto* choices = new QHBoxLayout;
    choices->addWidget(search, 1);
    choices->addWidget(hideTaken);
    choices->addWidget(followLinkBox);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(choices);
    layout->addWidget(status);
    layout->addWidget(tree);
    if (!restoreGeometry(settings.value(PlaceKey).toByteArray())) {
        resize(fontMetrics().averageCharWidth() * 80, fontMetrics().height() * 40);
    }

    connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        display(areas);
        if (text.isEmpty() && followLinkBox->isChecked()) {
            followLink();
        }
    });
    connect(hideTaken, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(HideTakenKey, on);
        display(areas);
    });
    connect(followLinkBox, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(FollowLinkKey, on);
        if (on && search->text().isEmpty()) {
            followLink();
        }
    });

    // A row for each area and each of its places, which keep their places in the list from then on.
    for (const AreaView& area : areas) {
        auto* row = new QTreeWidgetItem(tree, { QString::fromStdString(area.name) });
        for (const PlaceView& place : area.places) {
            new QTreeWidgetItem(row, { QString::fromStdString(place.name) });
        }
    }
    display(areas);
    connect(&watch, &GameWatch::changed, this, &ChecksWindow::take);
    connect(&watch, &GameWatch::unreadable, status, &QLabel::setText);
    connect(&watch, &GameWatch::lacking, status, [this] { status->setText(NotThisSeed); });
    watch.start();
}

void ChecksWindow::closeEvent(QCloseEvent* event) {
    QSettings().setValue(PlaceKey, saveGeometry());
    QWidget::closeEvent(event);
}

// With Follow Link on, the title closes every area, and Link's entering another area opens his.
void ChecksWindow::take(const std::vector<quint32>& read) {
    const bool wasInPlay = checks.inPlay();
    const std::vector<int> was = CurrentOf(areas);
    if (checks.take(read)) {
        display(checks.areas());
    }
    if (followLinkBox->isChecked() && search->text().isEmpty() && wasInPlay && !checks.inPlay()) {
        tree->collapseAll();
    } else if (followLinkBox->isChecked() && CurrentOf(areas) != was) {
        followLink();
    }
    int taken = 0;
    size_t places = 0;
    for (const AreaView& area : areas) {
        taken += area.taken;
        places += area.places.size();
    }
    status->setText(checks.inPlay() ? QString("%1 of %2 checks taken").arg(taken).arg(places) : Waiting);
}

// Shows each place, what it held once taken and each area's count. While the search holds text, only the places it
// matches show, every place of an area whose name it matches, and every area with a match is open.
void ChecksWindow::display(const std::vector<AreaView>& shown) {
    areas = shown;
    const QString text = search->text();
    const auto matches = [&](const std::string& words) {
        return QString::fromStdString(words).contains(text, Qt::CaseInsensitive);
    };
    for (size_t at = 0; at < areas.size(); ++at) {
        const AreaView& area = areas[at];
        QTreeWidgetItem* row = tree->topLevelItem(int(at));
        row->setText(1, QString("%1 / %2").arg(area.taken).arg(area.places.size()));
        Dim(row, area.taken == int(area.places.size()));
        bool showsAPlace = false;
        for (size_t place = 0; place < area.places.size(); ++place) {
            const PlaceView& held = area.places[place];
            QTreeWidgetItem* placeRow = row->child(int(place));
            placeRow->setText(1, QString::fromStdString(held.item));
            Dim(placeRow, held.taken);
            const bool matched = text.isEmpty() || matches(area.name) || matches(held.name) || matches(held.item);
            placeRow->setHidden(!matched || (held.taken && hideTaken->isChecked()));
            showsAPlace = showsAPlace || !placeRow->isHidden();
        }
        row->setHidden(!showsAPlace);
        if (!text.isEmpty()) {
            row->setExpanded(showsAPlace);
        }
    }
}

// Opens Link's areas alone and brings the first into view.
void ChecksWindow::followLink() {
    const std::vector<int> current = CurrentOf(areas);
    if (current.empty() || !search->text().isEmpty()) {
        return;
    }
    tree->collapseAll();
    for (const int area : current) {
        tree->topLevelItem(area)->setExpanded(true);
    }
    tree->scrollToItem(tree->topLevelItem(current.front()), QAbstractItemView::PositionAtTop);
}
