#pragma once

#include "core/RepoTypes.h"

class IFieldWriteQueue
{
public:
    virtual ~IFieldWriteQueue() = default;

    /// Returns a writeId. A refusing stub returns empty and queues nothing.
    virtual QString enqueue(const FieldWrite &write) = 0;
    virtual QVector<WriteReceipt> pending() const = 0;
};
