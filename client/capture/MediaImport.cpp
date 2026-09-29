#include "capture/MediaImport.h"

#include "capture/CaptureHash.h"
#include "capture/MediaInstant.h"

#include <QDateTime>
#include <QFileInfo>
#include <QUuid>

namespace {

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
    // ISO BMFF / MP4 (ftyp) that is not HEIC — gallery videos.
    if (bytes.size() >= 8 && bytes.mid(4, 4) == QByteArrayLiteral("ftyp"))
        return QStringLiteral("video/mp4");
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

void MediaImport::setFileByPhotoDate(bool on)
{
    m_fileByPhotoDate = on;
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
        const QString sha = sha256Hex(photo.bytes);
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
        const JpegExif exif = parseJpegExif(photo.bytes);

        ClockInput in;
        in.dayOffsetMin = m_stamp.shipOffsetMin.value_or(0);
        in.offsetSource = m_stamp.offsetSource;
        QDateTime wall = wallNow;
        if (exif.hasA1) {
            wall = QDateTime::fromString(exif.capturedAt, Qt::ISODate);
            in.utc = exif.utc;
            in.wall = wall;
        } else if (exif.hasA2) {
            wall = exif.utc;
            in.utc = exif.utc;
            in.wall = exif.utc;
            in.offsetSource = QStringLiteral("exif");
        } else if (exif.naiveWall.isValid()) {
            wall = QDateTime(exif.naiveWall.date(), exif.naiveWall.time());
            in.utc = utcNow;
            in.wall = wall;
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
        row.wallAt = exif.hasA1
            ? exif.capturedAt
            : (exif.hasA2 ? exif.utc.toUTC().toString(Qt::ISODate)
                          : (!exif.capturedAt.isEmpty() ? exif.capturedAt
                                                        : wall.toString(Qt::ISODate)));
        if (exif.hasA2 && !exif.hasA1)
            row.offsetSource = QStringLiteral("exif");
        row.shipAt = stamped.shipAt.toUTC().toString(Qt::ISODate);
        QString day = m_stamp.date;
        QString dayId = m_stamp.dayId;
        if (m_fileByPhotoDate && wall.isValid()
            && (exif.hasA1 || exif.hasA2 || exif.naiveWall.isValid())) {
            const QString photoDay = wall.date().toString(Qt::ISODate);
            if (!photoDay.isEmpty()) {
                day = photoDay;
                if (photoDay != m_stamp.date)
                    dayId.clear();
            }
        }
        row.dayDate = day;
        row.dayId = dayId;
        row.occasionId = m_stamp.occasionId;
        if (m_stamp.shipOffsetMin.has_value())
            row.shipOffsetMin = m_stamp.shipOffsetMin;
        row.clockConfidence = stamped.confidence;
        if (!(exif.hasA2 && !exif.hasA1))
            row.offsetSource = stamped.source;
        row.deviceLocalId = m_platform ? m_platform->deviceId() : QString();
        row.scopeKind = QStringLiteral("personal");
        row.backup = QStringLiteral("local_only");
        row.screened = false;
        row.screenState = QStringLiteral("unscreened");
        row.importRoute = m_importRoute.isEmpty() ? QStringLiteral("picker") : m_importRoute;
        row.reviewState = QStringLiteral("kept");

        QString folder = row.dayDate;
        if (folder.isEmpty()) {
            folder = wall.isValid() ? wall.date().toString(Qt::ISODate)
                                    : QStringLiteral("undated");
        }
        row.path = folder + QLatin1Char('/') + row.id + extOf(mime, photo.filename);

        ClockObservation obs;
        obs.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        obs.entryId = row.id;
        obs.deviceLocalId = row.deviceLocalId;
        obs.dayDate = row.dayDate;
        obs.detectedOffsetMin = stamped.detectedOffsetMin;
        obs.confidence = stamped.confidence;
        obs.source = row.offsetSource;
        obs.observedAt = row.wallAt;
        if (!m_index->commitFile(row, photo.bytes, QByteArray(), QString(), obs))
            continue;
        ++result.added;
    }
    return result;
}
