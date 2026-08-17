#pragma once

#include "LibraryScanner.h"

/// Injected enumerator. Emits the scripted library.
class FakeLibraryScanner : public LibraryScanner
{
public:
    explicit FakeLibraryScanner(QObject *parent = nullptr)
        : LibraryScanner(parent)
    {
    }

    ScanAccess liveAccess{ScanAccess::Full};
    QVector<LibraryItem> nextItems;
    QString version{QStringLiteral("v1")};
    int api{33};
    int prompts{0};

    void requestEnumerate() override { emit enumerated(nextItems); }
    ScanAccess access() const override { return liveAccess; }
    void requestPermission() override { ++prompts; }
    int permissionPromptCount() const override { return prompts; }
    QString mediaStoreVersion() const override { return version; }
    int apiLevel() const override { return api; }
};
