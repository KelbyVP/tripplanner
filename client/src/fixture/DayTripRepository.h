#pragma once

#include "DayIdentity.h"
#include "ITripRepository.h"

#include <QTimer>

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
/// The ViewModel sees ITripRepository and nothing else: days() answers with the
/// active calendar as domain rows, whichever source produced it. identityDays()
/// and trip() are the day-identity extras this class adds beside it.
class DayTripRepository : public ITripRepository
{
public:
    /// `occasions` is the Brief 11 diary channel. Null leaves the diary on the
    /// fixture, which is what a build without the descriptor wired wants.
    DayTripRepository(FixtureRepository *fixture, AssetChannel *identity,
                      AssetChannel *occasions = nullptr);

    /// The day-identity view of the active calendar: live rows, last-good
    /// rows, or empty while the fixture is serving. days() below is the
    /// domain-row answer every ViewModel walks (Brief 10 PR 5).
    QVector<DayIdentityRow> identityDays() const;
    DayIdentityTrip trip() const;

    /// Brief 11 K24: the diary's re-list interval, in milliseconds. It defaults
    /// to the occasion descriptor's 60 s and lives here rather than in the
    /// ViewModel, so a projection layer owns no timer and no I/O. Only tests
    /// shorten it.
    int occasionRefreshMs() const;
    void setOccasionRefreshMs(int ms);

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
    /// K25: the first configured read is the only implicit refresh.
    void ensureStarted() const;
    void onIdentityChanged();
    void syncFixture();
    /// Brief 11 K8 and K23: the repository, not the ViewModel, hands the diary
    /// its visible date and day id, and asks for one list per day.
    void syncOccasions() const;
    void onOccasionsChanged();
    /// K23: walk this repository's own days() once the visible day has an
    /// answer, and ask for one list per other date. Nothing here runs on a
    /// paint stack, and nothing here touches the visible rows.
    void prefetchOtherDays();
    void rebuild();

    FixtureRepository *m_fixture{nullptr};
    AssetChannel *m_identity{nullptr};
    AssetChannel *m_occasions{nullptr};
    TripRepositorySignals m_notifier;
    TripSnapshot m_snapshot;
    DayRow m_day;
    /// days.all_aboard as the server holds it, HH:MM. DayRow carries the same
    /// fact as minutes; the K10 critical rule compares against the occasion
    /// rows' raw `end` text, so the raw form is what has to reach the diary.
    /// Empty on the fixture path, which paints `critical` from its own JSON.
    QString m_dayAllAboard;
    QDate m_selected;
    /// K24: the diary's own re-list clock. A ViewModel that owned it could not
    /// be tested without a network and would re-acquire it per consumer.
    QTimer m_occasionRefresh;
    bool m_hasDay{false};
    bool m_fixtureInSync{true};
    bool m_occasionsPrefetched{false};
    mutable bool m_started{false};
};
