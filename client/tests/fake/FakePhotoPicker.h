#pragma once

#include "PhotoPicker.h"

/// Injected picker. Emits the scripted items or a cancel.
class FakePhotoPicker : public PhotoPicker
{
public:
    explicit FakePhotoPicker(QObject *parent = nullptr)
        : PhotoPicker(parent)
    {
    }

    int requestCount{0};
    bool cancelNext{false};
    QVector<PickedMedia> nextItems;

    void requestPick() override
    {
        ++requestCount;
        if (cancelNext) {
            emit pickCancelled();
            return;
        }
        emit picked(nextItems);
    }
};
