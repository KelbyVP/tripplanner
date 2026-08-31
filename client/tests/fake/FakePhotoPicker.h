#pragma once

#include "capture/MediaImport.h"

/// Injectable PhotoPicker. Returns the queued photos, or empty on cancel.
class FakePhotoPicker : public PhotoPicker
{
public:
    QVector<PickedPhoto> photos;
    bool cancel{false};
    int pickCount{0};

    QVector<PickedPhoto> pick() override
    {
        ++pickCount;
        if (cancel)
            return {};
        return photos;
    }
};
