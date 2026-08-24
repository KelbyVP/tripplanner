// Brief 10 seam 1: pure day-identity projection. No network. No clock. No cache.
// Every case calls DayIdentityProject directly with server-shaped JSON.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include "DayIdentity.h"
#include "DayIdentityProject.h"

using namespace DayIdentityProject;

namespace {

const QDate kStart(2026, 9, 26);
const QDate kEnd(2026, 10, 12);

QJsonObject escapeTripJson()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip_escape"));
    trip.insert(QStringLiteral("name"),
                QStringLiteral("Norwegian Escape - New York to Barcelona"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26 00:00:00.000Z"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12 00:00:00.000Z"));
    return trip;
}

DayIdentityTrip escapeTrip()
{
    DayIdentityTrip trip;
    trip.id = QStringLiteral("trip_escape");
    trip.ship = QStringLiteral("Norwegian Escape");
    trip.start = kStart;
    trip.end = kEnd;
    trip.dayCount = 17;
    return trip;
}

QJsonObject dayJson(const QString &id, const QString &date, const QString &kind,
                    const QString &portName, const QString &country)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), id);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("port_name"), portName);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    return day;
}

QJsonObject halifaxJson()
{
    return dayJson(QStringLiteral("day_halifax"),
                   QStringLiteral("2026-09-28 00:00:00.000Z"),
                   QStringLiteral("port"), QStringLiteral("Halifax"),
                   QStringLiteral("Canada"));
}

} // namespace

class TstDayIdentityProject : public QObject
{
    Q_OBJECT

private slots:
    void halifaxRowCarriesTitleNumberAndKind();
    void tripSpanGivesSeventeenDays();
    void serverDateTimeFormsParse();
    void shortOrGarbageDateIsInvalid();
    void seaDayWithEmptyCountryKeepsPortOnly();
    void emptyPortAndCountryComposesEmptyTitle();
    void emptyPortWithCountryHasNoCountryFallback();
    void spacedCountryComposesWithOneComma();
    void portNameWithACommaStillComposes();
    void composeTrimsBothSides();
    void shipTimeOffsetProjectsNonZero();
    void shipTimeOffsetAsStringProjects();
    void shipTimeOffsetZeroProjectsAsAnEngagedZero();
    void missingShipTimeOffsetIsAbsent();
    void nonNumericShipTimeOffsetIsAbsentAndRowKept();
    void invalidDateRowIsDroppedFromTheSnapshot();
    void eitherInvalidDateGivesDayNumberZero();
    void dayCountRejectsAnInvalidOrReversedSpan();
    void snapshotSortsByDateAndComposesEveryTitle();
    void snapshotFallsBackToListedCountWhenTheSpanIsUnusable();
    void snapshotLiveDateFallsBackToTheFirstDay();
    void snapshotSkipsNonObjectItems();
};

void TstDayIdentityProject::halifaxRowCarriesTitleNumberAndKind()
{
    const DayIdentityRow row = projectRow(escapeTrip(), halifaxJson());
    QCOMPARE(row.id, QStringLiteral("day_halifax"));
    QCOMPARE(row.date, QDate(2026, 9, 28));
    QCOMPARE(row.kind, QStringLiteral("port"));
    QCOMPARE(row.portName, QStringLiteral("Halifax"));
    QCOMPARE(row.country, QStringLiteral("Canada"));
    QCOMPARE(row.scope, QStringLiteral("scope_escape"));
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(row.dayNumber, 3);
}

void TstDayIdentityProject::tripSpanGivesSeventeenDays()
{
    QCOMPARE(dayCount(kStart, kEnd), 17);
    QCOMPARE(dayNumber(kStart, kStart), 1);
    QCOMPARE(dayNumber(kStart, QDate(2026, 9, 28)), 3);
    QCOMPARE(dayNumber(kStart, kEnd), 17);
}

void TstDayIdentityProject::serverDateTimeFormsParse()
{
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28")), QDate(2026, 9, 28));
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28 00:00:00.000Z")), QDate(2026, 9, 28));
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28T00:00:00.000Z")), QDate(2026, 9, 28));
    QCOMPARE(parsePbDate(QStringLiteral("  2026-09-28  ")), QDate(2026, 9, 28));
}

void TstDayIdentityProject::shortOrGarbageDateIsInvalid()
{
    QVERIFY(!parsePbDate(QString()).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("2026-09")).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("not-a-date")).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("2026-13-01")).isValid());
    QVERIFY(!parsePbDate(QStringLiteral("26 Sep 2026")).isValid());
}

void TstDayIdentityProject::seaDayWithEmptyCountryKeepsPortOnly()
{
    const DayIdentityRow row = projectRow(
        escapeTrip(), dayJson(QStringLiteral("day_sea"), QStringLiteral("2026-09-27"),
                              QStringLiteral("sea"), QStringLiteral("Atlantic"), QString()));
    QCOMPARE(row.portTitle, QStringLiteral("Atlantic"));
    QCOMPARE(row.kind, QStringLiteral("sea"));
    QCOMPARE(row.dayNumber, 2);
}

void TstDayIdentityProject::emptyPortAndCountryComposesEmptyTitle()
{
    // K12: seed 2026-10-05 has no port and no country. Do not invent copy.
    const DayIdentityRow row = projectRow(
        escapeTrip(), dayJson(QStringLiteral("day_oct05"), QStringLiteral("2026-10-05"),
                              QStringLiteral("sea"), QString(), QString()));
    QVERIFY(row.portTitle.isEmpty());
    QCOMPARE(row.dayNumber, 10);
    QCOMPARE(row.kind, QStringLiteral("sea"));
}

void TstDayIdentityProject::emptyPortWithCountryHasNoCountryFallback()
{
    // K11: an empty port_name yields an empty title. Country is never the title.
    QVERIFY(composePortTitle(QString(), QStringLiteral("Canada")).isEmpty());
    const DayIdentityRow row = projectRow(
        escapeTrip(), dayJson(QStringLiteral("day_odd"), QStringLiteral("2026-10-05"),
                              QStringLiteral("sea"), QString(), QStringLiteral("Canada")));
    QVERIFY(row.portTitle.isEmpty());
    QCOMPARE(row.country, QStringLiteral("Canada"));
}

void TstDayIdentityProject::spacedCountryComposesWithOneComma()
{
    QCOMPARE(composePortTitle(QStringLiteral("Gibraltar"), QStringLiteral("UK territory")),
             QStringLiteral("Gibraltar, UK territory"));
}

void TstDayIdentityProject::portNameWithACommaStillComposes()
{
    // Brief 06b K21 splits on the last comma, so country survives the round trip.
    const QString title = composePortTitle(QStringLiteral("Foo, Bar"), QStringLiteral("Baz"));
    QCOMPARE(title, QStringLiteral("Foo, Bar, Baz"));
    QCOMPARE(title.section(QLatin1Char(','), -1).trimmed(), QStringLiteral("Baz"));
}

void TstDayIdentityProject::composeTrimsBothSides()
{
    QCOMPARE(composePortTitle(QStringLiteral("  Halifax "), QStringLiteral(" Canada  ")),
             QStringLiteral("Halifax, Canada"));
    QVERIFY(composePortTitle(QStringLiteral("   "), QStringLiteral("Canada")).isEmpty());
    QCOMPARE(composePortTitle(QStringLiteral("Atlantic"), QStringLiteral("   ")),
             QStringLiteral("Atlantic"));
    QVERIFY(composePortTitle(QString(), QString()).isEmpty());
}

void TstDayIdentityProject::shipTimeOffsetProjectsNonZero()
{
    // Design brief 15 K9 stamps captures with the ship clock; Brief 13 derives
    // the leave-by ladder from it. A dropped offset is a missed ship.
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("ship_time_offset_min"), 360);
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.shipTimeOffsetMin.has_value());
    QCOMPARE(row.shipTimeOffsetMin.value(), 360);
}

void TstDayIdentityProject::shipTimeOffsetAsStringProjects()
{
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("ship_time_offset_min"), QStringLiteral("-240"));
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.shipTimeOffsetMin.has_value());
    QCOMPARE(row.shipTimeOffsetMin.value(), -240);
}

void TstDayIdentityProject::shipTimeOffsetZeroProjectsAsAnEngagedZero()
{
    // C13's other half. A day whose ship clock genuinely runs on UTC sent a 0
    // and must not read back as "unknown", or the fix has only moved the
    // collision to the other side.
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("ship_time_offset_min"), 0);
    DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.shipTimeOffsetMin.has_value());
    QCOMPARE(row.shipTimeOffsetMin.value(), 0);

    // Same for a hand-edited cache file that spelt the zero as a string.
    day.insert(QStringLiteral("ship_time_offset_min"), QStringLiteral(" 0 "));
    row = projectRow(escapeTrip(), day);
    QVERIFY(row.shipTimeOffsetMin.has_value());
    QCOMPARE(row.shipTimeOffsetMin.value(), 0);
}

void TstDayIdentityProject::missingShipTimeOffsetIsAbsent()
{
    // tdd-01 6.4.3 C13: absent is nullopt, never 0. A days row the server never
    // gave an offset for is not a UTC day.
    QVERIFY(!projectRow(escapeTrip(), halifaxJson()).shipTimeOffsetMin.has_value());
}

void TstDayIdentityProject::nonNumericShipTimeOffsetIsAbsentAndRowKept()
{
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("ship_time_offset_min"), QStringLiteral("later"));
    DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(!row.shipTimeOffsetMin.has_value());
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));

    day.insert(QStringLiteral("ship_time_offset_min"), true);
    QVERIFY(!projectRow(escapeTrip(), day).shipTimeOffsetMin.has_value());

    day.insert(QStringLiteral("ship_time_offset_min"), QJsonValue());
    row = projectRow(escapeTrip(), day);
    QVERIFY(!row.shipTimeOffsetMin.has_value());
    QCOMPARE(row.id, QStringLiteral("day_halifax"));
}

void TstDayIdentityProject::invalidDateRowIsDroppedFromTheSnapshot()
{
    QJsonArray items;
    items.append(halifaxJson());
    items.append(dayJson(QStringLiteral("day_bad"), QStringLiteral("nonsense"),
                         QStringLiteral("sea"), QStringLiteral("Atlantic"), QString()));
    const DayIdentitySnapshot snap = projectSnapshot(escapeTripJson(), items, QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 1);
    QCOMPARE(snap.days.at(0).id, QStringLiteral("day_halifax"));
}

void TstDayIdentityProject::eitherInvalidDateGivesDayNumberZero()
{
    QCOMPARE(dayNumber(QDate(), QDate(2026, 9, 28)), 0);
    QCOMPARE(dayNumber(kStart, QDate()), 0);
    QCOMPARE(dayNumber(QDate(), QDate()), 0);

    QJsonObject noStart = escapeTripJson();
    noStart.insert(QStringLiteral("start"), QStringLiteral(""));
    QJsonArray items;
    items.append(halifaxJson());
    const DayIdentitySnapshot snap = projectSnapshot(noStart, items, QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 1);
    QCOMPARE(snap.days.at(0).dayNumber, 0);
}

void TstDayIdentityProject::dayCountRejectsAnInvalidOrReversedSpan()
{
    QCOMPARE(dayCount(QDate(), kEnd), 0);
    QCOMPARE(dayCount(kStart, QDate()), 0);
    QCOMPARE(dayCount(kEnd, kStart), 0);
    QCOMPARE(dayCount(kStart, kStart), 1);
}

void TstDayIdentityProject::snapshotSortsByDateAndComposesEveryTitle()
{
    QJsonArray items;
    items.append(dayJson(QStringLiteral("day_oct05"), QStringLiteral("2026-10-05"),
                         QStringLiteral("sea"), QString(), QString()));
    items.append(halifaxJson());
    items.append(dayJson(QStringLiteral("day_embark"), QStringLiteral("2026-09-26"),
                         QStringLiteral("embark"), QStringLiteral("New York"),
                         QStringLiteral("USA")));

    const DayIdentitySnapshot snap = projectSnapshot(escapeTripJson(), items, QDate(2026, 9, 28));
    QCOMPARE(snap.trip.id, QStringLiteral("trip_escape"));
    QCOMPARE(snap.trip.ship, QStringLiteral("Norwegian Escape"));
    QCOMPARE(snap.trip.reservation, QStringLiteral("65851725"));
    QCOMPARE(snap.trip.name,
             QStringLiteral("Norwegian Escape - New York to Barcelona"));
    QCOMPARE(snap.trip.start, kStart);
    QCOMPARE(snap.trip.end, kEnd);
    QCOMPARE(snap.trip.dayCount, 17);
    QCOMPARE(snap.liveDate, QDate(2026, 9, 28));

    QCOMPARE(snap.days.size(), 3);
    QCOMPARE(snap.days.at(0).date, QDate(2026, 9, 26));
    QCOMPARE(snap.days.at(0).portTitle, QStringLiteral("New York, USA"));
    QCOMPARE(snap.days.at(0).dayNumber, 1);
    QCOMPARE(snap.days.at(1).portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(snap.days.at(1).dayNumber, 3);
    QVERIFY(snap.days.at(2).portTitle.isEmpty());
    QCOMPARE(snap.days.at(2).dayNumber, 10);
}

void TstDayIdentityProject::snapshotFallsBackToListedCountWhenTheSpanIsUnusable()
{
    QJsonObject trip = escapeTripJson();
    trip.insert(QStringLiteral("end"), QStringLiteral(""));
    QJsonArray items;
    items.append(halifaxJson());
    items.append(dayJson(QStringLiteral("day_embark"), QStringLiteral("2026-09-26"),
                         QStringLiteral("embark"), QStringLiteral("New York"),
                         QStringLiteral("USA")));
    const DayIdentitySnapshot snap = projectSnapshot(trip, items, QDate(2026, 9, 28));
    QVERIFY(!snap.trip.end.isValid());
    QCOMPARE(snap.trip.dayCount, 2);
}

void TstDayIdentityProject::snapshotLiveDateFallsBackToTheFirstDay()
{
    // K8's last leg. No device clock reaches this function.
    QJsonArray items;
    items.append(halifaxJson());
    items.append(dayJson(QStringLiteral("day_embark"), QStringLiteral("2026-09-26"),
                         QStringLiteral("embark"), QStringLiteral("New York"),
                         QStringLiteral("USA")));
    const DayIdentitySnapshot snap = projectSnapshot(escapeTripJson(), items, QDate());
    QCOMPARE(snap.liveDate, QDate(2026, 9, 26));

    const DayIdentitySnapshot empty = projectSnapshot(escapeTripJson(), QJsonArray(), QDate());
    QVERIFY(empty.days.isEmpty());
    QVERIFY(!empty.liveDate.isValid());
    QCOMPARE(empty.trip.dayCount, 17);
}

void TstDayIdentityProject::snapshotSkipsNonObjectItems()
{
    QJsonArray items;
    items.append(QJsonValue(QStringLiteral("day_halifax")));
    items.append(QJsonValue(7));
    items.append(halifaxJson());
    const DayIdentitySnapshot snap = projectSnapshot(escapeTripJson(), items, QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 1);
    QCOMPARE(snap.days.at(0).id, QStringLiteral("day_halifax"));
}

QTEST_MAIN(TstDayIdentityProject)
#include "tst_day_identity_project.moc"
