// FixtureRepository: ITripRepository over FixtureTrip. In-memory writes only.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonValue>
#include <QSignalSpy>

#include "FakeTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "ITripRepository.h"

class TstFixtureRepository : public QObject
{
    Q_OBJECT

private slots:
    void wrapsLoadedFixtureAsSourceFixture();
    void pagerNextThenLiveReturnsToHalifax();
    void selectDateDelegates();
    void refreshIsNoOp();
    void enqueueRecordsQueuedReceipt();
    void enqueueDoesNotMutateVisibleDay();
    void checklistGatesAreTrueOnFixture();
    void emptyTripVisibleDayIsNull();
    void nullTripIsIdleEmpty();
    void attachReconnectsChanged();
    void failedStateMatchesLastError();
    void selectDateMissDoesNotEmit();
    void instanceMatchesFixtureTripInstance();
    void asOfInvalidOnFixture();
    void neverReportsLive();

private:
    static QString writeTemp(const QString &name, const QByteArray &body);
};

QString TstFixtureRepository::writeTemp(const QString &name, const QByteArray &body)
{
    const QString path = QDir(QDir::tempPath()).filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QString();
    f.write(body);
    f.close();
    return path;
}

void TstFixtureRepository::wrapsLoadedFixtureAsSourceFixture()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);

    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.lastError().code.isEmpty());
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QCOMPARE(repo.occasions().size(), 5);
}

void TstFixtureRepository::pagerNextThenLiveReturnsToHalifax()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QSignalSpy spy(repo.repoSignals(), &TripRepositorySignals::changed);

    QVERIFY(repo.selectNextDay());
    QVERIFY(repo.visibleDay());
    QVERIFY(repo.visibleDay()->portTitle.contains(QStringLiteral("Sydney")));
    QVERIFY(spy.count() >= 1);
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(repo.visibleDay()->portTitle.contains(QStringLiteral("Halifax")));
}

void TstFixtureRepository::selectDateDelegates()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);

    QVERIFY(repo.selectNextDay());
    QVERIFY(repo.visibleDay()->portTitle.contains(QStringLiteral("Sydney")));

    QSignalSpy spy(repo.repoSignals(), &TripRepositorySignals::changed);
    QVERIFY(repo.selectDate(QDate(2026, 9, 28)));
    QCOMPARE(spy.count(), 1);
    QVERIFY(repo.visibleDay()->portTitle.contains(QStringLiteral("Halifax")));

    QVERIFY(!repo.selectDate(QDate(1999, 1, 1)));
    QCOMPARE(spy.count(), 1);
}

void TstFixtureRepository::refreshIsNoOp()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QSignalSpy spy(repo.repoSignals(), &TripRepositorySignals::changed);
    repo.refresh();
    QCOMPARE(spy.count(), 0);
}

void TstFixtureRepository::enqueueRecordsQueuedReceipt()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);

    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("u1");
    write.field = QStringLiteral("state");
    write.value = QStringLiteral("packed");
    write.baseRev = 0;
    QCOMPARE(repo.enqueue(write), QStringLiteral("w1"));
    QCOMPARE(repo.pending().size(), 1);
    QCOMPARE(repo.pending().at(0).state, WriteState::Queued);
    QCOMPARE(repo.pending().at(0).writeId, QStringLiteral("w1"));
}

void TstFixtureRepository::enqueueDoesNotMutateVisibleDay()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    const QString leaveBy = repo.visibleDay()->leaveBy;
    const int n = repo.occasions().size();

    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("u1");
    write.field = QStringLiteral("state");
    write.value = QStringLiteral("packed");
    repo.enqueue(write);

    QCOMPARE(repo.visibleDay()->leaveBy, leaveBy);
    QCOMPARE(repo.occasions().size(), n);
}

void TstFixtureRepository::checklistGatesAreTrueOnFixture()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QVERIFY(repo.isChecklistMember());
    QVERIFY(repo.canEditChecklist());
}

void TstFixtureRepository::emptyTripVisibleDayIsNull()
{
    FixtureTrip trip(nullptr);
    const QString path = writeTemp(QStringLiteral("tp-empty-days.json"),
                                   QByteArrayLiteral("{\"days\":[]}"));
    QVERIFY(!path.isEmpty());
    QVERIFY(trip.load(path));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QVERIFY(repo.visibleDay() == nullptr);
    QVERIFY(repo.occasions().isEmpty());
    QCOMPARE(repo.state(), SyncState::Idle);
    QFile::remove(path);
}

void TstFixtureRepository::nullTripIsIdleEmpty()
{
    TripRepositorySignals repoSignals;
    FixtureRepository repo(nullptr, &repoSignals);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay() == nullptr);
    QVERIFY(repo.occasions().isEmpty());
    QVERIFY(!repo.selectDate(QDate(2026, 9, 28)));
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(!repo.selectNextDay());
    QVERIFY(!repo.selectLiveDay());
    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("u1");
    write.field = QStringLiteral("state");
    write.value = QStringLiteral("packed");
    const QString writeId = repo.enqueue(write);
    QVERIFY(!writeId.isEmpty());
    QCOMPARE(repo.pending().size(), 1);
}

void TstFixtureRepository::attachReconnectsChanged()
{
    FixtureTrip first(nullptr);
    FixtureTrip second(nullptr);
    QVERIFY(first.load(QStringLiteral(TP_FIXTURE_JSON)));
    QVERIFY(second.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&first, &repoSignals);
    QSignalSpy spy(&repoSignals, &TripRepositorySignals::changed);

    repo.attach(&second);
    spy.clear();
    first.selectNextDay();
    QCOMPARE(spy.count(), 0);
    second.selectNextDay();
    QVERIFY(spy.count() >= 1);
}

void TstFixtureRepository::failedStateMatchesLastError()
{
    FakeTripRepository fake;
    QVERIFY(fake.lastError().code.isEmpty());
    QCOMPARE(fake.state(), SyncState::Idle);
    fake.setState(SyncState::Failed);
    QCOMPARE(fake.state(), SyncState::Failed);
    QVERIFY(!fake.lastError().code.isEmpty());
    fake.setLastError({});
    QVERIFY(fake.lastError().code.isEmpty());
    QVERIFY(fake.state() != SyncState::Failed);
    RepoError err;
    err.code = QStringLiteral("boom");
    fake.setLastError(err);
    QCOMPARE(fake.state(), SyncState::Failed);
    QCOMPARE(fake.lastError().code, QStringLiteral("boom"));
}

void TstFixtureRepository::selectDateMissDoesNotEmit()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QSignalSpy spy(repo.repoSignals(), &TripRepositorySignals::changed);
    QVERIFY(!repo.selectDate(QDate(1999, 1, 1)));
    QCOMPARE(spy.count(), 0);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
}

void TstFixtureRepository::instanceMatchesFixtureTripInstance()
{
    QVERIFY(FixtureRepository::instance()->visibleDay());
    QCOMPARE(FixtureRepository::instance()->visibleDay()->date,
             FixtureTrip::instance()->data().date);
}

void TstFixtureRepository::asOfInvalidOnFixture()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QVERIFY(!repo.asOf().isValid());
}

void TstFixtureRepository::neverReportsLive()
{
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals repoSignals;
    FixtureRepository repo(&trip, &repoSignals);
    QCOMPARE(repo.source(), Source::Fixture);
    QVERIFY(repo.source() != Source::Live);
    QCOMPARE(FixtureRepository::instance()->source(), Source::Fixture);
}

QTEST_MAIN(TstFixtureRepository)
#include "tst_fixture_repository.moc"
