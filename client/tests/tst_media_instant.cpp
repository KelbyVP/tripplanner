// Brief 15 PR 9. Photo ladder A1-A4 and video ladder V1-V5. Device zone is never read.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTimeZone>

#include "capture/DayBinder.h"
#include "capture/MediaInstant.h"

namespace {

void put16le(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
}

void put32le(QByteArray &out, quint32 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 24) & 0xFF));
}

void put16be(QByteArray &out, quint16 v)
{
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

void put32be(QByteArray &out, quint32 v)
{
    out.append(char((v >> 24) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

QByteArray asciiZ(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    bytes.append('\0');
    return bytes;
}

void appendIfdEntry(QByteArray &ifd, quint16 tag, quint16 type, quint32 count, quint32 valueOrOffset)
{
    put16le(ifd, tag);
    put16le(ifd, type);
    put32le(ifd, count);
    put32le(ifd, valueOrOffset);
}

QByteArray wrapApp1(const QByteArray &payload)
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    put16be(jpeg, quint16(payload.size() + 2));
    jpeg.append(payload);
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

QByteArray jpegExif(const QString &dateTimeOriginal, const QString &offset)
{
    QByteArray dtBytes = dateTimeOriginal.toUtf8();
    if (!dtBytes.isEmpty() && dtBytes.size() < 20)
        dtBytes.append('\0');
    const QByteArray offBytes = offset.isEmpty() ? QByteArray() : asciiZ(offset);
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 12 + 4;
    const quint32 exifIfd = ifd0 + ifd0Size;
    int exifCount = 0;
    if (!dtBytes.isEmpty())
        ++exifCount;
    if (!offBytes.isEmpty())
        ++exifCount;
    const quint32 exifIfdSize = 2 + quint32(exifCount) * 12 + 4;
    const quint32 dtOff = exifIfd + exifIfdSize;
    const quint32 offOff = dtOff + quint32(dtBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 1);
    appendIfdEntry(tiff, 0x8769, 4, 1, exifIfd);
    put32le(tiff, 0);
    put16le(tiff, quint16(exifCount));
    if (!dtBytes.isEmpty())
        appendIfdEntry(tiff, 0x9003, 2, quint32(dtBytes.size()), dtOff);
    if (!offBytes.isEmpty())
        appendIfdEntry(tiff, 0x9011, 2, quint32(offBytes.size()), offOff);
    put32le(tiff, 0);
    tiff.append(dtBytes);
    tiff.append(offBytes);

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);
    return wrapApp1(payload);
}

QByteArray jpegExifMakeModel(const QString &make, const QString &model)
{
    const QByteArray makeBytes = asciiZ(make);
    const QByteArray modelBytes = asciiZ(model);
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 2 * 12 + 4;
    const quint32 makeOff = ifd0 + ifd0Size;
    const quint32 modelOff = makeOff + quint32(makeBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 2);
    appendIfdEntry(tiff, 0x010F, 2, quint32(makeBytes.size()), makeOff);
    appendIfdEntry(tiff, 0x0110, 2, quint32(modelBytes.size()), modelOff);
    put32le(tiff, 0);
    tiff.append(makeBytes);
    tiff.append(modelBytes);

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);
    return wrapApp1(payload);
}

QByteArray jpegNaiveAndGps(const QString &dateTimeOriginal, const QString &dateStamp,
                           int h, int m, int s)
{
    QByteArray dtBytes = dateTimeOriginal.toUtf8();
    if (!dtBytes.isEmpty() && dtBytes.size() < 20)
        dtBytes.append('\0');
    const QByteArray dateBytes = asciiZ(dateStamp);
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 2 * 12 + 4;
    const quint32 exifIfd = ifd0 + ifd0Size;
    const quint32 exifIfdSize = 2 + 12 + 4;
    const quint32 gpsIfd = exifIfd + exifIfdSize;
    const quint32 gpsSize = 2 + 2 * 12 + 4;
    const quint32 dtOff = gpsIfd + gpsSize;
    const quint32 dateOff = dtOff + quint32(dtBytes.size());
    const quint32 timeOff = dateOff + quint32(dateBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 2);
    appendIfdEntry(tiff, 0x8769, 4, 1, exifIfd);
    appendIfdEntry(tiff, 0x8825, 4, 1, gpsIfd);
    put32le(tiff, 0);
    put16le(tiff, 1);
    appendIfdEntry(tiff, 0x9003, 2, quint32(dtBytes.size()), dtOff);
    put32le(tiff, 0);
    put16le(tiff, 2);
    appendIfdEntry(tiff, 0x001D, 2, quint32(dateBytes.size()), dateOff);
    appendIfdEntry(tiff, 0x0007, 5, 3, timeOff);
    put32le(tiff, 0);
    tiff.append(dtBytes);
    tiff.append(dateBytes);
    put32le(tiff, quint32(h));
    put32le(tiff, 1);
    put32le(tiff, quint32(m));
    put32le(tiff, 1);
    put32le(tiff, quint32(s));
    put32le(tiff, 1);

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);
    return wrapApp1(payload);
}

QByteArray jpegGps(const QString &dateStamp, int h, int m, int s)
{
    const QByteArray dateBytes = asciiZ(dateStamp);
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 12 + 4;
    const quint32 gpsIfd = ifd0 + ifd0Size;
    const quint32 gpsSize = 2 + 2 * 12 + 4;
    const quint32 dateOff = gpsIfd + gpsSize;
    const quint32 timeOff = dateOff + quint32(dateBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 1);
    appendIfdEntry(tiff, 0x8825, 4, 1, gpsIfd);
    put32le(tiff, 0);
    put16le(tiff, 2);
    appendIfdEntry(tiff, 0x001D, 2, quint32(dateBytes.size()), dateOff);
    appendIfdEntry(tiff, 0x0007, 5, 3, timeOff);
    put32le(tiff, 0);
    tiff.append(dateBytes);
    put32le(tiff, quint32(h));
    put32le(tiff, 1);
    put32le(tiff, quint32(m));
    put32le(tiff, 1);
    put32le(tiff, quint32(s));
    put32le(tiff, 1);

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);
    return wrapApp1(payload);
}

QByteArray box(const char *type, const QByteArray &payload)
{
    QByteArray out;
    put32be(out, quint32(8 + payload.size()));
    out.append(type, 4);
    out.append(payload);
    return out;
}

QByteArray mvhd(quint32 creation1904)
{
    QByteArray body;
    body.append(char(0));
    body.append(char(0));
    body.append(char(0));
    body.append(char(0));
    put32be(body, creation1904);
    put32be(body, creation1904);
    put32be(body, 1000);
    put32be(body, 1000);
    return box("mvhd", body);
}

const quint32 kUnixTo1904 = 2082844800u;

QByteArray mp4WithMvhd(const QDateTime &utc)
{
    const quint32 creation = quint32(utc.toSecsSinceEpoch() + kUnixTo1904);
    QByteArray moov = box("moov", mvhd(creation));
    QByteArray ftyp = box("ftyp", QByteArray("isomisom"));
    return ftyp + moov;
}

QByteArray mp4WithQtDate(const QString &iso)
{
    QByteArray key = QByteArray("com.apple.quicktime.creationdate");
    QByteArray keysBody;
    put32be(keysBody, 1);
    keysBody.append("mdta");
    keysBody.append(box("mdta", key)); // simplified; parser should find the string
    QByteArray ilst;
    ilst.append(iso.toUtf8());
    QByteArray meta;
    meta.append(char(0));
    meta.append(char(0));
    meta.append(char(0));
    meta.append(char(0));
    meta.append(box("keys", keysBody));
    meta.append(box("ilst", ilst));
    QByteArray udta = box("udta", box("meta", meta));
    QByteArray moov = box("moov", mvhd(0) + udta);
    return box("ftyp", QByteArray("qt  qt  ")) + moov;
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

} // namespace

class TstMediaInstant : public QObject
{
    Q_OBJECT

private slots:
    void a1WinsExifOffset();
    void a2WinsGpsUtc();
    void a3IsMtimeDerived();
    void a4IsMtime();
    void a4LocalTimeMtimeKeepsWallNumbers();
    void grepFailsZoneReads();
    void v1WinsQuicktimeCreationDate();
    void v2WinsUdtaOffsetOrZ();
    void v3MediumWhenAgreesWithV4();
    void v3ZoneShapedDropsLow();
    void v3DayBoundaryNeedsADay();
    void v3SameUtcDateDifferentShipDayNeedsADay();
    void v4LowPermanently();
    void v5IsMtime();
    void coverageEdges();
    void parseJpegExifGpsA2WithoutOffset();
    void parseJpegExifReadsMakeModel();
};

void TstMediaInstant::a1WinsExifOffset()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.bytes = jpegExif(QStringLiteral("2026:03:04 20:36:12"), QStringLiteral("-08:00"));
    in.dateTakenMs = 1;
    in.mtime = QDateTime(QDate(2020, 1, 1), QTime(0, 0, 0), QTimeZone::UTC);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("A1"));
    QCOMPARE(r.offsetSource, QStringLiteral("exif"));
    QCOMPARE(r.confidence, InstantConfidence::High);
    QCOMPARE(r.utc, QDateTime(QDate(2026, 3, 5), QTime(4, 36, 12), QTimeZone::UTC));
}

void TstMediaInstant::a2WinsGpsUtc()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.bytes = jpegGps(QStringLiteral("2026:03:05"), 4, 36, 0);
    in.mtime = QDateTime(QDate(2020, 1, 1), QTime(0, 0, 0), QTimeZone::UTC);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("A2"));
    QCOMPARE(r.offsetSource, QStringLiteral("exif"));
    QCOMPARE(r.confidence, InstantConfidence::High);
    QCOMPARE(r.utc.date(), QDate(2026, 3, 5));
}

void TstMediaInstant::parseJpegExifGpsA2WithoutOffset()
{
    const QByteArray jpeg = jpegNaiveAndGps(QStringLiteral("2026:03:04 20:36:12"),
                                            QStringLiteral("2026:03:05"), 4, 36, 0);
    const JpegExif exif = parseJpegExif(jpeg);
    QVERIFY(exif.hasA2);
    QVERIFY(!exif.hasA1);
    QCOMPARE(exif.utc, QDateTime(QDate(2026, 3, 5), QTime(4, 36, 0), QTimeZone::UTC));
    QCOMPARE(exif.gpsUtc, exif.utc);
    QVERIFY(exif.naiveWall.isValid());
    QCOMPARE(exif.naiveWall.date(), QDate(2026, 3, 4));

    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.bytes = jpeg;
    const MediaInstant r = resolveMediaInstant(in);
    QCOMPARE(r.rung, QStringLiteral("A2"));
    QCOMPARE(r.offsetSource, QStringLiteral("exif"));
    QCOMPARE(r.utc, exif.utc);
}

void TstMediaInstant::parseJpegExifReadsMakeModel()
{
    const JpegExif exif = parseJpegExif(
        jpegExifMakeModel(QStringLiteral("Google"), QStringLiteral("Pixel 10 Pro XL")));
    QCOMPARE(exif.make, QStringLiteral("Google"));
    QCOMPARE(exif.model, QStringLiteral("Pixel 10 Pro XL"));
    QCOMPARE(exif.device, QStringLiteral("Google Pixel 10 Pro XL"));
}

void TstMediaInstant::a3IsMtimeDerived()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.bytes = QByteArray::fromHex("ffd8ffe000104a464946");
    in.dateTakenMs = QDateTime(QDate(2026, 9, 28), QTime(17, 0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    in.mtime = QDateTime(QDate(2020, 1, 1), QTime(0, 0, 0), QTimeZone::UTC);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("A3"));
    QCOMPARE(r.offsetSource, QStringLiteral("mtime_derived"));
    QCOMPARE(r.confidence, InstantConfidence::Low);
}

void TstMediaInstant::a4IsMtime()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("A4"));
    QCOMPARE(r.offsetSource, QStringLiteral("mtime"));
    QCOMPARE(r.confidence, InstantConfidence::Low);
    QCOMPARE(r.utc, QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC));
}

void TstMediaInstant::a4LocalTimeMtimeKeepsWallNumbers()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), Qt::LocalTime);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("A4"));
    QCOMPARE(r.utc.date(), QDate(2026, 9, 28));
    QCOMPARE(r.utc.time(), QTime(12, 0, 0));
    QCOMPARE(r.utc.timeSpec(), Qt::UTC);
}

void TstMediaInstant::grepFailsZoneReads()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/MediaInstant.cpp"))
        + readRepo(QStringLiteral("client/capture/MediaInstant.h"))
        + readRepo(QStringLiteral("client/capture/DayBinder.cpp"))
        + readRepo(QStringLiteral("client/capture/DayBinder.h"))
        + readRepo(QStringLiteral("client/capture/FolderLibraryScanner.cpp"));
    QVERIFY(!blob.contains("systemTimeZone"));
    QVERIFY(!blob.contains("currentTimeZone"));
    QVERIFY(!blob.contains("QTimeZone::system"));
    QVERIFY(!blob.contains("QDateTime::currentDateTime()"));
    QVERIFY2(!blob.contains("mtime.toUTC()"), "A4/V5 must not convert LocalTime mtime");
    QVERIFY2(!blob.contains("lastModified().toUTC()"), "enumerator must not convert LocalTime");
    QVERIFY2(!blob.contains("Qt::LocalTime"), "must not stamp LocalTime into resolve");
}

void TstMediaInstant::v1WinsQuicktimeCreationDate()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.bytes = mp4WithQtDate(QStringLiteral("2026-09-28T14:03:11-03:00"));
    in.dateTakenMs = 1;
    in.mtime = QDateTime(QDate(2020, 1, 1), QTime(0, 0, 0), QTimeZone::UTC);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V1"));
    QCOMPARE(r.offsetSource, QStringLiteral("exif"));
    QCOMPARE(r.confidence, InstantConfidence::High);
}

void TstMediaInstant::v2WinsUdtaOffsetOrZ()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    QByteArray ilst = QByteArray("taken: 2026-09-28T17:03:11Z");
    QByteArray moov = box("moov", mvhd(0) + box("udta", box("ilst", ilst)));
    in.bytes = box("ftyp", QByteArray("isomisom")) + moov;
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V2"));
    QCOMPARE(r.confidence, InstantConfidence::High);
}

void TstMediaInstant::v3MediumWhenAgreesWithV4()
{
    const QDateTime instant(QDate(2026, 9, 28), QTime(17, 0, 0), QTimeZone::UTC);
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.bytes = mp4WithMvhd(instant);
    in.dateTakenMs = instant.toMSecsSinceEpoch();
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V3"));
    QCOMPARE(r.confidence, InstantConfidence::Medium);
    QVERIFY(!r.forceNeedsDay);
}

void TstMediaInstant::v3ZoneShapedDropsLow()
{
    const QDateTime v3(QDate(2026, 9, 28), QTime(17, 0, 0), QTimeZone::UTC);
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.bytes = mp4WithMvhd(v3);
    in.dateTakenMs = v3.addSecs(-3 * 3600).toMSecsSinceEpoch();
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V3"));
    QCOMPARE(r.confidence, InstantConfidence::Low);
}

void TstMediaInstant::v3DayBoundaryNeedsADay()
{
    const QDateTime v3(QDate(2026, 9, 28), QTime(2, 0, 0), QTimeZone::UTC);
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.bytes = mp4WithMvhd(v3);
    in.dateTakenMs = QDateTime(QDate(2026, 9, 27), QTime(23, 0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    in.tripStart = QDate(2026, 9, 26);
    in.tripEnd = QDate(2026, 10, 12);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.forceNeedsDay);
    QCOMPARE(r.confidence, InstantConfidence::Low);
}

void TstMediaInstant::v3SameUtcDateDifferentShipDayNeedsADay()
{
    TripWindow trip;
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    for (QDate d = trip.start.addDays(-1); d <= trip.end.addDays(2); d = d.addDays(1)) {
        BinderDay day;
        day.date = d;
        day.id = d.toString(Qt::ISODate);
        day.shipOffsetMin = -180;
        trip.days.append(day);
    }
    const QDateTime v3(QDate(2026, 9, 28), QTime(4, 0, 0), QTimeZone::UTC);
    const QDateTime v4(QDate(2026, 9, 28), QTime(1, 0, 0), QTimeZone::UTC);
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.bytes = mp4WithMvhd(v3);
    in.dateTakenMs = v4.toMSecsSinceEpoch();
    in.trip = trip;
    in.tripStart = trip.start;
    in.tripEnd = trip.end;
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V3"));
    QVERIFY2(r.forceNeedsDay, "same UTC date, different ship days, must fail closed");
}

void TstMediaInstant::v4LowPermanently()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.dateTakenMs = QDateTime(QDate(2026, 9, 28), QTime(17, 0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V4"));
    QCOMPARE(r.confidence, InstantConfidence::Low);
    QVERIFY(r.forceNeedsDay);
    const QByteArray src = readRepo(QStringLiteral("client/capture/MediaInstant.cpp"));
    QVERIFY(src.contains("low"));
}

void TstMediaInstant::v5IsMtime()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("video");
    in.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    const MediaInstant r = resolveMediaInstant(in);
    QVERIFY(r.valid);
    QCOMPARE(r.rung, QStringLiteral("V5"));
    QCOMPARE(r.offsetSource, QStringLiteral("mtime"));
    QCOMPARE(r.confidence, InstantConfidence::Low);
}

void TstMediaInstant::coverageEdges()
{
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    QVERIFY(!resolveMediaInstant(in).valid);
    in.kind = QStringLiteral("video");
    QVERIFY(!resolveMediaInstant(in).valid);
    in.bytes = QByteArray("not a container");
    in.mtime = QDateTime(QDate(2026, 9, 28), QTime(1, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(in).rung, QStringLiteral("V5"));

    MediaInstantInput badOff;
    badOff.kind = QStringLiteral("photo");
    badOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("xx"));
    badOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(badOff).rung, QStringLiteral("A4"));

    MediaInstantInput dashDate;
    dashDate.kind = QStringLiteral("photo");
    dashDate.bytes = jpegExif(QStringLiteral("2026-09-28 12:00:00"), QStringLiteral("+00:00"));
    QVERIFY(resolveMediaInstant(dashDate).valid);

    MediaInstantInput v3plain;
    v3plain.kind = QStringLiteral("video");
    v3plain.bytes = mp4WithMvhd(QDateTime(QDate(2026, 9, 28), QTime(17, 0, 0), QTimeZone::UTC));
    QCOMPARE(resolveMediaInstant(v3plain).confidence, InstantConfidence::Medium);

    MediaInstantInput v3odd;
    v3odd.kind = QStringLiteral("video");
    v3odd.bytes = v3plain.bytes;
    v3odd.dateTakenMs = v3plain.bytes.isEmpty()
        ? 0
        : QDateTime(QDate(2026, 9, 28), QTime(17, 0, 0), QTimeZone::UTC).addSecs(90).toMSecsSinceEpoch();
    QCOMPARE(resolveMediaInstant(v3odd).confidence, InstantConfidence::Low);

    MediaInstantInput oldMvhd;
    oldMvhd.kind = QStringLiteral("video");
    oldMvhd.bytes = box("ftyp", QByteArray("isomisom")) + box("moov", mvhd(100));
    oldMvhd.mtime = QDateTime(QDate(2026, 9, 28), QTime(1, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(oldMvhd).rung, QStringLiteral("V5"));

    MediaInstantInput nested;
    nested.kind = QStringLiteral("video");
    nested.bytes = box("ftyp", QByteArray("isom"))
        + box("moov", box("trak", mvhd(kUnixTo1904 + 1'000'000)));
    QVERIFY(resolveMediaInstant(nested).valid);

    MediaInstantInput naiveIso;
    naiveIso.kind = QStringLiteral("video");
    naiveIso.bytes = QByteArray("com.apple.quicktime.creationdate 2026-09-28T17:03:11 ");
    naiveIso.mtime = QDateTime(QDate(2026, 9, 28), QTime(1, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(naiveIso).rung, QStringLiteral("V5"));

    MediaInstantInput soiOnly;
    soiOnly.kind = QStringLiteral("photo");
    QByteArray soi;
    soi.append(char(0xFF));
    soi.append(char(0xD8));
    soi.append(char(0xFF));
    soi.append(char(0xD9));
    soiOnly.bytes = soi;
    soiOnly.dateTakenMs =
        QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    QCOMPARE(resolveMediaInstant(soiOnly).rung, QStringLiteral("A3"));

    QByteArray rst;
    rst.append(char(0xFF));
    rst.append(char(0xD8));
    rst.append(char(0xFF));
    rst.append(char(0xD0));
    rst.append(jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("-05:00")).mid(2));
    MediaInstantInput rstIn;
    rstIn.kind = QStringLiteral("photo");
    rstIn.bytes = rst;
    QCOMPARE(resolveMediaInstant(rstIn).rung, QStringLiteral("A1"));

    QByteArray notExif;
    notExif.append(char(0xFF));
    notExif.append(char(0xD8));
    notExif.append(char(0xFF));
    notExif.append(char(0xE1));
    put16be(notExif, 8);
    notExif.append("XXXXXX");
    notExif.append(char(0xFF));
    notExif.append(char(0xD9));
    MediaInstantInput junkApp1;
    junkApp1.kind = QStringLiteral("photo");
    junkApp1.bytes = notExif;
    junkApp1.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(junkApp1).rung, QStringLiteral("A4"));

    MediaInstantInput highOff;
    highOff.kind = QStringLiteral("photo");
    highOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("+15:00"));
    highOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(highOff).rung, QStringLiteral("A4"));

    QByteArray mm;
    mm.append(char(0xFF));
    mm.append(char(0xD8));
    mm.append(char(0xFF));
    mm.append(char(0xE1));
    QByteArray tiffMm;
    tiffMm.append("MM");
    put16be(tiffMm, 42);
    put32be(tiffMm, 8);
    put16be(tiffMm, 0);
    put32be(tiffMm, 0);
    QByteArray pay;
    pay.append("Exif");
    pay.append(char(0));
    pay.append(char(0));
    pay.append(tiffMm);
    put16be(mm, quint16(pay.size() + 2));
    mm.append(pay);
    mm.append(char(0xFF));
    mm.append(char(0xD9));
    MediaInstantInput mmIn;
    mmIn.kind = QStringLiteral("photo");
    mmIn.bytes = mm;
    mmIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(mmIn).rung, QStringLiteral("A4"));

    MediaInstantInput zbox;
    zbox.kind = QStringLiteral("video");
    QByteArray zero;
    put32be(zero, 0);
    zero.append("mdat");
    zbox.bytes = zero;
    zbox.mtime = QDateTime(QDate(2026, 9, 28), QTime(1, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(zbox).rung, QStringLiteral("V5"));

    QByteArray gpsBad = jpegGps(QStringLiteral("not-a-date"), 99, 99, 99);
    MediaInstantInput gpsIn;
    gpsIn.kind = QStringLiteral("photo");
    gpsIn.bytes = gpsBad;
    gpsIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(gpsIn).rung, QStringLiteral("A4"));

    QByteArray badMagic;
    badMagic.append(char(0xFF));
    badMagic.append(char(0xD8));
    badMagic.append(char(0xFF));
    badMagic.append(char(0xE1));
    QByteArray tiffBad;
    tiffBad.append("II");
    put16le(tiffBad, 1);
    put32le(tiffBad, 8);
    QByteArray payBad;
    payBad.append("Exif");
    payBad.append(char(0));
    payBad.append(char(0));
    payBad.append(tiffBad);
    put16be(badMagic, quint16(payBad.size() + 2));
    badMagic.append(payBad);
    badMagic.append(char(0xFF));
    badMagic.append(char(0xD9));
    MediaInstantInput magicIn;
    magicIn.kind = QStringLiteral("photo");
    magicIn.bytes = badMagic;
    magicIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(magicIn).rung, QStringLiteral("A4"));

    MediaInstantInput inlineOff;
    inlineOff.kind = QStringLiteral("photo");
    inlineOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("+00"));
    inlineOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(inlineOff).rung, QStringLiteral("A4"));

    MediaInstantInput colonOff;
    colonOff.kind = QStringLiteral("photo");
    colonOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("+0000"));
    colonOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(colonOff).rung, QStringLiteral("A4"));

    MediaInstantInput signOff;
    signOff.kind = QStringLiteral("photo");
    signOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("x00:00"));
    signOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(signOff).rung, QStringLiteral("A4"));

    MediaInstantInput minsOff;
    minsOff.kind = QStringLiteral("photo");
    minsOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("+00:99"));
    minsOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(minsOff).rung, QStringLiteral("A4"));

    MediaInstantInput digitOff;
    digitOff.kind = QStringLiteral("photo");
    digitOff.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("+0a:00"));
    digitOff.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(digitOff).rung, QStringLiteral("A4"));

    QByteArray many;
    many.append(char(0xFF));
    many.append(char(0xD8));
    many.append(char(0xFF));
    many.append(char(0xE1));
    QByteArray tiffMany;
    tiffMany.append("II");
    put16le(tiffMany, 42);
    put32le(tiffMany, 8);
    put16le(tiffMany, 100);
    QByteArray payMany;
    payMany.append("Exif");
    payMany.append(char(0));
    payMany.append(char(0));
    payMany.append(tiffMany);
    put16be(many, quint16(payMany.size() + 2));
    many.append(payMany);
    many.append(char(0xFF));
    many.append(char(0xD9));
    MediaInstantInput manyIn;
    manyIn.kind = QStringLiteral("photo");
    manyIn.bytes = many;
    manyIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(manyIn).rung, QStringLiteral("A4"));

    QByteArray gpsZero = jpegGps(QStringLiteral("2026:09:28"), 1, 2, 3);
    gpsZero.replace(gpsZero.lastIndexOf(char(1)), 1, QByteArray(1, char(0)));
    MediaInstantInput gpsZeroIn;
    gpsZeroIn.kind = QStringLiteral("photo");
    gpsZeroIn.bytes = gpsZero;
    gpsZeroIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QVERIFY(resolveMediaInstant(gpsZeroIn).valid);

    QByteArray farIfd;
    farIfd.append(char(0xFF));
    farIfd.append(char(0xD8));
    farIfd.append(char(0xFF));
    farIfd.append(char(0xE1));
    QByteArray tiffFar;
    tiffFar.append("II");
    put16le(tiffFar, 42);
    put32le(tiffFar, 0xFFFFFF00);
    QByteArray payFar;
    payFar.append("Exif");
    payFar.append(char(0));
    payFar.append(char(0));
    payFar.append(tiffFar);
    put16be(farIfd, quint16(payFar.size() + 2));
    farIfd.append(payFar);
    farIfd.append(char(0xFF));
    farIfd.append(char(0xD9));
    MediaInstantInput farIn;
    farIn.kind = QStringLiteral("photo");
    farIn.bytes = farIfd;
    farIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(farIn).rung, QStringLiteral("A4"));

    TripWindow oneDay;
    oneDay.start = QDate(2026, 9, 26);
    oneDay.end = QDate(2026, 10, 12);
    BinderDay only;
    only.date = QDate(2026, 9, 28);
    only.id = QStringLiteral("only");
    only.shipOffsetMin = -180;
    oneDay.days.append(only);
    const QDateTime v3u(QDate(2026, 9, 28), QTime(4, 0, 0), QTimeZone::UTC);
    MediaInstantInput oneIn;
    oneIn.kind = QStringLiteral("video");
    oneIn.bytes = mp4WithMvhd(v3u);
    oneIn.dateTakenMs =
        QDateTime(QDate(2026, 9, 28), QTime(1, 0, 0), QTimeZone::UTC).toMSecsSinceEpoch();
    oneIn.trip = oneDay;
    QVERIFY(resolveMediaInstant(oneIn).forceNeedsDay);

    QByteArray typeWrong;
    typeWrong.append(char(0xFF));
    typeWrong.append(char(0xD8));
    typeWrong.append(char(0xFF));
    typeWrong.append(char(0xE1));
    QByteArray tiffType;
    tiffType.append("II");
    put16le(tiffType, 42);
    put32le(tiffType, 8);
    put16le(tiffType, 1);
    appendIfdEntry(tiffType, 0x8769, 3, 1, 8);
    put32le(tiffType, 0);
    QByteArray payType;
    payType.append("Exif");
    payType.append(char(0));
    payType.append(char(0));
    payType.append(tiffType);
    put16be(typeWrong, quint16(payType.size() + 2));
    typeWrong.append(payType);
    typeWrong.append(char(0xFF));
    typeWrong.append(char(0xD9));
    MediaInstantInput typeIn;
    typeIn.kind = QStringLiteral("photo");
    typeIn.bytes = typeWrong;
    typeIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(typeIn).rung, QStringLiteral("A4"));

    QByteArray bigCount;
    bigCount.append(char(0xFF));
    bigCount.append(char(0xD8));
    bigCount.append(char(0xFF));
    bigCount.append(char(0xE1));
    QByteArray tiffBig;
    tiffBig.append("II");
    put16le(tiffBig, 42);
    put32le(tiffBig, 8);
    put16le(tiffBig, 1);
    appendIfdEntry(tiffBig, 0x9003, 2, 400, 20);
    put32le(tiffBig, 0);
    QByteArray payBig;
    payBig.append("Exif");
    payBig.append(char(0));
    payBig.append(char(0));
    payBig.append(tiffBig);
    put16be(bigCount, quint16(payBig.size() + 2));
    bigCount.append(payBig);
    bigCount.append(char(0xFF));
    bigCount.append(char(0xD9));
    MediaInstantInput bigIn;
    bigIn.kind = QStringLiteral("photo");
    bigIn.bytes = bigCount;
    bigIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(bigIn).rung, QStringLiteral("A4"));

    MediaInstantInput colonMid;
    colonMid.kind = QStringLiteral("photo");
    colonMid.bytes = jpegExif(QStringLiteral("2026:09:28 12:00:00"), QStringLiteral("+00x00"));
    colonMid.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(colonMid).rung, QStringLiteral("A4"));

    QByteArray stray;
    stray.append(char(0xFF));
    stray.append(char(0xD8));
    stray.append(char(0x00));
    stray.append(char(0x10));
    stray.append(char(0xFF));
    stray.append(char(0xD9));
    MediaInstantInput strayIn;
    strayIn.kind = QStringLiteral("photo");
    strayIn.bytes = stray;
    strayIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(strayIn).rung, QStringLiteral("A4"));

    MediaInstantInput gpsHour;
    gpsHour.kind = QStringLiteral("photo");
    gpsHour.bytes = jpegGps(QStringLiteral("2026:09:28"), 25, 0, 0);
    gpsHour.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(gpsHour).rung, QStringLiteral("A4"));

    MediaInstantInput badIso;
    badIso.kind = QStringLiteral("video");
    badIso.bytes = QByteArray("udta 2026-13-40T99:99:99Z");
    badIso.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(badIso).rung, QStringLiteral("V5"));

    MediaInstantInput videoNone;
    videoNone.kind = QStringLiteral("video");
    QVERIFY(!resolveMediaInstant(videoNone).valid);

    QByteArray tinyExif;
    tinyExif.append(char(0xFF));
    tinyExif.append(char(0xD8));
    tinyExif.append(char(0xFF));
    tinyExif.append(char(0xE1));
    QByteArray tinyPay;
    tinyPay.append("Exif");
    tinyPay.append(char(0));
    tinyPay.append(char(0));
    tinyPay.append("I");
    put16be(tinyExif, quint16(tinyPay.size() + 2));
    tinyExif.append(tinyPay);
    tinyExif.append(char(0xFF));
    tinyExif.append(char(0xD9));
    MediaInstantInput tinyIn;
    tinyIn.kind = QStringLiteral("photo");
    tinyIn.bytes = tinyExif;
    tinyIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(tinyIn).rung, QStringLiteral("A4"));

    QByteArray xx;
    xx.append(char(0xFF));
    xx.append(char(0xD8));
    xx.append(char(0xFF));
    xx.append(char(0xE1));
    QByteArray payXx;
    payXx.append("Exif");
    payXx.append(char(0));
    payXx.append(char(0));
    payXx.append("XXXXXXXX");
    put16be(xx, quint16(payXx.size() + 2));
    xx.append(payXx);
    xx.append(char(0xFF));
    xx.append(char(0xD9));
    MediaInstantInput xxIn;
    xxIn.kind = QStringLiteral("photo");
    xxIn.bytes = xx;
    xxIn.mtime = QDateTime(QDate(2026, 9, 28), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(resolveMediaInstant(xxIn).rung, QStringLiteral("A4"));
}

QTEST_MAIN(TstMediaInstant)
#include "tst_media_instant.moc"
