#pragma once

#include "AssetReplyRouter.h"
#include "ITripRepository.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <functional>

class DayIdentityCache;
class OccasionCache;
class QTimer;
struct DayIdentitySnapshot;

class DayTripRepository : public ITripRepository
{
public:
    DayTripRepository(IAssetTransport &transport,
                      ITripRepository *missPath,
                      TripRepositorySignals *repoSignals,
                      DayIdentityCache *cache,
                      OccasionCache *occasionCache = nullptr);
    ~DayTripRepository();

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setTripId(const QString &id);
    void setReservation(const QString &reservation);
    void setLiveDateOverride(const QString &iso);
    void setOccasionRefreshIntervalMs(int ms);

    const TripSnapshot &snapshot() const override;
    const DayRow *visibleDay() const override;
    QVector<Occasion> occasions() const override;
    bool selectDate(QDate date) override;
    bool selectPrevDay() override;
    bool selectNextDay() override;
    bool selectLiveDay() override;
    void refresh() override;
    Source source() const override;
    SyncState state() const override;
    QDateTime asOf() const override;
    RepoError lastError() const override;
    bool isChecklistMember() const override;
    bool canEditChecklist() const override;
    QString enqueue(const FieldWrite &write) override;
    QVector<WriteReceipt> pending() const override;

private:
    bool configured() const;
    void emitChanged();
    void publishFromMiss(SyncState state, Source source);
    void publishIdentity(const DayIdentitySnapshot &identity, Source source, SyncState state);
    void syncMissDate();
    QDate resolveLiveDate(const DayIdentitySnapshot &identity) const;
    void finishFail(SyncState state);
    void completeLive(const QJsonObject &tripJson, const QJsonArray &dayItems,
                      const QJsonArray &segmentItems);
    void fetchAuth();
    void fetchTrip();
    void fetchDays(const QJsonObject &tripJson);
    void fetchSegments(const QJsonObject &tripJson, const QJsonArray &dayItems);
    void listPages(const QString &collection, const QString &filter, const QString &sort,
                   bool bestEffort,
                   std::function<void(bool ok, bool offline, const QJsonArray &items)> done);
    void getPage(const QString &collection, const QString &filter, const QString &sort,
                 bool bestEffort, int page, QJsonArray acc,
                 std::function<void(bool ok, bool offline, const QJsonArray &items)> done);
    QString tripFilter(const QString &id) const;
    QString dayFilter(const QString &id) const;
    void loadOccasionCache();
    void maybeFetchVisibleOccasions(bool force);
    void fetchOccasionsFor(const QString &dayId, const QDate &date, bool visible,
                           bool force = false);
    void applyOccasionReply(const QDate &date, const QString &dayId, bool ok, bool offline,
                            const QJsonArray &items, bool visible);
    void prefetchOtherOccasions();
    void refreshVisibleOccasions();
    void syncOccasionTimer();

    ITripRepository *m_missPath{nullptr};
    TripRepositorySignals *m_signals{nullptr};
    DayIdentityCache *m_cache{nullptr};
    OccasionCache *m_occasionCache{nullptr};
    AssetReplyRouter m_router;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_tripId;
    QString m_reservation;
    QString m_liveOverride;
    QString m_token;
    bool m_inFlight{false};
    bool m_hasOverlay{false};
    TripSnapshot m_snapshot;
    QHash<QDate, QVector<Occasion>> m_occasionMapped;
    QSet<QDate> m_occasionResolved;
    QSet<QDate> m_occasionInFlight;
    QTimer *m_occasionTimer{nullptr};
    int m_occasionRefreshIntervalMs{60000};
};
