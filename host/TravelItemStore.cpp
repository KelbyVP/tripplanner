#include "TravelItemStore.h"

#include "AppConfig.h"
#include "AssetChannel.h"
#include "AssetLoginPool.h"
#include "DayIdentityCache.h"
#include "OnboardingService.h"
#include "QNetworkArtworkTransport.h"
#include "TripGateViewModel.h"
#include <QSet>

#include <QDate>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QPointer>
#include <QRandomGenerator>
#include "AppPaths.h"
#include <QUrl>

namespace {

AssetChannel *g_identity = nullptr;

QString defaultDayIdentityRoot()
{
    // Same directory ArtworkSession gives the day-identity channel.
    return AppPaths::appData()
        + QStringLiteral("/days/");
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
        int idx = QRandomGenerator::global()->bounded(static_cast<int>(sizeof(chars) - 1));
        result.append(QLatin1Char(chars[idx]));
    }
    return result;
}

} // namespace

QJsonObject TravelItem::data() const
{
    QJsonDocument doc = QJsonDocument::fromJson(dataJson.toUtf8());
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
    QString updatedStr = obj.value(QStringLiteral("updated")).toString();
    if (!updatedStr.isEmpty())
        item.updated = QDateTime::fromString(updatedStr, Qt::ISODateWithMs);
    return item;
}

TravelItemStore *TravelItemStore::instance()
{
    static TravelItemStore *s_instance = nullptr;
    if (!s_instance) {
        s_instance = new TravelItemStore();
    }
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

TravelItemStore::TravelItemStore(QObject *parent)
    : QObject(parent)
{
    m_transport = std::make_unique<QNetworkArtworkTransport>();
    m_logins = std::make_unique<AssetLoginPool>();
    m_remote.setTransport(m_transport.get());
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
        if (OnboardingService *svc = OnboardingService::instance())
            return svc->homeScopeId();
        return QString();
    });
    const AppConfig config = AppConfig::fromEnvironment();
    if (!config.travelSyncUrl.isEmpty())
        m_remote.setRecordsUrlOverride(config.travelSyncUrl);
    m_remote.setBaseUrl(config.url);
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
    if (!m_storagePath.isEmpty())
        return m_storagePath;
    QString dir = AppPaths::appData();
    if (dir.isEmpty())
        dir = QStringLiteral(".");
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("travel_items.json"));
}

void TravelItemStore::clear()
{
    m_items.clear();
    saveLocal();
    emit itemsChanged();
}

void TravelItemStore::loadLocal()
{
    QFile file(storagePath());
    if (!file.open(QIODevice::ReadOnly))
        return;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray())
        return;

    m_items.clear();
    const QJsonArray arr = doc.array();
    for (const QJsonValue &val : arr) {
        if (val.isObject()) {
            m_items.append(TravelItem::fromJson(val.toObject()));
        }
    }
}

void TravelItemStore::saveLocal()
{
    QFile file(storagePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;

    QJsonArray arr;
    for (const TravelItem &item : m_items) {
        arr.append(item.toJson());
    }
    file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

QVector<TravelItem> TravelItemStore::itemsForDate(const QString &date, const QString &travelerId, bool includeAll) const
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
    bool isNew = false;
    if (item.id.isEmpty()) {
        item.id = generateRandomId();
        isNew = true;
    }
    item.updated = m_clock->utcNow();

    int foundIdx = -1;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == item.id) {
            foundIdx = i;
            break;
        }
    }

    if (foundIdx >= 0) {
        m_items[foundIdx] = item;
    } else {
        m_items.append(item);
        isNew = true;
    }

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
        saveLocal();
        emit itemsChanged();
        deleteRemote(id);
    }
}

void TravelItemStore::pushRemote(const TravelItem &item, bool isNew)
{
    if (!m_remote.hasEndpoint())
        return;
    const QPointer<TravelItemStore> self(this);
    m_remote.push(item.toJson(), item.id, isNew, [self](bool ok, const QString &error) {
        if (!self || ok)
            return;
        self->m_lastError = QStringLiteral("Remote save failed: %1").arg(error);
        qWarning() << "[TravelItemStore]" << self->m_lastError;
        emit self->syncFailed(self->m_lastError);
        emit self->lastErrorChanged();
    });
}

void TravelItemStore::deleteRemote(const QString &id)
{
    if (!m_remote.hasEndpoint())
        return;
    const QPointer<TravelItemStore> self(this);
    m_remote.remove(id, [self](bool ok, const QString &error) {
        if (!self || ok)
            return;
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

    const QPointer<TravelItemStore> self(this);
    m_remote.refresh([self](bool ok, const QString &error, const QJsonArray &remoteItems) {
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
        for (const QJsonValue &val : remoteItems) {
            if (!val.isObject())
                continue;
            TravelItem remote = TravelItem::fromJson(val.toObject());
            if (remote.id.isEmpty())
                continue;

            int localIdx = -1;
            for (int i = 0; i < self->m_items.size(); ++i) {
                if (self->m_items[i].id == remote.id) {
                    localIdx = i;
                    break;
                }
            }

            if (localIdx >= 0) {
                if (remote.updated.isValid()
                    && (!self->m_items[localIdx].updated.isValid()
                        || remote.updated > self->m_items[localIdx].updated)) {
                    self->m_items[localIdx] = remote;
                    changed = true;
                }
            } else {
                self->m_items.append(remote);
                changed = true;
            }
        }

        if (changed) {
            self->saveLocal();
            emit self->itemsChanged();
        }
    });
}
