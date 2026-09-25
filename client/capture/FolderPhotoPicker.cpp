#include "capture/FolderPhotoPicker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

void FolderPhotoPicker::setPaths(const QStringList &paths)
{
    m_paths = paths;
}

void FolderPhotoPicker::setFolder(const QString &folder)
{
    m_folder = folder;
}

void FolderPhotoPicker::setSelectFolder(std::function<QString()> select)
{
    m_selectFolder = std::move(select);
}

QStringList FolderPhotoPicker::listImages(const QString &folder) const
{
    QDir dir(folder);
    if (!dir.exists())
        return {};
    const QStringList raw = dir.entryList(
        {QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
         QStringLiteral("*.heic"), QStringLiteral("*.webp"), QStringLiteral("*.JPG"),
         QStringLiteral("*.JPEG"), QStringLiteral("*.PNG"), QStringLiteral("*.HEIC"),
         QStringLiteral("*.WEBP"), QStringLiteral("*.mp4"),
         QStringLiteral("*.MP4")},
        QDir::Files, QDir::Name);
    QSet<QString> unique;
    for (const QString &name : raw)
        unique.insert(name);
    QStringList names = unique.values();
    names.sort();
    QStringList paths;
    for (const QString &name : names)
        paths.append(dir.filePath(name));
    return paths;
}

QVector<PickedPhoto> FolderPhotoPicker::load(const QStringList &paths) const
{
    QVector<PickedPhoto> out;
    for (const QString &path : paths) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        PickedPhoto photo;
        photo.bytes = file.readAll();
        if (photo.bytes.isEmpty())
            continue;
        photo.filename = QFileInfo(path).fileName();
        out.append(photo);
    }
    return out;
}

QVector<PickedPhoto> FolderPhotoPicker::pick()
{
    QStringList paths = m_paths;
    m_paths.clear();
    if (!paths.isEmpty())
        return load(paths);
    QString folder = m_folder;
    m_folder.clear();
    if (folder.isEmpty() && m_selectFolder)
        folder = m_selectFolder();
    if (folder.isEmpty())
        return {};
    return load(listImages(folder));
}
