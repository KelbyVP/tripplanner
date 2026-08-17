// ITripRepository: FakeTripRepository and FixtureRepository.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonValue>
#include <QQmlEngine>
#include <QSignalSpy>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "LeaveByViewModel.h"
#include "TodayViewModel.h"
#include "fake/FakeTripRepository.h"

class TstTripRepository : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void fakeEnqueueRefusesAndPendingIsEmpty();
    void fakeEmptyStoreHasNoVisibleDay();
    void fakeSelectDateMissesUnknownDay();
    void fakeSelectDateHitsAndPages();
    void fakeSelectLiveDayNoopsWhenAlreadyLive();
    void fakeRefreshEmitsChanged();
    void fakeInvalidSelectDateIsFalse();
    void todayReadsFakeRepository();
    void todayPagesThroughFakeRepository();
    void todayNotifiesWhenFakeEmitsChanged();
    void leaveByReadsFakeRepository();
    void leaveByWithoutRepositoryIsEmpty();

    void fixtureRepositoryMirrorsFixtureTrip();
    void fixtureRepositorySelectDate();
    void fixtureRepositorySelectDateMiss();
    void fixtureRepositorySelectDateInvalid();
    void fixtureRepositoryWritesRefuse();
    void fixtureRepositoryNullTripIsIdle();
    void fixtureRepositorySameTripRebuilds();
    void fixtureRepositoryDisconnectsOldTrip();
    void fixtureRepositoryPagerAtEnds();
    void fixtureRepositoryRefreshEmits();
    void fixtureRepositoryInstanceWiresTheBundledFixture();
    void todayCreateWiresFixtureRepository();
    void leaveByCreateWiresFixtureRepository();

    void policyUnknownIsMetered();
    void policyYesIsMetered();
    void policyNoIsUnscaled();
    void policyFailureDoublesToCeiling();
    void policySuccessResets();
    void policyOfflineStopsTimer();
    void policyNegativeFloorIsZero();
    void fixtureConnectivityRestartsOnceAfterOffline();
    void fixtureConnectivityIgnoredWhenNotOffline();
    void fixturePreferTextWhenMeteredUnknown();

    void fixtureTripSelectDate();
    void dayRowSplitsPortAndCountry();
    void dayRowWithoutCommaKeepsPortOnly();

private:
    FixtureTrip m_fixture{nullptr};
};

void TstTripRepository::init()
{
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));
    QVERIFY(m_fixture.loadCaptionsManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/captions/captions_manifest.json")));
}

void TstTripRepository::fakeEnqueueRefusesAndPendingIsEmpty()
{
    FakeTripRepository fake;
    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("row-1");
    write.field = QStringLiteral("packed");
    write.value = true;
    write.baseRev = 3;
    QCOMPARE(fake.enqueue(write), QString());
    QCOMPARE(fake.enqueueCalls, 1);
    QCOMPARE(fake.lastWrite.uuid, QStringLiteral("row-1"));
    QCOMPARE(fake.lastWrite.baseRev, 3);
    QVERIFY(fake.pending().isEmpty());
}

void TstTripRepository::fakeEmptyStoreHasNoVisibleDay()
{
    FakeTripRepository fake;
    QVERIFY(fake.visibleDay() == nullptr);
    QVERIFY(fake.occasions().isEmpty());
    QCOMPARE(fake.source(), Source::Fixture);
    QCOMPARE(fake.state(), SyncState::Ready);
    QVERIFY(!fake.asOf().isValid());
    QVERIFY(fake.lastError().code.isEmpty());
    QVERIFY(!fake.isChecklistMember());
    QVERIFY(!fake.canEditChecklist());
    QVERIFY(!fake.selectPrevDay());
    QVERIFY(!fake.selectNextDay());
}

void TstTripRepository::fakeSelectDateMissesUnknownDay()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    QVERIFY(!fake.selectDate(QDate(1999, 1, 1)));
    QCOMPARE(fake.snapshot().visible.date, m_fixture.data().date);
}

void TstTripRepository::fakeSelectDateHitsAndPages()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    QVERIFY(fake.snapshot().canGoPrev);
    QVERIFY(fake.snapshot().canGoNext);
    QVERIFY(fake.snapshot().isLiveDay);
    QVERIFY(fake.visibleDay());
    QCOMPARE(fake.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(fake.visibleDay()->country, QStringLiteral("Canada"));

    QVERIFY(fake.selectDate(QDate(2026, 9, 29)));
    QCOMPARE(fake.snapshot().visible.date, QDate(2026, 9, 29));
    QVERIFY(!fake.snapshot().isLiveDay);
    QVERIFY(fake.selectDate(QDate(2026, 9, 29)));

    QVERIFY(fake.selectPrevDay());
    QCOMPARE(fake.snapshot().visible.date, QDate(2026, 9, 28));
    QVERIFY(fake.selectNextDay());
    QCOMPARE(fake.snapshot().visible.date, QDate(2026, 9, 29));
    QVERIFY(fake.selectLiveDay());
    QCOMPARE(fake.snapshot().visible.date, QDate(2026, 9, 28));
}

void TstTripRepository::fakeSelectLiveDayNoopsWhenAlreadyLive()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    QVERIFY(!fake.selectLiveDay());
}

void TstTripRepository::fakeRefreshEmitsChanged()
{
    FakeTripRepository fake;
    QSignalSpy spy(&fake.notifier(), &TripRepositorySignals::changed);
    fake.refresh();
    QCOMPARE(spy.count(), 1);
}

void TstTripRepository::fakeInvalidSelectDateIsFalse()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    QVERIFY(!fake.selectDate(QDate()));
}

void TstTripRepository::todayReadsFakeRepository()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    fake.setArtwork(m_fixture.manifest());
    fake.setCaptions(m_fixture.captionsManifest());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.occasions()->rowCount(), 5);
    QVERIFY(vm.isLiveDay());
    QVERIFY(vm.canGoPrev());
    QVERIFY(vm.canGoNext());
}

void TstTripRepository::todayPagesThroughFakeRepository()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    vm.selectNextDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
    QVERIFY(!vm.isLiveDay());
    vm.selectLiveDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
}

void TstTripRepository::todayNotifiesWhenFakeEmitsChanged()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    TripData next = m_fixture.data();
    next.shipShortName = QStringLiteral("Prima");
    next.dayNumber = 2;
    next.dayCount = 10;
    fake.setVisible(next);
    fake.emitChanged();
    QCOMPARE(journal.count(), 1);
    QCOMPARE(vm.journalLine(), QStringLiteral("Prima · day 2 of 10"));
}

void TstTripRepository::leaveByReadsFakeRepository()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());

    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QCOMPARE(vm.slackMinutes(), 80);
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QVERIFY(vm.hasLeaveBy());
}

void TstTripRepository::leaveByWithoutRepositoryIsEmpty()
{
    LeaveByViewModel vm(nullptr);
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(!vm.hasLeaveBy());
}

void TstTripRepository::fixtureRepositoryMirrorsFixtureTrip()
{
    FixtureRepository repo(&m_fixture);
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(!repo.asOf().isValid());
    QVERIFY(repo.lastError().code.isEmpty());
    QVERIFY(repo.isChecklistMember());
    QVERIFY(!repo.canEditChecklist());
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(repo.snapshot().visible.date, m_fixture.data().date);
    QCOMPARE(repo.snapshot().days.size(), m_fixture.days().size());
    QVERIFY(repo.snapshot().canGoPrev);
    QVERIFY(repo.snapshot().isLiveDay);
    QVERIFY(!repo.snapshot().artwork.isEmpty());
}

void TstTripRepository::fixtureRepositorySelectDate()
{
    FixtureRepository repo(&m_fixture);
    QVERIFY(repo.selectDate(QDate(2026, 9, 29)));
    QCOMPARE(repo.snapshot().visible.date, QDate(2026, 9, 29));
    QVERIFY(repo.selectDate(QDate(2026, 9, 29)));
    QVERIFY(repo.selectPrevDay());
    QVERIFY(repo.selectNextDay());
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.snapshot().visible.date, QDate(2026, 9, 28));
}

void TstTripRepository::fixtureRepositorySelectDateMiss()
{
    FixtureRepository repo(&m_fixture);
    QVERIFY(!repo.selectDate(QDate(1999, 1, 1)));
    QCOMPARE(repo.snapshot().visible.date, QDate(2026, 9, 28));
}

void TstTripRepository::fixtureRepositorySelectDateInvalid()
{
    FixtureRepository repo(&m_fixture);
    QVERIFY(!repo.selectDate(QDate()));
}

void TstTripRepository::fixtureRepositoryWritesRefuse()
{
    FixtureRepository repo(&m_fixture);
    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("row-1");
    write.field = QStringLiteral("packed");
    write.value = QJsonValue(true);
    write.baseRev = 1;
    QCOMPARE(repo.enqueue(write), QString());
    QVERIFY(repo.pending().isEmpty());
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.lastError().code.isEmpty());
}

void TstTripRepository::fixtureRepositoryNullTripIsIdle()
{
    FixtureRepository repo(nullptr);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay() == nullptr);
    QVERIFY(repo.occasions().isEmpty());
    QVERIFY(!repo.selectDate(QDate(2026, 9, 28)));
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(!repo.selectNextDay());
    QVERIFY(!repo.selectLiveDay());
    QVERIFY(!repo.isChecklistMember());
    QVERIFY(!repo.canEditChecklist());
}

void TstTripRepository::fixtureRepositorySameTripRebuilds()
{
    FixtureRepository repo(&m_fixture);
    repo.setTrip(&m_fixture);
    QCOMPARE(repo.snapshot().visible.date, QDate(2026, 9, 28));
}

void TstTripRepository::fixtureRepositoryDisconnectsOldTrip()
{
    FixtureTrip other(nullptr);
    QVERIFY(other.load(QStringLiteral(TP_FIXTURE_JSON)));
    FixtureRepository repo(&m_fixture);
    repo.setTrip(&other);

    QSignalSpy spy(&repo.notifier(), &TripRepositorySignals::changed);
    QVERIFY(m_fixture.selectNextDay());
    QCOMPARE(spy.count(), 0);
    QVERIFY(other.selectNextDay());
    QCOMPARE(spy.count(), 1);
}

void TstTripRepository::fixtureRepositoryPagerAtEnds()
{
    FixtureRepository repo(&m_fixture);
    while (repo.snapshot().canGoPrev)
        QVERIFY(repo.selectPrevDay());
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(!repo.snapshot().canGoPrev);
    while (repo.snapshot().canGoNext)
        QVERIFY(repo.selectNextDay());
    QVERIFY(!repo.selectNextDay());
    QVERIFY(repo.selectLiveDay());
    QVERIFY(!repo.selectLiveDay());
}

void TstTripRepository::fixtureRepositoryRefreshEmits()
{
    FixtureRepository repo(&m_fixture);
    QSignalSpy spy(&repo.notifier(), &TripRepositorySignals::changed);
    repo.refresh();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(repo.snapshot().visible.date, m_fixture.data().date);
}

void TstTripRepository::fixtureRepositoryInstanceWiresTheBundledFixture()
{
    FixtureRepository *repo = FixtureRepository::instance();
    QVERIFY(repo);
    QCOMPARE(repo->snapshot().visible.date, QDate(2026, 9, 28));
}

void TstTripRepository::todayCreateWiresFixtureRepository()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->dateLabel(), QStringLiteral("Monday, September 28"));
    delete today;
}

void TstTripRepository::leaveByCreateWiresFixtureRepository()
{
    QQmlEngine engine;
    LeaveByViewModel *leaveBy = LeaveByViewModel::create(&engine, nullptr);
    QVERIFY(leaveBy);
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:05"));
    delete leaveBy;
}

void TstTripRepository::policyUnknownIsMetered()
{
    TripRefreshPolicy policy;
    policy.floorMs = 60 * 1000;
    policy.metered = Metered::Unknown;
    QCOMPARE(policy.scaledFloorMs(), 240 * 1000);
    QCOMPARE(policy.intervalMs(), 240 * 1000);
    QVERIFY(policy.preferTextBeforeBytes());
}

void TstTripRepository::policyYesIsMetered()
{
    TripRefreshPolicy policy;
    policy.floorMs = 10 * 1000;
    policy.metered = Metered::Yes;
    QCOMPARE(policy.scaledFloorMs(), 40 * 1000);
    QVERIFY(policy.preferTextBeforeBytes());
}

void TstTripRepository::policyNoIsUnscaled()
{
    TripRefreshPolicy policy;
    policy.floorMs = 60 * 1000;
    policy.metered = Metered::No;
    QCOMPARE(policy.scaledFloorMs(), 60 * 1000);
    QVERIFY(!policy.preferTextBeforeBytes());
}

void TstTripRepository::policyFailureDoublesToCeiling()
{
    TripRefreshPolicy policy;
    policy.floorMs = 60 * 1000;
    policy.metered = Metered::No;
    policy.noteFailure();
    QCOMPARE(policy.intervalMs(), 120 * 1000);
    policy.noteFailure();
    QCOMPARE(policy.intervalMs(), 240 * 1000);
    for (int i = 0; i < 8; ++i)
        policy.noteFailure();
    QCOMPARE(policy.intervalMs(), TripRefreshPolicy::kCeilingMs);
}

void TstTripRepository::policySuccessResets()
{
    TripRefreshPolicy policy;
    policy.floorMs = 15 * 1000;
    policy.metered = Metered::Yes;
    policy.noteFailure();
    QVERIFY(policy.intervalMs() > policy.scaledFloorMs());
    policy.noteSuccess();
    QCOMPARE(policy.intervalMs(), 60 * 1000);
}

void TstTripRepository::policyOfflineStopsTimer()
{
    TripRefreshPolicy policy;
    QVERIFY(policy.timerRuns(SyncState::Ready));
    QVERIFY(policy.timerRuns(SyncState::Idle));
    QVERIFY(policy.timerRuns(SyncState::Checking));
    QVERIFY(policy.timerRuns(SyncState::Failed));
    QVERIFY(!policy.timerRuns(SyncState::Offline));
}

void TstTripRepository::policyNegativeFloorIsZero()
{
    TripRefreshPolicy policy;
    policy.floorMs = -10;
    policy.metered = Metered::No;
    QCOMPARE(policy.scaledFloorMs(), 0);
    policy.noteFailure();
    QCOMPARE(policy.intervalMs(), 0);
}

void TstTripRepository::fixtureConnectivityRestartsOnceAfterOffline()
{
    FixtureRepository repo(&m_fixture);
    repo.setState(SyncState::Offline);
    QVERIFY(!repo.refreshPolicy().timerRuns(repo.state()));
    QVERIFY(!repo.restartedAfterOffline());
    repo.onConnectivityChanged();
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.restartedAfterOffline());
    repo.onConnectivityChanged();
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstTripRepository::fixtureConnectivityIgnoredWhenNotOffline()
{
    FixtureRepository repo(&m_fixture);
    QCOMPARE(repo.state(), SyncState::Ready);
    repo.setState(SyncState::Ready);
    repo.onConnectivityChanged();
    QVERIFY(!repo.restartedAfterOffline());
}

void TstTripRepository::fixturePreferTextWhenMeteredUnknown()
{
    FixtureRepository repo(&m_fixture);
    QVERIFY(repo.preferTextBeforeBytes());
    repo.refreshPolicy().metered = Metered::No;
    QVERIFY(!repo.preferTextBeforeBytes());
}

void TstTripRepository::fixtureTripSelectDate()
{
    QVERIFY(m_fixture.selectDate(QDate(2026, 9, 29)));
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 29));
    QVERIFY(m_fixture.selectDate(QDate(2026, 9, 29)));
    QVERIFY(!m_fixture.selectDate(QDate()));
    QVERIFY(!m_fixture.selectDate(QDate(1999, 1, 1)));
}

void TstTripRepository::dayRowSplitsPortAndCountry()
{
    TripData data;
    data.portTitle = QStringLiteral("Halifax, Canada");
    data.dayKind = QStringLiteral("port");
    data.date = QDate(2026, 9, 28);
    data.slackMinutes = 80;
    const DayRow row = dayRowFrom(data);
    QCOMPARE(row.portName, QStringLiteral("Halifax"));
    QCOMPARE(row.country, QStringLiteral("Canada"));
    QCOMPARE(row.kind, QStringLiteral("port"));
    QCOMPARE(row.slackMinutes, 80);
}

void TstTripRepository::dayRowWithoutCommaKeepsPortOnly()
{
    TripData data;
    data.portTitle = QStringLiteral("Positano");
    const DayRow row = dayRowFrom(data);
    QCOMPARE(row.portName, QStringLiteral("Positano"));
    QVERIFY(row.country.isEmpty());
}

QTEST_MAIN(TstTripRepository)
#include "tst_trip_repository.moc"
