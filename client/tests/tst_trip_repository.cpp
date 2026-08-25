// ITripRepository: ViewModels vs FakeTripRepository, then FixtureRepository.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDateTime>
#include <QJsonValue>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTime>
#include <QTimeZone>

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

    void todayReadsFakeRepository();
    void todayPagesThroughFakeRepository();
    void todayNotifiesWhenFakeEmitsChanged();
    void leaveByReadsFakeRepository();
    void leaveByWithoutRepositoryIsEmpty();

    void fakeEnqueueRefusesAndPendingIsEmpty();
    void fakeEmptyStoreHasNoVisibleDay();
    void fakeSelectDateMissesUnknownDay();
    void fakeSelectDateHitsAndPages();
    void fakeSelectLiveDayNoopsWhenAlreadyLive();
    void fakeRefreshEmitsChanged();
    void fakeInvalidSelectDateIsFalse();
    void fakeSourceTimesState_data();
    void fakeSourceTimesState();
    void fakeLastErrorNonemptyIffFailed();
    void fakeWriteSignals();
    void fakeNeverReportsLiveWithFixtureRows();

    void fixtureRepositoryMirrorsFixtureTrip();
    void fixtureRepositorySelectDate();
    void fixtureRepositorySelectDateMiss();
    void fixtureRepositorySelectDateInvalid();
    void fixtureRepositoryWritesRefuse();
    void fixtureRepositoryNullTripIsIdle();
    void fixtureRepositoryEmptyTripIsIdle();
    void fixtureRepositoryClearsTrip();
    void fixtureRepositorySameTripRebuilds();
    void fixtureRepositoryDisconnectsOldTrip();
    void fixtureRepositoryPagerAtEnds();
    void fixtureRepositoryRefreshEmits();
    void fixtureRepositoryInstanceWiresTheBundledFixture();
    void fixtureRepositorySourceIsNeverLive();
    void todayCreateWiresFixtureRepository();
    void leaveByCreateWiresFixtureRepository();

    void fixtureTripSelectDate();
    void dayRowSplitsPortAndCountry();
    void dayRowWithoutCommaKeepsPortOnly();

    // Brief 10 PR 5: the calendar every consumer walks is domain rows.
    void fixtureRepositoryDaysProjectTheWholeCalendar();
    void fakeRepositoryDaysProjectItsOwnCalendar();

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
    // Brief 13 K22. The engine paints the computation, not the fixture's
    // authored "3:05", and the clock is injected so the line is deterministic:
    // 17:47Z with the Halifax -180 offset is 2:47 PM ship time.
    vm.setClocksForTest(QDateTime(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC),
                        QDateTime(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC));
    vm.setTripRepository(&fake);
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QCOMPARE(vm.slackMinutes(), 71);
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QVERIFY(vm.hasLeaveBy());
}

void TstTripRepository::leaveByWithoutRepositoryIsEmpty()
{
    LeaveByViewModel vm(nullptr);
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(!vm.hasLeaveBy());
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
    QCOMPARE(fake.state(), SyncState::Idle);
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

void TstTripRepository::fakeSourceTimesState_data()
{
    QTest::addColumn<int>("source");
    QTest::addColumn<int>("state");

    const Source sources[] = {Source::Fixture, Source::LastGood, Source::Live};
    const SyncState states[] = {SyncState::Idle, SyncState::Checking, SyncState::Ready,
                                SyncState::Offline, SyncState::Failed};
    for (Source source : sources) {
        for (SyncState state : states) {
            const QString name = QString::number(static_cast<int>(source))
                + QLatin1Char('x') + QString::number(static_cast<int>(state));
            QTest::newRow(qPrintable(name)) << static_cast<int>(source)
                                            << static_cast<int>(state);
        }
    }
}

void TstTripRepository::fakeSourceTimesState()
{
    QFETCH(int, source);
    QFETCH(int, state);

    FakeTripRepository fake;
    fake.setSource(static_cast<Source>(source));
    fake.setState(static_cast<SyncState>(state));
    QCOMPARE(static_cast<int>(fake.source()), source);
    QCOMPARE(static_cast<int>(fake.state()), state);
    if (fake.state() == SyncState::Failed)
        QVERIFY(!fake.lastError().code.isEmpty());
    else
        QVERIFY(fake.lastError().code.isEmpty());
    if (fake.source() == Source::Live)
        QVERIFY(fake.snapshot().days.isEmpty());
}

void TstTripRepository::fakeLastErrorNonemptyIffFailed()
{
    FakeTripRepository fake;
    fake.setState(SyncState::Ready);
    QVERIFY(fake.lastError().code.isEmpty());
    fake.setState(SyncState::Failed);
    QCOMPARE(fake.lastError().code, QStringLiteral("failed"));
    fake.setLastError({QStringLiteral("net"), QStringLiteral("sync"), QStringLiteral("down")});
    QCOMPARE(fake.lastError().detail, QStringLiteral("down"));
    fake.setState(SyncState::Offline);
    QVERIFY(fake.lastError().code.isEmpty());
}

void TstTripRepository::fakeWriteSignals()
{
    FakeTripRepository fake;
    QSignalSpy settled(&fake.notifier(), &TripRepositorySignals::writeSettled);
    QSignalSpy conflicted(&fake.notifier(), &TripRepositorySignals::writeConflicted);
    fake.emitWriteSettled(QStringLiteral("w1"));
    fake.emitWriteConflicted(QStringLiteral("w2"), QStringLiteral("packing_plans"),
                             QStringLiteral("row"), QStringLiteral("packed"));
    QCOMPARE(settled.count(), 1);
    QCOMPARE(settled.at(0).at(0).toString(), QStringLiteral("w1"));
    QCOMPARE(conflicted.count(), 1);
    QCOMPARE(conflicted.at(0).at(3).toString(), QStringLiteral("packed"));
}

void TstTripRepository::fakeNeverReportsLiveWithFixtureRows()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    fake.setSource(Source::Live);
    QCOMPARE(fake.source(), Source::Live);
    QVERIFY(fake.snapshot().days.isEmpty());
    QVERIFY(fake.visibleDay() == nullptr);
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

void TstTripRepository::fixtureRepositoryEmptyTripIsIdle()
{
    FixtureTrip empty(nullptr);
    FixtureRepository repo(&empty);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay() == nullptr);
    QVERIFY(!repo.isChecklistMember());
}

void TstTripRepository::fixtureRepositoryClearsTrip()
{
    FixtureRepository repo(&m_fixture);
    repo.setTrip(nullptr);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay() == nullptr);
    QVERIFY(repo.occasions().isEmpty());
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

void TstTripRepository::fixtureRepositorySourceIsNeverLive()
{
    FixtureRepository repo(&m_fixture);
    QCOMPARE(repo.source(), Source::Fixture);
    QVERIFY(!repo.snapshot().days.isEmpty());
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
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:58"));
    delete leaveBy;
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

// Brief 10 PR 5. prefetchOtherDays walks ITripRepository::days(), so every
// implementation must answer with the calendar it is serving, as domain rows.
void TstTripRepository::fixtureRepositoryDaysProjectTheWholeCalendar()
{
    FixtureRepository repo(&m_fixture);
    const QVector<DayRow> days = repo.days();
    QCOMPARE(days.size(), m_fixture.days().size());
    QCOMPARE(days.at(0).portTitle, QStringLiteral("New York, USA"));
    QCOMPARE(days.at(2).portName, QStringLiteral("Halifax"));
    QCOMPARE(days.at(2).country, QStringLiteral("Canada"));
    QCOMPARE(days.at(2).date, QDate(2026, 9, 28));

    FixtureRepository empty(nullptr);
    QVERIFY(empty.days().isEmpty());
}

void TstTripRepository::fakeRepositoryDaysProjectItsOwnCalendar()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    QCOMPARE(fake.days().size(), m_fixture.days().size());
    QCOMPARE(fake.days().at(2).portName, QStringLiteral("Halifax"));
}

QTEST_MAIN(TstTripRepository)
#include "tst_trip_repository.moc"
