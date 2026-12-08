#pragma once

#include "IClock.h"
#include "TravelItemsRemote.h"

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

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
    QString travelerId{QStringLiteral("all")}; // "all", "kelby", "jill", "clint", "dawnell"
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
    /// The day-identity channel the session already holds. A create reads its scope.
    static void followIdentity(AssetChannel *identity);
    /// Drops the channel when it is the one `followIdentity` stored.
    static void unfollowIdentity(AssetChannel *identity);
    /// Last-good day calendar. Empty uses the session's days directory.
    void setIdentityCacheRoot(const QString &root);

    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }

    QVector<TravelItem> items() const { return m_items; }
    QVector<TravelItem> itemsForDate(const QString &date, const QString &travelerId = QString(), bool includeAll = true) const;

    TravelItem findItem(const QString &id) const;
    void saveItem(const TravelItem &item);
    void removeItem(const QString &id);
    void clear();

    void refreshRemote();
    bool isSyncing() const { return m_isSyncing; }
    QString lastError() const { return m_lastError; }
    void setStoragePath(const QString &path);
    void setClock(IClock &clock);

signals:
    void itemsChanged();
    void syncStatusChanged(bool isSyncing);
    void syncFailed(const QString &error);
    void lastErrorChanged();

private:
    void loadLocal();
    void saveLocal();
    void pushRemote(const TravelItem &item, bool isNew);
    void deleteRemote(const QString &id);
    QString storagePath() const;

    IClock *m_clock{&systemClock()};
    QVector<TravelItem> m_items;
    std::unique_ptr<QNetworkArtworkTransport> m_transport;
    std::unique_ptr<AssetLoginPool> m_logins;
    TravelItemsRemote m_remote;
    bool m_isSyncing{false};
    QString m_storagePath;
    QString m_identityCacheRoot;
    QString m_activeTripId;
    QString m_lastError;
};
