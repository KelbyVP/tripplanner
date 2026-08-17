#include "FolderPhotoPicker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <QtGlobal>

namespace {

QString mimeForName(const QString &name)
{
    const QString lower = name.toLower();
    if (lower.endsWith(QLatin1String(".png")))
        return QStringLiteral("image/png");
    if (lower.endsWith(QLatin1String(".webp")))
        return QStringLiteral("image/webp");
    if (lower.endsWith(QLatin1String(".heic")))
        return QStringLiteral("image/heic");
    return QStringLiteral("image/jpeg");
}

} // namespace

FolderPhotoPicker::FolderPhotoPicker(QObject *parent)
    : PhotoPicker(parent)
{
}

void FolderPhotoPicker::setPresetFolder(const QString &path)
{
    m_presetFolder = path;
}

void FolderPhotoPicker::setFolderChooser(std::function<QString()> chooser)
{
    m_chooser = std::move(chooser);
}

void FolderPhotoPicker::requestPick()
{
    QTimer::singleShot(0, this, [this]() {
        const QString folder =
            m_presetFolder.isEmpty() ? chooseFolder() : m_presetFolder;
        if (folder.isEmpty()) {
            emit pickCancelled();
            return;
        }
        emitFromFolder(folder);
    });
}

QString FolderPhotoPicker::chooseFolder() const
{
    if (m_chooser)
        return m_chooser();
    return {};
}

void FolderPhotoPicker::emitFromFolder(const QString &folder)
{
    QDir dir(folder);
    if (!dir.exists()) {
        emit pickCancelled();
        return;
    }
    const QStringList names = dir.entryList(
        QStringList{
            QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
            QStringLiteral("*.png"), QStringLiteral("*.webp"),
            QStringLiteral("*.heic"), QStringLiteral("*.JPG"),
            QStringLiteral("*.JPEG"), QStringLiteral("*.PNG"),
            QStringLiteral("*.WEBP"), QStringLiteral("*.HEIC")},
        QDir::Files, QDir::Name);
    QVector<PickedMedia> items;
    for (const QString &name : names) {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly) || f.size() == 0)
            continue;
        PickedMedia item;
        item.bytes = f.readAll();
        item.filename = name;
        item.mime = mimeForName(name);
        items.append(item);
    }
    if (items.isEmpty())
        emit pickCancelled();
    else
        emit picked(items);
}
