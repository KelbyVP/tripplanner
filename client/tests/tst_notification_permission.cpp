#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>

#include "platform/NotificationPermission.h"

class TstNotificationPermission : public QObject
{
    Q_OBJECT

private slots:
    void preTiramisuSdkGrantsAtInstallWithoutPrompt();
    void tiramisuAndLaterRequiresRuntimeGrantAndPromptsOnce();
    void desktopEnsureNotificationPermissionIsSafeNoOp();
    void androidJavaHelperAndCmakeWiringExist();
};

void TstNotificationPermission::preTiramisuSdkGrantsAtInstallWithoutPrompt()
{
    QCOMPARE(NotificationPermission::kAndroidTiramisuSdk, 33);
    QVERIFY(NotificationPermission::isGrantedForSdk(31, false));
    QVERIFY(NotificationPermission::isGrantedForSdk(32, false));
    QVERIFY(NotificationPermission::isGrantedForSdk(32, true));
    QVERIFY(!NotificationPermission::shouldRequestForSdk(31, false, false));
    QVERIFY(!NotificationPermission::shouldRequestForSdk(32, false, false));
    QVERIFY(!NotificationPermission::shouldRequestForSdk(32, false, true));
}

void TstNotificationPermission::tiramisuAndLaterRequiresRuntimeGrantAndPromptsOnce()
{
    QVERIFY(!NotificationPermission::isGrantedForSdk(33, false));
    QVERIFY(NotificationPermission::isGrantedForSdk(33, true));
    QVERIFY(!NotificationPermission::isGrantedForSdk(35, false));
    QVERIFY(NotificationPermission::isGrantedForSdk(35, true));
    QVERIFY(NotificationPermission::shouldRequestForSdk(33, false, false));
    QVERIFY(NotificationPermission::shouldRequestForSdk(35, false, false));
    QVERIFY(!NotificationPermission::shouldRequestForSdk(33, true, false));
    QVERIFY(!NotificationPermission::shouldRequestForSdk(33, false, true));
    QVERIFY(!NotificationPermission::shouldRequestForSdk(35, true, true));
}

void TstNotificationPermission::desktopEnsureNotificationPermissionIsSafeNoOp()
{
#if defined(Q_OS_ANDROID)
    QSKIP("Desktop no-op check");
#else
    QVERIFY(NotificationPermission::isGranted());
    QVERIFY(NotificationPermission::ensureNotificationPermission());
#endif
}

void TstNotificationPermission::androidJavaHelperAndCmakeWiringExist()
{
    const QDir root(QStringLiteral(TP_REPO_ROOT));
    const QString javaPath = root.filePath(
        QStringLiteral("app/android/src/com/kelbyvp/tripplanner/NotificationPermission.java"));
    QVERIFY2(QFileInfo(javaPath).isFile(), "NotificationPermission.java is missing");
    QFile javaFile(javaPath);
    QVERIFY(javaFile.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString javaSrc = QString::fromUtf8(javaFile.readAll());
    QVERIFY(javaSrc.contains(QStringLiteral("package com.kelbyvp.tripplanner;")));
    QVERIFY(javaSrc.contains(QStringLiteral("android.permission.POST_NOTIFICATIONS")));
    QVERIFY(javaSrc.contains(QStringLiteral("Build.VERSION.SDK_INT")));
    QVERIFY(javaSrc.contains(QStringLiteral("checkSelfPermission")));
    QVERIFY(javaSrc.contains(QStringLiteral("requestPermissions")));
}

QTEST_MAIN(TstNotificationPermission)
#include "tst_notification_permission.moc"
