#pragma once

#include "capture/MediaImport.h"

/// Android PhotoPicker: system photo picker. No library/media-store scope.
class AndroidPhotoPicker : public PhotoPicker
{
public:
    QVector<PickedPhoto> pick() override;
};
