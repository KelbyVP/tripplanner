#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QTime>
#include <QTimeZone>

#include "IClock.h"

class TstIClock : public QObject
{
    Q_OBJECT

private slots:
    void aFixedClockReturnsTheInstantsItWasGiven();
    void aOneArgumentClockUsesTheSameInstantForBoth();
    void anInvalidWallStaysInvalid();
    void theSystemClockIsCloseToTheWallClock();
    void systemClockIsOneObject();
    void deletingThroughTheInterfaceRunsTheDestructor();
};

void TstIClock::aFixedClockReturnsTheInstantsItWasGiven()
{
    const QDateTime utc(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC);
    const QDateTime wall(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC);
    const FixedClock clock(utc, wall);
    QCOMPARE(clock.utcNow(), utc);
    QCOMPARE(clock.wallNow(), wall);
}

void TstIClock::aOneArgumentClockUsesTheSameInstantForBoth()
{
    const QDateTime utc(QDate(2026, 9, 28), QTime(14, 5), QTimeZone::UTC);
    const FixedClock clock(utc);
    QCOMPARE(clock.utcNow(), utc);
    QCOMPARE(clock.wallNow(), utc);
}

void TstIClock::anInvalidWallStaysInvalid()
{
    const QDateTime utc(QDate(2026, 9, 28), QTime(14, 47), QTimeZone::UTC);
    const FixedClock clock(utc, QDateTime());
    QCOMPARE(clock.utcNow(), utc);
    QVERIFY(!clock.wallNow().isValid());
}

void TstIClock::theSystemClockIsCloseToTheWallClock()
{
    const QDateTime before = QDateTime::currentDateTimeUtc();
    const QDateTime read = SystemClock().utcNow();
    const QDateTime after = QDateTime::currentDateTimeUtc();
    QVERIFY(read >= before.addSecs(-1));
    QVERIFY(read <= after.addSecs(1));
    QVERIFY(SystemClock().wallNow().isValid());
}

void TstIClock::systemClockIsOneObject()
{
    QCOMPARE(&systemClock(), &systemClock());
    QVERIFY(systemClock().utcNow().isValid());
}

void TstIClock::deletingThroughTheInterfaceRunsTheDestructor()
{
    const QDateTime utc(QDate(2026, 9, 28), QTime(1, 0), QTimeZone::UTC);
    IClock *clock = new FixedClock(utc);
    QCOMPARE(clock->utcNow(), utc);
    delete clock;
}

QTEST_MAIN(TstIClock)
#include "tst_iclock.moc"
