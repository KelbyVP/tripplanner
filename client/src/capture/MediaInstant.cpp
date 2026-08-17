#include "MediaInstant.h"

#include "DayBinder.h"

#include <QTimeZone>

namespace {

int offsetSeconds(const QString &text)
{
    const int sign = text.startsWith(QLatin1Char('-')) ? -1 : 1;
    return sign * (text.mid(1, 2).toInt() * 3600 + text.mid(4, 2).toInt() * 60);
}

QDateTime parseExifLocal(const QString &when, const QString &off)
{
    const QDate date = QDate::fromString(when.left(10), QStringLiteral("yyyy:MM:dd"));
    const QTime time = QTime::fromString(when.mid(11, 8), QStringLiteral("HH:mm:ss"));
    if (!date.isValid() || !time.isValid() || off.size() < 6)
        return {};
    return QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(offsetSeconds(off)));
}

QDateTime parseGps(const QString &dateStamp, const QString &timeStamp)
{
    const QDate date = QDate::fromString(dateStamp, QStringLiteral("yyyy:MM:dd"));
    const QTime time = QTime::fromString(timeStamp.left(8), QStringLiteral("HH:mm:ss"));
    if (!date.isValid() || !time.isValid())
        return {};
    return QDateTime(date, time, QTimeZone::UTC);
}

QDateTime parseIso(const QString &text)
{
    QDateTime dt = QDateTime::fromString(text, Qt::ISODate);
    if (!dt.isValid())
        dt = QDateTime::fromString(text, Qt::ISODateWithMs);
    return dt;
}

bool hasExplicitOffset(const QString &text)
{
    return text.contains(QLatin1Char('Z'), Qt::CaseInsensitive)
        || text.contains(QLatin1Char('+'))
        || text.lastIndexOf(QLatin1Char('-')) > 7;
}

QDateTime fromMsecs(qint64 ms)
{
    if (ms <= 0)
        return {};
    return QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC);
}

QDateTime fromMvhd(qint64 secs)
{
    if (secs <= 0)
        return {};
    const QDateTime epoch(QDate(1904, 1, 1), QTime(0, 0), QTimeZone::UTC);
    return epoch.addSecs(secs);
}

bool plausibleZoneMinutes(qint64 deltaSec)
{
    if (deltaSec % 60 != 0)
        return false;
    const qint64 m = qAbs(deltaSec / 60);
    return m >= 15 && m <= 840 && (m % 15 == 0);
}

InstantFacts photoLadder(const InstantInput &in)
{
    InstantFacts out;
    const QDateTime a1 = parseExifLocal(in.dateTimeOriginal, in.offsetTimeOriginal);
    if (a1.isValid()) {
        out.utc = a1.toUTC();
        out.offsetSource = QStringLiteral("exif");
        out.confidence = QStringLiteral("high");
        return out;
    }
    const QDateTime a2 = parseGps(in.gpsDateStamp, in.gpsTimeStamp);
    if (a2.isValid()) {
        out.utc = a2;
        out.offsetSource = QStringLiteral("exif");
        out.confidence = QStringLiteral("high");
        return out;
    }
    const QDateTime a3 = fromMsecs(in.dateTakenMs);
    if (a3.isValid()) {
        out.utc = a3;
        out.offsetSource = QStringLiteral("mtime_derived");
        out.confidence = QStringLiteral("low");
        return out;
    }
    const QDateTime a4 = fromMsecs(in.mtimeMs);
    if (a4.isValid()) {
        out.utc = a4;
        out.offsetSource = QStringLiteral("mtime");
        out.confidence = QStringLiteral("low");
    }
    return out;
}

InstantFacts applyV3Cross(const InstantInput &in, const QDateTime &v3,
                          const QVector<DayOffset> &days)
{
    InstantFacts out;
    out.utc = v3;
    out.offsetSource = QStringLiteral("mvhd");
    if (in.videoDateTakenMs <= 0) {
        out.confidence = QStringLiteral("medium");
        return out;
    }
    const QDateTime v4 = fromMsecs(in.videoDateTakenMs);
    const qint64 delta = v3.secsTo(v4);
    if (qAbs(delta) <= 60) {
        out.confidence = QStringLiteral("medium");
        return out;
    }
    if (plausibleZoneMinutes(delta)) {
        out.confidence = QStringLiteral("low");
        if (!days.isEmpty()) {
            BindInput a;
            a.utc = v3;
            a.days = days;
            BindInput b;
            b.utc = v4;
            b.days = days;
            const BindResult ra = bindDay(a);
            const BindResult rb = bindDay(b);
            if (ra.dayDate != rb.dayDate || ra.needsDay || rb.needsDay) {
                out.utc = {};
                out.bindable = false;
            }
        }
        return out;
    }
    out.confidence = QStringLiteral("low");
    return out;
}

InstantFacts videoLadder(const InstantInput &in, const QVector<DayOffset> &days)
{
    InstantFacts out;
    if (!in.qtCreationDate.isEmpty() && hasExplicitOffset(in.qtCreationDate)) {
        const QDateTime dt = parseIso(in.qtCreationDate);
        if (dt.isValid()) {
            out.utc = dt.toUTC();
            out.offsetSource = QStringLiteral("qt");
            out.confidence = QStringLiteral("high");
            return out;
        }
    }
    if (!in.udtaDate.isEmpty() && hasExplicitOffset(in.udtaDate)) {
        const QDateTime dt = parseIso(in.udtaDate);
        if (dt.isValid()) {
            out.utc = dt.toUTC();
            out.offsetSource = QStringLiteral("udta");
            out.confidence = QStringLiteral("high");
            return out;
        }
    }
    const QDateTime v3 = fromMvhd(in.mvhdCreationTime);
    if (v3.isValid())
        return applyV3Cross(in, v3, days);
    const QDateTime v4 = fromMsecs(in.videoDateTakenMs);
    if (v4.isValid()) {
        out.utc = v4;
        out.offsetSource = QStringLiteral("date_taken");
        out.confidence = QStringLiteral("low");
        out.bindable = false;
        return out;
    }
    const QDateTime v5 = fromMsecs(in.mtimeMs);
    if (v5.isValid()) {
        out.utc = v5;
        out.offsetSource = QStringLiteral("mtime");
        out.confidence = QStringLiteral("low");
    }
    return out;
}

quint16 readU16(const QByteArray &data, int at, bool little)
{
    if (at < 0 || at + 1 >= data.size()) return 0;
    const auto *p = reinterpret_cast<const uchar *>(data.constData() + at);
    return little ? quint16(p[0] | (p[1] << 8)) : quint16((p[0] << 8) | p[1]);
}

quint32 readU32(const QByteArray &data, int at, bool little)
{
    if (at < 0 || at + 3 >= data.size()) return 0;
    const auto *p = reinterpret_cast<const uchar *>(data.constData() + at);
    return little ? quint32(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24))
                  : quint32((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

QString readAscii(const QByteArray &tiff, quint32 count, quint32 value)
{
    if (value >= quint32(tiff.size())) return {};
    QByteArray raw = tiff.mid(int(value), int(qMin(count, quint32(tiff.size()) - value)));
    while (raw.endsWith('\0'))
        raw.chop(1);
    return QString::fromLatin1(raw).trimmed();
}

void readIfd(const QByteArray &tiff, quint32 ifdOff, bool little, InstantInput *in,
             quint32 *exifIfd)
{
    if (ifdOff + 2 > quint32(tiff.size())) return;
    const quint16 count = readU16(tiff, int(ifdOff), little);
    for (int i = 0; i < count; ++i) {
        const int at = int(ifdOff) + 2 + i * 12;
        if (at + 12 > tiff.size())
            break;
        const quint16 tag = readU16(tiff, at, little);
        const quint32 n = readU32(tiff, at + 4, little);
        const quint32 value = readU32(tiff, at + 8, little);
        if (tag == 0x9003 || tag == 0x0132)
            in->dateTimeOriginal = readAscii(tiff, n, value);
        else if (tag == 0x9011 || tag == 0x9010)
            in->offsetTimeOriginal = readAscii(tiff, n, value);
        else if (tag == 0x8769 && exifIfd)
            *exifIfd = value;
    }
}

void parseJpegExif(const QByteArray &jpeg, InstantInput *in)
{
    if (jpeg.size() < 4 || uchar(jpeg.at(0)) != 0xFF || uchar(jpeg.at(1)) != 0xD8)
        return;
    int i = 2;
    while (i + 4 <= jpeg.size() && uchar(jpeg.at(i)) == 0xFF) {
        const uchar marker = uchar(jpeg.at(i + 1));
        const int len = (uchar(jpeg.at(i + 2)) << 8) | uchar(jpeg.at(i + 3));
        if (i + 2 + len > jpeg.size())
            break;
        if (marker == 0xE1) {
            const QByteArray payload = jpeg.mid(i + 4, len - 2);
            if (payload.startsWith(QByteArrayLiteral("Exif\0\0"))) {
                const QByteArray tiff = payload.mid(6);
                const bool little = tiff.startsWith(QByteArrayLiteral("II"));
                if (little || tiff.startsWith(QByteArrayLiteral("MM"))) {
                    quint32 exifIfd = 0;
                    readIfd(tiff, readU32(tiff, 4, little), little, in, &exifIfd);
                    if (exifIfd)
                        readIfd(tiff, exifIfd, little, in, nullptr);
                }
            }
        }
        i += 2 + len;
    }
}

quint32 be32(const QByteArray &b, int at)
{
    if (at < 0 || at + 3 >= b.size()) return 0;
    const auto *p = reinterpret_cast<const uchar *>(b.constData() + at);
    return (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | p[3];
}

void walkBoxes(const QByteArray &data, int from, int to, InstantInput *in)
{
    int i = from;
    while (i + 8 <= to) {
        const quint32 size = be32(data, i);
        const QByteArray type = data.mid(i + 4, 4);
        const qint64 next = qint64(i) + size;
        if (size == 0 || next <= i || next > to)
            break;
        if (type == QByteArrayLiteral("moov") || type == QByteArrayLiteral("udta"))
            walkBoxes(data, i + 8, int(next), in);
        else if (type == QByteArrayLiteral("mvhd") && in->mvhdCreationTime == 0
                 && i + 16 <= data.size() && uchar(data.at(i + 8)) == 0)
            in->mvhdCreationTime = be32(data, i + 12);
        i = int(next);
    }
}

void parseMp4(const QByteArray &bytes, InstantInput *in)
{
    walkBoxes(bytes, 0, bytes.size(), in);
}

} // namespace

InstantFacts resolveInstant(const InstantInput &in)
{
    return resolveInstant(in, {});
}

InstantFacts resolveInstant(const InstantInput &in, const QVector<DayOffset> &days)
{
    if (in.isVideo)
        return videoLadder(in, days);
    return photoLadder(in);
}

InstantInput instantFromBytes(const QByteArray &bytes, bool isVideo, qint64 mtimeMs)
{
    InstantInput in;
    in.isVideo = isVideo;
    in.mtimeMs = mtimeMs;
    if (isVideo)
        parseMp4(bytes, &in);
    else
        parseJpegExif(bytes, &in);
    return in;
}
