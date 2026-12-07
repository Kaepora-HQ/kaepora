#pragma once

#include "checks.h"
#include "game_watch.h"

#include <QWidget>

#include <vector>

class QCheckBox;
class QLabel;
class QLineEdit;
class QTreeWidget;

// The places one seed shuffles, by area, taken or not, as the running game holds them.
class ChecksWindow : public QWidget {
    Q_OBJECT

public:
    // Follows the game the named program runs through the channel.
    ChecksWindow(const GameChannel& channel, const QString& program, Checks checks);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void take(const std::vector<quint32>& read);
    void display(const std::vector<AreaView>& shown);
    void followLink();

    Checks checks;
    std::vector<AreaView> areas;
    QLabel* status;
    QLineEdit* search;
    QCheckBox* hideTaken;
    QCheckBox* followLinkBox;
    QTreeWidget* tree;
    GameWatch watch;
};
