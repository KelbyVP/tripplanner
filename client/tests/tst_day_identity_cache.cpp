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
    {"2026-10-05", "sea", "", ""},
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
    snap.trip.ship = QStringLiteral("Norwegian Escape");
    snap.trip.reservation = QStringLiteral("65851725");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    snap.trip.dayCount = 17;
    snap.liveDate = QDate(2026, 9, 28);

    int index = 0;
    for (const SeedDay &seed : kSeed) {
        DayIdentityRow row;
        row.id = QStringLiteral("day_%1").arg(index, 2, 10, QLatin1Char('0'));
        row.date = QDate::fromString(QString::fromLatin1(seed.date), Qt::ISODate);
        row.kind = QString::fromLatin1(seed.kind);
        row.portName = QString::fromLatin1(seed.portName);
        row.country = QString::fromLatin1(seed.country);
        row.scope = QStringLiteral("scope_escape");
        row.shipTimeOffsetMin = 0;
        row.portTitle = DayIdentityProject::composePortTitle(row.portName, row.country);
        row.dayNumber = DayIdentityProject::dayNumber(snap.trip.start, row.date);
        snap.days.append(row);
        ++index;
    }
    return snap;
}

QJsonObject readDisk(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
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

} // namespace

class TstDayIdentityCache : public QObject
{
    Q_OBJECT

private slots:
    void writeThenReadTheFullCalendarAndRecomputeDayThree();
    void diskCarriesServerFieldsOnlyAndNoExtraBag();
    void shipTimeOffsetSurvivesAWriteThenRead();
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
};

void TstDayIdentityCache::writeThenReadTheFullCalendarAndRecomputeDayThree()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));
    QVERIFY(QFile::exists(cache.filePath()));
    QCOMPARE(QFileInfo(cache.filePath()).fileName(), QStringLiteral("last-good.json"));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 17);
    QCOMPARE(back.trip.id, QStringLiteral("trip_escape"));
    QCOMPARE(back.trip.ship, QStringLiteral("Norwegian Escape"));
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

    // K12 survives the round trip: 2026-10-05 stays empty.
    const DayIdentityRow oct05 = back.days.at(9);
    QCOMPARE(oct05.date, QDate(2026, 10, 5));
    QVERIFY(oct05.portTitle.isEmpty());
    QCOMPARE(oct05.dayNumber, 10);
    QCOMPARE(back.days.at(16).dayNumber, 17);
}

void TstDayIdentityCache::diskCarriesServerFieldsOnlyAndNoExtraBag()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));

    const QJsonObject root = readDisk(cache.filePath());
    const QStringList rootKeys = root.keys();
    QCOMPARE(QSet<QString>(rootKeys.begin(), rootKeys.end()),
             QSet<QString>({QStringLiteral("trip"), QStringLiteral("liveDate"),
                            QStringLiteral("days")}));
    QCOMPARE(root.value(QStringLiteral("liveDate")).toString(),
             QStringLiteral("2026-09-28"));

    const QJsonObject trip = root.value(QStringLiteral("trip")).toObject();
    const QStringList tripKeys = trip.keys();
    QCOMPARE(QSet<QString>(tripKeys.begin(), tripKeys.end()),
             QSet<QString>({QStringLiteral("id"), QStringLiteral("name"),
                            QStringLiteral("ship"), QStringLiteral("reservation"),
                            QStringLiteral("start"), QStringLiteral("end")}));
    QCOMPARE(trip.value(QStringLiteral("start")).toString(), QStringLiteral("2026-09-26"));
    QCOMPARE(trip.value(QStringLiteral("end")).toString(), QStringLiteral("2026-10-12"));

    const QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QCOMPARE(days.size(), 17);
    const QJsonObject halifax = days.at(2).toObject();
    // K26: every key named and typed. No portTitle, no dayNumber, no extra bag.
    const QStringList dayKeys = halifax.keys();
    QCOMPARE(QSet<QString>(dayKeys.begin(), dayKeys.end()),
             QSet<QString>({QStringLiteral("id"), QStringLiteral("date"),
                            QStringLiteral("kind"), QStringLiteral("port_name"),
                            QStringLiteral("country"), QStringLiteral("scope"),
                            QStringLiteral("ship_time_offset_min")}));
    QCOMPARE(halifax.value(QStringLiteral("date")).toString(), QStringLiteral("2026-09-28"));
    QCOMPARE(halifax.value(QStringLiteral("port_name")).toString(), QStringLiteral("Halifax"));
    QCOMPARE(halifax.value(QStringLiteral("country")).toString(), QStringLiteral("Canada"));
    QVERIFY(halifax.value(QStringLiteral("ship_time_offset_min")).isDouble());

    const QString raw = QString::fromUtf8(QJsonDocument(root).toJson());
    QVERIFY(!raw.contains(QStringLiteral("portTitle")));
    QVERIFY(!raw.contains(QStringLiteral("dayNumber")));
    QVERIFY(!raw.contains(QStringLiteral("extra")));
}

void TstDayIdentityCache::shipTimeOffsetSurvivesAWriteThenRead()
{
    // Design brief 15 K9 and Brief 13 both fail without this value.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());

    DayIdentitySnapshot snap = escapeSnapshot();
    snap.days[2].shipTimeOffsetMin = 360;
    snap.days[16].shipTimeOffsetMin = -240;
    QVERIFY(cache.write(snap));

    const QJsonArray days = readDisk(cache.filePath()).value(QStringLiteral("days")).toArray();
    QCOMPARE(days.at(2).toObject().value(QStringLiteral("ship_time_offset_min")).toInt(), 360);
    QCOMPARE(days.at(16).toObject().value(QStringLiteral("ship_time_offset_min")).toInt(), -240);

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QVERIFY(back.days.at(2).shipTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(2).shipTimeOffsetMin.value(), 360);
    QVERIFY(back.days.at(16).shipTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(16).shipTimeOffsetMin.value(), -240);
    // The seed gives every other day an engaged 0, and a written 0 round-trips
    // as an engaged 0, not as an absence.
    QVERIFY(back.days.at(3).shipTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(3).shipTimeOffsetMin.value(), 0);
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
    snap.days[2].shipTimeOffsetMin = 360;
    snap.days[3].shipTimeOffsetMin = std::nullopt;
    QVERIFY(cache.write(snap));

    const QJsonArray days = readDisk(cache.filePath()).value(QStringLiteral("days")).toArray();
    const QJsonObject sydney = days.at(3).toObject();
    QVERIFY(sydney.contains(QStringLiteral("ship_time_offset_min")));
    QVERIFY(sydney.value(QStringLiteral("ship_time_offset_min")).isNull());
    const QStringList sydneyKeys = sydney.keys();
    const QStringList halifaxKeys = days.at(2).toObject().keys();
    QCOMPARE(QSet<QString>(sydneyKeys.begin(), sydneyKeys.end()),
             QSet<QString>(halifaxKeys.begin(), halifaxKeys.end()));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QVERIFY(!back.days.at(3).shipTimeOffsetMin.has_value());
    QVERIFY(back.days.at(2).shipTimeOffsetMin.has_value());
    QCOMPARE(back.days.at(2).shipTimeOffsetMin.value(), 360);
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
    day.insert(QStringLiteral("port_name"), QStringLiteral("Halifax"));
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
    root.insert(QStringLiteral("liveDate"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRaw(cache.filePath(), QJsonDocument(root).toJson()));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 1);
    QVERIFY(!back.days.at(0).shipTimeOffsetMin.has_value());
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

    QJsonObject root = readDisk(cache.filePath());
    QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QJsonArray broken;
    for (const QJsonValue &value : days) {
        QJsonObject day = value.toObject();
        day.insert(QStringLiteral("date"), QStringLiteral("soon"));
        broken.append(day);
    }
    root.insert(QStringLiteral("days"), broken);
    QVERIFY(writeRaw(cache.filePath(), QJsonDocument(root).toJson()));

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
    root.insert(QStringLiteral("liveDate"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), QJsonArray());
    QVERIFY(writeRaw(cache.filePath(), QJsonDocument(root).toJson()));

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
    root.insert(QStringLiteral("liveDate"), QStringLiteral("2026-09-28"));
    QVERIFY(writeRaw(cache.filePath(), QJsonDocument(root).toJson()));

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
    QCOMPARE(loaded.trip.ship, QStringLiteral("Norwegian Escape"));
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
    QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("last-good.json")));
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

    QJsonObject root = readDisk(cache.filePath());
    QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QJsonObject broken = days.at(4).toObject();
    broken.insert(QStringLiteral("date"), QStringLiteral("soon"));
    days.replace(4, broken);
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRaw(cache.filePath(), QJsonDocument(root).toJson()));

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
        root = readDisk(seedCache.filePath());
    }
    root.remove(QStringLiteral("liveDate"));
    QVERIFY(writeRaw(cache.filePath(), QJsonDocument(root).toJson()));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.liveDate, QDate(2026, 9, 26));
}

QTEST_MAIN(TstDayIdentityCache)
#include "tst_day_identity_cache.moc"
