#pragma once

#include "capture/LibraryScanner.h"

/// Android MediaStore enumerator. On desktop this is a denied stub.
class AndroidLibraryScanner : public LibraryScanner
{
public:
    LibraryAccess access() const override;
    bool requestAccess() override;
    int promptCount() const override;
    QString mediaStoreVersion() const override;
    int apiLevel() const override;
    QVector<LibraryItem> enumerate() const override;
};
