#include "capture/LibraryAccessGate.h"

QString libraryAccessName(LibraryAccess access)
{
    if (access == LibraryAccess::Full || access == LibraryAccess::Legacy)
        return QStringLiteral("full");
    if (access == LibraryAccess::Partial)
        return QStringLiteral("partial");
    return QStringLiteral("denied");
}

bool libraryCanScan(LibraryAccess access)
{
    return access == LibraryAccess::Full || access == LibraryAccess::Legacy;
}

/// W3, decided 2026-09-06 without a device. MediaStore.getVersion() was section 2's only
/// guard, and a Google Photos purge deletes and re-inserts rows. Either the re-inserted rows
/// get fresh generations, in which case the watermark already catches them, or the purge reset
/// the counter, in which case every re-inserted row sits below the mark and is skipped in
/// silence. The second condition costs one comparison on a path that runs once per pass, so it
/// is added rather than measured -- a later real purge confirms it and does not unblock it.
///
/// The signature of a reset is that the library's own highest generation falls below the
/// highest an earlier pass enumerated. Nothing else can produce that: an insert only raises the
/// live maximum, and a plain delete of the newest rows lowers it too but costs only one bounded
/// pass whose already-imported rows the sha check drops. The test is deliberately not "a row
/// below the mark the index does not hold": K38 lets enumerate() return metadata with no
/// bytes, so on the one platform this guard exists for there is no sha to test with, and a row
/// declined by the traveler or lying outside the trip window would fire it on every open.
bool generationCursorVoid(const GenerationCursorInput &in)
{
    if (!in.storedVersion.isEmpty() && in.liveVersion != in.storedVersion)
        return true;
    if (!in.generationPlatform || !in.sawRows || in.seenHighWater <= 0)
        return false;
    return in.liveMax < in.seenHighWater;
}

LibraryAccess resolveLibraryAccess(bool readMediaImages, bool readMediaVideo,
                                   bool visualUserSelected, bool readExternalStorage)
{
    if (readMediaImages && readMediaVideo)
        return LibraryAccess::Full;
    if (visualUserSelected)
        return LibraryAccess::Partial;
    if (readExternalStorage)
        return LibraryAccess::Legacy;
    return LibraryAccess::Denied;
}
