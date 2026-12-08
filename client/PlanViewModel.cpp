#include "PlanViewModel.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "SegmentEditor.h"
#include "TripGateViewModel.h"

UpcomingPortModel::UpcomingPortModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void UpcomingPortModel::setRows(const QVector<UpcomingPortView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int UpcomingPortModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant UpcomingPortModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();

    const UpcomingPortView &row = m_rows.at(index.row());
    switch (role) {
    case PortTitleRole:
        return row.portTitle;
    case DateRole:
        return row.date;
    case VehicleNameRole:
        return row.vehicleName;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> UpcomingPortModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[PortTitleRole] = "portTitle";
    roles[DateRole] = "date";
    roles[VehicleNameRole] = "vehicleName";
    return roles;
}

SegmentListModel::SegmentListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void SegmentListModel::setRows(const QVector<SegmentCatalogEntry> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int SegmentListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant SegmentListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const SegmentCatalogEntry &row = m_rows.at(index.row());
    switch (role) {
    case IdRole:
        return row.id;
    case KindRole:
        return row.kind;
    case KindLabelRole:
        return PlanViewModel::segmentKindLabel(row.kind);
    case OperatorRole:
        return row.operatorName;
    default:
        return {};
    }
}

QHash<int, QByteArray> SegmentListModel::roleNames() const
{
    return {
        {IdRole, "segmentId"},
        {KindRole, "kind"},
        {KindLabelRole, "kindLabel"},
        {OperatorRole, "operatorName"},
    };
}

namespace {

SegmentCatalogStore &ownedSegments()
{
    static SegmentCatalogStore store;
    return store;
}
} // namespace

SegmentCatalogStore *PlanViewModel::defaultSegmentStore()
{
    return &ownedSegments();
}

PlanViewModel::PlanViewModel(QObject *parent)
    : PlanViewModel(&ownedSegments(), parent)
{
    m_ownsSegments = false;
    TripGateViewModel *gate = TripGateViewModel::instance();
    if (gate) {
        auto syncFromGate = [this, gate]() {
            if (!gate->activeTripId().isEmpty()) {
                setActiveTrip(gate->activeTripId(), gate->activeTripName(),
                              gate->activeTripKind(), gate->activeTripStart(),
                              gate->activeTripEnd());
            }
        };
        connect(gate, &TripGateViewModel::activeTripChanged, this, syncFromGate);
        syncFromGate();
    }
}

PlanViewModel::PlanViewModel(SegmentCatalogStore *segments, QObject *parent)
    : QObject(parent)
    , m_segments(segments)
    , m_upcomingPorts(this)
    , m_segmentModel(this)
{
    if (m_segments)
        connect(m_segments, &SegmentCatalogStore::segmentsChanged,
                this, &PlanViewModel::reloadSegments);
    reloadSegments();
}

PlanViewModel *PlanViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PlanViewModel>(engine, [] {
        auto *instance = new PlanViewModel(static_cast<QObject *>(nullptr));
        SessionInstall::fire(instance);
        return instance;
    });
}


void PlanViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_trips == repo)
        return;

    if (m_trips)
        disconnect(&m_trips->notifier(), nullptr, this, nullptr);

    m_trips = repo;

    if (m_trips) {
        connect(&m_trips->notifier(), &TripRepositorySignals::changed,
                this, &PlanViewModel::applySnapshot);
    }
    applySnapshot();
}

void PlanViewModel::setSegmentStore(SegmentCatalogStore *store)
{
    if (m_segments == store)
        return;
    if (m_segments)
        disconnect(m_segments, nullptr, this, nullptr);
    m_segments = store;
    if (m_segments)
        connect(m_segments, &SegmentCatalogStore::segmentsChanged,
                this, &PlanViewModel::reloadSegments);
    reloadSegments();
}

QAbstractItemModel *PlanViewModel::upcomingPorts() const
{
    return const_cast<UpcomingPortModel *>(&m_upcomingPorts);
}

QAbstractItemModel *PlanViewModel::segments() const
{
    return const_cast<SegmentListModel *>(&m_segmentModel);
}

int PlanViewModel::segmentCount() const
{
    return m_segmentModel.rowCount();
}

bool PlanViewModel::hasSailSegment() const
{
    if (!m_segments || m_activeTripId.isEmpty())
        return false;
    for (const SegmentCatalogEntry &s : m_segments->forTrip(m_activeTripId)) {
        if (s.kind == QLatin1String("sail"))
            return true;
    }
    return false;
}

void PlanViewModel::refresh()
{
    if (m_trips)
        m_trips->refresh();
}

void PlanViewModel::setActiveTrip(const QString &id, const QString &name,
                                  const QString &kind, const QString &startIso,
                                  const QString &endIso)
{
    m_activeTripId = id;
    m_tripName = name;
    m_tripKindLabel = TripGateViewModel::kindLabel(kind);
    const QDate start = QDate::fromString(startIso, Qt::ISODate);
    const QDate end = QDate::fromString(endIso, Qt::ISODate);
    if (start.isValid() && end.isValid()) {
        m_tripDateSpan = start.toString(QStringLiteral("dd MMM")) + QStringLiteral(" – ")
            + end.toString(QStringLiteral("dd MMM yyyy"));
    } else if (start.isValid()) {
        m_tripDateSpan = start.toString(QStringLiteral("dd MMM yyyy"));
    } else {
        m_tripDateSpan.clear();
    }
    reloadSegments();
    emit tripChromeChanged();
}

bool PlanViewModel::isKnownSegmentKind(const QString &kind)
{
    return SegmentEditor::isKnownKind(kind);
}

QString PlanViewModel::segmentKindLabel(const QString &kind)
{
    if (kind == QLatin1String("sail"))
        return QStringLiteral("Cruise");
    if (kind == QLatin1String("flight"))
        return QStringLiteral("Flight");
    if (kind == QLatin1String("drive"))
        return QStringLiteral("Drive");
    if (kind == QLatin1String("stay"))
        return QStringLiteral("Stay");
    return kind;
}

QString PlanViewModel::addCruise(const QString &operatorName)
{
    if (hasSailSegment()) {
        // Already have the sail leg; still report the existing id.
        for (const SegmentCatalogEntry &s : m_segments->forTrip(m_activeTripId)) {
            if (s.kind == QLatin1String("sail"))
                return s.id;
        }
    }
    return addSegment(QStringLiteral("sail"), operatorName);
}

QString PlanViewModel::addFlightSegment()
{
    const QString id = addSegment(QStringLiteral("flight"), QString());
    emit openFlightSheet();
    return id;
}

QString PlanViewModel::addStaySegment()
{
    const QString id = addSegment(QStringLiteral("stay"), QString());
    emit openHotelSheet();
    return id;
}

QString PlanViewModel::addDriveSegment()
{
    return addSegment(QStringLiteral("drive"), QString());
}

bool PlanViewModel::removeSegment(const QString &id)
{
    if (!m_segments || id.trimmed().isEmpty())
        return false;
    const int before = m_segments->segments().size();
    m_segments->removeSegment(id.trimmed());
    return m_segments->segments().size() < before;
}

QString PlanViewModel::addSegment(const QString &kind, const QString &operatorName)
{
    const QString id = SegmentEditor::add(m_segments, m_activeTripId, kind, operatorName);
    if (!id.isEmpty() && !operatorName.trimmed().isEmpty() && m_segments == &ownedSegments()) {
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            if (gate->syncFixtureTrip() && gate->activeTripId() == m_activeTripId)
                gate->syncActiveTripToFixture();
        }
    }
    return id;
}

void PlanViewModel::reloadSegments()
{
    const QVector<SegmentCatalogEntry> rows =
        (m_segments && !m_activeTripId.isEmpty()) ? m_segments->forTrip(m_activeTripId)
                                                  : QVector<SegmentCatalogEntry>{};
    m_segmentModel.setRows(rows);
    emit segmentsChanged();
}

void PlanViewModel::applySnapshot()
{
    if (!m_trips) {
        m_totalDays = 0;
        m_seaDays = 0;
        m_portDays = 0;
        m_currentDayNumber = 0;
        m_portsVisited = 0;
        m_upcomingPorts.setRows({});
        emit dataChanged();
        return;
    }

    const QVector<DayRow> days = m_trips->days();
    const DayRow *visible = m_trips->visibleDay();

    m_totalDays = days.size();

    int seaCount = 0;
    int portCount = 0;

    for (const DayRow &day : days) {
        if (day.kind == QStringLiteral("sea"))
            ++seaCount;
        else if (day.kind == QStringLiteral("port"))
            ++portCount;
    }

    m_seaDays = seaCount;
    m_portDays = portCount;

    m_currentDayNumber = visible ? visible->dayNumber : 0;

    QDate liveDate = m_trips->snapshot().visible.liveDate;

    int visited = 0;
    QVector<UpcomingPortView> upcoming;

    for (const DayRow &day : days) {
        if (day.kind != QStringLiteral("port"))
            continue;

        if (liveDate.isValid() && day.date <= liveDate) {
            ++visited;
        } else {
            upcoming.append({day.portTitle, day.date, day.vehicleName});
        }
    }

    m_portsVisited = visited;
    m_upcomingPorts.setRows(upcoming);

    emit dataChanged();
}
