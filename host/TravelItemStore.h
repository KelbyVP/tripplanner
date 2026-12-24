#pragma once

#include "IClock.h"
#include "TravelItemsRemote.h"

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

#include <functional>
#include <memory>

class AssetChannel;
class QNetworkArtworkTransport;
class AssetLoginPool;

struct TravelItem
{
    QString id;
    QString tripId{QStringLiteral("escape-2026")};
    QString scope;
    QString itemType; // "flight" or "hotel"
    QString date;     // YYYY-MM-DD
    QString endDate;  // YYYY-MM-DD (optional, for hotel checkout)
    QString travelerId{QStringLiteral("all")};
    QString authorId;
    QString title;
    QString details;
    QString dataJson;
    QDateTime updated;

    QJsonObject data() const;
    void setData(const QJsonObject &obj);
    QJsonObject toJson() const;
    static TravelItem fromJson(const QJsonObject &obj);
};

class TravelItemStore : public QObject
{
    Q_OBJECT

public:
    explicit TravelItemStore(QObject *parent = nullptr);
    ~TravelItemStore() override;
    static TravelItemStore *instance();
    static void followIdentity(AssetChannel *identity);
    static void unfollowIdentity(AssetChannel *identity);
    void setIdentityCacheRoot(const QString &root);

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    void configureEndpoint(const QString &baseUrl, const QString &deviceId = QString());

    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }
    void setTripScopeResolver(std::function<QString(const QString &tripId)> fn);

    QVector<TravelItem> items() const { return m_items; }
    QVector<TravelItem> itemsForDate(const QString &date, const QString &travelerId = QString(),
                                     bool includeAll = true) const;

    TravelItem findItem(const QString &id) const;
    void saveItem(const TravelItem &item);
    void removeItem(const QString &id);
    void clear();

    void refreshRemote();
    bool isSyncing() const { return m_isSyncing; }
    QString lastError() const { return m_lastError; }
    void setStoragePath(const QString &path);
    void setClock(IClock &clock);

    bool isItemAcked(const QString &id) const { return m_ackedIds.contains(id); }
    bool isItemDirty(const QString &id) const { return m_dirtyIds.contains(id); }
    bool isItemTombstoned(const QString &id) const { return m_tombstones.contains(id); }

signals:
    void itemsChanged();
    void syncStatusChanged(bool isSyncing);
    void syncFailed(const QString &error);
    void lastErrorChanged();

private:
    void loadLocal();
    void saveLocal();
    void flushPending();
    void pushRemote(const TravelItem &item, bool isNew);
    void deleteRemote(const QString &id);
    QString storagePath() const;

    IClock *m_clock{&systemClock()};
    QVector<TravelItem> m_items;
    QSet<QString> m_ackedIds;
    QSet<QString> m_dirtyIds;
    QSet<QString> m_tombstones;
    QSet<QString> m_contestedIds;
    QSet<QString> m_pushInFlight;
    QSet<QString> m_deleteInFlight;
    std::unique_ptr<QNetworkArtworkTransport> m_transport;
    std::unique_ptr<AssetLoginPool> m_logins;
    TravelItemsRemote m_remote;
    bool m_isSyncing{false};
    QString m_scopeId{QStringLiteral("default")};
    QString m_storagePath;
    QString m_identityCacheRoot;
    QString m_activeTripId;
    std::function<QString(const QString &)> m_tripScopeResolver;
    QString m_lastError;
};
