#pragma once

#include "AboutViewModel.h"
#include "IActiveTrip.h"
#include "TripCatalogStore.h"

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <QVector>

class TripListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        NameRole,
        KindRole,
        KindLabelRole,
        DateSpanRole
    };

    explicit TripListModel(QObject *parent = nullptr);
    void setRows(const QVector<TripCatalogEntry> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<TripCatalogEntry> m_rows;
};

/// TP-13 trip gate: empty plate, last-open, select, create.
/// Kelby 2026-09-22: default last open; always reachable create/select.
class TripGateViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(TripGate)
    QML_SINGLETON

    Q_PROPERTY(bool hasTrips READ hasTrips NOTIFY tripsChanged)
    Q_PROPERTY(bool needsEmptyPlate READ needsEmptyPlate NOTIFY gateChanged)
    Q_PROPERTY(bool selectOpen READ selectOpen NOTIFY gateChanged)
    Q_PROPERTY(bool createOpen READ createOpen NOTIFY gateChanged)
    Q_PROPERTY(QString activeTripId READ activeTripId NOTIFY activeTripChanged)
    Q_PROPERTY(QString activeTripName READ activeTripName NOTIFY activeTripChanged)
    Q_PROPERTY(QString activeTripKind READ activeTripKind NOTIFY activeTripChanged)
    Q_PROPERTY(QString activeTripStart READ activeTripStart NOTIFY activeTripChanged)
    Q_PROPERTY(QString activeTripEnd READ activeTripEnd NOTIFY activeTripChanged)
    Q_PROPERTY(int tripCount READ tripCount NOTIFY tripsChanged)
    Q_PROPERTY(QAbstractItemModel *trips READ trips NOTIFY tripsChanged)
    Q_PROPERTY(QVariantList kindOptions READ kindOptions CONSTANT)

    // Word-budget binds — empty plate and sheets paint these, not literals.
    Q_PROPERTY(QString brandLine READ brandLine CONSTANT)
    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)
    Q_PROPERTY(QString createLabel READ createLabel CONSTANT)
    Q_PROPERTY(QString selectTitle READ selectTitle CONSTANT)
    Q_PROPERTY(QString newTripTitle READ newTripTitle CONSTANT)
    Q_PROPERTY(QString namePlaceholder READ namePlaceholder CONSTANT)
    Q_PROPERTY(QString saveLabel READ saveLabel CONSTANT)
    Q_PROPERTY(QString cancelLabel READ cancelLabel CONSTANT)
    Q_PROPERTY(bool aboutOpen READ aboutOpen NOTIFY gateChanged)
    Q_PROPERTY(QString settingsLabel READ settingsLabel CONSTANT)
    Q_PROPERTY(QString themeSettingsLabel READ themeSettingsLabel CONSTANT)
    Q_PROPERTY(QString aboutTitle READ aboutTitle CONSTANT)
    Q_PROPERTY(QString versionLine READ versionLine CONSTANT)

public:
    explicit TripGateViewModel(QObject *parent);
    explicit TripGateViewModel(TripCatalogStore *store, QObject *parent = nullptr);

    static TripGateViewModel *instance();
    static TripGateViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    static TripCatalogStore *defaultStore();

    void setStore(TripCatalogStore *store);
    TripCatalogStore *store() const { return m_store; }

    void setSyncFixtureTrip(bool enabled) { m_syncFixture = enabled; }
    bool syncFixtureTrip() const { return m_syncFixture; }
    Q_INVOKABLE void syncActiveTripToFixture();

    bool hasTrips() const;
    bool needsEmptyPlate() const;
    bool selectOpen() const { return m_selectOpen; }
    bool createOpen() const { return m_createOpen; }
    QString activeTripId() const { return m_active.id(); }
    QString activeTripName() const;
    QString activeTripKind() const;
    QString activeTripStart() const;
    QString activeTripEnd() const;
    int tripCount() const;
    QAbstractItemModel *trips() const;
    QVariantList kindOptions() const;

    QString brandLine() const { return QStringLiteral("Are We There Yet?"); }
    QString emptyLine() const { return QStringLiteral("Start a trip."); }
    QString createLabel() const { return QStringLiteral("New trip"); }
    QString selectTitle() const { return QStringLiteral("Your trips"); }
    QString newTripTitle() const { return QStringLiteral("New trip"); }
    QString namePlaceholder() const { return QStringLiteral("Name"); }
    QString saveLabel() const { return QStringLiteral("Create"); }
    QString cancelLabel() const { return QStringLiteral("Cancel"); }
    bool aboutOpen() const { return m_aboutOpen; }
    QString settingsLabel() const { return m_about.settingsLabel(); }
    QString themeSettingsLabel() const { return QStringLiteral("Theme map"); }
    QString aboutTitle() const { return m_about.title(); }
    QString versionLine() const { return m_about.versionLine(); }

    /// Seeds Escape fixture as first row when the catalog is empty.
    Q_INVOKABLE void ensureSeeded();
    /// Cold start: open last trip when present; otherwise leave empty plate up.
    Q_INVOKABLE void applyLastOpen();

    Q_INVOKABLE void openSelect();
    Q_INVOKABLE void openCreate();
    Q_INVOKABLE void openAbout();
    Q_INVOKABLE void closeAbout();
    Q_INVOKABLE void closeSheets();

    Q_INVOKABLE void selectTrip(const QString &id);
    Q_INVOKABLE QString createTrip(const QString &name, const QString &kind,
                                   const QString &startIso, const QString &endIso);

    static QString kindLabel(const QString &kind);
    static bool isKnownKind(const QString &kind);

signals:
    void tripsChanged();
    void gateChanged();
    void activeTripChanged();
    void tripActivated(const QString &id);

private:
    void reloadModel();
    void setActiveTripId(const QString &id);

    TripCatalogStore *m_store{nullptr};
    bool m_ownsStore{false};
    TripListModel m_model;
    IActiveTrip m_active;
    AboutViewModel m_about;
    bool m_selectOpen{false};
    bool m_createOpen{false};
    bool m_aboutOpen{false};
    bool m_gateResolved{false};
    bool m_syncFixture{false};
};
