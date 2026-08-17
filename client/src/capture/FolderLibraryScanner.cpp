#include "FolderLibraryScanner.h"

#include <QBuffer>
#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>

namespace {

QByteArray readAll(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    return f.readAll();
}

QByteArray thumbOf(const QByteArray &bytes)
{
    QImage img = QImage::fromData(bytes);
    if (img.isNull())
        return {};
    if (img.width() > 64 || img.height() > 64)
        img = img.scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return out;
}

bool isVideoName(const QString &name)
{
    const QString lower = name.toLower();
    return lower.endsWith(QLatin1String(".mp4")) || lower.endsWith(QLatin1String(".mov"))
        || lower.endsWith(QLatin1String(".m4v"));
}

bool isImageName(const QString &name)
{
    const QString lower = name.toLower();
    return lower.endsWith(QLatin1String(".jpg")) || lower.endsWith(QLatin1String(".jpeg"))
        || lower.endsWith(QLatin1String(".png")) || lower.endsWith(QLatin1String(".webp"))
        || lower.endsWith(QLatin1String(".heic"));
}

} // namespace

FolderLibraryScanner::FolderLibraryScanner(QObject *parent)
    : LibraryScanner(parent)
{
}

void FolderLibraryScanner::requestEnumerate()
{
    QVector<LibraryItem> items;
    int n = 0;
    for (const QString &root : m_folders) {
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString abs = it.next();
            const QFileInfo info(abs);
            if (!isImageName(info.fileName()) && !isVideoName(info.fileName()))
                continue;
            LibraryItem item;
            item.itemId = info.fileName() + QLatin1Char('-') + QString::number(n++);
            item.filename = info.fileName();
            item.bytes = readAll(abs);
            item.byteSize = item.bytes.size();
            item.mtimeMs = info.lastModified().toUTC().toMSecsSinceEpoch();
            item.relativePath = QDir(root).relativeFilePath(abs);
            item.folderRoot = root;
            item.isVideo = isVideoName(info.fileName());
            item.mime = item.isVideo ? QStringLiteral("video/mp4") : QStringLiteral("image/jpeg");
            if (!item.isVideo)
                item.thumbnail = thumbOf(item.bytes);
            item.instant = instantFromBytes(item.bytes, item.isVideo, item.mtimeMs);
            items.append(item);
        }
    }
    emit enumerated(items);
}

ScanAccess FolderLibraryScanner::access() const
{
    return ScanAccess::Full;
}

void FolderLibraryScanner::requestPermission()
{
    ++m_prompts;
}

int FolderLibraryScanner::permissionPromptCount() const
{
    return m_prompts;
}

QString FolderLibraryScanner::mediaStoreVersion() const
{
    return {};
}

int FolderLibraryScanner::apiLevel() const
{
    return 0;
}

void FolderLibraryScanner::setFolders(const QStringList &folders)
{
    m_folders = folders;
}

QStringList FolderLibraryScanner::folders() const
{
    return m_folders;
}
