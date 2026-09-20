#pragma once

#include "capture/LibraryScanner.h"

/// Android MediaStore enumerator. Desktop is Denied; picker is the fallback.
class AndroidLibraryScanner : public LibraryScanner
{
public:
    LibraryAccess access() const override;
    bool requestAccess() override;
    int promptCount() const override;
    QString mediaStoreVersion() const override;
    int apiLevel() const override;
    QVector<LibraryItem> enumerate() const override;
    QByteArray loadBytes(const QString &key) const override;
    QByteArray loadThumbnail(const QString &key) const override;
};
