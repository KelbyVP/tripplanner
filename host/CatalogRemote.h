#pragma once

#include "DayEventStore.h"
#include "ExpenseStore.h"
#include "IAssetTransport.h"
#include "SegmentCatalogStore.h"
#include "TripCatalogStore.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>

#include <functional>
#include <memory>

class AssetLoginPool;
class AssetReplyRouter;

/// Bidirectional PocketBase sync for traveler-created trips, Plan segments,
/// and Today diary events (`trips`, `segments`, `days`, `occasions`).
///
/// Authenticates via either `AssetLoginPool` (email/password) or the onboarded
/// traveler's persisted JWT (`bearerFallback`), and resolves the target scope
/// from `scopeFallback` (`OnboardingService::homeScopeId()`) or the caller's
/// first editable `scopes` row.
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

private:
    void withAuthAndScope(
        std::function<void(const QString &bearer, const QString &scopeId,
                           bool ok, const QString &error)> next);
    void withAuth(
        std::function<void(const QString &bearer, bool ok, const QString &error)> next);
    void ensureDayRecord(const QString &bearer, const QString &scopeId,
                         const QString &tripId, const QDate &date,
                         std::function<void(const QString &dayId, const QString &error)> next);
    void syncStoreSnapshots();

    std::unique_ptr<AssetReplyRouter> m_router;
    AssetLoginPool *m_pool{nullptr};
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_cachedScopeId;
    std::function<QString()> m_bearerFallback;
    std::function<QString()> m_scopeFallback;

    TripCatalogStore *m_trips{nullptr};
    SegmentCatalogStore *m_segments{nullptr};
    DayEventStore *m_events{nullptr};
    ExpenseStore *m_expenses{nullptr};
    QSet<QString> m_knownTripIds;
    QSet<QString> m_knownSegmentIds;
    QSet<QString> m_knownEventIds;
    QSet<QString> m_knownExpenseIds;
    /// Scope each set above was snapshotted from. A `setScopeId` reload changes
    /// the store's scope, which is not a user delete; comparing these keeps the
    /// reload path from pushing or deleting remote rows.
    QString m_knownTripScope;
    QString m_knownSegmentScope;
    QString m_knownEventScope;
    QString m_knownExpenseScope;
    bool m_applyingRemote{false};
};
