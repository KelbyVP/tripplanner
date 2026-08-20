#pragma once

#include "FixtureTrip.h"
#include "ITripRepository.h"

#include <QMetaObject>

class FixtureRepository : public ITripRepository
{
public:
    FixtureRepository(FixtureTrip *trip, TripRepositorySignals *repoSignals);
    ~FixtureRepository() override;

    static FixtureRepository *instance();
    TripRepositorySignals *repoSignals() const;

    void attach(FixtureTrip *trip);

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
    void bindTrip();
    void unbindTrip();
    void rebuild();

    FixtureTrip *m_trip{nullptr};
    TripRepositorySignals *m_signals{nullptr};
    QMetaObject::Connection m_tripConn;
    TripSnapshot m_snapshot;
    QVector<WriteReceipt> m_pending;
    int m_nextId{0};
};
