// Pure projection of G-named trip/day/segment JSON into DayIdentity types.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonObject>

#include "DayIdentityProject.h"

class TstDayIdentityProject : public QObject
{
    Q_OBJECT

private slots:
    void halifaxRowProjectsPlaceTitleDayNumberAndKind();
    void tripSpanProjectsDayCountSeventeen();
    void pocketBaseDatetimeParses();
    void seaPlaceWithEmptyCountryComposesPlaceOnly();
    void emptyPlaceAndCountryOn20261005ComposesEmptyTitle();
    void emptyPlaceWithCountryDoesNotFallBack();
    void gibraltarUkTerritoryKeepsOriginalCase();
    void placeWithEmbeddedCommaComposesLastCommaCountry();
    void segmentTimeOffsetMinMinus180Projects();
    void missingSegmentTimeOffsetMinIsZero();
    void nonNumericSegmentTimeOffsetMinIsZeroRowKept();
    void invalidDateDroppedFromSnapshot();
    void invalidDatesYieldDayNumberZero();
    void flightRailHotelKindsPassThrough();
    void firstVehicleNameTakesFirstNonEmptyInStartOrder();
    void firstVehicleNameEmptyWhenNoSegments();
    void snapshotWithoutTripSpanUsesListedDayCount();
    void snapshotSortsDaysByDate();
    void vehicleNameFallsBackToTripJsonWhenSegmentsEmpty();
};

namespace {

DayIdentityTrip escapeTrip()
{
    DayIdentityTrip trip;
    trip.id = QStringLiteral("trip_escape");
    trip.name = QStringLiteral("Norwegian Escape - New York to Barcelona");
    trip.reservation = QStringLiteral("65851725");
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    return trip;
}

QJsonObject escapeTripJson()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip_escape"));
    trip.insert(QStringLiteral("name"),
                QStringLiteral("Norwegian Escape - New York to Barcelona"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonObject dayJson(const QString &date, const QString &kind,
                    const QString &place, const QString &country)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("day_") + date);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), place);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    return day;
}

} // namespace

void TstDayIdentityProject::halifaxRowProjectsPlaceTitleDayNumberAndKind()
{
    QJsonObject day = dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                              QStringLiteral("Halifax"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("segment_time_offset_min"), -180);
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QCOMPARE(row.placeName, QStringLiteral("Halifax"));
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(row.dayNumber, 3);
    QCOMPARE(row.kind, QStringLiteral("port"));
}

void TstDayIdentityProject::tripSpanProjectsDayCountSeventeen()
{
    QCOMPARE(dayCount(QDate(2026, 9, 26), QDate(2026, 10, 12)), 17);
    QCOMPARE(dayCount(QDate(), QDate(2026, 10, 12)), 0);
    QCOMPARE(dayCount(QDate(2026, 9, 26), QDate()), 0);
}

void TstDayIdentityProject::pocketBaseDatetimeParses()
{
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28 00:00:00.000Z")),
             QDate(2026, 9, 28));
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28T00:00:00.000Z")),
             QDate(2026, 9, 28));
    QCOMPARE(parsePbDate(QStringLiteral("2026-09-28")), QDate(2026, 9, 28));
    QVERIFY(!parsePbDate(QStringLiteral("nope")).isValid());
    QVERIFY(!parsePbDate(QString()).isValid());
}

void TstDayIdentityProject::seaPlaceWithEmptyCountryComposesPlaceOnly()
{
    QCOMPARE(composePortTitle(QStringLiteral("Atlantic"), QString()),
             QStringLiteral("Atlantic"));
}

void TstDayIdentityProject::emptyPlaceAndCountryOn20261005ComposesEmptyTitle()
{
    QCOMPARE(composePortTitle(QString(), QString()), QString());
    QJsonObject day = dayJson(QStringLiteral("2026-10-05"), QStringLiteral("sea"),
                              QString(), QString());
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.portTitle.isEmpty());
    QCOMPARE(row.date, QDate(2026, 10, 5));
}

void TstDayIdentityProject::emptyPlaceWithCountryDoesNotFallBack()
{
    QCOMPARE(composePortTitle(QString(), QStringLiteral("Canada")), QString());
    QCOMPARE(composePortTitle(QStringLiteral("  "), QStringLiteral("Canada")),
             QString());
}

void TstDayIdentityProject::gibraltarUkTerritoryKeepsOriginalCase()
{
    QCOMPARE(composePortTitle(QStringLiteral("Gibraltar"),
                              QStringLiteral("UK territory")),
             QStringLiteral("Gibraltar, UK territory"));
}

void TstDayIdentityProject::placeWithEmbeddedCommaComposesLastCommaCountry()
{
    QCOMPARE(composePortTitle(QStringLiteral("Foo, Bar"), QStringLiteral("Baz")),
             QStringLiteral("Foo, Bar, Baz"));
}

void TstDayIdentityProject::segmentTimeOffsetMinMinus180Projects()
{
    QJsonObject day = dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                              QStringLiteral("Halifax"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("segment_time_offset_min"), -180);
    QCOMPARE(projectRow(escapeTrip(), day).segmentTimeOffsetMin, -180);
}

void TstDayIdentityProject::missingSegmentTimeOffsetMinIsZero()
{
    const QJsonObject day = dayJson(QStringLiteral("2026-09-28"),
                                    QStringLiteral("port"),
                                    QStringLiteral("Halifax"),
                                    QStringLiteral("Canada"));
    QCOMPARE(projectRow(escapeTrip(), day).segmentTimeOffsetMin, 0);
}

void TstDayIdentityProject::nonNumericSegmentTimeOffsetMinIsZeroRowKept()
{
    QJsonObject day = dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                              QStringLiteral("Halifax"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("segment_time_offset_min"), QStringLiteral("nope"));
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QCOMPARE(row.segmentTimeOffsetMin, 0);
    QCOMPARE(row.placeName, QStringLiteral("Halifax"));
    QCOMPARE(row.date, QDate(2026, 9, 28));
}

void TstDayIdentityProject::invalidDateDroppedFromSnapshot()
{
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    days.append(QStringLiteral("skip-me"));
    days.append(dayJson(QStringLiteral("not-a-date"), QStringLiteral("sea"),
                        QStringLiteral("Atlantic"), QString()));
    const DayIdentitySnapshot snap =
        projectSnapshot(escapeTripJson(), days, QJsonArray(), QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 1);
    QCOMPARE(snap.days.at(0).placeName, QStringLiteral("Halifax"));
}

void TstDayIdentityProject::invalidDatesYieldDayNumberZero()
{
    QCOMPARE(dayNumber(QDate(), QDate(2026, 9, 28)), 0);
    QCOMPARE(dayNumber(QDate(2026, 9, 26), QDate()), 0);
    QJsonObject day = dayJson(QStringLiteral("bogus"), QStringLiteral("port"),
                              QStringLiteral("Halifax"), QStringLiteral("Canada"));
    QCOMPARE(projectRow(escapeTrip(), day).dayNumber, 0);
}

void TstDayIdentityProject::flightRailHotelKindsPassThrough()
{
    for (const QString &kind : {QStringLiteral("flight"), QStringLiteral("rail"),
                                QStringLiteral("hotel")}) {
        const QJsonObject day = dayJson(QStringLiteral("2026-09-26"), kind,
                                        QStringLiteral("New York"),
                                        QStringLiteral("USA"));
        QCOMPARE(projectRow(escapeTrip(), day).kind, kind);
    }
}

void TstDayIdentityProject::firstVehicleNameTakesFirstNonEmptyInStartOrder()
{
    QJsonArray segments;
    QJsonObject later;
    later.insert(QStringLiteral("start"), QStringLiteral("2026-10-01"));
    later.insert(QStringLiteral("vehicle_name"), QStringLiteral("Later Ship"));
    segments.append(later);
    QJsonObject emptyFirst;
    emptyFirst.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    emptyFirst.insert(QStringLiteral("vehicle_name"), QString());
    segments.append(emptyFirst);
    QJsonObject escape;
    escape.insert(QStringLiteral("start"), QStringLiteral("2026-09-27"));
    escape.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    segments.append(escape);
    segments.append(QStringLiteral("skip-me"));
    QCOMPARE(firstVehicleName(segments), QStringLiteral("Norwegian Escape"));
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(escapeTripJson(), days, segments, QDate(2026, 9, 28));
    QCOMPARE(snap.trip.vehicleName, QStringLiteral("Norwegian Escape"));
}

void TstDayIdentityProject::firstVehicleNameEmptyWhenNoSegments()
{
    QCOMPARE(firstVehicleName(QJsonArray()), QString());
}

void TstDayIdentityProject::snapshotWithoutTripSpanUsesListedDayCount()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("t1"));
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    days.append(dayJson(QStringLiteral("2026-09-29"), QStringLiteral("port"),
                        QStringLiteral("Sydney NS"), QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(trip, days, QJsonArray(), QDate(2026, 9, 28));
    QCOMPARE(snap.trip.dayCount, 2);
    QCOMPARE(snap.liveDate, QDate(2026, 9, 28));
}

void TstDayIdentityProject::snapshotSortsDaysByDate()
{
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-29"), QStringLiteral("port"),
                        QStringLiteral("Sydney NS"), QStringLiteral("Canada")));
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(escapeTripJson(), days, QJsonArray(), QDate(2026, 9, 28));
    QCOMPARE(snap.days.size(), 2);
    QCOMPARE(snap.days.at(0).date, QDate(2026, 9, 28));
    QCOMPARE(snap.days.at(1).date, QDate(2026, 9, 29));
    QCOMPARE(snap.trip.dayCount, 17);
}

void TstDayIdentityProject::vehicleNameFallsBackToTripJsonWhenSegmentsEmpty()
{
    QJsonObject trip = escapeTripJson();
    trip.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    const DayIdentitySnapshot snap =
        projectSnapshot(trip, days, QJsonArray(), QDate(2026, 9, 28));
    QCOMPARE(snap.trip.vehicleName, QStringLiteral("Norwegian Escape"));
}

QTEST_MAIN(TstDayIdentityProject)
#include "tst_day_identity_project.moc"
