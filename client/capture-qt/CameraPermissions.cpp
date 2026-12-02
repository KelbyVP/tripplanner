#include "capture-qt/CameraPermissions.h"

#ifdef Q_OS_ANDROID
#include <QtCore/private/qandroidextras_p.h>
#endif

namespace CameraPermissions {

bool granted(const QString &perm)
{
#ifdef Q_OS_ANDROID
    auto future = QtAndroidPrivate::checkPermission(perm);
    future.waitForFinished();
    return future.result() == QtAndroidPrivate::Authorized;
#else
    Q_UNUSED(perm);
    return true;
#endif
}

void request(const QString &perm)
{
#ifdef Q_OS_ANDROID
    auto future = QtAndroidPrivate::requestPermission(perm);
    future.waitForFinished();
#else
    Q_UNUSED(perm);
#endif
}

} // namespace CameraPermissions
