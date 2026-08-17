#pragma once

#include "AssetCache.h"
#include "AssetDescriptor.h"
#include "DayIdentity.h"
#include "DayIdentityCache.h"
#include "ITripRepository.h"

#include <QDate>
#include <QString>

class AssetChannel;
class FixtureRepository;

/// ITripRepository over fixture, last-good, and the day-identity descriptor.
/// Owns source order. Adds no cache beyond AssetCache plus last-good.
class DayTripRepository : public ITripRepository
{
public:
    DayTripRepository(FixtureRepository *fixture, AssetChannel *channel,
                      const QString &cacheRoot);

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setCacheRoot(const QString &path);
    void setTripId(const QString &id);
    void setReservation(const QString &reservation);
    void setLiveDateOverride(const QDate &date);

    TripRepositorySignals &notifier() override;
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
    QDate resolvedLiveDate() const;
    QDate selectedDate() const;
    int indexOfDate(const QDate &date) const;
    int indexOfLiveDate() const;
    void onConfigChanged();
    void onChannelChanged();
    void goIdle();
    void loadLastGoodIfNeeded();
    void startFetch(bool force);
    void applyOverlay(Source source, SyncState state);
    void rebuildFromFixture();
    TripData tripDataFrom(const DayIdentityRow &row) const;

    FixtureRepository *m_fixture{nullptr};
    AssetChannel *m_channel{nullptr};
    DayIdentityCache m_daysCache;
    AssetCache m_assetCache;
    AssetDescriptor m_descriptor;
    TripRepositorySignals m_notifier;
    TripSnapshot m_snapshot;
    DayRow m_day;
    bool m_hasDay{false};
    DayIdentitySnapshot m_overlay;
    bool m_hasOverlay{false};
    bool m_triedLastGood{false};
    bool m_fetching{false};
    int m_selected{0};
    Source m_source{Source::Fixture};
    SyncState m_state{SyncState::Idle};
    RepoError m_error;
    QDateTime m_asOf;
    QString m_baseUrl;
    QString m_password;
    QDate m_liveDateOverride;
    QString m_seenIdentityState;
    QString m_seenIdentityText;
    QString m_seenIdentityError;
};
