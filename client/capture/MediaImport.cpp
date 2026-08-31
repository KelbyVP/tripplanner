#include "capture/MediaImport.h"

#include "JsonFileStore.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QTimeZone>
#include <QUuid>

#include <climits>
#include <cstring>

namespace {

struct ExifFacts {
    QDateTime instant;
    QString capturedAt;
    QString device;
    bool hasOriginal{false};
    bool hasOffset{false};
};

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
    const quint32 off = count > 4 ? readU32(base + entryOff + 8, le) : quint32(entryOff + 8);
    if (readU16(base + entryOff + 2, le) != 2 || count == 0 || count > 256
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
             quint32 *exifOff)
{
    if (ifdOff > quint32(size) || ifdOff + 2 > quint32(size))
        return;
    const int count = readU16(base + int(ifdOff), le);
    if (count > 64)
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
        }
    }
}

ExifFacts parseTiff(const char *base, int size)
{
    ExifFacts out;
    if (size < 8)
        return out;
    bool le = false;
    if (base[0] == 'I' && base[1] == 'I')
        le = true;
    else if (base[0] != 'M' || base[1] != 'M')
        return out;
    if (readU16(base + 2, le) != 42)
        return out;
    const quint32 ifd0 = readU32(base + 4, le);
    QString make;
    QString model;
    QString dateTime;
    QString offset;
    quint32 exifOff = 0;
    walkIfd(base, size, le, ifd0, &make, &model, nullptr, nullptr, &exifOff);
    if (exifOff)
        walkIfd(base, size, le, exifOff, nullptr, nullptr, &dateTime, &offset, nullptr);

    QString device = make.trimmed();
    const QString modelTrim = model.trimmed();
    if (!modelTrim.isEmpty()) {
        if (!device.isEmpty())
            device += QLatin1Char(' ');
        device += modelTrim;
    }
    out.device = device;

    const QDateTime parsed = parseExifDate(dateTime.trimmed());
    if (!parsed.isValid())
        return out;
    out.hasOriginal = true;
    const int secs = parseOffsetSeconds(offset);
    if (secs != INT_MIN) {
        QDateTime instant = parsed;
        instant.setTimeZone(QTimeZone::fromSecondsAheadOfUtc(secs));
        out.hasOffset = true;
        out.instant = instant;
        out.capturedAt = instant.toString(Qt::ISODate);
    } else {
        out.instant = parsed;
        out.capturedAt = parsed.toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
    }
    return out;
}

ExifFacts parseJpegExif(const QByteArray &jpeg)
{
    if (jpeg.size() < 4
        || quint8(jpeg.at(0)) != 0xFF
        || quint8(jpeg.at(1)) != 0xD8)
        return {};
    int i = 2;
    while (i + 4 <= jpeg.size() && quint8(jpeg.at(i)) == 0xFF) {
        const quint8 marker = quint8(jpeg.at(i + 1));
        if (marker == 0xDA || marker == 0xD9)
            break;
        if (marker == 0x00 || marker == 0x01
            || (marker >= 0xD0 && marker <= 0xD8)) {
            i += 2;
            continue;
        }
        const int len = (int(quint8(jpeg.at(i + 2))) << 8) | int(quint8(jpeg.at(i + 3)));
        if (len < 2 || i + 2 + len > jpeg.size())
            break;
        if (marker == 0xE1 && len >= 8) {
            const char *payload = jpeg.constData() + i + 4;
            const int n = len - 2;
            if (n >= 6 && memcmp(payload, "Exif\0\0", 6) == 0)
                return parseTiff(payload + 6, n - 6);
        }
        i += 2 + len;
    }
    return {};
}

QString mimeOf(const QByteArray &bytes, const QString &filename)
{
    if (bytes.size() >= 3
        && quint8(bytes.at(0)) == 0xFF
        && quint8(bytes.at(1)) == 0xD8
        && quint8(bytes[2]) == 0xFF)
        return QStringLiteral("image/jpeg");
    if (bytes.size() >= 8 && bytes.startsWith("\x89PNG\r\n\x1a\n"))
        return QStringLiteral("image/png");
    if (bytes.size() >= 12 && bytes.startsWith("RIFF")
        && bytes.mid(8, 4) == QByteArrayLiteral("WEBP"))
        return QStringLiteral("image/webp");
    if (bytes.size() >= 12 && bytes.mid(4, 4) == QByteArrayLiteral("ftyp")
        && bytes.mid(8, 4).startsWith("hei"))
        return QStringLiteral("image/heic");
    const QString ext = QFileInfo(filename).suffix().toLower();
    if (ext == QLatin1String("png"))
        return QStringLiteral("image/png");
    if (ext == QLatin1String("webp"))
        return QStringLiteral("image/webp");
    if (ext == QLatin1String("heic") || ext == QLatin1String("heif"))
        return QStringLiteral("image/heic");
    if (ext == QLatin1String("mp4"))
        return QStringLiteral("video/mp4");
    return QStringLiteral("image/jpeg");
}

QString extOf(const QString &mime, const QString &filename)
{
    if (mime == QLatin1String("image/png"))
        return QStringLiteral(".png");
    if (mime == QLatin1String("image/webp"))
        return QStringLiteral(".webp");
    if (mime == QLatin1String("image/heic"))
        return QStringLiteral(".heic");
    if (mime == QLatin1String("video/mp4"))
        return QStringLiteral(".mp4");
    const QString ext = QFileInfo(filename).suffix().toLower();
    if (ext == QLatin1String("png"))
        return QStringLiteral(".png");
    if (ext == QLatin1String("webp"))
        return QStringLiteral(".webp");
    if (ext == QLatin1String("heic") || ext == QLatin1String("heif"))
        return QStringLiteral(".heic");
    if (ext == QLatin1String("mp4"))
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

enum class ShaHit { None, Visible, Trash };

ShaHit findSha(const CaptureIndex &index, const QString &sha)
{
    const QVector<CaptureRecord> visible = index.listVisible();
    for (const CaptureRecord &row : visible) {
        if (row.sha256 == sha)
            return ShaHit::Visible;
    }
    const QVector<CaptureRecord> trash = index.listTrash();
    for (const CaptureRecord &row : trash) {
        if (row.sha256 == sha)
            return ShaHit::Trash;
    }
    return ShaHit::None;
}

} // namespace

void MediaImport::setIndex(CaptureIndex *index)
{
    m_index = index;
}

void MediaImport::setStorage(StorageSource *storage)
{
    m_storage = storage;
}

void MediaImport::setClock(ClockSource *clock)
{
    m_clock = clock;
}

void MediaImport::setPlatform(IPlatformServices *platform)
{
    m_platform = platform;
}

void MediaImport::setMediaRoot(const QString &root)
{
    m_mediaRoot = root;
}

void MediaImport::setDayStamp(const DayStamp &stamp)
{
    m_stamp = stamp;
}

void MediaImport::setImportRoute(const QString &route)
{
    m_importRoute = route;
}

ImportResult MediaImport::ingest(const QVector<PickedPhoto> &photos)
{
    ImportResult result;
    if (!m_index || m_mediaRoot.isEmpty())
        return result;

    const QDateTime utcNow =
        m_clock ? m_clock->utcNow() : QDateTime::currentDateTimeUtc();
    const QDateTime wallNow =
        m_clock ? m_clock->wallNow() : QDateTime::currentDateTime();

    for (const PickedPhoto &photo : photos) {
        if (photo.bytes.isEmpty())
            continue;
        if (m_storage && !m_storage->canAccept(photo.bytes.size())) {
            result.storageFull = true;
            break;
        }
        const QString sha = shaHex(photo.bytes);
        const ShaHit hit = findSha(*m_index, sha);
        if (hit == ShaHit::Visible) {
            ++result.duplicates;
            continue;
        }
        if (hit == ShaHit::Trash) {
            ++result.trashDuplicates;
            continue;
        }

        const QString mime = photo.mime.isEmpty() ? mimeOf(photo.bytes, photo.filename)
                                                  : photo.mime;
        const ExifFacts exif = parseJpegExif(photo.bytes);

        ClockInput in;
        in.dayOffsetMin = m_stamp.shipOffsetMin.value_or(0);
        in.offsetSource = m_stamp.offsetSource;
        QDateTime wall = wallNow;
        if (exif.hasOriginal && exif.hasOffset) {
            wall = exif.instant;
            in.utc = exif.instant.toUTC();
            in.wall = exif.instant;
        } else if (exif.hasOriginal) {
            wall = exif.instant;
            in.utc = utcNow;
            in.wall = exif.instant;
            in.offsetSource = QStringLiteral("unknown");
        } else {
            in.utc = utcNow;
            in.wall = wallNow;
        }
        const ClockStamp stamped = stamp(in);

        QString kind = photo.kind;
        if (kind.isEmpty()) {
            if (mime.startsWith(QLatin1String("video/"))
                || QFileInfo(photo.filename).suffix().compare(QLatin1String("mp4"),
                                                              Qt::CaseInsensitive)
                    == 0)
                kind = QStringLiteral("video");
            else
                kind = QStringLiteral("photo");
        }

        CaptureRecord row;
        row.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        row.kind = kind;
        row.source = QStringLiteral("imported");
        row.importFilename = photo.filename;
        row.importCapturedAt = exif.capturedAt;
        row.importDevice = exif.device;
        row.mime = mime;
        row.bytes = photo.bytes.size();
        row.sha256 = sha;
        row.wallAt = exif.hasOriginal ? exif.capturedAt : wall.toString(Qt::ISODate);
        row.shipAt = stamped.shipAt.toUTC().toString(Qt::ISODate);
        row.dayDate = m_stamp.date;
        row.dayId = m_stamp.dayId;
        row.occasionId = m_stamp.occasionId;
        if (m_stamp.shipOffsetMin.has_value())
            row.shipOffsetMin = m_stamp.shipOffsetMin;
        row.clockConfidence = stamped.confidence;
        row.offsetSource = stamped.source;
        row.deviceLocalId = m_platform ? m_platform->deviceId() : QString();
        row.scopeKind = QStringLiteral("personal");
        row.backup = QStringLiteral("local_only");
        row.screened = false;
        row.screenState = QStringLiteral("unscreened");
        row.importRoute = m_importRoute.isEmpty() ? QStringLiteral("picker") : m_importRoute;
        row.reviewState = QStringLiteral("kept");

        QString folder = m_stamp.date;
        if (folder.isEmpty()) {
            folder = wall.isValid() ? wall.date().toString(Qt::ISODate)
                                    : QStringLiteral("undated");
        }
        row.path = folder + QLatin1Char('/') + row.id + extOf(mime, photo.filename);

        const QString abs = QDir(m_mediaRoot).filePath(row.path);
        if (!JsonFileStore::writeBytes(abs, photo.bytes))
            continue;
        if (!m_index->append(row))
            continue;

        ClockObservation obs;
        obs.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        obs.entryId = row.id;
        obs.deviceLocalId = row.deviceLocalId;
        obs.dayDate = row.dayDate;
        obs.detectedOffsetMin = stamped.detectedOffsetMin;
        obs.confidence = stamped.confidence;
        obs.source = stamped.source;
        obs.observedAt = row.wallAt;
        m_index->appendClock(obs);
        ++result.added;
    }
    return result;
}
