#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// TDD 01 6.4.4, step 3.7, gaps S20 / S21 / S31. Layout resolves from window
// width, never from the operating system. app-spec 3.1 names three classes and
// app-spec 2.4 names their margins; this file is that table and nothing else.
//
// Width decides STRUCTURE. A capability - a camera exists, a keyboard exists -
// decides FEATURES, and belongs to IPlatformServices, not here.

/// One breakpoint row. `minWidthDp` is inclusive: a width equal to it is
/// already in this class.
struct LayoutProfile {
    QString sizeClass;
    int minWidthDp{0};
    int paneCount{1};
    QString navStyle;   // "bottom" | "rail"
    QString sheetStyle; // "bottom" | "dialog"
    int screenMarginDp{16};
};

// Normative breakpoint table - app-spec 3.1, 2.4, 2.5
class LayoutCatalogue
{
public:
    /// The three rows, ascending by width. Built once and shared.
    static const QVector<LayoutProfile> &all();
    static QStringList sizeClasses();

    /// The profile a viewport of this width takes. A width of zero or less
    /// resolves to compact rather than leaving the shell with no profile: a
    /// window reports 0 before it is shown.
    static LayoutProfile forWidth(qreal widthDp);
    /// Unknown or empty reads as compact - the narrowest layout is the safe
    /// answer, because it fits inside every wider one.
    static LayoutProfile bySizeClass(const QString &sizeClass);

    /// app-spec 2.3: type scales to 200% without a clipped screen, and body
    /// text is never smaller for content. So [1.0, 2.0], and a value that is
    /// not a number reads as 1.0.
    static qreal clampTextScale(qreal scale);
};
