#pragma once

#include "ITripRepository.h"
#include "SegmentCatalogStore.h"

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

struct UpcomingPortView {
    QString portTitle;
    QDate date;
    QString vehicleName;
};

class UpcomingPortModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        PortTitleRole = Qt::UserRole + 1,
        DateRole,
        VehicleNameRole
    };

    explicit UpcomingPortModel(QObject *parent = nullptr);

    void setRows(const QVector<UpcomingPortView> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<UpcomingPortView> m_rows;
};

class SegmentListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        KindRole,
        KindLabelRole,
        OperatorRole
    };

    explicit SegmentListModel(QObject *parent = nullptr);
    void setRows(const QVector<SegmentCatalogEntry> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<SegmentCatalogEntry> m_rows;
};

/// Plan home (TP-14): trip hero, add-to-trip tiles, voyage stats, ports below in QML.
class PlanViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Plan)
    QML_SINGLETON

    Q_PROPERTY(int totalDays READ totalDays NOTIFY dataChanged)
    Q_PROPERTY(int seaDaysCount READ seaDaysCount NOTIFY dataChanged)
    Q_PROPERTY(int portDaysCount READ portDaysCount NOTIFY dataChanged)
    Q_PROPERTY(int currentDayNumber READ currentDayNumber NOTIFY dataChanged)
    Q_PROPERTY(int portsVisited READ portsVisited NOTIFY dataChanged)
    Q_PROPERTY(QAbstractItemModel *upcomingPorts READ upcomingPorts NOTIFY dataChanged)

    Q_PROPERTY(QString tripName READ tripName NOTIFY tripChromeChanged)
    Q_PROPERTY(QString tripKindLabel READ tripKindLabel NOTIFY tripChromeChanged)
    Q_PROPERTY(QString tripDateSpan READ tripDateSpan NOTIFY tripChromeChanged)
    Q_PROPERTY(int segmentCount READ segmentCount NOTIFY segmentsChanged)
    Q_PROPERTY(QAbstractItemModel *segments READ segments NOTIFY segmentsChanged)
    Q_PROPERTY(bool hasSailSegment READ hasSailSegment NOTIFY segmentsChanged)

    Q_PROPERTY(QString cruiseTileLabel READ cruiseTileLabel CONSTANT)
    Q_PROPERTY(QString flightTileLabel READ flightTileLabel CONSTANT)
    Q_PROPERTY(QString hotelTileLabel READ hotelTileLabel CONSTANT)
    Q_PROPERTY(QString otherTileLabel READ otherTileLabel CONSTANT)
    Q_PROPERTY(QString portsSectionLabel READ portsSectionLabel CONSTANT)

public:
    explicit PlanViewModel(QObject *parent = nullptr);
    explicit PlanViewModel(SegmentCatalogStore *segments, QObject *parent = nullptr);

    static PlanViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    using CreateAttach = void (*)(PlanViewModel *);
    static void setCreateAttach(CreateAttach fn);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    void setSegmentStore(SegmentCatalogStore *store);
    SegmentCatalogStore *segmentStore() const { return m_segments; }

    int totalDays() const { return m_totalDays; }
    int seaDaysCount() const { return m_seaDays; }
    int portDaysCount() const { return m_portDays; }
    int currentDayNumber() const { return m_currentDayNumber; }
    int portsVisited() const { return m_portsVisited; }
    QAbstractItemModel *upcomingPorts() const;

    QString tripName() const { return m_tripName; }
    QString tripKindLabel() const { return m_tripKindLabel; }
    QString tripDateSpan() const { return m_tripDateSpan; }
    int segmentCount() const;
    QAbstractItemModel *segments() const;
    bool hasSailSegment() const;

    QString cruiseTileLabel() const { return QStringLiteral("Cruise"); }
    QString flightTileLabel() const { return QStringLiteral("Flight"); }
    QString hotelTileLabel() const { return QStringLiteral("Hotel"); }
    QString otherTileLabel() const { return QStringLiteral("Other"); }
    QString portsSectionLabel() const { return QStringLiteral("Ports"); }

    Q_INVOKABLE void refresh();
    /// Bind trip chrome from TripGate (name/kind/dates).
    Q_INVOKABLE void setActiveTrip(const QString &id, const QString &name,
                                   const QString &kind, const QString &startIso,
                                   const QString &endIso);

    /// Cruise → segments.kind sail (product-spec §3.1). Idempotent per trip.
    Q_INVOKABLE QString addCruise(const QString &operatorName = QString());
    /// Flight → segments.kind flight; QML also opens TravelItem flight sheet.
    Q_INVOKABLE QString addFlightSegment();
    /// Hotel → segments.kind stay; QML also opens TravelItem hotel sheet.
    Q_INVOKABLE QString addStaySegment();
    /// Other → segments.kind drive.
    Q_INVOKABLE QString addDriveSegment();

    static bool isKnownSegmentKind(const QString &kind);
    static QString segmentKindLabel(const QString &kind);

signals:
    void dataChanged();
    void tripChromeChanged();
    void segmentsChanged();
    void openFlightSheet();
    void openHotelSheet();

private:
    void applySnapshot();
    void reloadSegments();
    QString addSegment(const QString &kind, const QString &operatorName);

    ITripRepository *m_trips{nullptr};
    SegmentCatalogStore *m_segments{nullptr};
    bool m_ownsSegments{false};
    UpcomingPortModel m_upcomingPorts;
    SegmentListModel m_segmentModel;

    int m_totalDays{0};
    int m_seaDays{0};
    int m_portDays{0};
    int m_currentDayNumber{0};
    int m_portsVisited{0};

    QString m_activeTripId;
    QString m_tripName;
    QString m_tripKindLabel;
    QString m_tripDateSpan;
};
