#pragma once

#include "PhotoPicker.h"

/// Android system photo picker. No library permission.
class AndroidPhotoPicker : public PhotoPicker
{
public:
    explicit AndroidPhotoPicker(QObject *parent = nullptr);

    void requestPick() override;
    void completeWith(const QVector<PickedMedia> &items);
    void completeCancelled();
};
