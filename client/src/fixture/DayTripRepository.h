#pragma once

#include "DayIdentity.h"
#include "ITripRepository.h"

class AssetChannel;
class FixtureRepository;

/// Brief 10 K5: one source order, one source tag, one pager.
///
/// The repository serves the fixture unless the day-identity channel holds a
/// calendar; then it serves those rows and says whether they are live or
/// last-good. Every getter answers from rows already in hand - a pager walk
/// starts no request (K25), and the fixture is asked for one thing only, to
/// follow the visible date so occasions stay on that day (K14).
///
/// The ViewModel sees ITripRepository and nothing else; days() and trip() are
/// the day-identity extras Brief 10 PR 4 and PR 5 read.
class DayTripRepository : public ITripRepository
{
public:
    DayTripRepository(FixtureRepository *fixture, AssetChannel *identity);

    /// The active calendar: live rows, last-good rows, or empty on the fixture.
    QVector<DayIdentityRow> days() const;
    DayIdentityTrip trip() const;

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
    /// K25: the first configured read is the only implicit refresh.
    void ensureStarted() const;
    void onIdentityChanged();
    void syncFixture();
    void rebuild();

    FixtureRepository *m_fixture{nullptr};
    AssetChannel *m_identity{nullptr};
    TripRepositorySignals m_notifier;
    TripSnapshot m_snapshot;
    DayRow m_day;
    QDate m_selected;
    bool m_hasDay{false};
    bool m_fixtureInSync{true};
    mutable bool m_started{false};
};
