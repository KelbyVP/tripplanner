#pragma once

#include "capture/MediaImport.h"

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

/// Windows PhotoPicker: a folder the person chooses, then the images in it.
class FolderPhotoPicker : public PhotoPicker
{
public:
    void setPaths(const QStringList &paths);
    void setFolder(const QString &folder);
    void setSelectFolder(std::function<QString()> select);
    QVector<PickedPhoto> pick() override;

private:
    QVector<PickedPhoto> load(const QStringList &paths) const;
    QStringList listImages(const QString &folder) const;

    QStringList m_paths;
    QString m_folder;
    std::function<QString()> m_selectFolder;
};
