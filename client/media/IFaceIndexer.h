#pragma once

#include <QString>

class ICaptureCatalog;

/// Idle face walk. Capture emits the commit and calls this port; it does not
/// include the faces implementation.
class IFaceIndexer
{
public:
    virtual ~IFaceIndexer() = default;
    virtual int indexVisible(ICaptureCatalog &catalog, const QString &mediaRoot) = 0;
};
