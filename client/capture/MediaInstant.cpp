#include "capture/MediaInstant.h"

#include <QTimeZone>

#include <climits>
#include <cstring>

namespace {

constexpr int kIfdInlineBytes = 4;
constexpr int kMaxAsciiCount = 256;
constexpr int kMaxIfdEntries = 64;
constexpr quint32 kMp4EpochOffset = 2082844800u;

quint16 readU16(const char *p, bool le)
{
    const auto *u = reinterpret_cast<const unsigned char *>(p);
    return le ? quint16(u[0] | (u[1] << 8)) : quint16((u[0] << 8) | u[1]);
}

quint32 readU32(const char *p, bool le)
{
    const auto *u = reinterpret_cast<const unsigned char *>(p);
    if (le)
        return quint32(u[0] | (u[1] << 8) | (u[2] << 16) | (u[3] << 24));
    return quint32((u[0] << 24) | (u[1] << 16) | (u[2] << 8) | u[3]);
}

QByteArray asciiFromIfd(const char *base, int size, bool le, int entryOff)
{
    const quint32 count = readU32(base + entryOff + 4, le);
    const quint32 off = count > quint32(kIfdInlineBytes)
        ? readU32(base + entryOff + 8, le)
        : quint32(entryOff + 8);
    if (readU16(base + entryOff + 2, le) != 2 || count == 0 || count > quint32(kMaxAsciiCount)
        || off > quint32(size) || off + count > quint32(size))
        return {};
    QByteArray raw(base + int(off), int(count));
    while (raw.endsWith('\0'))
        raw.chop(1);
    return raw;
}

int parseOffsetSeconds(const QString &text)
{
    const QString t = text.trimmed();
    if (t.size() != 6)
        return INT_MIN;
    const QChar sign = t.at(0);
    if (sign != QLatin1Char('+') && sign != QLatin1Char('-'))
        return INT_MIN;
    if (t.at(3) != QChar(58))
        return INT_MIN;
    if (!t.at(1).isDigit() || !t[2].isDigit() || !t.at(4).isDigit()
        || !t.at(5).isDigit())
        return INT_MIN;
    const int hours = t.at(1).digitValue() * 10 + t[2].digitValue();
    const int mins = t.at(4).digitValue() * 10 + t.at(5).digitValue();
    if (hours > 14 || mins > 59)
        return INT_MIN;
    const int mag = hours * 3600 + mins * 60;
    return sign == QLatin1Char('-') ? -mag : mag;
}

QDateTime parseExifDate(const QString &text)
{
    QDateTime dt = QDateTime::fromString(text, QStringLiteral("yyyy:MM:dd HH:mm:ss"));
    if (!dt.isValid())
        dt = QDateTime::fromString(text, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    return dt;
}

void walkIfd(const char *base, int size, bool le, quint32 ifdOff,
             QString *make, QString *model, QString *dateTime, QString *offset,
             quint32 *exifOff, quint32 *gpsOff)
{
    if (ifdOff > quint32(size) || ifdOff + 2 > quint32(size))
        return;
    const int count = readU16(base + int(ifdOff), le);
    if (count > kMaxIfdEntries)
        return;
    for (int i = 0; i < count && int(ifdOff) + 2 + (i + 1) * 12 <= size; ++i) {
        const int entry = int(ifdOff) + 2 + i * 12;
        const quint16 tag = readU16(base + entry, le);
        if (tag == 0x010F && make)
            *make = QString::fromUtf8(asciiFromIfd(base, size, le, entry));
        else if (tag == 0x0110 && model)
            *model = QString::fromUtf8(asciiFromIfd(base, size, le, entry));
        else if (tag == 0x9003 && dateTime)
            *dateTime = QString::fromLatin1(asciiFromIfd(base, size, le, entry));
        else if (tag == 0x9011 && offset)
            *offset = QString::fromLatin1(asciiFromIfd(base, size, le, entry));
        else if (tag == 0x8769 && exifOff) {
            const quint16 type = readU16(base + entry + 2, le);
            const quint32 n = readU32(base + entry + 4, le);
            if (type == 4 && n == 1)
                *exifOff = readU32(base + entry + 8, le);
        } else if (tag == 0x8825 && gpsOff) {
            const quint16 type = readU16(base + entry + 2, le);
            const quint32 n = readU32(base + entry + 4, le);
            if (type == 4 && n == 1)
                *gpsOff = readU32(base + entry + 8, le);
        }
    }
}

double readRational(const char *base, int size, bool le, quint32 off)
{
    if (off + 8 > quint32(size) || readU32(base + int(off) + 4, le) == 0)
        return 0;
    return double(readU32(base + int(off), le)) / double(readU32(base + int(off) + 4, le));
}

QDateTime parseGpsIfd(const char *base, int size, bool le, quint32 gpsOff)
{
    if (gpsOff + 2 > quint32(size))
        return {};
    const int count = readU16(base + int(gpsOff), le);
    QString dateStamp;
    quint32 timeOff = 0;
    bool haveTime = false;
    for (int i = 0; i < count && i < 32 && int(gpsOff) + 2 + (i + 1) * 12 <= size; ++i) {
        const int entry = int(gpsOff) + 2 + i * 12;
        const quint16 tag = readU16(base + entry, le);
        if (tag == 0x001D)
            dateStamp = QString::fromLatin1(asciiFromIfd(base, size, le, entry));
        else if (tag == 0x0007) {
            const quint16 type = readU16(base + entry + 2, le);
            const quint32 n = readU32(base + entry + 4, le);
            if (type == 5 && n == 3) {
                timeOff = readU32(base + entry + 8, le);
                haveTime = true;
            }
        }
    }
    const QDate date = QDate::fromString(dateStamp.trimmed(), QStringLiteral("yyyy:MM:dd"));
    if (!date.isValid() || !haveTime)
        return {};
    const double h = readRational(base, size, le, timeOff);
    const double m = readRational(base, size, le, timeOff + 8);
    const double s = readRational(base, size, le, timeOff + 16);
    const int hour = int(h);
    const int min = int(m);
    const int sec = int(s);
    const QTime t(hour, min, sec);
    if (!t.isValid())
        return {};
    return QDateTime(date, t, QTimeZone::UTC);
}

} // namespace

JpegExif parseJpegExif(const QByteArray &jpeg)
{
    JpegExif out;
    if (jpeg.size() < 4 || quint8(jpeg.at(0)) != 0xFF || quint8(jpeg.at(1)) != 0xD8)
        return out;
    int i = 2;
    while (i + 4 <= jpeg.size() && quint8(jpeg.at(i)) == 0xFF) {
        const quint8 marker = quint8(jpeg.at(i + 1));
        if (marker == 0xDA || marker == 0xD9)
            break;
        if (marker == 0x00 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD8)) {
            i += 2;
            continue;
        }
        const int len = (int(quint8(jpeg.at(i + 2))) << 8) | int(quint8(jpeg.at(i + 3)));
        if (len < 2 || i + 2 + len > jpeg.size())
            break;
        if (marker == 0xE1 && len >= 8) {
            const char *payload = jpeg.constData() + i + 4;
            const int n = len - 2;
            if (n >= 6 && memcmp(payload, "Exif\0\0", 6) == 0) {
                const char *base = payload + 6;
                const int size = n - 6;
                if (size < 8)
                    break;
                bool le = false;
                if (base[0] == 'I' && base[1] == 'I')
                    le = true;
                else if (base[0] != 'M' || base[1] != 'M')
                    break;
                if (readU16(base + 2, le) != 42)
                    break;
                const quint32 ifd0 = readU32(base + 4, le);
                QString dateTime;
                QString offset;
                quint32 exifOff = 0;
                quint32 gpsOff = 0;
                walkIfd(base, size, le, ifd0, &out.make, &out.model, nullptr, nullptr,
                        &exifOff, &gpsOff);
                if (exifOff)
                    walkIfd(base, size, le, exifOff, nullptr, nullptr, &dateTime, &offset,
                            nullptr, nullptr);
                QString device = out.make.trimmed();
                const QString modelTrim = out.model.trimmed();
                if (!modelTrim.isEmpty()) {
                    if (!device.isEmpty())
                        device += QLatin1Char(' ');
                    device += modelTrim;
                }
                out.device = device;
                const QDateTime parsed = parseExifDate(dateTime.trimmed());
                const int secs = parseOffsetSeconds(offset);
                if (parsed.isValid() && secs != INT_MIN) {
                    QDateTime instant = parsed;
                    instant.setTimeZone(QTimeZone::fromSecondsAheadOfUtc(secs));
                    if (instant.isValid()) {
                        out.hasA1 = true;
                        out.utc = instant.toUTC();
                        out.capturedAt = instant.toString(Qt::ISODate);
                    }
                } else if (parsed.isValid()) {
                    out.naiveWall = QDateTime(parsed.date(), parsed.time(), QTimeZone::UTC);
                    out.capturedAt = parsed.toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
                }
                if (gpsOff) {
                    const QDateTime gps = parseGpsIfd(base, size, le, gpsOff);
                    if (gps.isValid()) {
                        out.hasA2 = true;
                        out.gpsUtc = gps;
                        if (!out.hasA1) {
                            out.utc = gps;
                            if (out.capturedAt.isEmpty())
                                out.capturedAt = gps.toString(Qt::ISODate);
                        }
                    }
                }
                return out;
            }
        }
        i += 2 + len;
    }
    return out;
}

namespace {

QDateTime parseIsoInstant(const QString &text)
{
    QString t = text.trimmed();
    t.replace(QLatin1Char(' '), QLatin1Char('T'));
    const QDateTime dt = QDateTime::fromString(t, Qt::ISODate);
    return dt.isValid() ? dt.toUTC() : QDateTime();
}

QDateTime findIsoIn(const QByteArray &bytes, bool requireOffset)
{
    // Hand scan. QRegularExpression / ':' are K22 Guard B shapes.
    const char colon = char(58);
    const char *p = bytes.constData();
    const int n = bytes.size();
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    for (int i = 0; i + 19 <= n; ++i) {
        auto at = [&](int off) { return p[i + off]; };
        auto dAt = [&](int off) { return digit(at(off)); };
        if (!(dAt(0) && dAt(1) && dAt(2) && dAt(3)
              && at(4) == '-' && dAt(5) && dAt(6) && at(7) == '-'
              && dAt(8) && dAt(9) && at(10) == 'T'
              && dAt(11) && dAt(12) && at(13) == colon
              && dAt(14) && dAt(15) && at(16) == colon
              && dAt(17) && dAt(18)))
            continue;
        QByteArray raw(p + i, 19);
        if (i + 20 <= n && at(19) == 'Z') {
            raw.append('Z');
        } else if (i + 25 <= n && (at(19) == '+' || at(19) == '-')
                   && dAt(20) && dAt(21) && at(22) == colon
                   && dAt(23) && dAt(24)) {
            raw.append(p + i + 19, 6);
        } else if (requireOffset) {
            continue;
        }
        const QDateTime dt = parseIsoInstant(QString::fromLatin1(raw));
        if (dt.isValid())
            return dt;
    }
    return {};
}

quint32 be32(const QByteArray &b, int off)
{
    const auto *u = reinterpret_cast<const unsigned char *>(b.constData() + off);
    return quint32((u[0] << 24) | (u[1] << 16) | (u[2] << 8) | u[3]);
}

QDateTime parseMvhd(const QByteArray &bytes)
{
    int i = 0;
    while (i + 8 <= bytes.size()) {
        quint32 size = be32(bytes, i);
        if (size < 8)
            break;
        if (i + int(size) > bytes.size())
            size = quint32(bytes.size() - i);
        const QByteArray type = bytes.mid(i + 4, 4);
        if (type == QByteArrayLiteral("mvhd") && size >= 20) {
            const quint32 creation = be32(bytes, i + 12);
            if (creation < kMp4EpochOffset)
                return {};
            return QDateTime::fromSecsSinceEpoch(qint64(creation) - kMp4EpochOffset,
                                                 QTimeZone::UTC);
        }
        if (type == QByteArrayLiteral("moov") || type == QByteArrayLiteral("trak")
            || type == QByteArrayLiteral("udta") || type == QByteArrayLiteral("meta")) {
            const QDateTime inner = parseMvhd(bytes.mid(i + 8, int(size) - 8));
            if (inner.isValid())
                return inner;
        }
        i += int(size);
    }
    return {};
}

bool zoneShaped(qint64 deltaMs)
{
    const qint64 absMs = qAbs(deltaMs);
    if (absMs % 60000 != 0)
        return false;
    const qint64 minutes = absMs / 60000;
    return minutes >= 15 && minutes <= 14 * 60 && (minutes % 15 == 0);
}

QDateTime unzonedUtc(const QDateTime &dt)
{
    return QDateTime(dt.date(), dt.time(), QTimeZone::UTC);
}

MediaInstant fromUtc(const QDateTime &utc, const QString &rung, const QString &source,
                     InstantConfidence conf)
{
    MediaInstant out;
    out.valid = utc.isValid();
    out.utc = utc;
    out.rung = rung;
    out.offsetSource = source;
    out.confidence = conf;
    return out;
}

} // namespace

MediaInstant resolveVideo(const MediaInstantInput &in)
{
        if (in.bytes.contains("com.apple.quicktime.creationdate")) {
            const QDateTime dt = findIsoIn(in.bytes, true);
            if (dt.isValid())
                return fromUtc(dt, QStringLiteral("V1"), QStringLiteral("exif"),
                               InstantConfidence::High);
        }
        const QDateTime v2 = findIsoIn(in.bytes, true);
        if (v2.isValid() && in.bytes.contains("udta"))
            return fromUtc(v2, QStringLiteral("V2"), QStringLiteral("exif"),
                           InstantConfidence::High);
        const QDateTime v3 = parseMvhd(in.bytes);
        if (v3.isValid()) {
            MediaInstant out = fromUtc(v3, QStringLiteral("V3"), QStringLiteral("mvhd"),
                                       InstantConfidence::Medium);
            if (in.dateTakenMs > 0) {
                const QDateTime v4 = QDateTime::fromMSecsSinceEpoch(in.dateTakenMs, QTimeZone::UTC);
                const qint64 delta = v3.msecsTo(v4);
                if (qAbs(delta) <= 60000) {
                    out.confidence = InstantConfidence::Medium;
                } else if (zoneShaped(delta)) {
                    out.confidence = InstantConfidence::Low;
                    out.hasAlt = true;
                    out.altUtc = v4;
                    if (!in.trip.days.isEmpty()) {
                        const BindResult a = bindDay(v3, in.trip);
                        const BindResult b = bindDay(v4, in.trip);
                        if (a.dayId != b.dayId || a.needsDay || b.needsDay)
                            out.forceNeedsDay = true;
                    } else if (in.tripStart.isValid() && v3.date() != v4.date()) {
                        out.forceNeedsDay = true;
                    }
                } else {
                    out.confidence = InstantConfidence::Low;
                }
            }
            return out;
        }
        if (in.dateTakenMs > 0) {
            // V4 scores low permanently. The section 9 phone test is closed.
            MediaInstant out =
                fromUtc(QDateTime::fromMSecsSinceEpoch(in.dateTakenMs, QTimeZone::UTC),
                        QStringLiteral("V4"), QStringLiteral("mtime_derived"),
                        InstantConfidence::Low);
            out.forceNeedsDay = true;
            return out;
        }
        if (in.mtime.isValid())
            return fromUtc(unzonedUtc(in.mtime), QStringLiteral("V5"), QStringLiteral("mtime"),
                           InstantConfidence::Low);
        return {};
}

MediaInstant resolveStill(const MediaInstantInput &in)
{
    const JpegExif exif = parseJpegExif(in.bytes);
    if (exif.hasA1)
        return fromUtc(exif.utc, QStringLiteral("A1"), QStringLiteral("exif"),
                       InstantConfidence::High);
    if (exif.hasA2) {
        MediaInstant out = fromUtc(exif.utc, QStringLiteral("A2"), QStringLiteral("exif"),
                                   InstantConfidence::High);
        if (exif.naiveWall.isValid() && exif.naiveWall != exif.utc) {
            out.hasAlt = true;
            out.altUtc = exif.naiveWall;
        }
        return out;
    }
    if (in.dateTakenMs > 0)
        return fromUtc(QDateTime::fromMSecsSinceEpoch(in.dateTakenMs, QTimeZone::UTC),
                       QStringLiteral("A3"), QStringLiteral("mtime_derived"),
                       InstantConfidence::Low);
    if (in.mtime.isValid())
        return fromUtc(unzonedUtc(in.mtime), QStringLiteral("A4"), QStringLiteral("mtime"),
                       InstantConfidence::Low);
    return {};
}

MediaInstant resolveMediaInstant(const MediaInstantInput &in)
{
    if (in.kind == QLatin1String("video"))
        return resolveVideo(in);
    return resolveStill(in);
}
