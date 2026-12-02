#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

namespace tptest {

inline void put16le(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
}

inline void put32le(QByteArray &out, quint32 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 24) & 0xFF));
}

inline void put16be(QByteArray &out, quint16 v)
{
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

inline void put32be(QByteArray &out, quint32 v)
{
    out.append(char((v >> 24) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

inline QByteArray asciiZ(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    bytes.append('\0');
    return bytes;
}

inline void appendIfdEntry(QByteArray &ifd, quint16 tag, quint16 type, quint32 count,
                           quint32 valueOrOffset)
{
    put16le(ifd, tag);
    put16le(ifd, type);
    put32le(ifd, count);
    put32le(ifd, valueOrOffset);
}

inline QByteArray exifPayload(const QByteArray &tiff)
{
    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);
    return payload;
}

inline QByteArray wrapApp1(const QByteArray &payload)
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

inline QByteArray box(const char *type, const QByteArray &payload)
{
    QByteArray out;
    put32be(out, quint32(8 + payload.size()));
    out.append(type, 4);
    out.append(payload);
    return out;
}

inline QByteArray mvhd(quint32 creation1904)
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

inline constexpr quint32 kUnixTo1904 = 2082844800u;

inline QByteArray jpegNaiveAndGps(const QString &dateTimeOriginal, const QString &gpsDate,
                                  int h, int m, int s)
{
    QByteArray dtBytes = dateTimeOriginal.toUtf8();
    if (!dtBytes.isEmpty() && dtBytes.size() < 20)
        dtBytes.append('\0');
    const QByteArray dateBytes = asciiZ(gpsDate);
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
    return wrapApp1(exifPayload(tiff));
}

inline QByteArray mp4WithMvhd(const QDateTime &utc)
{
    const quint32 creation = quint32(utc.toSecsSinceEpoch() + kUnixTo1904);
    return box("ftyp", QByteArray("isomisom")) + box("moov", mvhd(creation));
}

} // namespace tptest
