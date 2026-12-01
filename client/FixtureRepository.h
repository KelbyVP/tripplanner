#pragma once

#include "ITripRepository.h"
#include "core/NullTripFeeds.h"

class FixtureTrip;

/// ITripRepository over the design fixture. Look-lock and the suite use this.
class FixtureRepository : public ITripRepository
{
public:
    explicit FixtureRepository(FixtureTrip *trip = nullptr);

    /// Process-lifetime wrapper around FixtureTrip::instance().
    static FixtureRepository *instance();

    void setTrip(FixtureTrip *trip);

    TripRepositorySignals &notifier() override;
    const TripSnapshot &snapshot() const override;
    const DayRow *visibleDay() const override;
    QVector<DayRow> days() const override;
    QVector<Occasion> occasions() const override;
    QString occasionState() const override;
    QString occasionSource() const override;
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
    QJsonArray packingPlans() const override;
    QJsonObject packingItemStates() const override;
    QString packState() const override;
    QString packingTravelerId() const override;
    QString packingWriteMessage() const override;
    void setPackingTravelerId(const QString &travelerId) override;
    void setPacked(const QString &itemId, bool packed) override;
    void refreshPack() override;
    QString enqueue(const FieldWrite &write) override;
    QVector<WriteReceipt> pending() const override;
    std::optional<GroupFeed> groupFeed() const override;
    void shareCheckin(const QString &status, std::optional<int> slackMinutes) override;
    QString shareOutcome() const override;
    TripRepositories ports() { return TripRepositories::from(this); }

private:
    void rebuild();
    bool hasVisibleData() const;

    FixtureTrip *m_trip{nullptr};
    TripRepositorySignals m_notifier;
    TripSnapshot m_snapshot;
    QVector<DayRow> m_days;
    DayRow m_day;
    bool m_hasDay{false};
    SyncState m_state{SyncState::Idle};
    /// K25. The fixture cannot send a check-in anywhere, and a control that
    /// quietly did nothing is worse than one that says it did not, so the
    /// refusal is remembered rather than dropped.
    NullFieldWriteQueue m_nullWrites;
    NullGroupFeed m_nullGroup;
    QString m_packingTravelerId;
    QJsonObject m_packingItemStates;
};
