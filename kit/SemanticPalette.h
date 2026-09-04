#pragma once

#include <QColor>
#include <QString>
#include <QStringList>

#include "SkinCatalogue.h"

// TDD 01 6.4.10, step 3.11, gap S6. `SkinCatalogue` owns raw tokens; this file
// owns what a STATE means; `Theme.qml` keeps geometry and motion and resolves
// no colour at all.
//
// Before this there were five owners of that question: SkinController::tabInk,
// LeaveByViewModel's ladder, LeaveByViewModel's group dot, TodayViewModel's
// critical row, and two derived alphas in Theme.qml. A skin edit had to be
// chased through all five.
class SemanticPalette
{
public:
    /// Every state word this application paints, raw roles included.
    static QStringList states();

    /// The colour a state takes in this skin. An unnamed state resolves to
    /// `ink` - readable, so the mistake shows on screen rather than painting
    /// nothing at all.
    static QColor colorFor(const SkinTokens &tokens, const QString &state);

    /// The nav bar asks with a pair rather than a word, so this is the one
    /// place that pair becomes one of the four nav states.
    static QColor navInk(const SkinTokens &tokens, bool selected, bool dark);
};
