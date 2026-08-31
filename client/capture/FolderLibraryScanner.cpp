#include "capture/FolderLibraryScanner.h"

#include <QBuffer>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QTimeZone>

namespace {

QByteArray thumbnailOf(const QString &path)
{
    QImageReader reader(path);
    QSize scaled = reader.size();
    if (scaled.isValid()) {
        if (scaled.width() > 64 || scaled.height() > 64)
            scaled.scale(64, 64, Qt::KeepAspectRatio);
        scaled = QSize(qMax(16, scaled.width()), qMax(16, scaled.height()));
        reader.setScaledSize(scaled);
    }
    const QImage img = reader.read();
    if (img.isNull())
        return {};
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 70);
    return out;
}

QString mimeFor(const QFileInfo &info, bool isVideo)
{
    if (isVideo)
        return QStringLiteral("video/mp4");
    const QString s = info.suffix().toLower();
    if (s == QLatin1String("png"))
        return QStringLiteral("image/png");
    if (s == QLatin1String("heic") || s == QLatin1String("heif"))
        return QStringLiteral("image/heic");
    if (s == QLatin1String("webp"))
        return QStringLiteral("image/webp");
    if (s == QLatin1String("jpg") || s == QLatin1String("jpeg"))
        return QStringLiteral("image/jpeg");
    return {};
}

const qint64 kMetaPrefix = 256 * 1024;

void stampInstantFromPrefix(LibraryItem *item, const QString &path)
{
    if (!item)
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QByteArray prefix = file.read(kMetaPrefix);
    if (item->isVideo) {
        MediaInstantInput in;
        in.kind = QStringLiteral("video");
        in.bytes = prefix;
        in.mtime = item->mtime;
        const MediaInstant instant = resolveMediaInstant(in);
        if (!instant.valid || !instant.utc.isValid())
            return;
        if (instant.rung == QLatin1String("V1") || instant.rung == QLatin1String("V2")
            || instant.rung == QLatin1String("V3")) {
            item->dateTakenMs = instant.utc.toMSecsSinceEpoch();
            item->prefixInstant = instant;
        }
        return;
    }
    const JpegExif exif = parseJpegExif(prefix);
    if ((exif.hasA1 || exif.hasA2) && exif.utc.isValid())
        item->dateTakenMs = exif.utc.toMSecsSinceEpoch();
    else if (exif.naiveWall.isValid())
        item->dateTakenMs = exif.naiveWall.toMSecsSinceEpoch();
}

} // namespace

void FolderLibraryScanner::setFolder(const QString &folder)
{
    m_folder = folder;
}

LibraryAccess FolderLibraryScanner::access() const
{
    return LibraryAccess::Full;
}

bool FolderLibraryScanner::requestAccess()
{
    return true;
}

int FolderLibraryScanner::promptCount() const
{
    return 0;
}

QString FolderLibraryScanner::mediaStoreVersion() const
{
    return {};
}

int FolderLibraryScanner::apiLevel() const
{
    return 0;
}

QVector<LibraryItem> FolderLibraryScanner::enumerate() const
{
    QVector<LibraryItem> out;
    if (m_folder.isEmpty())
        return out;
    QDirIterator it(m_folder,
                    {QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                     QStringLiteral("*.heic"), QStringLiteral("*.webp"), QStringLiteral("*.mp4"),
                     QStringLiteral("*.JPG"), QStringLiteral("*.JPEG"), QStringLiteral("*.PNG"),
                     QStringLiteral("*.MP4")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QFileInfo info(path);
        if (info.size() <= 0)
            continue;
        LibraryItem item;
        item.relativePath = QDir(m_folder).relativeFilePath(path);
        item.key = item.relativePath;
        item.filename = info.fileName();
        item.bytesSize = info.size();
        const QDateTime modified = info.lastModified();
        item.mtime = QDateTime(modified.date(), modified.time(), QTimeZone::UTC);
        item.dateAddedMs = item.mtime.toMSecsSinceEpoch();
        item.isVideo = info.suffix().compare(QLatin1String("mp4"), Qt::CaseInsensitive) == 0;
        item.kind = item.isVideo ? QStringLiteral("video") : QStringLiteral("photo");
        item.mime = mimeFor(info, item.isVideo);
        item.thumbnail = item.isVideo ? QByteArray() : thumbnailOf(path);
        stampInstantFromPrefix(&item, path);
        out.append(item);
    }
    return out;
}

QByteArray FolderLibraryScanner::loadBytes(const QString &key) const
{
    if (m_folder.isEmpty() || key.isEmpty())
        return {};
    const QString path = QDir(m_folder).filePath(key);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}
