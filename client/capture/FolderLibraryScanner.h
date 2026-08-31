#pragma once

#include "capture/LibraryScanner.h"

#include <QString>

/// Windows folder walk. Identity watermark, not mtime cursor.
class FolderLibraryScanner : public LibraryScanner
{
public:
    void setFolder(const QString &folder);
    LibraryAccess access() const override;
    bool requestAccess() override;
    int promptCount() const override;
    QString mediaStoreVersion() const override;
    int apiLevel() const override;
    QVector<LibraryItem> enumerate() const override;
    QByteArray loadBytes(const QString &key) const override;

private:
    QString m_folder;
};
