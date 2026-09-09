#pragma once

#include "DayIdentity.h"
#include "ITripRepository.h"

#include <QTimer>

class AssetChannel;
class FixtureRepository;
class SyncPushChannel;
class SyncPullChannel;
class WriteQueue;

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
    ///
    /// `group` is the Brief 14 check-in channel, and null there means something
    /// stronger: groupFeed() answers "there is no feed", so Leave-by keeps
    /// painting the authored rows rather than an empty card (K11 rung 2).
    ///
    /// `packing` is the Brief 17 packing-plan channel. Null leaves the pack
    /// tab idle: no last-good, no fixture list.
    DayTripRepository(FixtureRepository *fixture, AssetChannel *identity,
                      AssetChannel *occasions = nullptr,
                      AssetChannel *group = nullptr,
                      AssetChannel *packing = nullptr);

    /// The day-identity view of the active calendar: live rows, last-good
    /// rows, or empty while the fixture is serving. days() below is the
    /// domain-row answer every ViewModel walks (Brief 10 PR 5).
    QVector<DayIdentityRow> identityDays() const;
    DayIdentityTrip trip() const;

    /// TDD 01 Phase 3 step 3.6. This device's write queue. Not owned; must
    /// outlive this. Null - which every build is until a composition root
    /// installs one - keeps the answer Brief 10 K3 gave: enqueue refuses and
    /// pending says nothing. That was never a property of this channel; it was
    /// the absence of anywhere to put a write, and the queue is that place.
    ///
    /// The repository adds no opinion of its own on top. Which collections may
    /// leave the device is the twinned pack's decision, made once in the
    /// registry the queue holds, so there is no second gate here to disagree
    /// with it.
    void setWriteQueue(WriteQueue *queue);

    /// What carries a queued write to the server (I-2). Not owned; may be null,
    /// which leaves the write on the disk where the queue put it.
    ///
    /// The repository asks it to flush at the two moments it knows something
    /// changed - a tap it just queued, and a pack refresh that came back, which
    /// is the only evidence this class has that the device can reach a server
    /// again. It never asks on a timer: a queue with nothing in it costs a
    /// flush nothing, and a queue with something in it is already waiting for
    /// one of those two.
    void setWritePush(SyncPushChannel *push);
    void setWritePull(SyncPullChannel *pull);

    /// Redirects the one wall clock this class reads - the moment it stamps on
    /// an outgoing envelope. `AssetChannel::setNowForTest` is the same seam for
    /// the same reason: a stamp nothing can pin is a stamp nothing can assert,
    /// and this one reaches the other side as section 6.9's `versions[].at`.
    void setNowForTest(const QDateTime &now);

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

    /// Brief 14. The check-in tick, in milliseconds. It defaults to the checkin
    /// descriptor's 15 s and lives here rather than in the ViewModel, so a
    /// projection layer owns no timer and no I/O. Only tests shorten it.
    int groupRefreshMs() const;
    void setGroupRefreshMs(int ms);
    /// K16. Whether the check-in clock is actually running. A test API, because
    /// "no requests were made" and "no timer is running" are different claims
    /// and only the second one survives somebody later giving the timer work.
    bool groupTickIsRunning() const;
    /// K15, K26. Whether a check-in channel is wired here at all - a different
    /// question from whether it is pointed at a server, which groupFeed()
    /// answers by being absent.
    bool hasGroupChannel() const { return m_group != nullptr; }

private:
    /// K25: the first configured read is the only implicit refresh.
    void ensureStarted() const;
    /// Brief 14 K16, K25. Leave-by is the only reader of the feed, so the group
    /// starts on the first groupFeed() read and never before - Today never wakes
    /// it. The ids come from the Brief 10 snapshot the repository already holds.
    void ensureGroupStarted() const;
    void onGroupChanged();
    void onPackingChanged();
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
    AssetChannel *m_group{nullptr};
    AssetChannel *m_packing{nullptr};
    WriteQueue *m_writes{nullptr};
    SyncPushChannel *m_push{nullptr};
    SyncPullChannel *m_pull{nullptr};
    /// D-1. Why the last pack tap did not stick, in one sentence, or empty.
    /// It lives here rather than on the channel because the write does: the
    /// channel decides, the queue takes it, and this is what the screen reads.
    QString m_packWriteMessage;
    /// The one clock this class reads. Invalid means the wall clock.
    QDateTime m_nowOverride;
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
    /// Brief 14. The check-in tick. It runs only once Leave-by has asked for a
    /// feed, and it stops the moment the actor gate says this login may not
    /// share, so a denied login costs one probe rather than four a minute.
    /// Mutable for the same reason m_started is: the first READ is what starts
    /// the group (K25), so the getter that starts it stays const to its caller.
    mutable QTimer m_groupRefresh;
    mutable bool m_groupStarted{false};
    /// K25's first row, and the only share outcome this class authors itself:
    /// with no channel wired there is nowhere to send, and the tap says so.
    QString m_shareOutcome;
    bool m_hasDay{false};
    bool m_fixtureInSync{true};
    bool m_occasionsPrefetched{false};
    mutable bool m_started{false};
};
