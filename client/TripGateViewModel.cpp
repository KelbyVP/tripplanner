#include "TripGateViewModel.h"

#include <QCoreApplication>
#include <QUuid>
#include <QVariantMap>

namespace {

TripCatalogStore &ownedStore()
{
    static TripCatalogStore store;
    return store;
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
    };
}

TripGateViewModel::TripGateViewModel(QObject *parent)
    : TripGateViewModel(&ownedStore(), parent)
{
    m_ownsStore = false;
}

TripGateViewModel::TripGateViewModel(TripCatalogStore *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_model(this)
{
    if (m_store) {
        connect(m_store, &TripCatalogStore::tripsChanged, this, &TripGateViewModel::reloadModel);
        connect(m_store, &TripCatalogStore::lastTripIdChanged, this, &TripGateViewModel::gateChanged);
    }
    reloadModel();
}

TripGateViewModel *TripGateViewModel::instance()
{
    static TripGateViewModel vm;
    return &vm;
}

TripGateViewModel *TripGateViewModel::create(QQmlEngine *, QJSEngine *)
{
    TripGateViewModel *vm = instance();
    QQmlEngine::setObjectOwnership(vm, QQmlEngine::CppOwnership);
    return vm;
}

void TripGateViewModel::setStore(TripCatalogStore *store)
{
    if (m_store == store)
        return;
    if (m_store)
        disconnect(m_store, nullptr, this, nullptr);
    m_store = store;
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
    if (!m_store || m_activeTripId.isEmpty())
        return {};
    return m_store->find(m_activeTripId).name;
}

QString TripGateViewModel::activeTripKind() const
{
    if (!m_store || m_activeTripId.isEmpty())
        return {};
    return m_store->find(m_activeTripId).kind;
}

QString TripGateViewModel::activeTripStart() const
{
    if (!m_store || m_activeTripId.isEmpty())
        return {};
    const QDate d = m_store->find(m_activeTripId).start;
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}

QString TripGateViewModel::activeTripEnd() const
{
    if (!m_store || m_activeTripId.isEmpty())
        return {};
    const QDate d = m_store->find(m_activeTripId).end;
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

QString TripGateViewModel::kindLabel(const QString &kind)
{
    if (kind == QLatin1String("cruise"))
        return QStringLiteral("Cruise");
    if (kind == QLatin1String("road"))
        return QStringLiteral("Road");
    if (kind == QLatin1String("general"))
        return QStringLiteral("General");
    return kind;
}

bool TripGateViewModel::isKnownKind(const QString &kind)
{
    return kind == QLatin1String("cruise") || kind == QLatin1String("road")
        || kind == QLatin1String("general");
}

void TripGateViewModel::ensureSeeded()
{
    if (!m_store || hasTrips())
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
    if (!m_store) {
        m_gateResolved = true;
        emit gateChanged();
        return;
    }

    const QString last = m_store->lastTripId();
    if (!last.isEmpty() && !m_store->find(last).id.isEmpty()) {
        setActiveTripId(last);
        m_gateResolved = true;
        emit gateChanged();
        return;
    }

    const QVector<TripCatalogEntry> all = m_store->trips();
    if (all.size() == 1) {
        setActiveTripId(all.first().id);
        m_gateResolved = true;
        emit gateChanged();
        return;
    }

    m_gateResolved = true;
    if (all.size() > 1) {
        m_selectOpen = true;
    }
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
    m_selectOpen = false;
    m_aboutOpen = false;
    m_createOpen = true;
    emit gateChanged();
}

void TripGateViewModel::openAbout()
{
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
    if (!m_selectOpen && !m_createOpen && !m_aboutOpen)
        return;
    m_selectOpen = false;
    m_createOpen = false;
    m_aboutOpen = false;
    emit gateChanged();
}

QString TripGateViewModel::versionLine() const
{
    QString ver = QCoreApplication::applicationVersion().trimmed();
#ifdef TP_APP_VERSION
    if (ver.isEmpty())
        ver = QString::fromUtf8(TP_APP_VERSION);
#endif
    if (ver.isEmpty())
        ver = QStringLiteral("0.0.0");
    return QStringLiteral("Version ") + ver;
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
    trip.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    trip.name = trimmed;
    trip.kind = kind;
    trip.start = QDate::fromString(startIso, Qt::ISODate);
    trip.end = QDate::fromString(endIso, Qt::ISODate);
    m_store->saveTrip(trip);
    setActiveTripId(trip.id);
    m_gateResolved = true;
    closeSheets();
    emit gateChanged();
    return trip.id;
}

void TripGateViewModel::reloadModel()
{
    m_model.setRows(m_store ? m_store->trips() : QVector<TripCatalogEntry>{});
    emit tripsChanged();
    emit gateChanged();
}

void TripGateViewModel::setActiveTripId(const QString &id)
{
    if (m_activeTripId == id)
        return;
    m_activeTripId = id;
    if (m_store)
        m_store->setLastTripId(id);
    emit activeTripChanged();
    emit tripActivated(id);
}
