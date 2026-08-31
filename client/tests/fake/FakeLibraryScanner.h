#pragma once

#include "capture/LibraryScanner.h"

/// Injectable LibraryScanner. ctest never talks to MediaStore.
class FakeLibraryScanner : public LibraryScanner
{
public:
    LibraryAccess live{LibraryAccess::Full};
    bool grantOnPrompt{false};
    QString version{QStringLiteral("v1")};
    int api{33};
    QVector<LibraryItem> all;

    LibraryAccess access() const override { return live; }

    bool requestAccess() override
    {
        ++m_prompts;
        if (grantOnPrompt) {
            live = LibraryAccess::Full;
            return true;
        }
        return false;
    }

    int promptCount() const override { return m_prompts; }
    QString mediaStoreVersion() const override { return version; }
    int apiLevel() const override { return api; }
    QVector<LibraryItem> enumerate() const override { return all; }

    QByteArray loadBytes(const QString &key) const override
    {
        ++loadCount;
        lastLoadKey = key;
        for (const LibraryItem &item : all) {
            if (item.key == key)
                return item.bytes;
        }
        return {};
    }

    void resetPrompts() { m_prompts = 0; }

    mutable int loadCount{0};
    mutable QString lastLoadKey;

private:
    int m_prompts{0};
};
