// Seam 2: DayIdentityCache. Temp root. No QStandardPaths. No socket.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "DayIdentityCache.h"

namespace {

struct DayDef {
    const char *date;
    const char *kind;
    const char *port;
    const char *country;
};

const DayDef kEscapeDays[] = {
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

DayIdentitySnapshot makeEscapeSnapshot()
{
    DayIdentitySnapshot snap;
    snap.trip.id = QStringLiteral("trip1");
    snap.trip.name = QStringLiteral("Norwegian Escape - New York to Barcelona");
    snap.trip.ship = QStringLiteral("Norwegian Escape");
    snap.trip.reservation = QStringLiteral("65851725");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    snap.trip.dayCount = 17;
    snap.liveDate = QDate(2026, 9, 28);
    for (const DayDef &def : kEscapeDays) {
        DayIdentityRow row;
        row.id = QStringLiteral("d-") + QLatin1String(def.date);
        row.date = QDate::fromString(QLatin1String(def.date), Qt::ISODate);
        row.kind = QString::fromLatin1(def.kind);
        row.portName = QString::fromLatin1(def.port);
        row.country = QString::fromLatin1(def.country);
        row.scope = QStringLiteral("esc-scope");
        row.shipTimeOffsetMin = (row.date == QDate(2026, 9, 28)) ? 360 : 0;
        row.portTitle = QStringLiteral("MUST_NOT_PERSIST");
        row.dayNumber = 99;
        snap.days.push_back(row);
    }
    return snap;
}

QString cacheFile(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("last-good.json"));
}

QJsonObject readDisk(const QString &root)
{
    QFile f(cacheFile(root));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool writeRaw(const QString &root, const QJsonObject &obj)
{
    QDir().mkpath(root);
    QFile f(cacheFile(root));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    return f.write(json) == json.size();
}

const DayIdentityRow *findDay(const DayIdentitySnapshot &snap, const QDate &date)
{
    for (const DayIdentityRow &row : snap.days) {
        if (row.date == date)
            return &row;
    }
    return nullptr;
}

} // namespace

class TstDayIdentityCache : public QObject
{
    Q_OBJECT

private slots:
    void writeThenReadFullCalendar();
    void diskOmitsPortTitleAndDayNumber();
    void diskCarriesFormatVersion();
    void nonZeroOffsetSurvivesRoundTrip();
    void missingOffsetReadsAsZero();
    void missingFileIsAMiss();
    void emptyDaysIsAMiss();
    void missingDaysKeyIsAMiss();
    void corruptJsonIsAMissAndLeavesMemory();
    void writeToDirectoryPathFails();
    void writeWhenRootCannotBeCreatedFails();
    void oldFormatVersionIsAMiss();
    void missingFormatVersionIsAMiss();
    void writeEmptyDaysFails();
    void writeCreatesMissingRoot();
    void readNullOutIsAMiss();
    void allInvalidDatesOnDiskIsAMiss();
    void daysNotAnArrayIsAMiss();
    void invalidLiveDateRoundTripsAsInvalid();
};

void TstDayIdentityCache::writeThenReadFullCalendar()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));

    DayIdentitySnapshot snap;
    QVERIFY(cache.read(&snap));
    QCOMPARE(snap.days.size(), 17);
    QCOMPARE(snap.trip.dayCount, 17);
    QCOMPARE(snap.trip.ship, QStringLiteral("Norwegian Escape"));
    QCOMPARE(snap.trip.reservation, QStringLiteral("65851725"));
    QCOMPARE(snap.trip.start, QDate(2026, 9, 26));
    QCOMPARE(snap.trip.end, QDate(2026, 10, 12));
    QCOMPARE(snap.liveDate, QDate(2026, 9, 28));

    const DayIdentityRow *halifax = findDay(snap, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->dayNumber, 3);
    QCOMPARE(halifax->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(halifax->kind, QStringLiteral("port"));

    const DayIdentityRow *emptySea = findDay(snap, QDate(2026, 10, 5));
    QVERIFY(emptySea);
    QCOMPARE(emptySea->portTitle, QString());
    QCOMPARE(emptySea->dayNumber, 10);

    const DayIdentityRow *embark = findDay(snap, QDate(2026, 9, 26));
    QVERIFY(embark);
    QCOMPARE(embark->dayNumber, 1);
    QCOMPARE(embark->portTitle, QStringLiteral("New York, USA"));
}

void TstDayIdentityCache::diskOmitsPortTitleAndDayNumber()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));

    const QJsonObject obj = readDisk(tmp.path());
    QVERIFY(!obj.contains(QStringLiteral("portTitle")));
    QVERIFY(!obj.contains(QStringLiteral("dayNumber")));
    QVERIFY(!obj.contains(QStringLiteral("extra")));
    const QJsonObject trip = obj.value(QStringLiteral("trip")).toObject();
    QVERIFY(!trip.contains(QStringLiteral("portTitle")));
    QVERIFY(!trip.contains(QStringLiteral("dayNumber")));
    QVERIFY(!trip.contains(QStringLiteral("dayCount")));
    const QJsonArray days = obj.value(QStringLiteral("days")).toArray();
    QCOMPARE(days.size(), 17);
    for (const QJsonValue &value : days) {
        const QJsonObject day = value.toObject();
        QVERIFY(!day.contains(QStringLiteral("portTitle")));
        QVERIFY(!day.contains(QStringLiteral("dayNumber")));
        QVERIFY(day.contains(QStringLiteral("ship_time_offset_min")));
        QVERIFY(day.contains(QStringLiteral("port_name")));
        QVERIFY(day.contains(QStringLiteral("country")));
        QVERIFY(day.contains(QStringLiteral("scope")));
        QVERIFY(day.contains(QStringLiteral("kind")));
        QVERIFY(day.contains(QStringLiteral("date")));
        QVERIFY(day.contains(QStringLiteral("id")));
    }
}

void TstDayIdentityCache::diskCarriesFormatVersion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));
    const QJsonObject obj = readDisk(tmp.path());
    QCOMPARE(obj.value(QStringLiteral("formatVersion")).toInt(),
             DayIdentityCache::kFormatVersion);
}

void TstDayIdentityCache::nonZeroOffsetSurvivesRoundTrip()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));
    DayIdentitySnapshot snap;
    QVERIFY(cache.read(&snap));
    const DayIdentityRow *halifax = findDay(snap, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->shipTimeOffsetMin, 360);
}

void TstDayIdentityCache::missingOffsetReadsAsZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));

    QJsonObject obj = readDisk(tmp.path());
    QJsonArray days = obj.value(QStringLiteral("days")).toArray();
    QJsonObject first = days.at(0).toObject();
    first.remove(QStringLiteral("ship_time_offset_min"));
    days.replace(0, first);
    obj.insert(QStringLiteral("days"), days);
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentitySnapshot snap;
    QVERIFY(cache.read(&snap));
    QCOMPARE(snap.days.at(0).shipTimeOffsetMin, 0);
}

void TstDayIdentityCache::missingFileIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::emptyDaysIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject obj;
    obj.insert(QStringLiteral("formatVersion"), DayIdentityCache::kFormatVersion);
    obj.insert(QStringLiteral("trip"), QJsonObject());
    obj.insert(QStringLiteral("liveDate"), QStringLiteral("2026-09-28"));
    obj.insert(QStringLiteral("days"), QJsonArray());
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::missingDaysKeyIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject obj;
    obj.insert(QStringLiteral("formatVersion"), DayIdentityCache::kFormatVersion);
    obj.insert(QStringLiteral("trip"), QJsonObject());
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::corruptJsonIsAMissAndLeavesMemory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));
    DayIdentitySnapshot snap;
    QVERIFY(cache.read(&snap));
    QCOMPARE(snap.days.size(), 17);

    QFile bad(cacheFile(tmp.path()));
    QVERIFY(bad.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(bad.write(QByteArrayLiteral("not-json")) > 0);
    bad.close();

    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.days.size(), 17);
    const DayIdentityRow *halifax = findDay(snap, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->dayNumber, 3);
}

void TstDayIdentityCache::writeToDirectoryPathFails()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("last-good.json")));

    DayIdentitySnapshot before = makeEscapeSnapshot();
    DayIdentityCache cache(tmp.path());
    QVERIFY(!cache.write(before));
    QCOMPARE(before.days.size(), 17);
    QVERIFY(QFileInfo(cacheFile(tmp.path())).isDir());
}

void TstDayIdentityCache::writeWhenRootCannotBeCreatedFails()
{
    DayIdentityCache cache(QStringLiteral("sadf1sakj:/nope/days"));
    DayIdentitySnapshot snap = makeEscapeSnapshot();
    QVERIFY(!cache.write(snap));
    QCOMPARE(snap.days.size(), 17);
}

void TstDayIdentityCache::oldFormatVersionIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));

    QJsonObject obj = readDisk(tmp.path());
    obj.insert(QStringLiteral("formatVersion"), 0);
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));

    obj.insert(QStringLiteral("formatVersion"), 2);
    QVERIFY(writeRaw(tmp.path(), obj));
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::missingFormatVersionIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));

    QJsonObject obj = readDisk(tmp.path());
    obj.remove(QStringLiteral("formatVersion"));
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::writeEmptyDaysFails()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot empty;
    empty.trip.ship = QStringLiteral("Norwegian Escape");
    empty.liveDate = QDate(2026, 9, 28);
    QVERIFY(!cache.write(empty));
    QVERIFY(!QFile::exists(cacheFile(tmp.path())));
}

void TstDayIdentityCache::writeCreatesMissingRoot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString nested = QDir(tmp.path()).filePath(QStringLiteral("days"));
    DayIdentityCache cache(nested);
    QVERIFY(cache.write(makeEscapeSnapshot()));
    QVERIFY(QFile::exists(cacheFile(nested)));
}

void TstDayIdentityCache::readNullOutIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(makeEscapeSnapshot()));
    QVERIFY(!cache.read(nullptr));
}

void TstDayIdentityCache::allInvalidDatesOnDiskIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("bad"));
    day.insert(QStringLiteral("date"), QStringLiteral("nope"));
    day.insert(QStringLiteral("kind"), QStringLiteral("sea"));
    QJsonObject obj;
    obj.insert(QStringLiteral("formatVersion"), DayIdentityCache::kFormatVersion);
    obj.insert(QStringLiteral("trip"), QJsonObject());
    obj.insert(QStringLiteral("days"), QJsonArray{day});
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::daysNotAnArrayIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject obj;
    obj.insert(QStringLiteral("formatVersion"), DayIdentityCache::kFormatVersion);
    obj.insert(QStringLiteral("days"), QStringLiteral("nope"));
    QVERIFY(writeRaw(tmp.path(), obj));

    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot snap;
    snap.trip.ship = QStringLiteral("kept");
    QVERIFY(!cache.read(&snap));
    QCOMPARE(snap.trip.ship, QStringLiteral("kept"));
}

void TstDayIdentityCache::invalidLiveDateRoundTripsAsInvalid()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentitySnapshot snap = makeEscapeSnapshot();
    snap.liveDate = QDate();
    snap.trip.start = QDate();
    snap.trip.end = QDate();
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(snap));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QVERIFY(!back.liveDate.isValid());
    QVERIFY(!back.trip.start.isValid());
    QVERIFY(!back.trip.end.isValid());
    QCOMPARE(back.trip.dayCount, 17);
}

QTEST_MAIN(TstDayIdentityCache)
#include "tst_day_identity_cache.moc"
