#include "PlanViewModel.h"
#include "JsonFileStore.h"
#include "QmlSingleton.h"
#include "RecordId.h"
#include "SessionInstall.h"

#include "SegmentEditor.h"
#include "TripGateViewModel.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QStringList>
#include <QVariantMap>

namespace {

QString extrasPathFor(const SegmentCatalogStore *store)
{
    if (!store || store->storagePath().isEmpty())
        return {};
    const QFileInfo info(store->storagePath());
    const QString dir = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    return QDir(dir).filePath(QStringLiteral("segment_extras.json"));
}

QJsonObject loadExtras(const SegmentCatalogStore *store)
{
    const QString path = extrasPathFor(store);
    QJsonObject obj;
    if (!path.isEmpty())
        JsonFileStore::read(path, &obj);
    return obj;
}

void saveExtras(const SegmentCatalogStore *store, const QJsonObject &obj)
{
    const QString path = extrasPathFor(store);
    if (!path.isEmpty())
        JsonFileStore::write(path, obj);
}

QString formatDateRange(const QDate &start, const QDate &end)
{
    if (start.isValid() && end.isValid()) {
        return start.toString(QStringLiteral("dd MMM")) + QStringLiteral(" – ")
            + end.toString(QStringLiteral("dd MMM yyyy"));
    }
    if (start.isValid())
        return start.toString(QStringLiteral("dd MMM yyyy"));
    if (end.isValid())
        return end.toString(QStringLiteral("dd MMM yyyy"));
    return {};
}

QString formatOffsetLabel(int minutes, bool includeZero)
{
    if (minutes == 0)
        return includeZero ? QStringLiteral("UTC+0") : QString();
    const QChar sign = minutes > 0 ? QLatin1Char('+') : QLatin1Char('-');
    const int absMin = qAbs(minutes);
    const int hours = absMin / 60;
    const int mins = absMin % 60;
    if (mins == 0)
        return QStringLiteral("UTC%1%2").arg(sign).arg(hours);
    return QStringLiteral("UTC%1%2:%3")
        .arg(sign)
        .arg(hours)
        .arg(mins, 2, 10, QLatin1Char('0'));
}

} // namespace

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

void SegmentListModel::setRows(const QVector<SegmentRowView> &rows)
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
    const SegmentRowView &row = m_rows.at(index.row());
    switch (role) {
    case IdRole:
        return row.entry.id;
    case KindRole:
        return row.entry.kind;
    case KindLabelRole:
        return PlanViewModel::segmentKindLabel(row.entry.kind);
    case OperatorRole:
        return row.entry.operatorName;
    case VehicleRole:
        return row.vehicleName;
    case StartIsoRole:
        return row.entry.start.isValid() ? row.entry.start.toString(Qt::ISODate) : QString();
    case EndIsoRole:
        return row.entry.end.isValid() ? row.entry.end.toString(Qt::ISODate) : QString();
    case DateSpanRole:
        return row.dateSpan;
    case ClockOffsetMinRole:
        return row.clockOffsetMin;
    case ClockOffsetLabelRole:
        return row.clockOffsetLabel;
    case SummaryLineRole:
        return row.summaryLine;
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
        {VehicleRole, "vehicleName"},
        {StartIsoRole, "startIso"},
        {EndIsoRole, "endIso"},
        {DateSpanRole, "dateSpan"},
        {ClockOffsetMinRole, "clockOffsetMin"},
        {ClockOffsetLabelRole, "clockOffsetLabel"},
        {SummaryLineRole, "summaryLine"},
    };
}

// defaultSegmentStore() is defined in PlanDefaultSegmentStore.cpp (TripPlannerSkin).

PlanViewModel::PlanViewModel(QObject *parent)
    : PlanViewModel(defaultSegmentStore(), parent)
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

QVariantList PlanViewModel::segmentKindOptions() const
{
    QVariantList out;
    const QStringList kinds = {QStringLiteral("sail"), QStringLiteral("flight"),
                               QStringLiteral("stay"), QStringLiteral("drive")};
    for (const QString &k : kinds) {
        QVariantMap row;
        row.insert(QStringLiteral("kind"), k);
        row.insert(QStringLiteral("label"), segmentKindLabel(k));
        out.append(row);
    }
    return out;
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

void PlanViewModel::requestFlightSheet()
{
    emit openFlightSheet();
}

void PlanViewModel::requestHotelSheet()
{
    emit openHotelSheet();
}

QString PlanViewModel::addDriveSegment()
{
    return addSegment(QStringLiteral("drive"), QString());
}

QString PlanViewModel::formatClockOffset(int minutes) const
{
    return formatOffsetLabel(minutes, true);
}

QString PlanViewModel::saveSegmentDetails(const QString &segmentId,
                                          const QString &kind,
                                          const QString &operatorName,
                                          const QString &vehicleName,
                                          const QString &startIso,
                                          const QString &endIso,
                                          int clockOffsetMin)
{
    if (!m_segments || m_activeTripId.isEmpty() || !isKnownSegmentKind(kind))
        return {};

    SegmentCatalogEntry seg;
    const QString trimmedId = segmentId.trimmed();
    if (!trimmedId.isEmpty()) {
        for (const SegmentCatalogEntry &existing : m_segments->forTrip(m_activeTripId)) {
            if (existing.id == trimmedId) {
                seg = existing;
                break;
            }
        }
    }
    if (seg.id.isEmpty())
        seg.id = newPbRecordId();
    seg.tripId = m_activeTripId;
    seg.kind = kind;
    seg.operatorName = operatorName.trimmed();
    seg.start = QDate::fromString(startIso.trimmed(), Qt::ISODate);
    seg.end = QDate::fromString(endIso.trimmed(), Qt::ISODate);
    if (seg.start.isValid() && seg.end.isValid() && seg.end < seg.start)
        seg.end = seg.start;

    QJsonObject extras = loadExtras(m_segments);
    QJsonObject itemExtra;
    itemExtra.insert(QStringLiteral("vehicleName"), vehicleName.trimmed());
    itemExtra.insert(QStringLiteral("clockOffsetMin"), clockOffsetMin);
    extras.insert(seg.id, itemExtra);
    saveExtras(m_segments, extras);

    m_segments->saveSegment(seg);
    reloadSegments();

    if (m_segments == defaultSegmentStore()) {
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            if (gate->syncFixtureTrip() && gate->activeTripId() == m_activeTripId)
                gate->syncActiveTripToFixture();
        }
    }
    return seg.id;
}

bool PlanViewModel::removeSegment(const QString &id)
{
    if (!m_segments || id.trimmed().isEmpty())
        return false;
    const QString target = id.trimmed();
    const int before = m_segments->segments().size();
    m_segments->removeSegment(target);
    if (m_segments->segments().size() < before) {
        QJsonObject extras = loadExtras(m_segments);
        if (extras.contains(target)) {
            extras.remove(target);
            saveExtras(m_segments, extras);
        }
        return true;
    }
    return false;
}

QString PlanViewModel::addSegment(const QString &kind, const QString &operatorName)
{
    const QString id = SegmentEditor::add(m_segments, m_activeTripId, kind, operatorName);
    if (!id.isEmpty() && !operatorName.trimmed().isEmpty() && m_segments == defaultSegmentStore()) {
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            if (gate->syncFixtureTrip() && gate->activeTripId() == m_activeTripId)
                gate->syncActiveTripToFixture();
        }
    }
    return id;
}

void PlanViewModel::reloadSegments()
{
    const QVector<SegmentCatalogEntry> entries =
        (m_segments && !m_activeTripId.isEmpty()) ? m_segments->forTrip(m_activeTripId)
                                                  : QVector<SegmentCatalogEntry>{};
    const QJsonObject extras = loadExtras(m_segments);
    QVector<SegmentRowView> rows;
    rows.reserve(entries.size());
    for (const SegmentCatalogEntry &entry : entries) {
        SegmentRowView row;
        row.entry = entry;
        const QJsonObject itemExtra = extras.value(entry.id).toObject();
        row.vehicleName = itemExtra.value(QStringLiteral("vehicleName")).toString().trimmed();
        row.clockOffsetMin = itemExtra.value(QStringLiteral("clockOffsetMin")).toInt(0);
        row.dateSpan = formatDateRange(entry.start, entry.end);
        row.clockOffsetLabel = formatOffsetLabel(row.clockOffsetMin, false);

        QStringList parts;
        if (!entry.operatorName.trimmed().isEmpty())
            parts.append(entry.operatorName.trimmed());
        if (!row.vehicleName.isEmpty())
            parts.append(row.vehicleName);
        if (!row.dateSpan.isEmpty())
            parts.append(row.dateSpan);
        if (!row.clockOffsetLabel.isEmpty())
            parts.append(row.clockOffsetLabel);
        row.summaryLine = parts.join(QStringLiteral(" · "));
        rows.append(row);
    }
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
