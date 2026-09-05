#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>

#include "LayoutCatalogue.h"

/// TDD 01 6.4.4, step 3.7. The QML singleton `Viewport`.
///
/// The class is `LayoutService`, as the TDD names it, but the QML element is
/// `Viewport` and not `Layout`: QtQuick.Layouts already owns `Layout` as an
/// attached type, and a singleton of that name silently shadows every
/// `Layout.fillWidth` in the tree - which is exactly what it did on the first
/// build of this step.
///
/// One input, `setViewport(widthDp, heightDp)`, and one structural answer,
/// `sizeClass`, taken from the kit breakpoint table - so no screen keys on the
/// operating system and no screen carries a second copy of a breakpoint (gaps
/// S20, S21).
///
/// Defect D-9. This surface used to re-export every column of that table -
/// `widthDp`, `heightDp`, `paneCount`, `navStyle`, `sheetStyle`,
/// `screenMarginDp`, `screenMargin`, `medium`, `expanded`, `sizeClassFor`,
/// `dp`, `sp` - and the shipped shell called three of the fourteen members.
/// The columns describe the two-pane and three-pane wide layouts app-spec 3.2
/// promises; this app draws one compact surface at every window size, inside a
/// device card on a wide one, so nothing that paints could consume them. They
/// stay in `kit/LayoutCatalogue` as the machine-readable record of app-spec
/// 3.1 - `client/tools/width_class_check.ps1` reads that table as a named gate
/// step, and `kit/tests/tst_layout_catalogue.cpp` asserts every column - and
/// they leave the QML surface until a layout exists that draws them.
/// `tst_layout_service.cpp` sweeps this header and fails on the next member no
/// shipped QML calls.
///
/// `density` and `textScale` stay, because `Theme.sp()` reads both on every
/// shipped font size (app-spec 2.3, gap S31). That arithmetic is a QML
/// function rather than an `sp()` here: a Q_INVOKABLE reads its members
/// directly and QML captures nothing, so a C++ `sp()` would bind once and
/// never move again. The 200% clamp stays here, in `setTextScale`.
///
/// Whether there is a keyboard, a camera, or a whole screen to fill is NOT
/// asked here. Those are capabilities, and they live on `Platform`.
class LayoutService : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Viewport)
    QML_SINGLETON

    Q_PROPERTY(QString sizeClass READ sizeClass NOTIFY viewportChanged)
    Q_PROPERTY(bool compact READ compact NOTIFY viewportChanged)
    Q_PROPERTY(qreal textScale READ textScale WRITE setTextScale NOTIFY textScaleChanged)
    Q_PROPERTY(qreal density READ density WRITE setDensity NOTIFY metricsChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit LayoutService(QObject *parent);

    static LayoutService *instance();
    static LayoutService *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    Q_INVOKABLE void setViewport(qreal widthDp, qreal heightDp);

    QString sizeClass() const { return m_profile.sizeClass; }
    bool compact() const;
    qreal textScale() const { return m_textScale; }
    qreal density() const { return m_density; }

    void setTextScale(qreal scale);
    /// A density of zero or less would collapse every measurement on screen,
    /// so an unusable value keeps the last good one.
    void setDensity(qreal density);

signals:
    void viewportChanged();
    void textScaleChanged();
    void metricsChanged();

private:
    // The last viewport, kept so an identical call does not rebind every
    // screen. Nothing reads it back: a screen asks for the class, not the
    // width.
    qreal m_widthDp{0};
    qreal m_heightDp{0};
    qreal m_textScale{1.0};
    qreal m_density{1.0};
    LayoutProfile m_profile{LayoutCatalogue::forWidth(0)};
};
