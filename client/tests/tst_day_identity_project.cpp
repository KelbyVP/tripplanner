// Seam 1: DayIdentityProject. Pure parse and compose. No socket.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonObject>

#include "DayIdentityProject.h"

namespace {

QJsonObject tripJson()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip1"));
    trip.insert(QStringLiteral("name"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonObject dayJson(const QString &date, const QString &kind,
                    const QString &port, const QString &country)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("d-") + date);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("port_name"), port);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("esc-scope"));
    return day;
}

DayIdentityTrip escapeTrip()
{
    DayIdentityTrip trip;
    trip.id = QStringLiteral("trip1");
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    return trip;
}

} // namespace

class TstDayIdentityProject : public QObject
{
    Q_OBJECT

private slots:
    void halifaxRowComposesTitleAndDayNumber();
    void tripSpanIsSeventeenDays();
    void pocketBaseDatetimeParses();
    void pocketBaseTDatetimeParses();
    void seaDayKeepsPortWithoutCountry();
    void emptyPortAndCountryYieldEmptyTitle();
    void emptyPortDoesNotFallBackToCountry();
    void gibraltarKeepsTerritorySuffix();
    void lastCommaCountryStillParses();
    void offsetThreeSixtyProjects();
    void missingOffsetIsZero();
    void nonNumericOffsetIsZeroAndRowIsKept();
    void invalidDateIsDroppedFromSnapshot();
    void invalidEitherDateYieldsDayNumberZero();
    void composeTrimsBothSides();
    void composeBlankPortAfterTrimIsEmpty();
    void bareIsoDateParses();
    void shortOrGarbageDateIsInvalid();
    void driveAndRestKindsStayAsThemselves();
    void snapshotSortsByDateAndKeepsEmptySea();
    void listedCountUsedWhenTripDatesInvalid();
    void nonObjectDayItemsAreSkipped();
    void dayCountZeroWhenEitherBoundInvalid();
};

void TstDayIdentityProject::halifaxRowComposesTitleAndDayNumber()
{
    QJsonObject day = dayJson(QStringLiteral("2026-09-28"),
                              QStringLiteral("port"),
                              QStringLiteral("Halifax"),
                              QStringLiteral("Canada"));
    day.insert(QStringLiteral("ship_time_offset_min"), 0);
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(row.dayNumber, 3);
    QCOMPARE(row.kind, QStringLiteral("port"));
    QCOMPARE(row.date, QDate(2026, 9, 28));
    QCOMPARE(row.portName, QStringLiteral("Halifax"));
    QCOMPARE(row.country, QStringLiteral("Canada"));
    QCOMPARE(row.shipTimeOffsetMin, 0);
}

void TstDayIdentityProject::tripSpanIsSeventeenDays()
{
    QCOMPARE(dayCount(QDate(2026, 9, 26), QDate(2026, 10, 12)), 17);
    const DayIdentitySnapshot snap = projectSnapshot(
        tripJson(),
        QJsonArray{dayJson(QStringLiteral("2026-09-28"),
                           QStringLiteral("port"),
                           QStringLiteral("Halifax"),
                           QStringLiteral("Canada"))},
        QDate(2026, 9, 28));
    QCOMPARE(snap.trip.dayCount, 17);
    QCOMPARE(snap.trip.ship, QStringLiteral("Norwegian Escape"));
    QCOMPARE(snap.trip.reservation, QStringLiteral("65851725"));
    QCOMPARE(snap.liveDate, QDate(2026, 9, 28));
}

void TstDayIdentityProject::pocketBaseDatetimeParses()
{
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28 00:00:00.000Z")),
             QDate(2026, 9, 28));
}

void TstDayIdentityProject::pocketBaseTDatetimeParses()
{
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28T00:00:00.000Z")),
             QDate(2026, 9, 28));
}

void TstDayIdentityProject::seaDayKeepsPortWithoutCountry()
{
    QCOMPARE(composePortTitle(QStringLiteral("Atlantic"), QString()),
             QStringLiteral("Atlantic"));
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        dayJson(QStringLiteral("2026-09-27"),
                QStringLiteral("sea"),
                QStringLiteral("Atlantic"),
                QString()));
    QCOMPARE(row.portTitle, QStringLiteral("Atlantic"));
    QCOMPARE(row.dayNumber, 2);
}

void TstDayIdentityProject::emptyPortAndCountryYieldEmptyTitle()
{
    QCOMPARE(composePortTitle(QString(), QString()), QString());
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        dayJson(QStringLiteral("2026-10-05"),
                QStringLiteral("sea"),
                QString(),
                QString()));
    QCOMPARE(row.portTitle, QString());
    QCOMPARE(row.dayNumber, 10);
}

void TstDayIdentityProject::emptyPortDoesNotFallBackToCountry()
{
    QCOMPARE(composePortTitle(QString(), QStringLiteral("Canada")), QString());
}

void TstDayIdentityProject::gibraltarKeepsTerritorySuffix()
{
    QCOMPARE(composePortTitle(QStringLiteral("Gibraltar"),
                              QStringLiteral("UK territory")),
             QStringLiteral("Gibraltar, UK territory"));
}

void TstDayIdentityProject::lastCommaCountryStillParses()
{
    QCOMPARE(composePortTitle(QStringLiteral("Foo, Bar"), QStringLiteral("Baz")),
             QStringLiteral("Foo, Bar, Baz"));
}

void TstDayIdentityProject::offsetThreeSixtyProjects()
{
    QJsonObject day = dayJson(QStringLiteral("2026-09-28"),
                              QStringLiteral("port"),
                              QStringLiteral("Halifax"),
                              QStringLiteral("Canada"));
    day.insert(QStringLiteral("ship_time_offset_min"), 360);
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QCOMPARE(row.shipTimeOffsetMin, 360);
}

void TstDayIdentityProject::missingOffsetIsZero()
{
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        dayJson(QStringLiteral("2026-09-28"),
                QStringLiteral("port"),
                QStringLiteral("Halifax"),
                QStringLiteral("Canada")));
    QCOMPARE(row.shipTimeOffsetMin, 0);
    QCOMPARE(row.id, QStringLiteral("d-2026-09-28"));
    QCOMPARE(row.scope, QStringLiteral("esc-scope"));
}

void TstDayIdentityProject::nonNumericOffsetIsZeroAndRowIsKept()
{
    QJsonObject day = dayJson(QStringLiteral("2026-09-28"),
                              QStringLiteral("port"),
                              QStringLiteral("Halifax"),
                              QStringLiteral("Canada"));
    day.insert(QStringLiteral("ship_time_offset_min"), QStringLiteral("nope"));
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QCOMPARE(row.shipTimeOffsetMin, 0);
    QCOMPARE(row.date, QDate(2026, 9, 28));
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));
}

void TstDayIdentityProject::invalidDateIsDroppedFromSnapshot()
{
    QJsonArray items;
    items.append(dayJson(QStringLiteral("2026-09-28"),
                         QStringLiteral("port"),
                         QStringLiteral("Halifax"),
                         QStringLiteral("Canada")));
    items.append(dayJson(QStringLiteral("not-a-date"),
                         QStringLiteral("sea"),
                         QStringLiteral("Atlantic"),
                         QString()));
    const DayIdentitySnapshot snap =
        projectSnapshot(tripJson(), items, QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 1);
    QCOMPARE(snap.days.at(0).date, QDate(2026, 9, 28));
}

void TstDayIdentityProject::invalidEitherDateYieldsDayNumberZero()
{
    QCOMPARE(dayNumber(QDate(), QDate(2026, 9, 28)), 0);
    QCOMPARE(dayNumber(QDate(2026, 9, 26), QDate()), 0);
    QCOMPARE(dayNumber(QDate(), QDate()), 0);
}

void TstDayIdentityProject::composeTrimsBothSides()
{
    QCOMPARE(composePortTitle(QStringLiteral("  Halifax  "),
                              QStringLiteral("  Canada  ")),
             QStringLiteral("Halifax, Canada"));
}

void TstDayIdentityProject::composeBlankPortAfterTrimIsEmpty()
{
    QCOMPARE(composePortTitle(QStringLiteral("   "), QStringLiteral("Canada")),
             QString());
}

void TstDayIdentityProject::bareIsoDateParses()
{
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28")), QDate(2026, 9, 28));
}

void TstDayIdentityProject::shortOrGarbageDateIsInvalid()
{
    QVERIFY(!parsePbDate(QString()).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("2026-09-2")).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("garbage-date-xx")).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("2026-13-40")).isValid());
}

void TstDayIdentityProject::driveAndRestKindsStayAsThemselves()
{
    QCOMPARE(projectRow(escapeTrip(),
                        dayJson(QStringLiteral("2026-09-28"),
                                QStringLiteral("drive"),
                                QStringLiteral("Halifax"),
                                QStringLiteral("Canada")))
                 .kind,
             QStringLiteral("drive"));
    QCOMPARE(projectRow(escapeTrip(),
                        dayJson(QStringLiteral("2026-09-28"),
                                QStringLiteral("rest"),
                                QStringLiteral("Halifax"),
                                QStringLiteral("Canada")))
                 .kind,
             QStringLiteral("rest"));
}

void TstDayIdentityProject::snapshotSortsByDateAndKeepsEmptySea()
{
    QJsonArray items;
    items.append(dayJson(QStringLiteral("2026-10-05"),
                         QStringLiteral("sea"),
                         QString(),
                         QString()));
    items.append(dayJson(QStringLiteral("2026-09-26"),
                         QStringLiteral("embark"),
                         QStringLiteral("New York"),
                         QStringLiteral("USA")));
    items.append(dayJson(QStringLiteral("2026-09-28"),
                         QStringLiteral("port"),
                         QStringLiteral("Halifax"),
                         QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(tripJson(), items, QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 3);
    QCOMPARE(snap.days.at(0).date, QDate(2026, 9, 26));
    QCOMPARE(snap.days.at(1).date, QDate(2026, 9, 28));
    QCOMPARE(snap.days.at(2).date, QDate(2026, 10, 5));
    QCOMPARE(snap.days.at(2).portTitle, QString());
    QCOMPARE(snap.days.at(0).dayNumber, 1);
    QCOMPARE(snap.days.at(1).dayNumber, 3);
}

void TstDayIdentityProject::listedCountUsedWhenTripDatesInvalid()
{
    QJsonObject trip = tripJson();
    trip.insert(QStringLiteral("start"), QStringLiteral("nope"));
    trip.insert(QStringLiteral("end"), QStringLiteral("also-nope"));
    QJsonArray items;
    items.append(dayJson(QStringLiteral("2026-09-28"),
                         QStringLiteral("port"),
                         QStringLiteral("Halifax"),
                         QStringLiteral("Canada")));
    items.append(dayJson(QStringLiteral("2026-09-29"),
                         QStringLiteral("port"),
                         QStringLiteral("Sydney NS"),
                         QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(trip, items, QDate(2026, 9, 28));
    QCOMPARE(snap.trip.dayCount, 2);
    QVERIFY(!snap.trip.start.isValid());
    QVERIFY(!snap.trip.end.isValid());
    QCOMPARE(snap.days.at(0).dayNumber, 0);
}

void TstDayIdentityProject::nonObjectDayItemsAreSkipped()
{
    QJsonArray items;
    items.append(QStringLiteral("skip-me"));
    items.append(dayJson(QStringLiteral("2026-09-28"),
                         QStringLiteral("port"),
                         QStringLiteral("Halifax"),
                         QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(tripJson(), items, QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 1);
}

void TstDayIdentityProject::dayCountZeroWhenEitherBoundInvalid()
{
    QCOMPARE(dayCount(QDate(), QDate(2026, 10, 12)), 0);
    QCOMPARE(dayCount(QDate(2026, 9, 26), QDate()), 0);
}

QTEST_MAIN(TstDayIdentityProject)
#include "tst_day_identity_project.moc"
