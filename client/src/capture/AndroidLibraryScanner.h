#pragma once

#include "LibraryScanner.h"

/// MediaStore enumerator. Desktop builds keep a hookable stub.
class AndroidLibraryScanner : public LibraryScanner
{
public:
    explicit AndroidLibraryScanner(QObject *parent = nullptr);

    void requestEnumerate() override;
    ScanAccess access() const override;
    void requestPermission() override;
    int permissionPromptCount() const override;
    QString mediaStoreVersion() const override;
    int apiLevel() const override;

    void setAccess(ScanAccess access);
    void setItems(const QVector<LibraryItem> &items);
    void setMediaStoreVersion(const QString &version);
    void setApiLevel(int api);

private:
    ScanAccess m_access{ScanAccess::Denied};
    QVector<LibraryItem> m_items;
    QString m_version;
    int m_api{33};
    int m_prompts{0};
};
