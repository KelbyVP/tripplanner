#include "capture/FolderLibraryScanner.h"

#include <QCryptographicHash>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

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
        file.open(QIODevice::ReadOnly);
        const QByteArray bytes = file.readAll();
        if (bytes.isEmpty())
            continue;
        const QFileInfo info(path);
        LibraryItem item;
        item.relativePath = QDir(m_folder).relativeFilePath(path);
        item.key = item.relativePath;
        item.filename = info.fileName();
        item.bytes = bytes;
        item.thumbnail = bytes;
        item.bytesSize = bytes.size();
        item.mtime = info.lastModified();
        item.dateAddedMs = item.mtime.toMSecsSinceEpoch();
        item.isVideo = info.suffix().compare(QLatin1String("mp4"), Qt::CaseInsensitive) == 0;
        item.kind = item.isVideo ? QStringLiteral("video") : QStringLiteral("photo");
        item.mime = item.isVideo ? QStringLiteral("video/mp4") : QStringLiteral("image/jpeg");
        out.append(item);
    }
    return out;
}
