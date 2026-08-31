#pragma once

#include "capture/MediaImport.h"

/// DISPLAY_NAME from the picker, or imported.jpg when that name is empty.
QString importedFilenameFromDisplayName(const QString &displayName);

/// Android PhotoPicker: system photo picker. No library/media-store scope.
class AndroidPhotoPicker : public PhotoPicker
{
public:
    QVector<PickedPhoto> pick() override;
};
