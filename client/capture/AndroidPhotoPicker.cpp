#include "capture/AndroidPhotoPicker.h"

#ifdef Q_OS_ANDROID
// System photo picker only. Do not request a library / media-store scope
// (withdrawn 2025-03-31). Bytes are read inside the pick; no URL is stored.
#endif

QVector<PickedPhoto> AndroidPhotoPicker::pick()
{
#ifdef Q_OS_ANDROID
    // Wired when the Android package hosts this translation unit. The
    // Windows ctest path is the empty return below.
    return {};
#else
    return {};
#endif
}
