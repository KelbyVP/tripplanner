// Brief 10 seam 1: pure day-identity projection. No network. No clock. No cache.
// Every case calls DayIdentityProject directly with server-shaped JSON.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QFile>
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
    day.insert(QStringLiteral("place_name"), portName);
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

/// Brief 12 K9/K10: the seven call-time keys under the locked server column
/// names. all_aboard, never allAboard; gangway_queue_min is the only
/// gangway-queue column.
QJsonObject withCallWindow(QJsonObject day, const QJsonValue &arrival,
                           const QJsonValue &gangwayOpen, const QJsonValue &allAboard,
                           const QJsonValue &tender, const QJsonValue &tenderOut,
                           const QJsonValue &tenderBack, const QJsonValue &queue)
{
    day.insert(QStringLiteral("arrival"), arrival);
    day.insert(QStringLiteral("gangway_open"), gangwayOpen);
    day.insert(QStringLiteral("all_aboard"), allAboard);
    day.insert(QStringLiteral("tender"), tender);
    day.insert(QStringLiteral("tender_out_min"), tenderOut);
    day.insert(QStringLiteral("tender_back_min"), tenderBack);
    day.insert(QStringLiteral("gangway_queue_min"), queue);
    return day;
}

/// Every one of the seven at the value a sea day carries: empty, false, zero.
void verifyDefaults(const DayIdentityRow &row)
{
    QVERIFY(row.arrival.isEmpty());
    QVERIFY(row.gangwayOpen.isEmpty());
    QVERIFY(row.allAboardHhmm.isEmpty());
    QVERIFY(!row.tender);
    QCOMPARE(row.tenderOutMin, 0);
    QCOMPARE(row.tenderBackMin, 0);
    QCOMPARE(row.gangwayQueueMin, 0);
}

/// The production source, for the one structural case below. A behavioural
/// assertion cannot see the difference between two coercions that agree today
/// and a single coercion wearing two names; only the text can.
QString projectSource()
{
    QFile source(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/kit/DayIdentityProject.cpp"));
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(source.readAll());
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
    // Brief 12 PR 6, seam 1: the seven call-time keys.
    void callWindowProjectsTheSevenServerKeys();
    void aTenderCallCarriesItsThreeDurations();
    void aSeaDayProjectsTheEmptyDefaults();
    void anItemMissingTheSevenProjectsTheSameDefaults();
    void aStringTenderAndStringDurationCoerce();
    void anUnusableDurationIsZeroAndANegativeOnePassesThrough();
    void theClocksAreStoredVerbatimAndNeverNormalized();
    void aStoredClockWithWhitespaceReachesEveryReaderTrimmed();
    void theCallWindowNeverRoutesThroughTheOffsetCoercion();
    void theDurationCoercionDoesNotCallTheOffsetCoercion();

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
    // K11: an empty place_name yields an empty title. Country is never the title.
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
    day.insert(QStringLiteral("segment_time_offset_min"), 360);
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.segmentTimeOffsetMin.value(), 360);
}

void TstDayIdentityProject::shipTimeOffsetAsStringProjects()
{
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("segment_time_offset_min"), QStringLiteral("-240"));
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.segmentTimeOffsetMin.value(), -240);
}

void TstDayIdentityProject::shipTimeOffsetZeroProjectsAsAnEngagedZero()
{
    // C13's other half. A day whose ship clock genuinely runs on UTC sent a 0
    // and must not read back as "unknown", or the fix has only moved the
    // collision to the other side.
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("segment_time_offset_min"), 0);
    DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.segmentTimeOffsetMin.value(), 0);

    // Same for a hand-edited cache file that spelt the zero as a string.
    day.insert(QStringLiteral("segment_time_offset_min"), QStringLiteral(" 0 "));
    row = projectRow(escapeTrip(), day);
    QVERIFY(row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.segmentTimeOffsetMin.value(), 0);
}

void TstDayIdentityProject::missingShipTimeOffsetIsAbsent()
{
    // tdd-01 6.4.3 C13: absent is nullopt, never 0. A days row the server never
    // gave an offset for is not a UTC day.
    QVERIFY(!projectRow(escapeTrip(), halifaxJson()).segmentTimeOffsetMin.has_value());
}

void TstDayIdentityProject::nonNumericShipTimeOffsetIsAbsentAndRowKept()
{
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("segment_time_offset_min"), QStringLiteral("later"));
    DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(!row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));

    day.insert(QStringLiteral("segment_time_offset_min"), true);
    QVERIFY(!projectRow(escapeTrip(), day).segmentTimeOffsetMin.has_value());

    day.insert(QStringLiteral("segment_time_offset_min"), QJsonValue());
    row = projectRow(escapeTrip(), day);
    QVERIFY(!row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.id, QStringLiteral("day_halifax"));
}

void TstDayIdentityProject::callWindowProjectsTheSevenServerKeys()
{
    // Brief 12 K9. This layer is the wire and the last-good file, so the three
    // clocks stay the HH:MM strings the server sent. Minutes are DayRow's
    // representation and are produced at rowFrom, one layer down.
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral("08:00"), QStringLiteral("08:00"),
                       QStringLiteral("16:30"), false, 0, 0, 0));
    QCOMPARE(row.arrival, QStringLiteral("08:00"));
    QCOMPARE(row.gangwayOpen, QStringLiteral("08:00"));
    QCOMPARE(row.allAboardHhmm, QStringLiteral("16:30"));
    QVERIFY(!row.tender);
    QCOMPARE(row.tenderOutMin, 0);
    QCOMPARE(row.tenderBackMin, 0);
    QCOMPARE(row.gangwayQueueMin, 0);
    // The Brief 10 fields are untouched by the new ones.
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(row.dayNumber, 3);
}

void TstDayIdentityProject::aTenderCallCarriesItsThreeDurations()
{
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral("07:30"), QStringLiteral("08:15"),
                       QStringLiteral("16:30"), true, 25, 30, 10));
    QVERIFY(row.tender);
    QCOMPARE(row.arrival, QStringLiteral("07:30"));
    QCOMPARE(row.gangwayOpen, QStringLiteral("08:15"));
    QCOMPARE(row.tenderOutMin, 25);
    QCOMPARE(row.tenderBackMin, 30);
    QCOMPARE(row.gangwayQueueMin, 10);
}

void TstDayIdentityProject::aSeaDayProjectsTheEmptyDefaults()
{
    // K19 makes every column optional, so a sea day is saved as empty string,
    // false and zero rather than as an absent key.
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        withCallWindow(dayJson(QStringLiteral("day_sea"), QStringLiteral("2026-09-27"),
                               QStringLiteral("sea"), QStringLiteral("Atlantic"), QString()),
                       QString(), QString(), QString(), false, 0, 0, 0));
    verifyDefaults(row);
    QCOMPARE(row.dayNumber, 2);
}

void TstDayIdentityProject::anItemMissingTheSevenProjectsTheSameDefaults()
{
    // K9 rule 2. A last-good file written before Brief 12, or a server that has
    // not run 013 yet, sends no such keys at all. That is the same day as one
    // that sent empties - not a fault, and never a partial window.
    verifyDefaults(projectRow(escapeTrip(), halifaxJson()));
}

void TstDayIdentityProject::aStringTenderAndStringDurationCoerce()
{
    // A hand-edited cache file, or a text body, may spell a bool or a number as
    // a string. That is a shape the projection tolerates rather than a day it
    // drops.
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral("08:00"), QStringLiteral("08:00"),
                       QStringLiteral("16:30"), QStringLiteral("true"),
                       QStringLiteral(" 25 "), QStringLiteral("30"),
                       QStringLiteral("12")));
    QVERIFY(row.tender);
    QCOMPARE(row.tenderOutMin, 25);
    QCOMPARE(row.tenderBackMin, 30);
    QCOMPARE(row.gangwayQueueMin, 12);

    // Case does not matter, and anything that is not "true" is false. A bool
    // column has no third answer, so an unreadable value reads as no tender.
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("tender"), QStringLiteral("TRUE"));
    QVERIFY(projectRow(escapeTrip(), day).tender);
    day.insert(QStringLiteral("tender"), QStringLiteral("no"));
    QVERIFY(!projectRow(escapeTrip(), day).tender);
    day.insert(QStringLiteral("tender"), 1);
    QVERIFY(!projectRow(escapeTrip(), day).tender);
    day.insert(QStringLiteral("tender"), QJsonValue());
    QVERIFY(!projectRow(escapeTrip(), day).tender);
    day.insert(QStringLiteral("tender"), true);
    QVERIFY(projectRow(escapeTrip(), day).tender);
}

void TstDayIdentityProject::anUnusableDurationIsZeroAndANegativeOnePassesThrough()
{
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("gangway_queue_min"), QStringLiteral("abc"));
    QCOMPARE(projectRow(escapeTrip(), day).gangwayQueueMin, 0);
    day.insert(QStringLiteral("gangway_queue_min"), QJsonValue());
    QCOMPARE(projectRow(escapeTrip(), day).gangwayQueueMin, 0);
    day.insert(QStringLiteral("gangway_queue_min"), true);
    QCOMPARE(projectRow(escapeTrip(), day).gangwayQueueMin, 0);

    // A negative duration is nonsense, and assertDayAshore is what refuses it
    // on the way in. The client repeats the server's answer rather than
    // inventing a correction that would hide the bad row.
    day.insert(QStringLiteral("gangway_queue_min"), -5);
    day.insert(QStringLiteral("tender_out_min"), -1);
    const DayIdentityRow row = projectRow(escapeTrip(), day);
    QCOMPARE(row.gangwayQueueMin, -5);
    QCOMPARE(row.tenderOutMin, -1);
    QCOMPARE(row.id, QStringLiteral("day_halifax"));
}

void TstDayIdentityProject::theClocksAreStoredVerbatimAndNeverNormalized()
{
    // K9's reason for keeping strings here: a minute count written back would
    // silently normalize a malformed curator value, and the K5 hide on the next
    // read would be gone. An unpadded "8:00" stays "8:00" at this layer and is
    // rejected one layer down, where TimeDomain::parseShipHhmm answers -1.
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral("8:00"), QStringLiteral("24:00"),
                       QStringLiteral("aa:bb"), false, 0, 0, 0));
    QCOMPARE(row.arrival, QStringLiteral("8:00"));
    QCOMPARE(row.gangwayOpen, QStringLiteral("24:00"));
    QCOMPARE(row.allAboardHhmm, QStringLiteral("aa:bb"));

    // A non-string clock is not a clock. It reads as absent, not as a coerced
    // number, so nothing downstream can format it.
    QJsonObject day = halifaxJson();
    day.insert(QStringLiteral("arrival"), 800);
    QVERIFY(projectRow(escapeTrip(), day).arrival.isEmpty());
}

void TstDayIdentityProject::aStoredClockWithWhitespaceReachesEveryReaderTrimmed()
{
    // Two client readers, one legal stored value, two answers. The server
    // validates all_aboard through a parse that TRIMS, and 013 puts no pattern
    // on the column, so " 16:30" was a 200 and " 16:30" is what a pre-fix row
    // still returns. The diary trims and paints the gangway-close row red;
    // TimeDomain::parseShipHhmm is strict and no-trim, so the leave-by chip
    // disappears on the same day. The projection is the client's one wire seam,
    // so the whitespace dies here and both readers see one string.
    //
    // Padding is NOT rescued: " 8:00 " is still "8:00", still unusable, still
    // hidden by K5. Trimming is not normalizing a format.
    const DayIdentityRow row = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral("\t08:00"),
                       QStringLiteral("08:00 "), QStringLiteral(" 16:30 "),
                       false, 0, 0, 0));
    QCOMPARE(row.arrival, QStringLiteral("08:00"));
    QCOMPARE(row.gangwayOpen, QStringLiteral("08:00"));
    QCOMPARE(row.allAboardHhmm, QStringLiteral("16:30"));

    const DayIdentityRow unpadded = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral(" 8:00 "), QJsonValue(),
                       QJsonValue(), false, 0, 0, 0));
    QCOMPARE(unpadded.arrival, QStringLiteral("8:00"));

    // A blank column stays blank rather than becoming a written empty string.
    const DayIdentityRow blank = projectRow(
        escapeTrip(),
        withCallWindow(halifaxJson(), QStringLiteral("   "), QJsonValue(),
                       QJsonValue(), false, 0, 0, 0));
    QVERIFY(blank.arrival.isEmpty());
}

void TstDayIdentityProject::theCallWindowNeverRoutesThroughTheOffsetCoercion()
{
    // The two coercions answer differently on purpose and must not be merged:
    // an absent clock offset is nullopt (0 is UTC), an absent duration is 0.
    QJsonObject day = withCallWindow(halifaxJson(), QStringLiteral("08:00"),
                                     QStringLiteral("08:00"), QStringLiteral("16:30"),
                                     false, 0, 0, 0);
    DayIdentityRow row = projectRow(escapeTrip(), day);
    QVERIFY(!row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.gangwayQueueMin, 0);

    day.insert(QStringLiteral("segment_time_offset_min"), 360);
    row = projectRow(escapeTrip(), day);
    QVERIFY(row.segmentTimeOffsetMin.has_value());
    QCOMPARE(row.segmentTimeOffsetMin.value(), 360);
    QCOMPARE(row.gangwayQueueMin, 0);
    QCOMPARE(row.allAboardHhmm, QStringLiteral("16:30"));
}

void TstDayIdentityProject::theDurationCoercionDoesNotCallTheOffsetCoercion()
{
    // The case above pins the two answers; this pins the two contracts. Written
    // as `offsetMinutesFrom(value).value_or(0)`, every future tightening of the
    // offset rule - a range check, a rejection of a negative - would silently
    // become a duration rule too, and the values would agree right up until the
    // day one of them was meant not to. What the two genuinely share is the
    // JSON tolerance, so that is what they share: one neutral primitive, and
    // each coercion owning its own answer for "absent".
    const QString source = projectSource();
    QVERIFY(!source.isEmpty());
    const int start = source.indexOf(QStringLiteral("int durationMinutesFrom("));
    QVERIFY(start >= 0);
    const int end = source.indexOf(QStringLiteral("\n}"), start);
    QVERIFY(end > start);
    const QString body = source.mid(start, end - start);
    QVERIFY2(!body.contains(QStringLiteral("offsetMinutesFrom")),
             qPrintable(body));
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
