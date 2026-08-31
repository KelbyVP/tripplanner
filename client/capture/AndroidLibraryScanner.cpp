#include "capture/AndroidLibraryScanner.h"

LibraryAccess AndroidLibraryScanner::access() const
{
    return LibraryAccess::Denied;
}

bool AndroidLibraryScanner::requestAccess()
{
    return false;
}

int AndroidLibraryScanner::promptCount() const
{
    return 0;
}

QString AndroidLibraryScanner::mediaStoreVersion() const
{
    return {};
}

int AndroidLibraryScanner::apiLevel() const
{
    return 0;
}

QVector<LibraryItem> AndroidLibraryScanner::enumerate() const
{
    return {};
}
