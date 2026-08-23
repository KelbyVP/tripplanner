#pragma once

#include "ITripRepository.h"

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
    QString enqueue(const FieldWrite &write) override;
    QVector<WriteReceipt> pending() const override;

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
};
