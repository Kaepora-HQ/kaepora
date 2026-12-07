#pragma once

#include <QProcessEnvironment>
#include <QString>

// The folder of the game whose program the player chose, when it leads to a game, else the one Triforce built last.
// Empty when that folder holds no game Kaepora can start.
QString FindTriforce(const QString& chosen);

bool TriforceLoadsInPlaceOfTheSeed(const QString& mod);

bool PlayTriforce(const QString& folder, QProcessEnvironment environment);
