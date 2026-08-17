#include "MediaImport.h"

#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "IPlatformServices.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTimeZone>
#include <QUuid>

namespace {

const qint64 kMib = 1024 * 1024;
const qint64 kMinFree = 50 * kMib;
const QRegularExpression kDayFolder(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

quint16 readU16(const QByteArray &data, int at, bool little)
{
    if (at < 0 || at + 1 >= data.size())
        return 0;
    const auto *p = reinterpret_cast<const uchar *>(data.constData() + at);
    return little ? quint16(p[0] | (p[1] << 8)) : quint16((p[0] << 8) | p[1]);
}

quint32 readU32(const QByteArray &data, int at, bool little)
{
    if (at < 0 || at + 3 >= data.size())
        return 0;
    const auto *p = reinterpret_cast<const uchar *>(data.constData() + at);
    return little ? quint32(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24))
                  : quint32((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

QString readAscii(const QByteArray &tiff, quint32 count, quint32 value)
{
    if (value >= quint32(tiff.size()))
        return {};
    QByteArray raw = tiff.mid(int(value), int(qMin(count, quint32(tiff.size()) - value)));
    while (raw.endsWith('\0'))
        raw.chop(1);
    return QString::fromLatin1(raw).trimmed();
}

struct ExifFacts {
    QDateTime wall;
    bool hasOffset{false};
    QString capturedAt;
    QString device;
};

int offsetSeconds(const QString &text)
{
    const int sign = text.startsWith(QLatin1Char('-')) ? -1 : 1;
    return sign * (text.mid(1, 2).toInt() * 3600 + text.mid(4, 2).toInt() * 60);
}

void applyExifWhen(ExifFacts *out, const QString &when, const QString &off)
{
    const QDate date = QDate::fromString(when.left(10), QStringLiteral("yyyy:MM:dd"));
    const QTime time = QTime::fromString(when.mid(11, 8), QStringLiteral("HH:mm:ss"));
    if (!date.isValid() || !time.isValid())
        return;
    out->capturedAt = date.toString(QStringLiteral("yyyy-MM-dd")) + QLatin1Char('T')
        + time.toString(QStringLiteral("HH:mm:ss"));
    if (off.size() < 6)
        return;
    out->hasOffset = true;
    out->wall = QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(offsetSeconds(off)));
    out->capturedAt = out->wall.toString(Qt::ISODate);
}

void readIfd(const QByteArray &tiff, quint32 ifdOff, bool little, QString *dateOrig,
             QString *offOrig, QString *make, QString *model, quint32 *exifIfd)
{
    const quint16 count = readU16(tiff, int(ifdOff), little);
    for (int i = 0; i < count; ++i) {
        const int at = int(ifdOff) + 2 + i * 12;
        if (at + 12 > tiff.size())
            break;
        const quint16 tag = readU16(tiff, at, little);
        const quint32 n = readU32(tiff, at + 4, little);
        const quint32 value = readU32(tiff, at + 8, little);
        if (tag == 0x010F)
            *make = readAscii(tiff, n, value);
        else if (tag == 0x0110)
            *model = readAscii(tiff, n, value);
        else if (tag == 0x9003 || tag == 0x0132)
            *dateOrig = readAscii(tiff, n, value);
        else if (tag == 0x9011 || tag == 0x9010)
            *offOrig = readAscii(tiff, n, value);
        else if (tag == 0x8769 && exifIfd)
            *exifIfd = value;
    }
}

ExifFacts parseExif(const QByteArray &jpeg)
{
    ExifFacts out;
    if (jpeg.size() < 4 || uchar(jpeg.at(0)) != 0xFF || uchar(jpeg.at(1)) != 0xD8)
        return out;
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
                    QString when;
                    QString off;
                    QString make;
                    QString model;
                    quint32 exifIfd = 0;
                    readIfd(tiff, readU32(tiff, 4, little), little, &when, &off, &make,
                            &model, &exifIfd);
                    if (exifIfd)
                        readIfd(tiff, exifIfd, little, &when, &off, &make, &model, nullptr);
                    applyExifWhen(&out, when, off);
                    out.device = model.startsWith(make) ? model
                                                        : (make + QLatin1Char(' ') + model).trimmed();
                }
            }
        }
        i += 2 + len;
    }
    return out;
}

QString extFor(const PickedMedia &item)
{
    const QString name = item.filename.toLower();
    if (name.endsWith(QLatin1String(".png")))
        return QStringLiteral(".png");
    if (name.endsWith(QLatin1String(".webp")))
        return QStringLiteral(".webp");
    if (name.endsWith(QLatin1String(".heic")))
        return QStringLiteral(".heic");
    if (name.endsWith(QLatin1String(".jpeg")) || name.endsWith(QLatin1String(".jpg")))
        return QStringLiteral(".jpg");
    if (name.endsWith(QLatin1String(".mp4")) || name.endsWith(QLatin1String(".mov"))
        || name.endsWith(QLatin1String(".m4v")))
        return QStringLiteral(".mp4");
    if (item.mime.contains(QLatin1String("png")))
        return QStringLiteral(".png");
    if (item.mime.contains(QLatin1String("webp")))
        return QStringLiteral(".webp");
    if (item.mime.contains(QLatin1String("heic")))
        return QStringLiteral(".heic");
    if (item.mime.contains(QLatin1String("video")))
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

QString mimeFor(const PickedMedia &item)
{
    if (!item.mime.isEmpty())
        return item.mime;
    const QString ext = extFor(item);
    if (ext == QLatin1String(".png"))
        return QStringLiteral("image/png");
    if (ext == QLatin1String(".webp"))
        return QStringLiteral("image/webp");
    if (ext == QLatin1String(".heic"))
        return QStringLiteral("image/heic");
    if (ext == QLatin1String(".mp4"))
        return QStringLiteral("video/mp4");
    return QStringLiteral("image/jpeg");
}

QString baseName(const QString &filename)
{
    const QString norm = QDir::fromNativeSeparators(filename);
    const int slash = norm.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? norm.mid(slash + 1) : filename;
}

bool writeWhole(const QString &abs, const QByteArray &bytes)
{
    if (!QDir().mkpath(QFileInfo(abs).absolutePath()))
        return false;
    QFile f(abs);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = f.write(bytes) == bytes.size() && f.flush();
    f.close();
    return ok;
}

} // namespace

MediaImport::MediaImport(const QString &capturesRoot, CaptureIndex *index,
                         StorageSource *storage, ClockSource *clock,
                         const IPlatformServices *platform)
    : m_root(capturesRoot)
    , m_index(index)
    , m_storage(storage)
    , m_clock(clock)
    , m_platform(platform)
    , m_scopeKind(QStringLiteral("personal"))
{
}

void MediaImport::setDayStamp(const DayStamp &stamp)
{
    m_day = stamp;
}

void MediaImport::setJoinScope(const QString &scopeKind, const QString &scopeId)
{
    if (!scopeKind.isEmpty())
        m_scopeKind = scopeKind;
    m_scopeId = scopeId;
}

void MediaImport::setImportRoute(const QString &route)
{
    if (!route.isEmpty())
        m_importRoute = route;
}

void MediaImport::setWriteOccasion(bool on)
{
    m_writeOccasion = on;
}

void MediaImport::setBoundDay(const QString &dayDate, const QString &dayId, int offsetMin,
                             const QString &offsetSource, const QDateTime &wall)
{
    m_hasBoundDay = true;
    m_boundDate = dayDate;
    m_boundDayId = dayId;
    m_boundOffset = offsetMin;
    m_boundOffsetSource = offsetSource;
    m_boundWall = wall;
}

void MediaImport::setBoundInstant(const QDateTime &wall, const QString &offsetSource)
{
    m_boundWall = wall;
    m_boundOffsetSource = offsetSource;
}

void MediaImport::setLibraryOrder(qint64 generationAdded, const QString &folderRoot)
{
    m_generationAdded = generationAdded;
    m_folderRoot = folderRoot;
}

MediaImport::Outcome MediaImport::importPicked(const QVector<PickedMedia> &items)
{
    Outcome out;
    if (!m_index || !m_storage || !m_clock)
        return out;
    for (const PickedMedia &item : items) {
        if (item.bytes.isEmpty()) {
            ++out.refused;
            continue;
        }
        if (m_storage->freeBytes() < kMinFree
            || qint64(item.bytes.size()) > m_storage->freeBytes()) {
            ++out.refused;
            out.toast = QStringLiteral("Storage is low");
            continue;
        }
        const QString digest = shaHex(item.bytes);
        if (!m_index->findBySha256(digest).id.isEmpty()) {
            ++out.duplicates;
            continue;
        }

        CaptureRecord row;
        row.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        row.kind = mimeFor(item).startsWith(QLatin1String("video/")) ? QStringLiteral("video")
                                                                    : QStringLiteral("photo");
        row.source = QStringLiteral("imported");
        row.importRoute = m_importRoute;
        row.generationAdded = m_generationAdded;
        row.folderRoot = m_folderRoot;
        row.importFilename = baseName(item.filename);
        row.mime = mimeFor(item);
        row.bytes = item.bytes.size();
        row.sha256 = digest;
        row.backup = QStringLiteral("local_only");
        row.screened = false;
        row.screenState = QStringLiteral("unscreened");
        row.reviewState = QStringLiteral("kept");
        row.scopeKind = m_scopeKind;
        row.scopeId = m_scopeId;
        if (m_platform)
            row.deviceLocalId = m_platform->deviceId();
        row.dayDate = m_hasBoundDay ? m_boundDate : m_day.date;
        row.dayId = m_hasBoundDay ? m_boundDayId : m_day.dayId;
        row.placeName = m_day.portName;
        if (m_writeOccasion)
            row.occasionId = m_day.occasionId;

        const ExifFacts exif = parseExif(item.bytes);
        row.importDevice = exif.device;
        row.importCapturedAt = exif.capturedAt;
        if (m_hasBoundDay && m_boundWall.isValid()) {
            row.wallAt = m_boundWall;
            row.offsetSource = m_boundOffsetSource;
            row.shipOffsetMin = m_boundOffset;
            row.shipAt = m_boundWall.toUTC().addSecs(qint64(m_boundOffset) * 60);
            row.clockConfidence = (m_boundOffsetSource == QLatin1String("exif")
                                   || m_boundOffsetSource == QLatin1String("qt")
                                   || m_boundOffsetSource == QLatin1String("udta"))
                ? 1.0
                : 0.2;
        } else if (!m_boundWall.isNull() && m_boundWall.isValid() && !m_hasBoundDay) {
            row.wallAt = m_boundWall;
            row.offsetSource = m_boundOffsetSource;
            row.clockConfidence = 0.2;
            row.shipOffsetMin = 0;
            row.shipAt = m_boundWall.toUTC();
        } else if (exif.hasOffset && exif.wall.isValid()) {
            ClockInput in;
            in.utc = m_clock->utcNow();
            in.wall = exif.wall;
            in.dayOffsetMin = m_day.shipOffsetMin;
            in.offsetSource = m_day.offsetSource;
            const ClockStamp stamp = stampClock(in);
            row.wallAt = exif.wall;
            row.shipAt = stamp.shipAt;
            row.shipOffsetMin = m_day.shipOffsetMin;
            row.clockConfidence = stamp.confidence;
            row.offsetSource = stamp.source;
        } else {
            ClockInput in;
            in.utc = m_clock->utcNow();
            in.wall = m_clock->wallNow();
            in.dayOffsetMin = m_day.shipOffsetMin;
            in.offsetSource = m_day.offsetSource;
            const ClockStamp stamp = stampClock(in);
            row.wallAt = stamp.wallAt;
            if (!exif.capturedAt.isEmpty()) {
                row.offsetSource = QStringLiteral("unknown");
                row.clockConfidence = 0;
                row.shipOffsetMin = 0;
                row.shipAt = m_clock->utcNow();
            } else {
                row.shipAt = stamp.shipAt;
                row.shipOffsetMin = m_day.shipOffsetMin;
                row.clockConfidence = stamp.confidence;
                row.offsetSource = stamp.source;
            }
        }

        QString folder = row.dayDate;
        if (!kDayFolder.match(folder).hasMatch())
            folder = row.wallAt.date().toString(QStringLiteral("yyyy-MM-dd"));
        row.path = folder + QLatin1Char('/') + row.id + extFor(item);
        const QString abs = QDir(m_root).filePath(row.path);
        if (!writeWhole(abs, item.bytes)) {
            ++out.refused;
            continue;
        }
        if (!m_index->append(row)) {
            QFile::remove(abs);
            ++out.refused;
            continue;
        }
        ++out.imported;
        out.rows.append(row);
    }
    return out;
}
