#include "TpNoModalDialogs.h"

#include <QtTest>

#include "SubjectKeys.h"

class TstSubjectKeys : public QObject
{
    Q_OBJECT

private slots:
    void dayKeySlugsCountryAndPort();
    void occasionContentKeyUsesTheCalendarDate();
    void invalidDateAsksForNothing();
    void recordIdKeyIsNotTheContentKey();
    void startFromTime_data();
    void startFromTime();
    void quoteFilterEscapesQuotes();
};

void TstSubjectKeys::dayKeySlugsCountryAndPort()
{
    QCOMPARE(SubjectKeys::daySubjectKey(QStringLiteral("Canada"), QStringLiteral("Halifax")),
             QStringLiteral("days:canada/halifax"));
}

void TstSubjectKeys::occasionContentKeyUsesTheCalendarDate()
{
    QCOMPARE(SubjectKeys::occasionSubjectKey(QDate(2026, 9, 28), QStringLiteral("08:00"),
                                             QStringLiteral("Breakfast")),
             QStringLiteral("occasions:2026-09-28/08-00/breakfast"));
}

void TstSubjectKeys::invalidDateAsksForNothing()
{
    QVERIFY(SubjectKeys::occasionSubjectKey(QDate(), QStringLiteral("08:00"),
                                            QStringLiteral("Breakfast"))
                .isEmpty());
}

void TstSubjectKeys::recordIdKeyIsNotTheContentKey()
{
    QCOMPARE(SubjectKeys::getUniqueID(QStringLiteral("occ-pool-1")),
             QStringLiteral("occ-pool-1"));
    QCOMPARE(SubjectKeys::occasionSubjectKey(QStringLiteral("occ-pool-1")),
             QStringLiteral("occasions:occ-pool-1"));
    QVERIFY(SubjectKeys::occasionSubjectKey(QStringLiteral("occ-pool-1"))
            != SubjectKeys::occasionSubjectKey(QDate(2026, 10, 1), QStringLiteral("08:00"),
                                               QStringLiteral("Breakfast")));
}

void TstSubjectKeys::startFromTime_data()
{
    QTest::addColumn<QString>("time");
    QTest::addColumn<QString>("start");
    QTest::newRow("am") << QStringLiteral("8:00 AM") << QStringLiteral("08:00");
    QTest::newRow("pm") << QStringLiteral("6:30 PM") << QStringLiteral("18:30");
    QTest::newRow("noon") << QStringLiteral("12:00 PM") << QStringLiteral("12:00");
    QTest::newRow("midnight") << QStringLiteral("12:00 AM") << QStringLiteral("00:00");
    QTest::newRow("unpadded") << QStringLiteral("9:00") << QStringLiteral("09:00");
    QTest::newRow("already") << QStringLiteral("08:00") << QStringLiteral("08:00");
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("bad") << QStringLiteral("noon") << QString();
}

void TstSubjectKeys::startFromTime()
{
    QFETCH(QString, time);
    QFETCH(QString, start);
    QCOMPARE(SubjectKeys::startFromTime(time), start);
}

void TstSubjectKeys::quoteFilterEscapesQuotes()
{
    QCOMPARE(SubjectKeys::quoteFilter(QStringLiteral("a\"b")),
             QStringLiteral("\"a\\\"b\""));
}

QTEST_MAIN(TstSubjectKeys)
#include "tst_subject_keys.moc"
