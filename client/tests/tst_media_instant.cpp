// MediaInstant: A1-A4, V1-V5, no system zone.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTimeZone>

#include "DayBinder.h"
#include "MediaInstant.h"

class TstMediaInstant : public QObject
{
    Q_OBJECT

private slots:
    void a1ExifOffsetWins();
    void a2GpsStampWins();
    void a3DateTakenIsMtimeDerived();
    void a4MtimeWins();
    void v1QuickTimeWins();
    void v2UdtaOffsetWins();
    void v3AgreesWithV4KeepsMedium();
    void v3ZoneShapedDropToLow();
    void v3DayBoundaryFailsClosed();
    void v3OtherDisagreementIsLow();
    void v4WinsAndStaysLow();
    void v5MtimeWins();
    void noSystemZoneInSources();
    void instantFromBytesReadsJpegAndEmpty();
    void instantFromBytesReadsJpegExif();
    void videoIsoWithMsAndBadMvhd();
    void v3WithoutV4IsMedium();
    void invalidGpsAndEmptyMtimeFallThrough();
    void truncatedJpegDoesNotReadPastBuffer();
};

namespace {

QDateTime utcAt(int y, int mo, int d, int h, int mi, int s)
{
    return QDateTime(QDate(y, mo, d), QTime(h, mi, s), QTimeZone::UTC);
}

DayOffset day(const QString &date, int off)
{
    DayOffset d;
    d.date = date;
    d.dayId = date;
    d.offsetMin = off;
    d.hasOffset = true;
    return d;
}

} // namespace

void TstMediaInstant::a1ExifOffsetWins()
{
    InstantInput in;
    in.dateTimeOriginal = QStringLiteral("2026:09:27 14:03:11");
    in.offsetTimeOriginal = QStringLiteral("-03:00");
    in.gpsDateStamp = QStringLiteral("2026:09:28");
    in.dateTakenMs = 1;
    in.mtimeMs = 2;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("exif"));
    QCOMPARE(f.confidence, QStringLiteral("high"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 17, 3, 11));
    QVERIFY(f.bindable);
}

void TstMediaInstant::a2GpsStampWins()
{
    InstantInput in;
    in.dateTimeOriginal = QStringLiteral("2026:09:27 14:03:11");
    in.gpsDateStamp = QStringLiteral("2026:09:27");
    in.gpsTimeStamp = QStringLiteral("17:03:11");
    in.dateTakenMs = 1;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("exif"));
    QCOMPARE(f.confidence, QStringLiteral("high"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 17, 3, 11));
}

void TstMediaInstant::a3DateTakenIsMtimeDerived()
{
    InstantInput in;
    in.dateTakenMs = QDateTime(QDate(2026, 9, 27), QTime(17, 3, 11), QTimeZone::UTC)
                         .toMSecsSinceEpoch();
    in.mtimeMs = 99;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mtime_derived"));
    QCOMPARE(f.confidence, QStringLiteral("low"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 17, 3, 11));
    QVERIFY(f.offsetSource != QLatin1String("date_taken"));
}

void TstMediaInstant::a4MtimeWins()
{
    InstantInput in;
    in.mtimeMs = QDateTime(QDate(2026, 9, 27), QTime(18, 0, 0), QTimeZone::UTC)
                     .toMSecsSinceEpoch();
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mtime"));
    QCOMPARE(f.confidence, QStringLiteral("low"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 18, 0, 0));
}

void TstMediaInstant::v1QuickTimeWins()
{
    InstantInput in;
    in.isVideo = true;
    in.qtCreationDate = QStringLiteral("2026-09-27T14:03:11-03:00");
    in.udtaDate = QStringLiteral("2026-09-27T17:03:11Z");
    in.mvhdCreationTime = 1;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("qt"));
    QCOMPARE(f.confidence, QStringLiteral("high"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 17, 3, 11));
}

void TstMediaInstant::v2UdtaOffsetWins()
{
    InstantInput in;
    in.isVideo = true;
    in.udtaDate = QStringLiteral("2026-09-27T17:03:11Z");
    in.mvhdCreationTime = 1;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("udta"));
    QCOMPARE(f.confidence, QStringLiteral("high"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 17, 3, 11));
}

void TstMediaInstant::v3AgreesWithV4KeepsMedium()
{
    InstantInput in;
    in.isVideo = true;
    const QDateTime utc = utcAt(2026, 9, 27, 17, 3, 11);
    const QDateTime epoch(QDate(1904, 1, 1), QTime(0, 0), QTimeZone::UTC);
    in.mvhdCreationTime = epoch.secsTo(utc);
    in.videoDateTakenMs = utc.toMSecsSinceEpoch() + 15000;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mvhd"));
    QCOMPARE(f.confidence, QStringLiteral("medium"));
    QCOMPARE(f.utc, utc);
    QVERIFY(f.bindable);
}

void TstMediaInstant::v3ZoneShapedDropToLow()
{
    InstantInput in;
    in.isVideo = true;
    const QDateTime utc = utcAt(2026, 9, 27, 17, 3, 11);
    const QDateTime epoch(QDate(1904, 1, 1), QTime(0, 0), QTimeZone::UTC);
    in.mvhdCreationTime = epoch.secsTo(utc);
    in.videoDateTakenMs = utc.addSecs(3 * 3600).toMSecsSinceEpoch();
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mvhd"));
    QCOMPARE(f.confidence, QStringLiteral("low"));
}

void TstMediaInstant::v3DayBoundaryFailsClosed()
{
    InstantInput in;
    in.isVideo = true;
    const QDateTime utc = utcAt(2026, 9, 27, 22, 0, 0);
    const QDateTime epoch(QDate(1904, 1, 1), QTime(0, 0), QTimeZone::UTC);
    in.mvhdCreationTime = epoch.secsTo(utc);
    in.videoDateTakenMs = utc.addSecs(6 * 3600).toMSecsSinceEpoch();
    QVector<DayOffset> days;
    days.append(day(QStringLiteral("2026-09-27"), 0));
    days.append(day(QStringLiteral("2026-09-28"), 0));
    const InstantFacts f = resolveInstant(in, days);
    QVERIFY(!f.bindable);
    QVERIFY(!f.utc.isValid());
}

void TstMediaInstant::v3OtherDisagreementIsLow()
{
    InstantInput in;
    in.isVideo = true;
    const QDateTime utc = utcAt(2026, 9, 27, 17, 3, 11);
    const QDateTime epoch(QDate(1904, 1, 1), QTime(0, 0), QTimeZone::UTC);
    in.mvhdCreationTime = epoch.secsTo(utc);
    in.videoDateTakenMs = utc.addSecs(90).toMSecsSinceEpoch();
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mvhd"));
    QCOMPARE(f.confidence, QStringLiteral("low"));
    QCOMPARE(f.utc, utc);
}

void TstMediaInstant::v4WinsAndStaysLow()
{
    InstantInput in;
    in.isVideo = true;
    in.videoDateTakenMs = utcAt(2026, 9, 27, 17, 3, 11).toMSecsSinceEpoch();
    in.mtimeMs = 1;
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("date_taken"));
    QCOMPARE(f.confidence, QStringLiteral("low"));
    QVERIFY(!f.bindable);
}

void TstMediaInstant::v5MtimeWins()
{
    InstantInput in;
    in.isVideo = true;
    in.mtimeMs = utcAt(2026, 9, 27, 18, 0, 0).toMSecsSinceEpoch();
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mtime"));
    QCOMPARE(f.confidence, QStringLiteral("low"));
    QCOMPARE(f.utc, utcAt(2026, 9, 27, 18, 0, 0));
}

void TstMediaInstant::instantFromBytesReadsJpegAndEmpty()
{
    const InstantInput empty = instantFromBytes({}, false, 0);
    QVERIFY(empty.dateTimeOriginal.isEmpty());
    const InstantInput video = instantFromBytes(QByteArrayLiteral("ftypisomxxxx"), true, 1000);
    QVERIFY(video.isVideo);
    QCOMPARE(video.mtimeMs, qint64(1000));
    QByteArray mvhd;
    auto be32 = [&](quint32 v) {
        mvhd.append(char((v >> 24) & 0xff));
        mvhd.append(char((v >> 16) & 0xff));
        mvhd.append(char((v >> 8) & 0xff));
        mvhd.append(char(v & 0xff));
    };
    be32(24);
    mvhd += QByteArrayLiteral("moov");
    be32(16);
    mvhd += QByteArrayLiteral("mvhd");
    mvhd.append(char(0));
    mvhd.append(char(0));
    mvhd.append(char(0));
    mvhd.append(char(0));
    be32(100);
    const InstantInput fromMvhd = instantFromBytes(mvhd, true, 0);
    QCOMPARE(fromMvhd.mvhdCreationTime, qint64(100));
}

void TstMediaInstant::instantFromBytesReadsJpegExif()
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    QByteArray app1;
    app1 += QByteArrayLiteral("Exif\0\0");
    QByteArray tiff;
    tiff += QByteArrayLiteral("II");
    tiff.append(char(42));
    tiff.append(char(0));
    tiff.append(char(8));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(1));
    tiff.append(char(0));
    tiff.append(char(0x32));
    tiff.append(char(0x01));
    tiff.append(char(2));
    tiff.append(char(0));
    tiff.append(char(20));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    const int blob = 8 + 2 + 12 + 4;
    tiff.append(char(blob));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff += QByteArrayLiteral("2026:09:27 12:00:00");
    tiff.append(char(0));
    const int len = app1.size() + tiff.size() + 2;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    jpeg.append(char((len >> 8) & 0xff));
    jpeg.append(char(len & 0xff));
    jpeg += app1;
    jpeg += tiff;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    const InstantInput in = instantFromBytes(jpeg, false, 0);
    QVERIFY(in.dateTimeOriginal.contains(QStringLiteral("2026:09:27")));
}

void TstMediaInstant::videoIsoWithMsAndBadMvhd()
{
    InstantInput in;
    in.isVideo = true;
    in.qtCreationDate = QStringLiteral("2026-09-27T14:03:11.500-03:00");
    InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("qt"));
    QCOMPARE(f.utc.date(), QDate(2026, 9, 27));
    QCOMPARE(f.utc.toUTC().time().hour(), 17);
    InstantInput bad;
    bad.isVideo = true;
    bad.qtCreationDate = QStringLiteral("not-a-date+00:00");
    bad.udtaDate = QStringLiteral("also-badZ");
    InstantFacts miss = resolveInstant(bad);
    QVERIFY(miss.offsetSource.isEmpty() || miss.utc.isValid() == false);
    InstantInput v1;
    v1.isVideo = true;
    QByteArray box;
    auto be32 = [&](quint32 v) {
        box.append(char((v >> 24) & 0xff));
        box.append(char((v >> 16) & 0xff));
        box.append(char((v >> 8) & 0xff));
        box.append(char(v & 0xff));
    };
    be32(1);
    box += QByteArrayLiteral("mdat");
    be32(0);
    be32(16);
    be32(8);
    box += QByteArrayLiteral("free");
    InstantInput parsed = instantFromBytes(box, true, 5);
    QCOMPARE(parsed.mtimeMs, qint64(5));
}

void TstMediaInstant::v3WithoutV4IsMedium()
{
    InstantInput in;
    in.isVideo = true;
    const QDateTime utc = utcAt(2026, 9, 27, 17, 3, 11);
    const QDateTime epoch(QDate(1904, 1, 1), QTime(0, 0), QTimeZone::UTC);
    in.mvhdCreationTime = epoch.secsTo(utc);
    const InstantFacts f = resolveInstant(in);
    QCOMPARE(f.offsetSource, QStringLiteral("mvhd"));
    QCOMPARE(f.confidence, QStringLiteral("medium"));
}

void TstMediaInstant::invalidGpsAndEmptyMtimeFallThrough()
{
    InstantInput in;
    in.gpsDateStamp = QStringLiteral("bad");
    in.gpsTimeStamp = QStringLiteral("xx");
    InstantFacts f = resolveInstant(in);
    QVERIFY(!f.utc.isValid());
    in.mtimeMs = -1;
    f = resolveInstant(in);
    QVERIFY(!f.utc.isValid());
    QCOMPARE(instantFromBytes(QByteArrayLiteral("nope"), false, 0).dateTimeOriginal, QString());
}

namespace {

QByteArray jpegWrapExif(const QByteArray &tiff)
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    const QByteArray payload = QByteArrayLiteral("Exif\0\0") + tiff;
    const int app1Len = payload.size() + 2;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    jpeg.append(char((app1Len >> 8) & 0xff));
    jpeg.append(char(app1Len & 0xff));
    jpeg += payload;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

} // namespace

void TstMediaInstant::truncatedJpegDoesNotReadPastBuffer()
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    jpeg.append(char(0x00));
    jpeg.append(char(0x40));
    jpeg += QByteArrayLiteral("Exif\0\0");
    jpeg += QByteArrayLiteral("II");
    jpeg.append(char(42));
    jpeg.append(char(0));
    jpeg.append(char(8));
    jpeg.append(char(0));
    jpeg.append(char(0));
    jpeg.append(char(0));
    jpeg.append(char(40));
    jpeg.append(char(0));
    const InstantInput in = instantFromBytes(jpeg, false, 0);
    QVERIFY(in.dateTimeOriginal.isEmpty());
    QVERIFY(in.offsetTimeOriginal.isEmpty());

    QByteArray tiff;
    tiff += QByteArrayLiteral("II");
    tiff.append(char(42));
    tiff.append(char(0));
    tiff.append(char(8));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(0));
    tiff.append(char(40));
    tiff.append(char(0));
    const InstantInput in2 = instantFromBytes(jpegWrapExif(tiff), false, 0);
    QVERIFY(in2.dateTimeOriginal.isEmpty());

    // IFD offset sits past the TIFF. readU32 and readIfd must stop.
    const InstantInput shortTiff = instantFromBytes(jpegWrapExif(QByteArrayLiteral("II*")), false, 0);
    QVERIFY(shortTiff.dateTimeOriginal.isEmpty());

    QByteArray pastIfd = QByteArrayLiteral("II");
    pastIfd.append(char(42));
    pastIfd.append(char(0));
    pastIfd.append(char(200));
    pastIfd.append(char(0));
    pastIfd.append(char(0));
    pastIfd.append(char(0));
    const InstantInput in3 = instantFromBytes(jpegWrapExif(pastIfd), false, 0);
    QVERIFY(in3.dateTimeOriginal.isEmpty());

    // Complete IFD entry whose ASCII pointer sits past the TIFF.
    QByteArray asciiPast = QByteArrayLiteral("II");
    asciiPast.append(char(42));
    asciiPast.append(char(0));
    asciiPast.append(char(8));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(1));
    asciiPast.append(char(0));
    asciiPast.append(char(0x03));
    asciiPast.append(char(0x90));
    asciiPast.append(char(2));
    asciiPast.append(char(0));
    asciiPast.append(char(20));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(80));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    asciiPast.append(char(0));
    const InstantInput in4 = instantFromBytes(jpegWrapExif(asciiPast), false, 0);
    QVERIFY(in4.dateTimeOriginal.isEmpty());

    // Big-endian TIFF plus a nested Exif IFD pointer (0x8769).
    QByteArray mm;
    mm += QByteArrayLiteral("MM");
    mm.append(char(0));
    mm.append(char(42));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(8));
    mm.append(char(0));
    mm.append(char(1));
    mm.append(char(0x87));
    mm.append(char(0x69));
    mm.append(char(0));
    mm.append(char(4));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(1));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(26));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    mm.append(char(0));
    const InstantInput in5 = instantFromBytes(jpegWrapExif(mm), false, 0);
    QVERIFY(in5.dateTimeOriginal.isEmpty());

    InstantInput video;
    video.isVideo = true;
    QCOMPARE(instantFromBytes(QByteArrayLiteral("xxxx"), true, 0).mvhdCreationTime, qint64(0));
}

void TstMediaInstant::noSystemZoneInSources()
{
    const QStringList files = {
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/MediaInstant.cpp"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayBinder.cpp"),
    };
    for (const QString &path : files) {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("systemTimeZone"), qPrintable(path));
        QVERIFY2(!text.contains("systemTimeZoneId"), qPrintable(path));
        QVERIFY2(!text.contains("currentDateTime()"), qPrintable(path));
        QVERIFY2(!text.contains("QTimeZone::system"), qPrintable(path));
        QVERIFY2(!text.contains("LocalTime"), qPrintable(path));
        QVERIFY2(!text.contains("MemoryChannel"), qPrintable(path));
    }
}

QTEST_MAIN(TstMediaInstant)
#include "tst_media_instant.moc"
