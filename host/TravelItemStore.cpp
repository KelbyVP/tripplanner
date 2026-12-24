#include "TravelItemStore.h"

#include "AppConfig.h"
#include "AppPaths.h"
#include "AssetChannel.h"
#include "AssetLoginPool.h"
#include "DayIdentityCache.h"
#include "OnboardingService.h"
#include "QNetworkArtworkTransport.h"
#include "TripGateViewModel.h"
#include "conflict/ContestedSheetModel.h"

#include <QDate>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QPointer>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QUrl>

namespace {

AssetChannel *g_identity = nullptr;

QString defaultDayIdentityRoot()
{
    return AppPaths::appData() + QStringLiteral("/days/");
}

QString sanitizeScopeToken(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    QString out;
    out.reserve(trimmed.size());
    bool lastUnderscore = false;
    for (const QChar ch : trimmed) {
        const ushort u = ch.unicode();
        const bool safe = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z')
            || (u >= '0' && u <= '9') || ch == QLatin1Char('.')
            || ch == QLatin1Char('_') || ch == QLatin1Char('-');
        if (safe) {
            out.append(ch);
            lastUnderscore = (ch == QLatin1Char('_'));
        } else if (!lastUnderscore) {
            out.append(QLatin1Char('_'));
            lastUnderscore = true;
        }
    }
    return out.isEmpty() ? QStringLiteral("default") : out;
}

QString scopeOnDay(const DayIdentitySnapshot &snapshot, const QString &itemDate)
{
    const QDate wanted = QDate::fromString(itemDate, Qt::ISODate);
    if (wanted.isValid()) {
        for (const DayIdentityRow &day : snapshot.days) {
            if (day.date == wanted && !day.scope.trimmed().isEmpty())
                return day.scope.trimmed();
        }
    }
    if (snapshot.liveDate.isValid()) {
        for (const DayIdentityRow &day : snapshot.days) {
            if (day.date == snapshot.liveDate && !day.scope.trimmed().isEmpty())
                return day.scope.trimmed();
        }
    }
    for (const DayIdentityRow &day : snapshot.days) {
        if (!day.scope.trimmed().isEmpty())
            return day.scope.trimmed();
    }
    return {};
}

QString heldIdentityScope(const QString &cacheRoot, const QString &itemDate)
{
    if (g_identity) {
        const QString live = scopeOnDay(g_identity->identitySnapshot(), itemDate);
        if (!live.isEmpty())
            return live;
    }
    const QString root = cacheRoot.isEmpty() ? defaultDayIdentityRoot() : cacheRoot;
    if (root.isEmpty())
        return {};
    DayIdentitySnapshot snapshot;
    if (!DayIdentityCache(root).read(&snapshot))
        return {};
    return scopeOnDay(snapshot, itemDate);
}

QString generateRandomId()
{
    static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    QString result;
    result.reserve(15);
    for (int i = 0; i < 15; ++i) {
        const int idx = QRandomGenerator::global()->bounded(static_cast<int>(sizeof(chars) - 1));
        result.append(QLatin1Char(chars[idx]));
    }
    return result;
}

QJsonArray setToJsonArray(const QSet<QString> &set)
{
    QStringList sorted = set.values();
    sorted.sort();
    return QJsonArray::fromStringList(sorted);
}

QSet<QString> jsonArrayToSet(const QJsonArray &arr)
{
    QSet<QString> out;
    for (const QJsonValue &v : arr) {
        const QString s = v.toString().trimmed();
        if (!s.isEmpty())
            out.insert(s);
    }
    return out;
}

} // namespace

QJsonObject TravelItem::data() const
{
    const QJsonDocument doc = QJsonDocument::fromJson(dataJson.toUtf8());
    return doc.isObject() ? doc.object() : QJsonObject();
}

void TravelItem::setData(const QJsonObject &obj)
{
    dataJson = QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QJsonObject TravelItem::toJson() const
{
    QJsonObject obj;
    obj[QStringLiteral("id")] = id;
    obj[QStringLiteral("trip")] = tripId;
    if (!scope.isEmpty())
        obj[QStringLiteral("scope")] = scope;
    obj[QStringLiteral("item_type")] = itemType;
    obj[QStringLiteral("date")] = date;
    if (!endDate.isEmpty())
        obj[QStringLiteral("endDate")] = endDate;
    obj[QStringLiteral("traveler_id")] = travelerId;
    obj[QStringLiteral("author_id")] = authorId;
    obj[QStringLiteral("title")] = title;
    obj[QStringLiteral("details")] = details;
    obj[QStringLiteral("data_json")] = dataJson;
    if (updated.isValid())
        obj[QStringLiteral("updated")] = updated.toUTC().toString(Qt::ISODateWithMs);
    return obj;
}

TravelItem TravelItem::fromJson(const QJsonObject &obj)
{
    TravelItem item;
    item.id = obj.value(QStringLiteral("id")).toString();
    QString trip = obj.value(QStringLiteral("trip")).toString();
    if (trip.isEmpty())
        trip = obj.value(QStringLiteral("trip_id")).toString();
    item.tripId = trip.isEmpty() ? QStringLiteral("escape-2026") : trip;
    item.scope = obj.value(QStringLiteral("scope")).toString();
    item.itemType = obj.value(QStringLiteral("item_type")).toString();
    item.date = obj.value(QStringLiteral("date")).toString();
    item.endDate = obj.value(QStringLiteral("endDate")).toString();
    item.travelerId = obj.value(QStringLiteral("traveler_id")).toString(QStringLiteral("all"));
    item.authorId = obj.value(QStringLiteral("author_id")).toString();
    item.title = obj.value(QStringLiteral("title")).toString();
    item.details = obj.value(QStringLiteral("details")).toString();
    item.dataJson = obj.value(QStringLiteral("data_json")).toString();
    const QString updatedStr = obj.value(QStringLiteral("updated")).toString();
    if (!updatedStr.isEmpty())
        item.updated = QDateTime::fromString(updatedStr, Qt::ISODateWithMs);
    return item;
}

TravelItemStore *TravelItemStore::instance()
{
    static TravelItemStore *s_instance = nullptr;
    if (!s_instance)
        s_instance = new TravelItemStore();
    return s_instance;
}

void TravelItemStore::followIdentity(AssetChannel *identity)
{
    g_identity = identity;
}

void TravelItemStore::unfollowIdentity(AssetChannel *identity)
{
    if (g_identity == identity)
        g_identity = nullptr;
}

void TravelItemStore::setIdentityCacheRoot(const QString &root)
{
    m_identityCacheRoot = root.trimmed();
}

void TravelItemStore::setScopeId(const QString &scopeId)
{
    const QString normalized = sanitizeScopeToken(scopeId);
    if (m_scopeId == normalized)
        return;
    m_scopeId = normalized;
    loadLocal();
    emit itemsChanged();
}

void TravelItemStore::configureEndpoint(const QString &baseUrl, const QString &deviceId)
{
    const QString trimmedUrl = baseUrl.trimmed();
    const QString trimmedDev = deviceId.trimmed();
    if (!trimmedDev.isEmpty()) {
        if (m_transport)
            m_transport->setDeviceId(trimmedDev);
        m_remote.setDeviceId(trimmedDev);
    }
    if (!trimmedUrl.isEmpty() && m_remote.baseUrl() != trimmedUrl)
        m_remote.setBaseUrl(trimmedUrl);
}

void TravelItemStore::setActiveTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (m_activeTripId == trimmed)
        return;
    m_activeTripId = trimmed;
    if (!trimmed.isEmpty())
        m_remote.setTripId(trimmed);
    emit itemsChanged();
}

void TravelItemStore::setTripScopeResolver(std::function<QString(const QString &tripId)> fn)
{
    m_tripScopeResolver = std::move(fn);
}

TravelItemStore::TravelItemStore(QObject *parent)
    : QObject(parent)
{
    m_transport = std::make_unique<QNetworkArtworkTransport>();
    m_logins = std::make_unique<AssetLoginPool>();
    const QString storedDev = OnboardingService::storedDeviceId();
    if (!storedDev.isEmpty())
        m_transport->setDeviceId(storedDev);
    m_remote.setTransport(m_transport.get());
    if (!storedDev.isEmpty())
        m_remote.setDeviceId(storedDev);
    m_remote.setLoginPool(m_logins.get());
    m_remote.setBearerFallback([] {
        if (OnboardingService *svc = OnboardingService::instance())
            return svc->authToken();
        return QString();
    });
    m_remote.setIdentityScope([this](const QString &date) {
        const QString dayScope = heldIdentityScope(m_identityCacheRoot, date);
        if (!dayScope.isEmpty())
            return dayScope;
        const QString openTripId = m_remote.tripId();
        if (!openTripId.isEmpty() && m_tripScopeResolver) {
            const QString tripScope = m_tripScopeResolver(openTripId).trimmed();
            if (!tripScope.isEmpty())
                return tripScope;
        }
        if (OnboardingService *svc = OnboardingService::instance())
            return svc->homeScopeId();
        return QString();
    });
    const AppConfig config = AppConfig::fromEnvironment();
    if (!config.travelSyncUrl.isEmpty())
        m_remote.setRecordsUrlOverride(config.travelSyncUrl);

    QString resolvedUrl = config.url;
    if (resolvedUrl.isEmpty() && config.travelSyncUrl.isEmpty()) {
        if (OnboardingService *svc = OnboardingService::instance()) {
            if (svc->hasToken() || svc->hasExplicitServerUrl())
                resolvedUrl = svc->effectiveServerUrl(config.url);
        }
    }
    m_remote.setBaseUrl(resolvedUrl);

    QString email = config.artworkEmail;
    if (email.isEmpty())
        email = QStringLiteral("artwork-client@tripplanner.local");
    m_remote.setIdentity(email, config.artworkPassword);
    if (!config.scopeId.isEmpty())
        m_remote.setScopeId(config.scopeId);
    const QString trip = config.tripId;
    if (!trip.isEmpty()) {
        m_activeTripId = trip;
        m_remote.setTripId(trip);
    }
    loadLocal();
    refreshRemote();
}

TravelItemStore::~TravelItemStore() = default;

void TravelItemStore::setStoragePath(const QString &path)
{
    m_storagePath = path;
    loadLocal();
}

void TravelItemStore::setClock(IClock &clock)
{
    m_clock = &clock;
}

QString TravelItemStore::storagePath() const
{
    const bool customScope = !m_scopeId.isEmpty() && m_scopeId != QLatin1String("default");
    if (!m_storagePath.isEmpty()) {
        if (!customScope)
            return m_storagePath;
        const QFileInfo fi(m_storagePath);
        if (fi.isDir())
            return m_storagePath;
        const QString suffix = fi.suffix();
        const QString baseName = fi.completeBaseName();
        const QString fileName = suffix.isEmpty()
            ? (baseName + QLatin1Char('_') + m_scopeId)
            : (baseName + QLatin1Char('_') + m_scopeId + QLatin1Char('.') + suffix);
        return fi.dir().filePath(fileName);
    }
    QString dir = AppPaths::appData();
    if (dir.isEmpty())
        dir = QStringLiteral(".");
    QDir().mkpath(dir);
    const QString fileName = customScope
        ? QStringLiteral("travel_items_%1.json").arg(m_scopeId)
        : QStringLiteral("travel_items.json");
    return QDir(dir).filePath(fileName);
}

namespace {

QJsonObject travelComparable(const TravelItem &item)
{
    return QJsonObject{
        {QStringLiteral("title"), item.title},
        {QStringLiteral("details"), item.details},
        {QStringLiteral("date"), item.date},
        {QStringLiteral("end_date"), item.endDate},
        {QStringLiteral("item_type"), item.itemType},
        {QStringLiteral("traveler_id"), item.travelerId},
        {QStringLiteral("author_id"), item.authorId},
        {QStringLiteral("data_json"), item.dataJson},
        {QStringLiteral("trip"), item.tripId},
        {QStringLiteral("scope"), item.scope},
    };
}

bool travelContentDiffers(const TravelItem &local, const TravelItem &remote)
{
    return travelComparable(local) != travelComparable(remote);
}

void reportTravelConflict(const TravelItem &local, const TravelItem &remote,
                          const QJsonObject &rawRemote)
{
    ContestedSheetModel *sheet = ContestedSheetModel::installed();
    if (!sheet)
        return;

    const QJsonObject localComp = travelComparable(local);
    const QJsonObject remoteComp = travelComparable(remote);
    QSet<QString> keys;
    for (auto it = localComp.constBegin(); it != localComp.constEnd(); ++it)
        keys.insert(it.key());
    for (auto it = remoteComp.constBegin(); it != remoteComp.constEnd(); ++it)
        keys.insert(it.key());

    QStringList contested;
    QJsonArray conflicts;
    const QString entityRef = QStringLiteral("trip_items/") + local.id;
    QString remoteBy = rawRemote.value(QStringLiteral("updated_by")).toString().trimmed();
    if (remoteBy.isEmpty())
        remoteBy = QStringLiteral("co-traveler");
    const QString localAt = local.updated.isValid()
        ? local.updated.toUTC().toString(Qt::ISODateWithMs)
        : QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    const QString remoteAt = rawRemote.value(QStringLiteral("updated")).toString();

    for (const QString &field : keys) {
        const QJsonValue localVal = localComp.value(field);
        const QJsonValue remoteVal = remoteComp.value(field);
        if (localVal == remoteVal)
            continue;
        contested.append(field);
        QJsonObject vLocal;
        vLocal.insert(QStringLiteral("field"), field);
        vLocal.insert(QStringLiteral("by"), QStringLiteral("this device"));
        vLocal.insert(QStringLiteral("at"), localAt);
        vLocal.insert(QStringLiteral("value"), localVal);
        QJsonObject vRemote;
        vRemote.insert(QStringLiteral("field"), field);
        vRemote.insert(QStringLiteral("by"), remoteBy);
        vRemote.insert(QStringLiteral("at"), remoteAt);
        vRemote.insert(QStringLiteral("value"), remoteVal);
        QJsonObject row;
        row.insert(QStringLiteral("entity_ref"), entityRef);
        row.insert(QStringLiteral("field"), field);
        row.insert(QStringLiteral("resolution"), QString());
        row.insert(QStringLiteral("versions"), QJsonArray{vLocal, vRemote});
        conflicts.append(row);
    }
    if (contested.isEmpty())
        return;
    contested.sort();
    QJsonObject sheetRow = localComp;
    sheetRow.insert(QStringLiteral("id"), local.id);
    sheetRow.insert(QStringLiteral("contested_fields"), QJsonArray::fromStringList(contested));
    sheet->load(QStringLiteral("trip_items"), sheetRow, conflicts);
}

void reportTravelDeletionConflict(const TravelItem &local)
{
    ContestedSheetModel *sheet = ContestedSheetModel::installed();
    if (!sheet)
        return;

    const QString localAt = local.updated.isValid()
        ? local.updated.toUTC().toString(Qt::ISODateWithMs)
        : QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    const QString remoteAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    QJsonObject vLocal;
    vLocal.insert(QStringLiteral("field"), QStringLiteral("__deleted"));
    vLocal.insert(QStringLiteral("by"), QStringLiteral("this device"));
    vLocal.insert(QStringLiteral("at"), localAt);
    vLocal.insert(QStringLiteral("value"), false);
    QJsonObject vRemote;
    vRemote.insert(QStringLiteral("field"), QStringLiteral("__deleted"));
    vRemote.insert(QStringLiteral("by"), QStringLiteral("server"));
    vRemote.insert(QStringLiteral("at"), remoteAt);
    vRemote.insert(QStringLiteral("value"), true);
    QJsonObject conflictRow;
    conflictRow.insert(QStringLiteral("entity_ref"), QStringLiteral("trip_items/") + local.id);
    conflictRow.insert(QStringLiteral("field"), QStringLiteral("__deleted"));
    conflictRow.insert(QStringLiteral("resolution"), QString());
    conflictRow.insert(QStringLiteral("versions"), QJsonArray{vLocal, vRemote});

    QJsonObject sheetRow = travelComparable(local);
    sheetRow.insert(QStringLiteral("id"), local.id);
    sheetRow.insert(QStringLiteral("__deleted"), true);
    sheetRow.insert(QStringLiteral("contested_fields"),
                    QJsonArray{QStringLiteral("__deleted")});
    sheet->load(QStringLiteral("trip_items"), sheetRow, QJsonArray{conflictRow});
}

} // namespace

void TravelItemStore::clear()
{
    m_items.clear();
    m_ackedIds.clear();
    m_dirtyIds.clear();
    m_tombstones.clear();
    m_contestedIds.clear();
    saveLocal();
    emit itemsChanged();
}

void TravelItemStore::loadLocal()
{
    m_items.clear();
    m_ackedIds.clear();
    m_dirtyIds.clear();
    m_tombstones.clear();
    m_contestedIds.clear();

    QFile file(storagePath());
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (doc.isArray()) {
        const QJsonArray arr = doc.array();
        for (const QJsonValue &val : arr) {
            if (val.isObject())
                m_items.append(TravelItem::fromJson(val.toObject()));
        }
        return;
    }
    if (!doc.isObject())
        return;

    const QJsonObject root = doc.object();
    const QJsonArray arr = root.value(QStringLiteral("items")).toArray();
    for (const QJsonValue &val : arr) {
        if (val.isObject())
            m_items.append(TravelItem::fromJson(val.toObject()));
    }
    m_ackedIds = jsonArrayToSet(root.value(QStringLiteral("acked")).toArray());
    m_dirtyIds = jsonArrayToSet(root.value(QStringLiteral("dirty")).toArray());
    m_tombstones = jsonArrayToSet(root.value(QStringLiteral("tombstones")).toArray());
}

void TravelItemStore::saveLocal()
{
    const QString path = storagePath();
    const QFileInfo fi(path);
    if (fi.exists() && fi.isDir())
        return;
    QDir().mkpath(fi.dir().absolutePath());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;

    QJsonArray arr;
    for (const TravelItem &item : m_items)
        arr.append(item.toJson());

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), arr);
    root.insert(QStringLiteral("acked"), setToJsonArray(m_ackedIds));
    root.insert(QStringLiteral("dirty"), setToJsonArray(m_dirtyIds));
    root.insert(QStringLiteral("tombstones"), setToJsonArray(m_tombstones));

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return;
    }
    file.commit();
}

QVector<TravelItem> TravelItemStore::itemsForDate(const QString &date, const QString &travelerId,
                                                  bool includeAll) const
{
    QVector<TravelItem> result;
    for (const TravelItem &item : m_items) {
        if (!m_activeTripId.isEmpty() && !item.tripId.isEmpty() && item.tripId != m_activeTripId)
            continue;
        bool dateMatches = false;
        if (item.date == date) {
            dateMatches = true;
        } else if (!item.endDate.isEmpty() && item.date <= date && date <= item.endDate) {
            dateMatches = true;
        }
        if (!dateMatches)
            continue;

        if (travelerId.isEmpty() || travelerId == QStringLiteral("all")) {
            result.append(item);
        } else {
            if (item.travelerId == travelerId) {
                result.append(item);
            } else if (includeAll && item.travelerId == QStringLiteral("all")) {
                result.append(item);
            }
        }
    }
    return result;
}

TravelItem TravelItemStore::findItem(const QString &id) const
{
    for (const TravelItem &item : m_items) {
        if (item.id == id)
            return item;
    }
    return TravelItem();
}

void TravelItemStore::saveItem(const TravelItem &newItem)
{
    TravelItem item = newItem;
    if (!m_activeTripId.isEmpty()
        && (item.tripId.isEmpty() || item.tripId == QLatin1String("escape-2026"))) {
        item.tripId = m_activeTripId;
    }
    if (item.id.isEmpty())
        item.id = generateRandomId();
    item.updated = m_clock->utcNow();

    int foundIdx = -1;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == item.id) {
            foundIdx = i;
            break;
        }
    }

    if (foundIdx >= 0)
        m_items[foundIdx] = item;
    else
        m_items.append(item);

    m_dirtyIds.insert(item.id);
    m_tombstones.remove(item.id);
    const bool isNew = !m_ackedIds.contains(item.id);

    saveLocal();
    emit itemsChanged();
    pushRemote(item, isNew);
}

void TravelItemStore::removeItem(const QString &id)
{
    int foundIdx = -1;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == id) {
            foundIdx = i;
            break;
        }
    }
    if (foundIdx >= 0) {
        m_items.removeAt(foundIdx);
        m_dirtyIds.remove(id);
        m_tombstones.insert(id);
        saveLocal();
        emit itemsChanged();
        deleteRemote(id);
    }
}

void TravelItemStore::flushPending()
{
    if (!m_remote.hasEndpoint())
        return;

    const QStringList tombs = m_tombstones.values();
    for (const QString &id : tombs) {
        if (!m_deleteInFlight.contains(id))
            deleteRemote(id);
    }

    const QVector<TravelItem> snapshot = m_items;
    for (const TravelItem &item : snapshot) {
        if (!m_dirtyIds.contains(item.id) || m_pushInFlight.contains(item.id))
            continue;
        pushRemote(item, !m_ackedIds.contains(item.id));
    }
}

void TravelItemStore::pushRemote(const TravelItem &item, bool isNew)
{
    if (!m_remote.hasEndpoint())
        return;
    if (m_pushInFlight.contains(item.id))
        return;

    if (m_contestedIds.contains(item.id))
        return;

    m_pushInFlight.insert(item.id);
    const QString itemId = item.id;
    const QDateTime sentUpdated = item.updated;
    const QPointer<TravelItemStore> self(this);
    m_remote.push(item.toJson(), itemId, isNew,
                  [self, itemId, isNew, sentUpdated](bool ok, const QString &error) {
                      if (!self)
                          return;
                      self->m_pushInFlight.remove(itemId);
                      if (ok) {
                          self->m_ackedIds.insert(itemId);
                          const TravelItem current = self->findItem(itemId);
                          if (!current.id.isEmpty() && current.updated == sentUpdated)
                              self->m_dirtyIds.remove(itemId);
                          self->saveLocal();
                          if (!current.id.isEmpty() && self->m_dirtyIds.contains(itemId))
                              self->pushRemote(current, false);
                          return;
                      }
                      if (isNew && error == QLatin1String("HTTP 400")) {
                          self->m_ackedIds.insert(itemId);
                          self->saveLocal();
                          const TravelItem current = self->findItem(itemId);
                          if (!current.id.isEmpty()) {
                              self->pushRemote(current, false);
                              return;
                          }
                      }
                      self->m_lastError = QStringLiteral("Remote save failed: %1").arg(error);
                      qWarning() << "[TravelItemStore]" << self->m_lastError;
                      emit self->syncFailed(self->m_lastError);
                      emit self->lastErrorChanged();
                      const TravelItem current = self->findItem(itemId);
                      if (!current.id.isEmpty() && current.updated != sentUpdated
                          && self->m_dirtyIds.contains(itemId)) {
                          self->pushRemote(current, !self->m_ackedIds.contains(itemId));
                      }
                  });
}

void TravelItemStore::deleteRemote(const QString &id)
{
    if (!m_remote.hasEndpoint())
        return;
    if (m_deleteInFlight.contains(id))
        return;

    m_deleteInFlight.insert(id);
    const QPointer<TravelItemStore> self(this);
    m_remote.remove(id, [self, id](bool ok, const QString &error) {
        if (!self)
            return;
        self->m_deleteInFlight.remove(id);
        if (ok || error == QLatin1String("HTTP 404")) {
            self->m_tombstones.remove(id);
            self->m_ackedIds.remove(id);
            self->saveLocal();
            return;
        }
        self->m_lastError = QStringLiteral("Remote delete failed: %1").arg(error);
        qWarning() << "[TravelItemStore]" << self->m_lastError;
        emit self->syncFailed(self->m_lastError);
        emit self->lastErrorChanged();
    });
}

void TravelItemStore::refreshRemote()
{
    if (!m_remote.hasEndpoint())
        return;

    m_isSyncing = true;
    emit syncStatusChanged(true);

    QSet<QString> preRefreshCleanAcked;
    const QString refreshedTrip = m_remote.tripId();
    for (const TravelItem &item : m_items) {
        if (!item.id.isEmpty() && m_ackedIds.contains(item.id)
            && !m_dirtyIds.contains(item.id) && !m_tombstones.contains(item.id)) {
            if (refreshedTrip.isEmpty() || item.tripId.isEmpty() || item.tripId == refreshedTrip)
                preRefreshCleanAcked.insert(item.id);
        }
    }

    const QPointer<TravelItemStore> self(this);
    m_remote.refresh([self, preRefreshCleanAcked, refreshedTrip](
                         bool ok, const QString &error, const QJsonArray &remoteItems) {
        if (!self)
            return;
        self->m_isSyncing = false;
        emit self->syncStatusChanged(false);

        if (!ok) {
            if (error == QStringLiteral("invalid JSON payload"))
                self->m_lastError = QStringLiteral("Sync failed: invalid JSON payload");
            else
                self->m_lastError = QStringLiteral("Sync failed: %1").arg(error);
            qWarning() << "[TravelItemStore]" << self->m_lastError;
            emit self->syncFailed(self->m_lastError);
            emit self->lastErrorChanged();
            return;
        }

        bool changed = false;
        bool marksChanged = false;
        QSet<QString> seenRemoteIds;
        for (const QJsonValue &val : remoteItems) {
            if (!val.isObject())
                continue;
            const TravelItem remote = TravelItem::fromJson(val.toObject());
            if (remote.id.isEmpty())
                continue;
            seenRemoteIds.insert(remote.id);

            if (self->m_tombstones.contains(remote.id)) {
                self->deleteRemote(remote.id);
                continue;
            }

            int localIdx = -1;
            for (int i = 0; i < self->m_items.size(); ++i) {
                if (self->m_items[i].id == remote.id) {
                    localIdx = i;
                    break;
                }
            }

            if (localIdx >= 0) {
                const TravelItem &local = self->m_items.at(localIdx);
                // A dirty local booking and a different remote copy are both
                // kept. Replacing the local row here was silent last-write-wins.
                if (self->m_dirtyIds.contains(remote.id) && travelContentDiffers(local, remote)) {
                    self->m_contestedIds.insert(remote.id);
                    reportTravelConflict(local, remote, val.toObject());
                    continue;
                }
                self->m_contestedIds.remove(remote.id);
                if (!self->m_ackedIds.contains(remote.id)) {
                    self->m_ackedIds.insert(remote.id);
                    marksChanged = true;
                }
                if (remote.updated.isValid()
                    && (!local.updated.isValid()
                        || remote.updated > local.updated)) {
                    self->m_items[localIdx] = remote;
                    if (self->m_dirtyIds.remove(remote.id))
                        marksChanged = true;
                    changed = true;
                }
            } else {
                self->m_items.append(remote);
                self->m_ackedIds.insert(remote.id);
                changed = true;
            }
        }

        for (int i = self->m_items.size() - 1; i >= 0; --i) {
            const TravelItem &local = self->m_items.at(i);
            const QString id = local.id;
            if (id.isEmpty() || seenRemoteIds.contains(id))
                continue;
            if (!refreshedTrip.isEmpty() && !local.tripId.isEmpty()
                && local.tripId != refreshedTrip) {
                continue;
            }
            if (self->m_tombstones.contains(id) || !self->m_ackedIds.contains(id))
                continue;
            if (self->m_dirtyIds.contains(id)) {
                if (!self->m_contestedIds.contains(id)) {
                    self->m_contestedIds.insert(id);
                    reportTravelDeletionConflict(local);
                }
                continue;
            }
            if (!preRefreshCleanAcked.contains(id))
                continue;
            self->m_items.removeAt(i);
            self->m_ackedIds.remove(id);
            changed = true;
        }

        if (changed || marksChanged)
            self->saveLocal();
        if (changed)
            emit self->itemsChanged();
        self->flushPending();
    });
}
