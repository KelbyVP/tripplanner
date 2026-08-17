#include "AndroidLibraryScanner.h"

AndroidLibraryScanner::AndroidLibraryScanner(QObject *parent)
    : LibraryScanner(parent)
{
}

void AndroidLibraryScanner::requestEnumerate()
{
#ifdef Q_OS_ANDROID
    emit enumerated(m_items);
#else
    emit enumerated(m_items);
#endif
}

ScanAccess AndroidLibraryScanner::access() const
{
    return m_access;
}

void AndroidLibraryScanner::requestPermission()
{
    ++m_prompts;
}

int AndroidLibraryScanner::permissionPromptCount() const
{
    return m_prompts;
}

QString AndroidLibraryScanner::mediaStoreVersion() const
{
    return m_version;
}

int AndroidLibraryScanner::apiLevel() const
{
    return m_api;
}

void AndroidLibraryScanner::setAccess(ScanAccess access)
{
    m_access = access;
}

void AndroidLibraryScanner::setItems(const QVector<LibraryItem> &items)
{
    m_items = items;
}

void AndroidLibraryScanner::setMediaStoreVersion(const QString &version)
{
    m_version = version;
}

void AndroidLibraryScanner::setApiLevel(int api)
{
    m_api = api;
}
