#include "UpdateApplier.h"

#include "AndroidIds.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

UpdateApplier::UpdateApplier(QObject *parent)
    : QObject(parent)
{
}

QString UpdateApplier::targetDownloadPath(const QString &version)
{
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (baseDir.isEmpty())
        baseDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QString updateDir = QDir(baseDir).filePath(QStringLiteral("updates"));
    QDir().mkpath(updateDir);
    return QDir(updateDir).filePath(QStringLiteral("TripPlanner-%1.apk").arg(version));
}

bool UpdateApplier::applyPackage(const QString &packagePath, QString *errorOut)
{
#if !defined(Q_OS_ANDROID)
    Q_UNUSED(packagePath);
    if (errorOut)
        *errorOut = QStringLiteral("In-app automatic install is supported directly on Android.");
    return false;
#else
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        if (errorOut)
            *errorOut = QStringLiteral("No Android context");
        return false;
    }

    const QString authority = QString::fromLatin1(TP_ANDROID_PACKAGE_AUTHORITY);
    QJniObject file = QJniObject("java/io/File", "(Ljava/lang/String;)V",
                                 QJniObject::fromString(packagePath).object<jstring>());
    if (!file.isValid()) {
        if (errorOut)
            *errorOut = QStringLiteral("Invalid APK path");
        return false;
    }

    QJniObject uri = QJniObject::callStaticObjectMethod(
        "androidx/core/content/FileProvider",
        "getUriForFile",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/io/File;)Landroid/net/Uri;",
        context.object(),
        QJniObject::fromString(authority).object<jstring>(),
        file.object());

    if (!uri.isValid()) {
        if (errorOut)
            *errorOut = QStringLiteral("FileProvider failed to create content URI for APK");
        qCritical() << "[UpdateApplier] FileProvider.getUriForFile returned null for" << packagePath;
        return false;
    }

    QJniObject action = QJniObject::fromString(QStringLiteral("android.intent.action.VIEW"));
    QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V", action.object<jstring>());
    QJniObject mime = QJniObject::fromString(QStringLiteral("application/vnd.android.package-archive"));
    intent.callObjectMethod("setDataAndType",
                            "(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;",
                            uri.object(), mime.object<jstring>());

    const jint flags = 0x00000001 /* FLAG_GRANT_READ_URI_PERMISSION */
                       | 0x10000000 /* FLAG_ACTIVITY_NEW_TASK */;
    intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", flags);

    qInfo() << "[UpdateApplier] Launching package installer for URI:" << uri.toString();

    QJniObject pm = context.callObjectMethod("getPackageManager", "()Landroid/content/pm/PackageManager;");
    bool allowed = true;
    if (pm.isValid()) {
        allowed = pm.callMethod<jboolean>("canRequestPackageInstalls");
    }

    if (!allowed) {
        QJniObject settingsAction = QJniObject::fromString(QStringLiteral("android.settings.MANAGE_UNKNOWN_APP_SOURCES"));
        QJniObject settingsIntent("android/content/Intent", "(Ljava/lang/String;)V", settingsAction.object<jstring>());
        QJniObject pkgUri = QJniObject::callStaticObjectMethod(
            "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
            QJniObject::fromString(QStringLiteral("package:")
                                    + QLatin1String(TP_ANDROID_PACKAGE_ID))
                .object<jstring>());
        settingsIntent.callObjectMethod("setData", "(Landroid/net/Uri;)Landroid/content/Intent;", pkgUri.object());
        settingsIntent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", jint(0x10000000));
        context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", settingsIntent.object());
        if (errorOut)
            *errorOut = QStringLiteral("Please allow installing apps from Are We There Yet, then tap Update again.");
        return false;
    }

    context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", intent.object());
    return true;
#endif
}
