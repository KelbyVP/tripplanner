// Last-good calendar JSON. G field names only. Temp directory, no AppData.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "DayIdentityCache.h"
#include "DayIdentityProject.h"

class TstDayIdentityCache : public QObject
{
    Q_OBJECT

private slots:
    void writeThenReadFullCalendarReprojectsHalifax();
    void segmentTimeOffsetMinSurvivesRoundTrip();
    void dayObjectWithoutOffsetReadsAsZero();
    void missingFileIsMissNoThrow();
    void emptyDaysIsMiss();
    void corruptJsonIsMissMemoryUnchanged();
    void writeToNonWritablePathReturnsFalse();
    void diskJsonDoesNotContainLegacyPortNameOrShipTimeOffsetKeys();
    void missingDaysKeyIsMiss();
    void daysNotArrayIsMiss();
    void writeFailsWhenLastGoodIsDirectory();
};

namespace {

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
                    const QString &place, const QString &country, int offset)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("day_") + date);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), place);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), offset);
    return day;
}

QJsonArray escapeDayItems()
{
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-26"), QStringLiteral("embark"),
                        QStringLiteral("New York"), QStringLiteral("USA"), 0));
    days.append(dayJson(QStringLiteral("2026-09-27"), QStringLiteral("sea"),
                        QStringLiteral("Atlantic"), QString(), 0));
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"), -180));
    days.append(dayJson(QStringLiteral("2026-09-29"), QStringLiteral("port"),
                        QStringLiteral("Sydney NS"), QStringLiteral("Canada"), 0));
    days.append(dayJson(QStringLiteral("2026-09-30"), QStringLiteral("sea"),
                        QStringLiteral("Atlantic crossing"), QString(), 0));
    days.append(dayJson(QStringLiteral("2026-10-01"), QStringLiteral("sea"),
                        QStringLiteral("Atlantic crossing"), QString(), 0));
    days.append(dayJson(QStringLiteral("2026-10-02"), QStringLiteral("sea"),
                        QStringLiteral("Atlantic crossing"), QString(), 0));
    days.append(dayJson(QStringLiteral("2026-10-03"), QStringLiteral("sea"),
                        QStringLiteral("Atlantic crossing"), QString(), 0));
    days.append(dayJson(QStringLiteral("2026-10-04"), QStringLiteral("port"),
                        QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal"), 0));
    days.append(dayJson(QStringLiteral("2026-10-05"), QStringLiteral("sea"),
                        QString(), QString(), 0));
    days.append(dayJson(QStringLiteral("2026-10-06"), QStringLiteral("port"),
                        QStringLiteral("Madeira"), QStringLiteral("Portugal"), 0));
    days.append(dayJson(QStringLiteral("2026-10-07"), QStringLiteral("port"),
                        QStringLiteral("Gibraltar"), QStringLiteral("UK territory"), 0));
    days.append(dayJson(QStringLiteral("2026-10-08"), QStringLiteral("port"),
                        QStringLiteral("Motril"), QStringLiteral("Spain"), 0));
    days.append(dayJson(QStringLiteral("2026-10-09"), QStringLiteral("port"),
                        QStringLiteral("Melilla"), QStringLiteral("Spain"), 0));
    days.append(dayJson(QStringLiteral("2026-10-10"), QStringLiteral("port"),
                        QStringLiteral("Ibiza"), QStringLiteral("Spain"), 0));
    days.append(dayJson(QStringLiteral("2026-10-11"), QStringLiteral("port"),
                        QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain"), 0));
    days.append(dayJson(QStringLiteral("2026-10-12"), QStringLiteral("disembark"),
                        QStringLiteral("Barcelona"), QStringLiteral("Spain"), 0));
    return days;
}

QJsonArray escapeSegments()
{
    QJsonArray segments;
    QJsonObject seg;
    seg.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    seg.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    segments.append(seg);
    return segments;
}

DayIdentitySnapshot escapeSnapshot()
{
    return projectSnapshot(escapeTripJson(), escapeDayItems(), escapeSegments(),
                           QDate(2026, 9, 28));
}

QString lastGoodPath(const QString &dir)
{
    return QDir(dir).filePath(QStringLiteral("last-good.json"));
}

bool writeRaw(const QString &dir, const QByteArray &body)
{
    QFile f(lastGoodPath(dir));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(body);
    f.close();
    return true;
}

const DayIdentityRow *rowOn(const DayIdentitySnapshot &snap, QDate date)
{
    for (const DayIdentityRow &row : snap.days) {
        if (row.date == date)
            return &row;
    }
    return nullptr;
}

} // namespace

void TstDayIdentityCache::writeThenReadFullCalendarReprojectsHalifax()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString root = QDir(tmp.path()).filePath(QStringLiteral("days"));
    DayIdentityCache cache(root);

    const DayIdentitySnapshot written = escapeSnapshot();
    QCOMPARE(written.days.size(), 17);
    QVERIFY(cache.write(written));

    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.size(), 17);
    const DayIdentityRow *halifax = rowOn(read, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->dayNumber, 3);
    QCOMPARE(halifax->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(halifax->kind, QStringLiteral("port"));
    QCOMPARE(read.trip.vehicleName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(read.trip.dayCount, 17);
    QCOMPARE(read.liveDate, QDate(2026, 9, 28));

    QFile f(lastGoodPath(root));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray body = f.readAll();
    QVERIFY(!body.contains("portTitle"));
    QVERIFY(!body.contains("dayNumber"));
    QVERIFY(body.contains("place_name"));
    QVERIFY(body.contains("segment_time_offset_min"));
    QVERIFY(body.contains("vehicle_name"));
}

void TstDayIdentityCache::segmentTimeOffsetMinSurvivesRoundTrip()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    const DayIdentityRow *halifax = rowOn(read, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->segmentTimeOffsetMin, -180);
}

void TstDayIdentityCache::dayObjectWithoutOffsetReadsAsZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QJsonObject day = dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                                    QStringLiteral("Halifax"), QStringLiteral("Canada"),
                                    -180);
    QJsonObject stripped = day;
    stripped.remove(QStringLiteral("segment_time_offset_min"));
    QJsonArray days;
    days.append(stripped);
    QJsonObject root;
    root.insert(QStringLiteral("trip"), escapeTripJson());
    root.insert(QStringLiteral("liveDate"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), days);
    QVERIFY(writeRaw(tmp.path(), QJsonDocument(root).toJson(QJsonDocument::Compact)));

    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.size(), 1);
    QCOMPARE(read.days.at(0).segmentTimeOffsetMin, 0);
}

void TstDayIdentityCache::missingFileIsMissNoThrow()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot out;
    out.trip.name = QStringLiteral("keep-me");
    QVERIFY(!cache.read(&out));
    QCOMPARE(out.trip.name, QStringLiteral("keep-me"));
}

void TstDayIdentityCache::emptyDaysIsMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject root;
    root.insert(QStringLiteral("trip"), escapeTripJson());
    root.insert(QStringLiteral("liveDate"), QStringLiteral("2026-09-28"));
    root.insert(QStringLiteral("days"), QJsonArray());
    QVERIFY(writeRaw(tmp.path(), QJsonDocument(root).toJson(QJsonDocument::Compact)));

    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot out;
    out.trip.name = QStringLiteral("keep-me");
    QVERIFY(!cache.read(&out));
    QCOMPARE(out.trip.name, QStringLiteral("keep-me"));
}

void TstDayIdentityCache::corruptJsonIsMissMemoryUnchanged()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(tmp.path(), QByteArrayLiteral("not-json{{{")));
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot out;
    out.trip.name = QStringLiteral("keep-me");
    QVERIFY(!cache.read(&out));
    QCOMPARE(out.trip.name, QStringLiteral("keep-me"));
}

void TstDayIdentityCache::writeToNonWritablePathReturnsFalse()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocked"));
    QFile f(blocker);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("x");
    f.close();
    DayIdentityCache cache(QDir(blocker).filePath(QStringLiteral("days")));
    QVERIFY(!cache.write(escapeSnapshot()));
}

void TstDayIdentityCache::diskJsonDoesNotContainLegacyPortNameOrShipTimeOffsetKeys()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(escapeSnapshot()));
    QFile f(lastGoodPath(tmp.path()));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray body = f.readAll();
    QVERIFY(!body.contains(QByteArray("\"port") + "_name\""));
    QVERIFY(!body.contains(QByteArray("ship") + "_time_offset_min"));
    QVERIFY(!body.contains("\"ship\""));
}

void TstDayIdentityCache::missingDaysKeyIsMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject root;
    root.insert(QStringLiteral("trip"), escapeTripJson());
    QVERIFY(writeRaw(tmp.path(), QJsonDocument(root).toJson(QJsonDocument::Compact)));
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot out;
    QVERIFY(!cache.read(&out));
}

void TstDayIdentityCache::daysNotArrayIsMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject root;
    root.insert(QStringLiteral("days"), QStringLiteral("nope"));
    QVERIFY(writeRaw(tmp.path(), QJsonDocument(root).toJson(QJsonDocument::Compact)));
    DayIdentityCache cache(tmp.path());
    DayIdentitySnapshot out;
    QVERIFY(!cache.read(&out));
}

void TstDayIdentityCache::writeFailsWhenLastGoodIsDirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(QDir().mkpath(lastGoodPath(tmp.path())));
    DayIdentityCache cache(tmp.path());
    QVERIFY(!cache.write(escapeSnapshot()));
}

QTEST_MAIN(TstDayIdentityCache)
#include "tst_day_identity_cache.moc"
