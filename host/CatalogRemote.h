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
/// Today diary events, and expenses (`trips`, `segments`, `days`, `occasions`,
/// `expenses`).
///
/// Authenticates via either `AssetLoginPool` (email/password) or the onboarded
/// traveler's persisted JWT (`bearerFallback`), and resolves the target scope
/// from `scopeFallback` (`OnboardingService::homeScopeId()`) or the caller's
/// first editable `scopes` row.
///
/// Creates, edits, and deletes all go out. A refresh applies a remote row only
/// when the local row has no unpushed edit and the snapshot is newer than the
/// write this device last had acknowledged. A row saved before the ledger
/// existed is compared on the first refresh and is not replaced. A local delete
/// is a tombstone: it is pushed, and a later refresh cannot put that row back
/// while the server still lists it. A delete the server answers with 404 drops
/// that tombstone at once. Any other failure keeps it, so the delete is sent
/// again. Refresh reads every page of each collection. One failed page fails
/// that collection, so a short list cannot drop a tombstone the server still has.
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
    /// Pushes dirty rows (create or update) and tombstoned deletes. A row
    /// already in flight is left to its callback, which calls back here if a
    /// newer edit or a delete arrived while it was out.
    void pushOutstanding();
    void pushOutstandingTrips();
    void pushOutstandingSegments();
    void pushOutstandingEvents();
    void pushOutstandingExpenses();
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
    /// One in-flight create, update, or delete per catalog row (`"t:" + id`).
    QSet<QString> m_syncInFlight;
};
