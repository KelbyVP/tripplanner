#pragma once

#include "PhotoPicker.h"

#include <QString>
#include <functional>

/// Windows folder picker. Reads whole files from the chosen folder.
class FolderPhotoPicker : public PhotoPicker
{
public:
    explicit FolderPhotoPicker(QObject *parent = nullptr);

    void requestPick() override;
    void setPresetFolder(const QString &path);
    void setFolderChooser(std::function<QString()> chooser);

private:
    QString chooseFolder() const;
    void emitFromFolder(const QString &folder);

    QString m_presetFolder;
    std::function<QString()> m_chooser;
};
