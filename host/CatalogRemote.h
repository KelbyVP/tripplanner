#pragma once

#include "DayEventStore.h"
#include "ExpenseStore.h"
#include "IAssetTransport.h"
#include "SegmentCatalogStore.h"
#include "TripCatalogStore.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QVariantList>

#include <functional>
#include <memory>

class AssetLoginPool;
class AssetReplyRouter;

class CatalogRemote : public QObject
{
    Q_OBJECT

public:
    explicit CatalogRemote(QObject *parent = nullptr);
    ~CatalogRemote() override;

    void setTransport(IAssetTransport *transport);
    void setLoginPool(AssetLoginPool *pool);
    void setBaseUrl(const QString &baseUrl);
    void setIdentity(const QString &email, const QString &password);
    void setBearerFallback(std::function<QString()> fn);
    void setScopeFallback(std::function<QString()> fn);
    void setPersonalScopeHint(std::function<QString()> fn);

    void setActiveWriteScope(const QString &scopeId);
    QString activeWriteScope() const { return m_activeWriteScopeId; }
    QString tripScopeFor(const QString &tripId) const;
    QVariantList availableScopes() const { return m_availableScopes; }

    void bindStores(TripCatalogStore *trips, SegmentCatalogStore *segments,
                    DayEventStore *events, ExpenseStore *expenses = nullptr);

    bool hasEndpoint() const;
    bool isApplyingRemote() const { return m_applyingRemote; }

    void pushTrip(const TripCatalogEntry &trip,
                  std::function<void(bool ok, const QString &error)> done = {});
    void pushSegment(const SegmentCatalogEntry &segment,
                     std::function<void(bool ok, const QString &error)> done = {});
    void pushDayEvent(const DayEventEntry &event,
                      std::function<void(bool ok, const QString &error)> done = {});
    void deleteRemoteOccasion(const QString &occasionId,
                              std::function<void(bool ok, const QString &error)> done = {});
    void pushExpense(const ExpenseEntry &expense,
                     std::function<void(bool ok, const QString &error)> done = {});
    void deleteRemoteExpense(const QString &expenseId,
                             std::function<void(bool ok, const QString &error)> done = {});
    void refresh(std::function<void(bool ok, const QString &error)> done = {});

signals:
    void availableScopesChanged();

private:
    void withAuthAndScope(
        const QString &forTripId,
        std::function<void(const QString &bearer, const QString &scopeId,
                           bool ok, const QString &error)> next);
    void withAuth(
        std::function<void(const QString &bearer, bool ok, const QString &error)> next);
    void ensureDayRecord(const QString &bearer, const QString &scopeId,
                         const QString &tripId, const QDate &date,
                         std::function<void(const QString &dayId, const QString &error)> next);
    void syncStoreSnapshots();
    void pushOutstanding();
    void pushOutstandingTrips();
    void pushOutstandingSegments();
    void pushOutstandingEvents();
    void pushOutstandingExpenses();
    bool isContestedHold(const QString &key, int currentGen) const;
    bool checkPatchConflict(const QString &collection, const QString &key,
                            const QString &id, int currentGen,
                            const QString &baselineUpdated,
                            const QJsonObject &localComparable);
    void notePullConflict(const QString &collection, const QString &key,
                          const QString &id, int currentGen,
                          const QString &remoteUpdated,
                          const QJsonObject &localComparable,
                          const QJsonObject &remoteComparable,
                          const QJsonObject &rawRemote);
    void noteDeletionConflict(const QString &collection, const QString &key,
                              const QString &id, int currentGen);
    void sendTrip(const TripCatalogEntry &trip, bool update, int generation,
                  std::function<void(bool ok, const QString &error)> done = {});
    void sendSegment(const SegmentCatalogEntry &segment, bool update, int generation,
                     std::function<void(bool ok, const QString &error)> done = {});
    void sendEvent(const DayEventEntry &event, bool update, int generation,
                   std::function<void(bool ok, const QString &error)> done = {});
    void sendExpense(const ExpenseEntry &expense, bool update, int generation,
                     std::function<void(bool ok, const QString &error)> done = {});
    void deleteRemoteTrip(const QString &tripId,
                          std::function<void(bool ok, const QString &error)> done = {});
    void deleteRemoteSegment(const QString &segmentId,
                             std::function<void(bool ok, const QString &error)> done = {});

    std::unique_ptr<AssetReplyRouter> m_router;
    AssetLoginPool *m_pool{nullptr};
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_activeWriteScopeId;
    QString m_cachedScopeId;
    QString m_refreshedBearer;
    QVariantList m_availableScopes;
    QHash<QString, QString> m_tripScopeByTripId;
    QHash<QString, int> m_contestedGeneration;
    QHash<QString, QString> m_lastSeenRemoteUpdated;
    QHash<QString, QJsonObject> m_lastSeenRemoteComparable;
    QHash<QString, QJsonObject> m_lastSeenRemoteRaw;
    std::function<QString()> m_bearerFallback;
    std::function<QString()> m_scopeFallback;
    std::function<QString()> m_personalScopeHint;

    TripCatalogStore *m_trips{nullptr};
    SegmentCatalogStore *m_segments{nullptr};
    DayEventStore *m_events{nullptr};
    ExpenseStore *m_expenses{nullptr};
    QSet<QString> m_knownTripIds;
    QSet<QString> m_knownSegmentIds;
    QSet<QString> m_knownEventIds;
    QSet<QString> m_knownExpenseIds;
    QString m_knownTripScope;
    QString m_knownSegmentScope;
    QString m_knownEventScope;
    QString m_knownExpenseScope;
    bool m_applyingRemote{false};
    QSet<QString> m_syncInFlight;
};
