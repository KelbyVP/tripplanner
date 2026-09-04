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

    /// app-spec 4.2's persistent frame. `dark` is the leave-by ground, and it
    /// is a ground rather than a skin, so the frame asks with the flag and the
    /// table answers with the pair. PersistentFrame.qml composed these itself
    /// until the review of step 3.10; a QML ternary over two raw tokens is the
    /// same split gap S6 names, and it is also where the frame acquired a
    /// status line no reader could see (penRed on navy is 1.00:1 in Plain).
    static QColor frameInk(const SkinTokens &tokens, bool dark);
    static QColor frameGround(const SkinTokens &tokens, bool dark);
    /// app-spec 5.2's strip. Its urgency is carried by the strip being there
    /// at all, so the ink is the one that reads on the ground it sits on.
    static QColor frameStatusInk(const SkinTokens &tokens, bool dark);
};
