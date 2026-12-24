// TDD 01 6.4.13, step 3.10, gap S22. The QML singleton `Frame`. It owns the
// app-spec 4.2 chrome and it is a painter only: the repository answers the trip
// and the sync state, kit/FrameChrome composes the strings, and this class holds
// neither rule.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "FrameViewModel.h"
#include "fake/FakeTripRepository.h"

class TstFrameViewModel : public QObject
{
    Q_OBJECT

private slots:
    void withNoRepositoryTheFrameIsSilent();
    void theTripLineComesFromTheVisibleDay();
    void oneTripIsAButton();
    void zeroTripsIsNotAButton();
    void aSecondTripStaysAButton();
    void theStatusStripFollowsTheSyncState();
    void aRepositoryChangeRepaintsTheFrame();
    void detachingTheRepositoryClearsTheFrame();
    void anEmptyTripProducesAnEmptyScopeLabel();
    void theScopeLabelComesFromTheVisibleDayScope();
    void theScopeLabelStaysEmptyWhenScopeIsEmpty();
    void settingTheScopeEmitsScopeLabelChanged();
    void theBellFollowsTheUnreadCount();
    void anIdenticalSnapshotEmitsNothing();
    void theSyncFaultFollowsTheChannel();
    void theSyncFlushHookIsInvokedOnCommit();
};

namespace {

TripData escapeDaySix()
{
    TripData data;
    data.shipShortName = QStringLiteral("Escape");
    data.dayNumber = 6;
    data.date = QDate(2026, 10, 1);
    data.liveDate = data.date;
    data.portTitle = QStringLiteral("Ponta Delgada, Portugal");
    return data;
}

} // namespace

void TstFrameViewModel::withNoRepositoryTheFrameIsSilent()
{
    FrameViewModel frame(nullptr);
    QCOMPARE(frame.tripLine(), QString());
    QVERIFY(!frame.tripIsButton());
    QCOMPARE(frame.scopeLabel(), QString());
    QCOMPARE(frame.badgeText(), QString());
    QVERIFY(!frame.statusVisible());
}

void TstFrameViewModel::theTripLineComesFromTheVisibleDay()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QCOMPARE(frame.tripLine(), QString::fromUtf8("Escape \xC2\xB7 Day 6"));
}

void TstFrameViewModel::oneTripIsAButton()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    // Kelby 2026-09-22: create/select stay reachable with one trip.
    frame.setTripCount(1);
    QVERIFY(frame.tripIsButton());
}

void TstFrameViewModel::zeroTripsIsNotAButton()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    frame.setTripCount(0);
    QVERIFY(!frame.tripIsButton());
}

void TstFrameViewModel::aSecondTripStaysAButton()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    frame.setTripCount(2);
    QVERIFY(frame.tripIsButton());
}

void TstFrameViewModel::theStatusStripFollowsTheSyncState()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    repo.setState(SyncState::Offline);
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QVERIFY(frame.statusVisible());
    QVERIFY(!frame.statusLine().isEmpty());

    repo.setState(SyncState::Ready);
    repo.setOccasionState(QStringLiteral("ready"));
    frame.refresh();
    QVERIFY(!frame.statusVisible());
    QCOMPARE(frame.statusLine(), QString());
}

void TstFrameViewModel::aRepositoryChangeRepaintsTheFrame()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QSignalSpy spy(&frame, &FrameViewModel::frameChanged);

    TripData next = escapeDaySix();
    next.dayNumber = 7;
    repo.setVisible(next);
    emit repo.notifier().changed();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(frame.tripLine(), QString::fromUtf8("Escape \xC2\xB7 Day 7"));
}

void TstFrameViewModel::detachingTheRepositoryClearsTheFrame()
{
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QVERIFY(!frame.tripLine().isEmpty());
    frame.setTripRepository(nullptr);
    QCOMPARE(frame.tripLine(), QString());
    // And the old repository must no longer reach it.
    emit repo.notifier().changed();
    QCOMPARE(frame.tripLine(), QString());
}

void TstFrameViewModel::anEmptyTripProducesAnEmptyScopeLabel()
{
    FakeTripRepository repo;
    TripData data;
    repo.setVisible(data);
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QCOMPARE(frame.scopeLabel(), QString());
}

void TstFrameViewModel::theScopeLabelComesFromTheVisibleDayScope()
{
    FakeTripRepository repo;
    TripData data = escapeDaySix();
    data.label = QStringLiteral("Fixture Label");
    repo.setVisible(data);
    DayRow row = dayRowFrom(data);
    row.scope = QStringLiteral("Private Scope");
    repo.setVisibleRow(row);
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QCOMPARE(frame.scopeLabel(), QStringLiteral("Private Scope"));
}

void TstFrameViewModel::theScopeLabelStaysEmptyWhenScopeIsEmpty()
{
    FakeTripRepository repo;
    TripData data;
    data.shipShortName = QStringLiteral("Escape");
    data.label = QStringLiteral("My Trip");
    repo.setVisible(data);
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QCOMPARE(frame.scopeLabel(), QString());
}

void TstFrameViewModel::settingTheScopeEmitsScopeLabelChanged()
{
    FakeTripRepository repo;
    TripData data = escapeDaySix();
    repo.setVisible(data);
    DayRow row = dayRowFrom(data);
    row.scope = QStringLiteral("Scope A");
    repo.setVisibleRow(row);

    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QSignalSpy spy(&frame, &FrameViewModel::scopeLabelChanged);

    row.scope = QStringLiteral("Scope B");
    repo.setVisibleRow(row);
    emit repo.notifier().changed();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(frame.scopeLabel(), QStringLiteral("Scope B"));
}

void TstFrameViewModel::theBellFollowsTheUnreadCount()
{
    FrameViewModel frame(nullptr);
    QCOMPARE(frame.badgeText(), QString());
    frame.setUnreadCount(4);
    QCOMPARE(frame.badgeText(), QStringLiteral("4"));
    frame.setUnreadCount(0);
    QCOMPARE(frame.badgeText(), QString());
}

void TstFrameViewModel::anIdenticalSnapshotEmitsNothing()
{
    // The repository emits on every refresh, and the frame sits over every
    // screen; a repaint per emit would rebind the whole shell.
    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QSignalSpy spy(&frame, &FrameViewModel::frameChanged);
    emit repo.notifier().changed();
    QCOMPARE(spy.count(), 0);
}

void TstFrameViewModel::theSyncFaultFollowsTheChannel()
{
    FrameViewModel bare(nullptr);
    QCOMPARE(bare.syncFault(), FrameViewModel::NoSyncFault);

    FakeTripRepository repo;
    repo.setVisible(escapeDaySix());
    repo.setState(SyncState::Failed);
    FrameViewModel frame(nullptr);
    frame.setTripRepository(&repo);
    QCOMPARE(frame.syncFault(), FrameViewModel::FailedSyncFault);

    repo.setState(SyncState::Offline);
    QCOMPARE(frame.syncFault(), FrameViewModel::OfflineSyncFault);

    repo.setState(SyncState::Ready);
    repo.setOccasionState(QStringLiteral("ready"));
    QCOMPARE(frame.syncFault(), FrameViewModel::NoSyncFault);
}

void TstFrameViewModel::theSyncFlushHookIsInvokedOnCommit()
{
    FrameViewModel frame(nullptr);
    int flushed = 0;
    FrameViewModel::setSyncFlushHook([&flushed]() { ++flushed; });
    QSignalSpy spy(&frame, &FrameViewModel::syncFlushRequested);
    frame.requestSyncFlush();
    QCOMPARE(flushed, 1);
    QCOMPARE(spy.count(), 1);

    FrameViewModel::setSyncFlushHook({});
    frame.requestSyncFlush();
    QCOMPARE(flushed, 1);
    QCOMPARE(spy.count(), 2);
}

QTEST_MAIN(TstFrameViewModel)
#include "tst_frame_view_model.moc"
