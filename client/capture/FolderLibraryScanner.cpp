#include "capture/FolderLibraryScanner.h"

#include <QBuffer>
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
        QFile file(path);
        const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        if (bytes.isEmpty())
            continue;
        const QFileInfo info(path);
        LibraryItem item;
        item.relativePath = QDir(m_folder).relativeFilePath(path);
        item.key = item.relativePath;
        item.filename = info.fileName();
        item.bytes = bytes;
        item.bytesSize = bytes.size();
        const QDateTime modified = info.lastModified();
        item.mtime = QDateTime(modified.date(), modified.time(), QTimeZone::UTC);
        item.dateAddedMs = item.mtime.toMSecsSinceEpoch();
        item.isVideo = info.suffix().compare(QLatin1String("mp4"), Qt::CaseInsensitive) == 0;
        item.kind = item.isVideo ? QStringLiteral("video") : QStringLiteral("photo");
        item.mime = item.isVideo ? QStringLiteral("video/mp4") : QStringLiteral("image/jpeg");
        item.thumbnail = item.isVideo ? QByteArray() : thumbnailOf(path);
        out.append(item);
    }
    return out;
}
