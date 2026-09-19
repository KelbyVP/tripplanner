#include "TravelItemStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

namespace {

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

static QString baseRemoteUrl()
{
    const QString env = qEnvironmentVariable("TP_TRAVEL_SYNC_URL").trimmed();
    if (!env.isEmpty())
        return env;
    return QStringLiteral("https:") + QStringLiteral("//pb.rock-my-retirement.com/api/collections/trip_items/records");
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
    obj[QStringLiteral("trip_id")] = tripId;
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
    item.tripId = obj.value(QStringLiteral("trip_id")).toString(QStringLiteral("escape-2026"));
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

TravelItemStore::TravelItemStore(QObject *parent)
    : QObject(parent)
{
    loadLocal();
    refreshRemote();
}

void TravelItemStore::setStoragePath(const QString &path)
{
    m_storagePath = path;
    loadLocal();
}

QString TravelItemStore::storagePath() const
{
    if (!m_storagePath.isEmpty())
        return m_storagePath;
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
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
    bool isNew = false;
    if (item.id.isEmpty()) {
        item.id = generateRandomId();
        isNew = true;
    }
    item.updated = QDateTime::currentDateTimeUtc();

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
    QUrl url;
    QNetworkRequest req;
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QJsonObject body = item.toJson();

    QNetworkReply *reply = nullptr;
    if (isNew) {
        url = QUrl(baseRemoteUrl());
        req.setUrl(url);
        QByteArray data = QJsonDocument(body).toJson(QJsonDocument::Compact);
        reply = m_nam.post(req, data);
    } else {
        url = QUrl(baseRemoteUrl() + QStringLiteral("/") + item.id);
        req.setUrl(url);
        QByteArray data = QJsonDocument(body).toJson(QJsonDocument::Compact);
        reply = m_nam.sendCustomRequest(req, "PATCH", data);
    }

    if (reply) {
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                m_lastError = QStringLiteral("Remote save failed: %1").arg(reply->errorString());
                qWarning() << "[TravelItemStore]" << m_lastError;
                emit syncFailed(m_lastError);
                emit lastErrorChanged();
            }
        });
    }
}

void TravelItemStore::deleteRemote(const QString &id)
{
    QUrl url(baseRemoteUrl() + QStringLiteral("/") + id);
    QNetworkRequest req(url);
    QNetworkReply *reply = m_nam.deleteResource(req);
    if (reply) {
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                m_lastError = QStringLiteral("Remote delete failed: %1").arg(reply->errorString());
                qWarning() << "[TravelItemStore]" << m_lastError;
                emit syncFailed(m_lastError);
                emit lastErrorChanged();
            }
        });
    }
}

void TravelItemStore::refreshRemote()
{
    m_isSyncing = true;
    emit syncStatusChanged(true);

    QUrl url(baseRemoteUrl());
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"), QStringLiteral("(trip_id='escape-2026')"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("500"));
    url.setQuery(query);

    QNetworkRequest req(url);
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_isSyncing = false;
        emit syncStatusChanged(false);

        if (reply->error() != QNetworkReply::NoError) {
            m_lastError = QStringLiteral("Sync failed: %1").arg(reply->errorString());
            qWarning() << "[TravelItemStore]" << m_lastError;
            emit syncFailed(m_lastError);
            emit lastErrorChanged();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            m_lastError = QStringLiteral("Sync failed: invalid JSON payload");
            qWarning() << "[TravelItemStore]" << m_lastError;
            emit syncFailed(m_lastError);
            emit lastErrorChanged();
            return;
        }

        QJsonArray remoteItems = doc.object().value(QStringLiteral("items")).toArray();
        bool changed = false;

        for (const QJsonValue &val : remoteItems) {
            if (!val.isObject())
                continue;
            TravelItem remote = TravelItem::fromJson(val.toObject());
            if (remote.id.isEmpty())
                continue;

            int localIdx = -1;
            for (int i = 0; i < m_items.size(); ++i) {
                if (m_items[i].id == remote.id) {
                    localIdx = i;
                    break;
                }
            }

            if (localIdx >= 0) {
                if (remote.updated.isValid() && (!m_items[localIdx].updated.isValid() || remote.updated > m_items[localIdx].updated)) {
                    m_items[localIdx] = remote;
                    changed = true;
                }
            } else {
                m_items.append(remote);
                changed = true;
            }
        }

        if (changed) {
            saveLocal();
            emit itemsChanged();
        }
    });
}
