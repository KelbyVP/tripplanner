#pragma once

#include "LibraryScanner.h"

/// Recursive folder walk. Identity watermark lives in ScanState.
class FolderLibraryScanner : public LibraryScanner
{
public:
    explicit FolderLibraryScanner(QObject *parent = nullptr);

    void requestEnumerate() override;
    ScanAccess access() const override;
    void requestPermission() override;
    int permissionPromptCount() const override;
    QString mediaStoreVersion() const override;
    int apiLevel() const override;

    void setFolders(const QStringList &folders);
    QStringList folders() const;

private:
    QStringList m_folders;
    int m_prompts{0};
};
