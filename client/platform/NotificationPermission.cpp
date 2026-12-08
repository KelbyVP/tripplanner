#include "platform/NotificationPermission.h"

#ifdef Q_OS_ANDROID
#include "AndroidIds.h"

#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

namespace NotificationPermission {

bool isGrantedForSdk(int sdkInt, bool runtimeGranted)
{
    if (sdkInt < kAndroidTiramisuSdk)
        return true;
    return runtimeGranted;
}

bool shouldRequestForSdk(int sdkInt, bool runtimeGranted, bool alreadyRequested)
{
    if (sdkInt < kAndroidTiramisuSdk)
        return false;
    return !runtimeGranted && !alreadyRequested;
}

bool isGranted()
{
#ifdef Q_OS_ANDROID
    const int sdk = QNativeInterface::QAndroidApplication::sdkVersion();
    if (sdk < kAndroidTiramisuSdk)
        return true;
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return false;
    QJniEnvironment env;
    const jboolean granted = QJniObject::callStaticMethod<jboolean>(
        TP_ANDROID_PACKAGE_JNI "/NotificationPermission",
        "isGranted",
        "(Landroid/content/Context;)Z",
        context.object());
    if (env.checkAndClearExceptions())
        return false;
    return isGrantedForSdk(sdk, granted != JNI_FALSE);
#else
    return true;
#endif
}

bool ensureNotificationPermission()
{
#ifdef Q_OS_ANDROID
    const int sdk = QNativeInterface::QAndroidApplication::sdkVersion();
    if (sdk < kAndroidTiramisuSdk)
        return true;
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return false;
    QJniEnvironment env;
    const jboolean granted = QJniObject::callStaticMethod<jboolean>(
        TP_ANDROID_PACKAGE_JNI "/NotificationPermission",
        "ensureRequested",
        "(Landroid/content/Context;)Z",
        context.object());
    if (env.checkAndClearExceptions())
        return false;
    return isGrantedForSdk(sdk, granted != JNI_FALSE);
#else
    return true;
#endif
}

} // namespace NotificationPermission
