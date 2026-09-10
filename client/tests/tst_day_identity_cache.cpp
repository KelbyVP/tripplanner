// Brief 10 seam 2: the last-good day-identity cache. Temp root. No network.
// The file is an interim store; TDD 01 Phase 3 step 3.5 retires it.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>

#include <optional>

#include "DayIdentity.h"
#include "DayIdentityCache.h"
#include "DayIdentityProject.h"

namespace {

struct SeedDay {
    const char *date;
    const char *kind;
    const char *portName;
    const char *country;
};

// tests/fixtures/reference-trip-data.js DAY_DEFS, the seeded Escape calendar.
const SeedDay kSeed[] = {
    {"2026-09-26", "embark", "New York", "USA"},
    {"2026-09-27", "sea", "Atlantic", ""},
    {"2026-09-28", "port", "Halifax", "Canada"},
    {"2026-09-29", "port", "Sydney NS", "Canada"},
    {"2026-09-30", "sea", "Atlantic crossing", ""},
    {"2026-10-01", "sea", "Atlantic crossing", ""},
    {"2026-10-02", "sea", "Atlantic crossing", ""},
    {"2026-10-03", "sea", "Atlantic crossing", ""},
    {"2026-10-04", "port", "Ponta Delgada", "Portugal"},
    {"2026-10-05", "sea", "Atlantic crossing", ""},
    {"2026-10-06", "port", "Madeira", "Portugal"},
    {"2026-10-07", "port", "Gibraltar", "UK territory"},
    {"2026-10-08", "port", "Motril", "Spain"},
    {"2026-10-09", "port", "Melilla", "Spain"},
    {"2026-10-10", "port", "Ibiza", "Spain"},
    {"2026-10-11", "port", "Palma de Mallorca", "Spain"},
    {"2026-10-12", "disembark", "Barcelona", "Spain"},
};

DayIdentitySnapshot escapeSnapshot()
{
    DayIdentitySnapshot snap;
    snap.trip.id = QStringLiteral("trip_escape");
    snap.trip.name = QStringLiteral("Norwegian Escape - New York to Barcelona");
    snap.trip.reservation = QStringLiteral("65851725");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    snap.trip.dayCount = 17;
    snap.liveDate = QDate(2026, 9, 28);

    // K-12. The trip's one leg. Every day of the sailing is inside it, so every
    // row's vehicleName is the name this segment carries.
    TripSegment sail;
    sail.id = QStringLiteral("seg_sail");
    sail.kind = QStringLiteral("sail");
    sail.start = QDate(2026, 9, 26);
    sail.end = QDate(2026, 10, 12);
    sail.vehicleName = QStringLiteral("Norwegian Escape");
    snap.segments.append(sail);

    int index = 0;
    for (const SeedDay &seed : kSeed) {
        DayIdentityRow row;
        row.id = QStringLiteral("day_%1").arg(index, 2, 10, QLatin1Char('0'));
        row.date = QDate::fromString(QString::fromLatin1(seed.date), Qt::ISODate);
        row.kind = QString::fromLatin1(seed.kind);
        row.portName = QString::fromLatin1(seed.portName);
        row.country = QString::fromLatin1(seed.country);
        row.scope = QStringLiteral("scope_escape");
        row.segmentTimeOffsetMin = 0;
        row.portTitle = DayIdentityProject::composePortTitle(row.portName, row.country);
        row.dayNumber = DayIdentityProject::dayNumber(snap.trip.start, row.date);
        row.vehicleName = DayIdentityProject::vehicleNameFor(snap.segments, row.date);
        snap.days.append(row);
        ++index;
    }
    return snap;
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = f.write(bytes) == bytes.size();
    f.close();
    return ok;
}

/// The one calendar record, read straight off the store's collection file.
/// The tests below check what is ON DISK, so they read the file rather than
/// asking the store - a schema that stopped declaring a field would otherwise
/// hide the field's absence behind its own reader.
QJsonObject readRecord(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonArray records = QJsonDocument::fromJson(f.readAll())
                                   .object()
                                   .value(QStringLiteral("records"))
                                   .toArray();
    return records.isEmpty() ? QJsonObject() : records.first().toObject();
}

/// Puts one record back in the store's own file shape. The key is set here
/// because there is exactly one calendar record and the cache reads it by that
/// name; a case that wants a record the cache cannot find writes raw bytes.
bool writeRecord(const QString &path, const QJsonObject &record)
{
    QJsonObject row = record;
    row.insert(QStringLiteral("id"), QStringLiteral("last-good"));
    QJsonArray records;
    records.append(row);
    QJsonObject body;
    body.insert(QStringLiteral("version"), 1);
    body.insert(QStringLiteral("collection"), QStringLiteral("trip_calendar"));
    body.insert(QStringLiteral("records"), records);
    return writeRaw(path, QJsonDocument(body).toJson());
}

} // namespace

class TstDayIdentityCache : public QObject
{
    Q_OBJECT

private slots:
    void writeThenReadTheFullCalendarAndRecomputeDayThree();
    void diskCarriesServerFieldsOnlyAndNoExtraBag();
    void shipTimeOffsetSurvivesAWriteThenRead();
    // Brief 12 PR 6, seam 2: the seven call-time fields on the last-good file.
    void callWindowSurvivesAWriteThenRead();
    void aStoredDayWithoutTheCallWindowReadsBackAsDefaults();
    void aCorruptCallWindowValueDoesNotFailTheRead();
    // K-12, seam 2: the trip's legs on the last-good file.
    void segmentsRoundTripAsServerRowsAndTheVehicleIsDerivedOnRead();
    void aFileWithNoSegmentsKeyReadsBackNamingNoVehicle();
    void aStoredSegmentWithNoSpanNamesNoVehicleOnRead();
    void absentShipTimeOffsetWritesJsonNullUnderTheSameKey();
    void dayWithoutShipTimeOffsetReadsAbsent();
    void missingFileIsAMiss();
    void everyStoredRowUnusableIsAMiss();
    void emptyDaysArrayIsAMiss();
    void missingDaysArrayIsAMiss();
    void corruptJsonIsAMissAndLeavesMemoryAlone();
    void writeToANonWritablePathReturnsFalse();
    void writeRefusesAnEmptyCalendar();
    void writeCreatesAMissingRoot();
    void readDropsARowWithAnUnusableDate();
    void readRecomputesTheLiveDateWhenTheFileHasNone();
    void anEmptyRootWritesNothingAndHitsNothing();
};

void TstDayIdentityCache::writeThenReadTheFullCalendarAndRecomputeDayThree()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));
    QVERIFY(QFile::exists(cache.filePath()));
    QCOMPARE(QFileInfo(cache.filePath()).fileName(), QStringLiteral("trip_calendar.json"));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 17);
    QCOMPARE(back.trip.id, QStringLiteral("trip_escape"));
    QCOMPARE(back.trip.name,
             QStringLiteral("Norwegian Escape - New York to Barcelona"));
    QCOMPARE(back.trip.reservation, QStringLiteral("65851725"));
    QCOMPARE(back.trip.start, QDate(2026, 9, 26));
    QCOMPARE(back.trip.end, QDate(2026, 10, 12));
    QCOMPARE(back.trip.dayCount, 17);
    QCOMPARE(back.liveDate, QDate(2026, 9, 28));

    // Projection re-runs on read: Halifax is day 3 with a composed title.
    const DayIdentityRow halifax = back.days.at(2);
    QCOMPARE(halifax.date, QDate(2026, 9, 28));
    QCOMPARE(halifax.dayNumber, 3);
    QCOMPARE(halifax.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(halifax.kind, QStringLiteral("port"));
    QCOMPARE(halifax.scope, QStringLiteral("scope_escape"));

    // 2026-10-05 carries Atlantic crossing round trip.
    const DayIdentityRow oct05 = back.days.at(9);
    QCOMPARE(oct05.date, QDate(2026, 10, 5));
    QCOMPARE(oct05.portTitle, QStringLiteral("Atlantic crossing"));
    QCOMPARE(oct05.dayNumber, 10);
    QCOMPARE(back.days.at(16).dayNumber, 17);
}

void TstDayIdentityCache::diskCarriesServerFieldsOnlyAndNoExtraBag()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    const QJsonObject root = readRecord(cache.filePath());
    const QStringList rootKeys = root.keys();
    QCOMPARE(QSet<QString>(rootKeys.begin(), rootKeys.end()),
             QSet<QString>({QStringLiteral("id"), QStringLiteral("trip"),
                            QStringLiteral("live_date"), QStringLiteral("days"),
                            QStringLiteral("segments")}));
    QCOMPARE(root.value(QStringLiteral("id")).toString(), QStringLiteral("last-good"));
    QCOMPARE(root.value(QStringLiteral("live_date")).toString(),
             QStringLiteral("2026-09-28"));

    const QJsonObject trip = root.value(QStringLiteral("trip")).toObject();
    const QStringList tripKeys = trip.keys();
    QCOMPARE(QSet<QString>(tripKeys.begin(), tripKeys.end()),
             QSet<QString>({QStringLiteral("id"), QStringLiteral("name"),
                            QStringLiteral("reservation"), QStringLiteral("start"),
                            QStringLiteral("end")}));
    QCOMPARE(trip.value(QStringLiteral("start")).toString(), QStringLiteral("2026-09-26"));
    QCOMPARE(trip.value(QStringLiteral("end")).toString(), QStringLiteral("2026-10-12"));

    const QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QCOMPARE(days.size(), 17);
    const QJsonObject halifax = days.at(2).toObject();
    // K26: every key named and typed. No portTitle, no dayNumber, no extra bag.
    const QStringList dayKeys = halifax.keys();
    QCOMPARE(QSet<QString>(dayKeys.begin(), dayKeys.end()),
             QSet<QString>({QStringLiteral("id"), QStringLiteral("date"),
                            QStringLiteral("kind"), QStringLiteral("place_name"),
                            QStringLiteral("country"), QStringLiteral("scope"),
                            QStringLiteral("segment_time_offset_min"),
                            // Brief 12 K9: seven named, typed columns. No bag.
                            QStringLiteral("arrival"), QStringLiteral("gangway_open"),
                            QStringLiteral("all_aboard"), QStringLiteral("tender"),
                            QStringLiteral("tender_out_min"),
                            QStringLiteral("tender_back_min"),
                            QStringLiteral("gangway_queue_min")}));
    QCOMPARE(dayKeys.size(), 14);
    QCOMPARE(halifax.value(QStringLiteral("date")).toString(), QStringLiteral("2026-09-28"));
    QCOMPARE(halifax.value(QStringLiteral("place_name")).toString(), QStringLiteral("Halifax"));
    QCOMPARE(halifax.value(QStringLiteral("country")).toString(), QStringLiteral("Canada"));
    QVERIFY(halifax.value(QStringLiteral("segment_time_offset_min")).isDouble());

    const QString raw = QString::fromUtf8(QJsonDocument(root).toJson());
    QVERIFY(!raw.contains(QStringLiteral("portTitle")));
    QVERIFY(!raw.contains(QStringLiteral("dayNumber")));
    QVERIFY(!raw.contains(QStringLiteral("extra")));
    // Brief 12 K10: the names are locked. all_aboard, never allAboard;
    // gangway_queue_min is the only gangway-queue column.
    QVERIFY(!raw.contains(QStringLiteral("allAboard")));
    QVERIFY(!raw.contains(QStringLiteral("\"queue_min\"")));
}

void TstDayIdentityCache::shipTimeOffsetSurvivesAWriteThenRead()
{
    // Design brief 15 K9 and Brief 13 both fail without this value.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    DayIdentitySnapshot snap = escapeSnapshot();
    snap.days[2].segmentTimeOffsetMin = 360;
    snap.days[16].segmentTimeOffsetMin = -240;
    QVERIFY(cache.write(snap));

    const QJsonArray days = readRecord(cache.filePath()).value(QStringLiteral("days")).toArray();
    QCOMPARE(days.at(2).toObject().value(QStringLiteral("segment_time_offset_min")).toInt(), 360);
    QCOMPARE(days.at(16).toObject().value(QStringLiteral("segment_time_offset_min")).toInt(), -240);

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QVERIFY(back.days.at(2).segmentTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(2).segmentTimeOffsetMin.value(), 360);
    QVERIFY(back.days.at(16).segmentTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(16).segmentTimeOffsetMin.value(), -240);
    // The seed gives every other day an engaged 0, and a written 0 round-trips
    // as an engaged 0, not as an absence.
    QVERIFY(back.days.at(3).segmentTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(3).segmentTimeOffsetMin.value(), 0);
}

void TstDayIdentityCache::callWindowSurvivesAWriteThenRead()
{
    // Brief 12 K6/K7. The last-good file is the whole of the offline answer: a
    // remembered call time beats no call time, and it can only be remembered if
    // it was written. Nothing here parses - the strings round trip verbatim.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    DayIdentitySnapshot snap = escapeSnapshot();
    snap.days[2].arrival = QStringLiteral("08:00");
    snap.days[2].gangwayOpen = QStringLiteral("08:00");
    snap.days[2].allAboardHhmm = QStringLiteral("16:30");
    snap.days[2].tender = true;
    snap.days[2].tenderOutMin = 25;
    snap.days[2].tenderBackMin = 30;
    snap.days[2].gangwayQueueMin = 12;
    QVERIFY(cache.write(snap));

    const QJsonArray days = readRecord(cache.filePath()).value(QStringLiteral("days")).toArray();
    const QJsonObject halifax = days.at(2).toObject();
    QCOMPARE(halifax.value(QStringLiteral("arrival")).toString(), QStringLiteral("08:00"));
    QCOMPARE(halifax.value(QStringLiteral("gangway_open")).toString(), QStringLiteral("08:00"));
    QCOMPARE(halifax.value(QStringLiteral("all_aboard")).toString(), QStringLiteral("16:30"));
    QCOMPARE(halifax.value(QStringLiteral("tender")).toBool(), true);
    QCOMPARE(halifax.value(QStringLiteral("tender_out_min")).toInt(), 25);
    QCOMPARE(halifax.value(QStringLiteral("tender_back_min")).toInt(), 30);
    QCOMPARE(halifax.value(QStringLiteral("gangway_queue_min")).toInt(), 12);

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    const DayIdentityRow row = back.days.at(2);
    QCOMPARE(row.arrival, QStringLiteral("08:00"));
    QCOMPARE(row.gangwayOpen, QStringLiteral("08:00"));
    QCOMPARE(row.allAboardHhmm, QStringLiteral("16:30"));
    QVERIFY(row.tender);
    QCOMPARE(row.tenderOutMin, 25);
    QCOMPARE(row.tenderBackMin, 30);
    QCOMPARE(row.gangwayQueueMin, 12);

    // K26 is unchanged by the seven: portTitle, dayNumber and dayCount still
    // come from re-projection, not from disk.
    QCOMPARE(row.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(row.dayNumber, 3);
    QCOMPARE(back.trip.dayCount, 17);

    // A sea day round trips as the defaults, so the file never invents a window.
    const DayIdentityRow sea = back.days.at(1);
    QVERIFY(sea.arrival.isEmpty());
    QVERIFY(sea.gangwayOpen.isEmpty());
    QVERIFY(sea.allAboardHhmm.isEmpty());
    QVERIFY(!sea.tender);
    QCOMPARE(sea.gangwayQueueMin, 0);
}

void TstDayIdentityCache::aStoredDayWithoutTheCallWindowReadsBackAsDefaults()
{
    // A last-good file written by the Brief 10 client has none of the seven.
    // It must still read, and the day it names must simply have no window.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("day_halifax"));
    day.insert(QStringLiteral("date"), QStringLiteral("2026-09-28"));
    day.insert(QStringLiteral("kind"), QStringLiteral("port"));
    day.insert(QStringLiteral("place_name"), QStringLiteral("Halifax"));
    day.insert(QStringLiteral("country"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), 0);
    QJsonArray days;
    days.append(day);
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip_escape"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    QJsonObject root;
    root.insert(QStringLiteral("trip"), trip);
    root.insert(QStringLiteral("live_date"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 1);
    const DayIdentityRow row = back.days.at(0);
    QVERIFY(row.arrival.isEmpty());
    QVERIFY(row.gangwayOpen.isEmpty());
    QVERIFY(row.allAboardHhmm.isEmpty());
    QVERIFY(!row.tender);
    QCOMPARE(row.tenderOutMin, 0);
    QCOMPARE(row.tenderBackMin, 0);
    QCOMPARE(row.gangwayQueueMin, 0);
    QCOMPARE(row.dayNumber, 3);
}

void TstDayIdentityCache::aCorruptCallWindowValueDoesNotFailTheRead()
{
    // A hand-edited file with the wrong type in one cell is not a miss. The
    // day still reads, with that one value at its default, because dropping the
    // whole calendar over a bad duration would take the offline screen down.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    QJsonObject root = readRecord(cache.filePath());
    QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QJsonObject halifax = days.at(2).toObject();
    halifax.insert(QStringLiteral("tender"), 7);
    halifax.insert(QStringLiteral("gangway_queue_min"), QStringLiteral("abc"));
    halifax.insert(QStringLiteral("all_aboard"), QJsonArray());
    days.replace(2, halifax);
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 17);
    QVERIFY(!back.days.at(2).tender);
    QCOMPARE(back.days.at(2).gangwayQueueMin, 0);
    QVERIFY(back.days.at(2).allAboardHhmm.isEmpty());
    QCOMPARE(back.days.at(2).portName, QStringLiteral("Halifax"));
}

void TstDayIdentityCache::segmentsRoundTripAsServerRowsAndTheVehicleIsDerivedOnRead()
{
    // The file stores the SEGMENT ROWS, under the server column names, and not
    // the resolved per-day answer. Storing the answer would make this writer a
    // second author of it; storing the rows means read() re-runs the one rule.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    const QJsonArray segments =
        readRecord(cache.filePath()).value(QStringLiteral("segments")).toArray();
    QCOMPARE(segments.size(), 1);
    const QJsonObject sail = segments.first().toObject();
    const QStringList keys = sail.keys();
    QCOMPARE(QSet<QString>(keys.begin(), keys.end()),
             QSet<QString>({QStringLiteral("id"), QStringLiteral("kind"),
                            QStringLiteral("start"), QStringLiteral("end"),
                            QStringLiteral("vehicle_name")}));
    QCOMPARE(sail.value(QStringLiteral("start")).toString(), QStringLiteral("2026-09-26"));
    QCOMPARE(sail.value(QStringLiteral("end")).toString(), QStringLiteral("2026-10-12"));
    QCOMPARE(sail.value(QStringLiteral("vehicle_name")).toString(),
             QStringLiteral("Norwegian Escape"));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.segments.size(), 1);
    QCOMPARE(back.segments.at(0).start, QDate(2026, 9, 26));
    QCOMPARE(back.days.at(2).vehicleName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(back.days.at(16).vehicleName, QStringLiteral("Norwegian Escape"));
}

void TstDayIdentityCache::aFileWithNoSegmentsKeyReadsBackNamingNoVehicle()
{
    // A Brief 10 file, or one written before K-12. It is a HIT, not a miss: the
    // calendar still paints. Every day simply names no vehicle until the next
    // successful refresh writes the legs.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    QJsonObject record = readRecord(cache.filePath());
    record.remove(QStringLiteral("segments"));
    QVERIFY(writeRecord(cache.filePath(), record));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 17);
    QVERIFY(back.segments.isEmpty());
    QVERIFY(back.days.at(2).vehicleName.isEmpty());
    QCOMPARE(back.days.at(2).portTitle, QStringLiteral("Halifax, Canada"));
}

void TstDayIdentityCache::aStoredSegmentWithNoSpanNamesNoVehicleOnRead()
{
    // D2 on the cached path, not only the live one: the rule is one function.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    DayIdentitySnapshot snap = escapeSnapshot();
    snap.segments[0].end = QDate();
    QVERIFY(cache.write(snap));

    QJsonObject stored = readRecord(cache.filePath());
    QCOMPARE(stored.value(QStringLiteral("segments")).toArray().first().toObject()
                 .value(QStringLiteral("end")).toString(),
             QString());

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.segments.size(), 1);
    QVERIFY(back.days.at(2).vehicleName.isEmpty());
}

void TstDayIdentityCache::absentShipTimeOffsetWritesJsonNullUnderTheSameKey()
{
    // K26 pins the day object's key set as one literal list. An absent offset
    // therefore writes JSON null under the same key rather than dropping it,
    // so the key set never varies with the data, and null reads back as
    // nullopt (C13) rather than as a UTC zero.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    DayIdentitySnapshot snap = escapeSnapshot();
    snap.days[2].segmentTimeOffsetMin = 360;
    snap.days[3].segmentTimeOffsetMin = std::nullopt;
    QVERIFY(cache.write(snap));

    const QJsonArray days = readRecord(cache.filePath()).value(QStringLiteral("days")).toArray();
    const QJsonObject sydney = days.at(3).toObject();
    QVERIFY(sydney.contains(QStringLiteral("segment_time_offset_min")));
    QVERIFY(sydney.value(QStringLiteral("segment_time_offset_min")).isNull());
    const QStringList sydneyKeys = sydney.keys();
    const QStringList halifaxKeys = days.at(2).toObject().keys();
    QCOMPARE(QSet<QString>(sydneyKeys.begin(), sydneyKeys.end()),
             QSet<QString>(halifaxKeys.begin(), halifaxKeys.end()));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QVERIFY(!back.days.at(3).segmentTimeOffsetMin.has_value());
    QVERIFY(back.days.at(2).segmentTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(2).segmentTimeOffsetMin.value(), 360);
    QCOMPARE(back.days.at(3).portName, QStringLiteral("Sydney NS"));
}

void TstDayIdentityCache::dayWithoutShipTimeOffsetReadsAbsent()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("day_halifax"));
    day.insert(QStringLiteral("date"), QStringLiteral("2026-09-28"));
    day.insert(QStringLiteral("kind"), QStringLiteral("port"));
    day.insert(QStringLiteral("place_name"), QStringLiteral("Halifax"));
    day.insert(QStringLiteral("country"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    QJsonArray days;
    days.append(day);
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip_escape"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    QJsonObject root;
    root.insert(QStringLiteral("trip"), trip);
    root.insert(QStringLiteral("live_date"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 1);
    QVERIFY(!back.days.at(0).segmentTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(0).dayNumber, 3);
}

void TstDayIdentityCache::missingFileIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(QDir(tmp.path()).filePath(QStringLiteral("days")));
    DayIdentitySnapshot back;
    QVERIFY(!cache.read(&back));
    QVERIFY(back.days.isEmpty());
    QVERIFY(!cache.read(nullptr));
}

void TstDayIdentityCache::everyStoredRowUnusableIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    QJsonObject root = readRecord(cache.filePath());
    QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QJsonArray broken;
    for (const QJsonValue &value : days) {
        QJsonObject day = value.toObject();
        day.insert(QStringLiteral("date"), QStringLiteral("soon"));
        broken.append(day);
    }
    root.insert(QStringLiteral("days"), broken);
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot loaded = escapeSnapshot();
    QVERIFY(!cache.read(&loaded));
    QCOMPARE(loaded.days.size(), 17);
}

void TstDayIdentityCache::emptyDaysArrayIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QJsonObject root;
    root.insert(QStringLiteral("trip"), QJsonObject());
    root.insert(QStringLiteral("live_date"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), QJsonArray());
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(!cache.read(&back));
}

void TstDayIdentityCache::missingDaysArrayIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QJsonObject root;
    root.insert(QStringLiteral("trip"), QJsonObject());
    root.insert(QStringLiteral("live_date"), QStringLiteral("2026-09-28"));
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(!cache.read(&back));

    // A JSON array at the root is not this file either.
    QVERIFY(writeRaw(cache.filePath(), QByteArrayLiteral("[]")));
    QVERIFY(!cache.read(&back));
}

void TstDayIdentityCache::corruptJsonIsAMissAndLeavesMemoryAlone()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeRaw(cache.filePath(), QByteArrayLiteral("{ not json")));

    DayIdentitySnapshot loaded = escapeSnapshot();
    QVERIFY(!cache.read(&loaded));
    QCOMPARE(loaded.days.size(), 17);
    QCOMPARE(loaded.days.at(2).portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(loaded.days.at(2).vehicleName, QStringLiteral("Norwegian Escape"));
}

void TstDayIdentityCache::writeToANonWritablePathReturnsFalse()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));

    DayIdentityCache cache(QDir(blocker).filePath(QStringLiteral("days")));
    QVERIFY(!cache.write(escapeSnapshot()));
    DayIdentitySnapshot back;
    QVERIFY(!cache.read(&back));

    // A directory where the file belongs cannot be opened for writing either.
    DayIdentityCache blocked(tmp.path());
    QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("trip_calendar.json")));
    QVERIFY(!blocked.write(escapeSnapshot()));
    QVERIFY(!blocked.read(&back));
    QVERIFY(back.days.isEmpty());
}

void TstDayIdentityCache::writeRefusesAnEmptyCalendar()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot snap = escapeSnapshot();
    snap.days.clear();
    QVERIFY(!cache.write(snap));
    QVERIFY(!QFile::exists(cache.filePath()));
}

void TstDayIdentityCache::writeCreatesAMissingRoot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString nested = QDir(tmp.path()).filePath(QStringLiteral("nested/days"));
    QVERIFY(!QFileInfo::exists(nested));
    DayIdentityCache cache(nested);
    QVERIFY(cache.write(escapeSnapshot()));
    QVERIFY(QFileInfo(nested).isDir());
    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 17);
}

void TstDayIdentityCache::readDropsARowWithAnUnusableDate()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    QJsonObject root = readRecord(cache.filePath());
    QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QJsonObject broken = days.at(4).toObject();
    broken.insert(QStringLiteral("date"), QStringLiteral("soon"));
    days.replace(4, broken);
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 16);
    QCOMPARE(back.days.at(2).dayNumber, 3);
    QCOMPARE(back.days.at(4).date, QDate(2026, 10, 1));
}

void TstDayIdentityCache::readRecomputesTheLiveDateWhenTheFileHasNone()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QJsonObject root = QJsonObject();
    {
        DayIdentityCache seedCache(tmp.path());
        QVERIFY(seedCache.write(escapeSnapshot()));
        root = readRecord(seedCache.filePath());
    }
    root.remove(QStringLiteral("live_date"));
    QVERIFY(writeRecord(cache.filePath(), root));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.liveDate, QDate(2026, 9, 26));
}

/// TDD step 3.5. An empty root used to resolve to the working directory, so a
/// cache built without one dropped last-good.json wherever the app happened to
/// start and then read it back on the next run from wherever THAT run started.
/// It now holds nothing, which is what LeaveByCache already promised one screen
/// over.
void TstDayIdentityCache::anEmptyRootWritesNothingAndHitsNothing()
{
    DayIdentityCache cache((QString()));
    QVERIFY(cache.filePath().isEmpty());
    QVERIFY(!cache.write(escapeSnapshot()));
    DayIdentitySnapshot back;
    QVERIFY(!cache.read(&back));
    QVERIFY(back.days.isEmpty());
}

QTEST_MAIN(TstDayIdentityCache)
#include "tst_day_identity_cache.moc"
