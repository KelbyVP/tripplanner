#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

/// TDD 01 step 3.8, gap S23. The QML singleton `Destinations`, projected from
/// kit/DestinationCatalogue rather than written out in QML.
///
/// It holds no table of its own: every getter walks the catalogue, so the nav
/// bar, the shortcut set and any ViewModel that needs a destination all read
/// one list. Adding a screen is a catalogue row.
class DestinationModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Destinations)
    QML_SINGLETON

    /// The nav rows this build paints, in bar order. CONSTANT because the
    /// table is normative and never changes at runtime.
    Q_PROPERTY(QVariantList tabs READ tabs CONSTANT)
    /// The five app-spec 4.1 destinations, in Ctrl+1..Ctrl+5 order.
    Q_PROPERTY(QVariantList destinations READ destinations CONSTANT)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit DestinationModel(QObject *parent);

    static DestinationModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    QVariantList tabs() const;
    QVariantList destinations() const;

    /// The table row for a tab id. An unknown id reads as Today.
    Q_INVOKABLE QVariantMap tabOf(const QString &id) const;
    /// True when id really is a tab, so `--page leaveby` is not treated as one.
    Q_INVOKABLE bool has(const QString &id) const;
    /// The bar position of a tab id. An unknown id reads as Today.
    Q_INVOKABLE int indexOf(const QString &id) const;
    /// The tab that carries an app-spec destination, or "" when none does.
    Q_INVOKABLE QString tabForDestination(const QString &destinationId) const;
};
