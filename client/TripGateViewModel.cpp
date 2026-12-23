#include "TripGateViewModel.h"
#include "QmlSingleton.h"

#include "FixtureTrip.h"
#include "PlanViewModel.h"
#include "RecordId.h"

#include <QCryptographicHash>
#include <QSettings>
#include <QVariantMap>

namespace {

TripCatalogStore &ownedStore()
{
    static TripCatalogStore store;
    return store;
}

QString escapeSentinelKey(const TripCatalogStore *store)
{
    if (!store)
        return {};
    const QByteArray digest =
        QCryptographicHash::hash(store->storagePath().toUtf8(), QCryptographicHash::Sha256).toHex();
    return QStringLiteral("tripGate/escapeDeleted/") + QString::fromLatin1(digest.left(24));
}

} // namespace

TripListModel::TripListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void TripListModel::setRows(const QVector<TripCatalogEntry> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int TripListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant TripListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const TripCatalogEntry &row = m_rows.at(index.row());
    switch (role) {
    case IdRole:
        return row.id;
    case NameRole:
        return row.name;
    case KindRole:
        return row.kind;
    case KindLabelRole:
        return TripGateViewModel::kindLabel(row.kind);
    case DateSpanRole: {
        if (!row.start.isValid() && !row.end.isValid())
            return QString();
        if (row.start.isValid() && row.end.isValid())
            return row.start.toString(QStringLiteral("dd MMM")) + QStringLiteral(" – ")
                + row.end.toString(QStringLiteral("dd MMM yyyy"));
        if (row.start.isValid())
            return row.start.toString(QStringLiteral("dd MMM yyyy"));
        return row.end.toString(QStringLiteral("dd MMM yyyy"));
    }
    case StartIsoRole:
        return row.start.isValid() ? row.start.toString(Qt::ISODate) : QString();
    case EndIsoRole:
        return row.end.isValid() ? row.end.toString(Qt::ISODate) : QString();
    default:
        return {};
    }
}

QHash<int, QByteArray> TripListModel::roleNames() const
{
    return {
        {IdRole, "tripId"},
        {NameRole, "name"},
        {KindRole, "kind"},
        {KindLabelRole, "kindLabel"},
        {DateSpanRole, "dateSpan"},
        {StartIsoRole, "startIso"},
        {EndIsoRole, "endIso"},
    };
}

TripCatalogStore *TripGateViewModel::defaultStore()
{
    return &ownedStore();
}

TripGateViewModel::TripGateViewModel(QObject *parent)
    : TripGateViewModel(&ownedStore(), parent)
{
    m_ownsStore = false;
    m_syncFixture = true;
}

TripGateViewModel::TripGateViewModel(TripCatalogStore *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_model(this)
    , m_active(store)
{
    if (m_store) {
        connect(m_store, &TripCatalogStore::tripsChanged, this, &TripGateViewModel::reloadModel);
        connect(m_store, &TripCatalogStore::lastTripIdChanged, this, &TripGateViewModel::gateChanged);
    }
    reloadModel();
}

TripGateViewModel *TripGateViewModel::instance()
{
    static TripGateViewModel vm(static_cast<QObject *>(nullptr));
    return &vm;
}

TripGateViewModel *TripGateViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<TripGateViewModel>(engine, [] { return TripGateViewModel::instance(); });
}

void TripGateViewModel::setStore(TripCatalogStore *store)
{
    if (m_store == store)
        return;
    if (m_store)
        disconnect(m_store, nullptr, this, nullptr);
    m_store = store;
    m_active.bind(store);
    if (m_store) {
        connect(m_store, &TripCatalogStore::tripsChanged, this, &TripGateViewModel::reloadModel);
        connect(m_store, &TripCatalogStore::lastTripIdChanged, this, &TripGateViewModel::gateChanged);
    }
    reloadModel();
}

bool TripGateViewModel::hasTrips() const
{
    return tripCount() > 0;
}

bool TripGateViewModel::needsEmptyPlate() const
{
    // Block the shell until last-open runs, and whenever the catalog is empty.
    return !m_gateResolved || !hasTrips();
}

int TripGateViewModel::tripCount() const
{
    return m_store ? m_store->trips().size() : 0;
}

QAbstractItemModel *TripGateViewModel::trips() const
{
    return const_cast<TripListModel *>(&m_model);
}

QString TripGateViewModel::activeTripName() const
{
    return m_active.name();
}

QString TripGateViewModel::activeTripKind() const
{
    return m_active.kind();
}

QString TripGateViewModel::activeTripStart() const
{
    return m_active.startIso();
}

QString TripGateViewModel::activeTripEnd() const
{
    return m_active.endIso();
}

QString TripGateViewModel::editingTripName() const
{
    return (m_store && !m_editingTripId.isEmpty()) ? m_store->find(m_editingTripId).name : QString();
}

QString TripGateViewModel::editingTripKind() const
{
    if (!m_store || m_editingTripId.isEmpty())
        return QStringLiteral("cruise");
    const QString k = m_store->find(m_editingTripId).kind;
    return k.isEmpty() ? QStringLiteral("cruise") : k;
}

QString TripGateViewModel::editingTripStart() const
{
    if (!m_store || m_editingTripId.isEmpty())
        return {};
    const QDate d = m_store->find(m_editingTripId).start;
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}

QString TripGateViewModel::editingTripEnd() const
{
    if (!m_store || m_editingTripId.isEmpty())
        return {};
    const QDate d = m_store->find(m_editingTripId).end;
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}

QVariantList TripGateViewModel::kindOptions() const
{
    QVariantList out;
    const QStringList kinds = {QStringLiteral("cruise"), QStringLiteral("road"),
                               QStringLiteral("general")};
    for (const QString &k : kinds) {
        QVariantMap row;
        row.insert(QStringLiteral("kind"), k);
        row.insert(QStringLiteral("label"), kindLabel(k));
        out.append(row);
    }
    return out;
}

QVariantList TripGateViewModel::createKindOptions() const
{
    QVariantList out;
    const QStringList kinds = {QStringLiteral("cruise"),
                               QStringLiteral("flight_hotel"),
                               QStringLiteral("road"),
                               QStringLiteral("rail"),
                               QStringLiteral("general")};
    for (const QString &k : kinds) {
        QVariantMap row;
        row.insert(QStringLiteral("kind"), k);
        row.insert(QStringLiteral("label"), kindLabel(k));
        out.append(row);
    }
    return out;
}

QString TripGateViewModel::kindLabel(const QString &kind)
{
    if (kind == QLatin1String("cruise"))
        return QStringLiteral("Cruise");
    if (kind == QLatin1String("flight_hotel"))
        return QStringLiteral("Flight & hotel");
    if (kind == QLatin1String("road"))
        return QStringLiteral("Road");
    if (kind == QLatin1String("rail"))
        return QStringLiteral("Rail");
    if (kind == QLatin1String("general"))
        return QStringLiteral("General");
    return kind;
}

bool TripGateViewModel::isKnownKind(const QString &kind)
{
    return kind == QLatin1String("cruise")
        || kind == QLatin1String("flight_hotel")
        || kind == QLatin1String("road")
        || kind == QLatin1String("rail")
        || kind == QLatin1String("general");
}

bool TripGateViewModel::isEscapeDeletedForStore() const
{
    const QString key = escapeSentinelKey(m_store);
    if (key.isEmpty())
        return false;
    QSettings settings;
    return settings.value(key, false).toBool();
}

void TripGateViewModel::setEscapeDeletedForStore(bool deleted) const
{
    const QString key = escapeSentinelKey(m_store);
    if (key.isEmpty())
        return;
    QSettings settings;
    if (deleted)
        settings.setValue(key, true);
    else
        settings.remove(key);
}

void TripGateViewModel::ensureSeeded()
{
    if (!m_store || hasTrips() || isEscapeDeletedForStore())
        return;

    TripCatalogEntry escape;
    escape.id = QStringLiteral("escape-2026");
    escape.name = QStringLiteral("Escape");
    escape.kind = QStringLiteral("cruise");
    escape.start = QDate(2026, 9, 26);
    escape.end = QDate(2026, 10, 12);
    escape.fixtureKey = QStringLiteral("escape_day6");
    m_store->saveTrip(escape);
}

void TripGateViewModel::applyLastOpen()
{
    ensureSeeded();
    const IActiveTrip::Pick pick = m_active.pickLastOpen();
    if (!pick.id.isEmpty())
        setActiveTripId(pick.id);
    m_gateResolved = true;
    if (pick.openSelect)
        m_selectOpen = true;
    emit gateChanged();
}

void TripGateViewModel::openSelect()
{
    m_createOpen = false;
    m_aboutOpen = false;
    m_selectOpen = true;
    emit gateChanged();
}

void TripGateViewModel::openCreate()
{
    m_editingTripId.clear();
    m_selectOpen = false;
    m_aboutOpen = false;
    m_createOpen = true;
    emit gateChanged();
}

void TripGateViewModel::openEdit(const QString &id)
{
    if (!m_store || id.trimmed().isEmpty() || m_store->find(id.trimmed()).id.isEmpty())
        return;
    m_editingTripId = id.trimmed();
    m_selectOpen = false;
    m_aboutOpen = false;
    m_createOpen = true;
    emit gateChanged();
}

void TripGateViewModel::openAbout()
{
    m_editingTripId.clear();
    m_selectOpen = false;
    m_createOpen = false;
    m_aboutOpen = true;
    emit gateChanged();
}

void TripGateViewModel::closeAbout()
{
    if (!m_aboutOpen)
        return;
    m_aboutOpen = false;
    emit gateChanged();
}

void TripGateViewModel::closeSheets()
{
    if (!m_selectOpen && !m_createOpen && !m_aboutOpen && m_editingTripId.isEmpty())
        return;
    m_selectOpen = false;
    m_createOpen = false;
    m_aboutOpen = false;
    m_editingTripId.clear();
    emit gateChanged();
}

void TripGateViewModel::selectTrip(const QString &id)
{
    if (!m_store || id.isEmpty() || m_store->find(id).id.isEmpty())
        return;
    setActiveTripId(id);
    m_gateResolved = true;
    closeSheets();
    emit gateChanged();
}

QString TripGateViewModel::createTrip(const QString &name, const QString &kind,
                                      const QString &startIso, const QString &endIso)
{
    if (!m_store)
        return {};

    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !isKnownKind(kind))
        return {};

    TripCatalogEntry trip;
    trip.id = newPbRecordId();
    trip.name = trimmed;
    trip.kind = kind;
    trip.start = QDate::fromString(startIso.trimmed(), Qt::ISODate);
    trip.end = QDate::fromString(endIso.trimmed(), Qt::ISODate);
    if (trip.start.isValid() && trip.end.isValid() && trip.end < trip.start)
        trip.end = trip.start;
    m_store->saveTrip(trip);
    setActiveTripId(trip.id);
    m_gateResolved = true;
    closeSheets();
    emit gateChanged();
    return trip.id;
}

bool TripGateViewModel::updateTrip(const QString &id, const QString &name, const QString &kind,
                                   const QString &startIso, const QString &endIso)
{
    if (!m_store || id.trimmed().isEmpty())
        return false;
    TripCatalogEntry existing = m_store->find(id.trimmed());
    if (existing.id.isEmpty())
        return false;
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !isKnownKind(kind))
        return false;

    const QDate newStart = QDate::fromString(startIso.trimmed(), Qt::ISODate);
    QDate newEnd = QDate::fromString(endIso.trimmed(), Qt::ISODate);
    if (newStart.isValid() && newEnd.isValid() && newEnd < newStart)
        newEnd = newStart;

    const bool datesChanged = (newStart != existing.start || newEnd != existing.end);
    const bool kindChanged = (kind != existing.kind);
    existing.name = trimmed;
    existing.kind = kind;
    existing.start = newStart;
    existing.end = newEnd;
    if (datesChanged || kindChanged)
        existing.fixtureKey.clear();

    m_store->saveTrip(existing);
    if (activeTripId() == existing.id) {
        if (m_syncFixture)
            syncActiveTripToFixture();
        emit activeTripChanged();
    }
    closeSheets();
    emit gateChanged();
    return true;
}

bool TripGateViewModel::deleteTrip(const QString &id)
{
    if (!m_store || id.trimmed().isEmpty())
        return false;
    const QString target = id.trimmed();
    if (m_store->find(target).id.isEmpty())
        return false;

    if (target == QLatin1String("escape-2026"))
        setEscapeDeletedForStore(true);

    const bool wasActive = (activeTripId() == target);
    m_store->removeTrip(target);

    if (wasActive) {
        const IActiveTrip::Pick next = m_active.pickLastOpen();
        if (!next.id.isEmpty()) {
            setActiveTripId(next.id);
        } else {
            m_store->setLastTripId(QString());
            m_active.bind(m_store);
            emit activeTripChanged();
        }
    }
    if (!hasTrips())
        closeSheets();
    emit gateChanged();
    return true;
}

void TripGateViewModel::reloadModel()
{
    m_model.setRows(m_store ? m_store->trips() : QVector<TripCatalogEntry>{});
    emit tripsChanged();
    emit gateChanged();
}

void TripGateViewModel::syncActiveTripToFixture()
{
    if (!m_store)
        return;
    const QString id = activeTripId();
    if (id.isEmpty())
        return;
    const TripCatalogEntry entry = m_store->find(id);
    if (entry.id.isEmpty())
        return;
    QString vehicle;
    if (SegmentCatalogStore *segStore = PlanViewModel::defaultSegmentStore()) {
        for (const SegmentCatalogEntry &seg : segStore->forTrip(entry.id)) {
            if (!seg.operatorName.trimmed().isEmpty()) {
                vehicle = seg.operatorName.trimmed();
                break;
            }
        }
    }
    FixtureTrip::instance()->applyCatalogTrip(entry.id, entry.name, entry.kind,
                                              entry.start, entry.end,
                                              entry.fixtureKey, vehicle);
}

void TripGateViewModel::setActiveTripId(const QString &id)
{
    if (!m_active.select(id))
        return;
    if (m_syncFixture)
        syncActiveTripToFixture();
    emit activeTripChanged();
    emit tripActivated(id);
}
