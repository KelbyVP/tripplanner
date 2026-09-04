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
/// One input, `setViewport(widthDp, heightDp)`. Every structural answer -
/// size class, pane count, nav style, sheet style, screen margin - falls out
/// of the kit breakpoint table, so no screen keys on the operating system and
/// no screen carries a second copy of a breakpoint (gaps S20, S21).
///
/// `dp()` and `sp()` are the two units app-spec 2.3 and 2.4 ask for and the
/// client never had (gap S31). `dp` is a device-independent unit times the
/// device density; `sp` is `dp` times the user's text scale, which the
/// catalogue clamps to the 200% ceiling app-spec 2.3 states.
///
/// Whether there is a keyboard, a camera, or a whole screen to fill is NOT
/// asked here. Those are capabilities, and they live on `Platform`.
class LayoutService : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Viewport)
    QML_SINGLETON

    Q_PROPERTY(qreal widthDp READ widthDp NOTIFY viewportChanged)
    Q_PROPERTY(qreal heightDp READ heightDp NOTIFY viewportChanged)
    Q_PROPERTY(QString sizeClass READ sizeClass NOTIFY viewportChanged)
    Q_PROPERTY(int paneCount READ paneCount NOTIFY viewportChanged)
    Q_PROPERTY(QString navStyle READ navStyle NOTIFY viewportChanged)
    Q_PROPERTY(QString sheetStyle READ sheetStyle NOTIFY viewportChanged)
    Q_PROPERTY(int screenMarginDp READ screenMarginDp NOTIFY viewportChanged)
    /// The same margin in device pixels, so QML never multiplies by hand.
    Q_PROPERTY(qreal screenMargin READ screenMargin NOTIFY metricsChanged)
    Q_PROPERTY(bool compact READ compact NOTIFY viewportChanged)
    Q_PROPERTY(bool medium READ medium NOTIFY viewportChanged)
    Q_PROPERTY(bool expanded READ expanded NOTIFY viewportChanged)
    Q_PROPERTY(qreal textScale READ textScale WRITE setTextScale NOTIFY textScaleChanged)
    Q_PROPERTY(qreal density READ density WRITE setDensity NOTIFY metricsChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit LayoutService(QObject *parent);

    static LayoutService *instance();
    static LayoutService *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    Q_INVOKABLE void setViewport(qreal widthDp, qreal heightDp);
    /// What a candidate width would resolve to, without committing to it.
    Q_INVOKABLE QString sizeClassFor(qreal widthDp) const;
    Q_INVOKABLE qreal dp(qreal units) const;
    Q_INVOKABLE qreal sp(qreal units) const;

    qreal widthDp() const { return m_widthDp; }
    qreal heightDp() const { return m_heightDp; }
    QString sizeClass() const { return m_profile.sizeClass; }
    int paneCount() const { return m_profile.paneCount; }
    QString navStyle() const { return m_profile.navStyle; }
    QString sheetStyle() const { return m_profile.sheetStyle; }
    int screenMarginDp() const { return m_profile.screenMarginDp; }
    qreal screenMargin() const { return dp(m_profile.screenMarginDp); }
    bool compact() const;
    bool medium() const;
    bool expanded() const;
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
    qreal m_widthDp{0};
    qreal m_heightDp{0};
    qreal m_textScale{1.0};
    qreal m_density{1.0};
    LayoutProfile m_profile{LayoutCatalogue::forWidth(0)};
};
