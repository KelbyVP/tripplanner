#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QFile>
#include "../UpdateService.h"

class TstUpdateService : public QObject
{
    Q_OBJECT

private slots:
    void testVersionCompare();
    void testVersionCodeCompare();
    void versionCodeFromMatchesPublishFormula();
    void equalVersionIsNotAvailableWhenCodeIsStale();
    void newerRemoteVersionIsAvailable();
    void installedApplicationVersionIsRecorded();
    void headerDoesNotHardcodeInstalledVersion();
    void appStampComesFromProjectVersion();
};

void TstUpdateService::testVersionCompare()
{
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("0.6.1"), QStringLiteral("0.6.0")));
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("0.7.0"), QStringLiteral("0.6.0")));
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("1.0.0"), QStringLiteral("0.9.9")));
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("0.6.8"), QStringLiteral("0.6.7")));

    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.6.0"), QStringLiteral("0.6.0")));
    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.5.9"), QStringLiteral("0.6.0")));
    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.6.0"), QStringLiteral("0.6.1")));
    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.6.7"), QStringLiteral("0.6.7")));
    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.6.8"), QStringLiteral("0.6.8")));
}

void TstUpdateService::testVersionCodeCompare()
{
    QVERIFY(UpdateService::isNewerVersionCode(601, 600));
    QVERIFY(UpdateService::isNewerVersionCode(1000, 600));
    QVERIFY(!UpdateService::isNewerVersionCode(600, 600));
    QVERIFY(!UpdateService::isNewerVersionCode(599, 600));
    QVERIFY(!UpdateService::isNewerVersionCode(607, 607));
}

void TstUpdateService::versionCodeFromMatchesPublishFormula()
{
    QCOMPARE(UpdateService::versionCodeFrom(QStringLiteral("0.6.0")), 600);
    QCOMPARE(UpdateService::versionCodeFrom(QStringLiteral("0.6.6")), 606);
    QCOMPARE(UpdateService::versionCodeFrom(QStringLiteral("0.6.7")), 607);
    QCOMPARE(UpdateService::versionCodeFrom(QStringLiteral("0.6.8")), 608);
    QCOMPARE(UpdateService::versionCodeFrom(QStringLiteral("1.2.3")), 10203);

    QFile publish(QStringLiteral(TP_REPO_ROOT "/app/tools/publish-release.ps1"));
    QVERIFY(publish.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(publish.readAll());
    QVERIFY(text.contains(QStringLiteral("$maj * 10000 + $min * 100 + $pat")));
}

void TstUpdateService::equalVersionIsNotAvailableWhenCodeIsStale()
{
    UpdateInfo remote;
    remote.version = QStringLiteral("0.6.7");
    remote.versionCode = 607;

    QVERIFY(!UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.7"), 607));
    QVERIFY(!UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.7"), 600));
    QVERIFY(!UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.7"), 0));
}

void TstUpdateService::newerRemoteVersionIsAvailable()
{
    UpdateInfo remote;
    remote.version = QStringLiteral("0.6.8");
    remote.versionCode = 608;

    QVERIFY(UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.0"), 600));
    QVERIFY(UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.6"), 606));
    QVERIFY(UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.7"), 607));
    QVERIFY(!UpdateService::isUpdateAvailable(remote, QStringLiteral("0.6.8"), 608));
}

void TstUpdateService::installedApplicationVersionIsRecorded()
{
    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.7"));
    UpdateService service;
    QCOMPARE(service.currentVersion(), QStringLiteral("0.6.7"));
    QCOMPARE(service.currentVersionCode(), 607);
}

void TstUpdateService::headerDoesNotHardcodeInstalledVersion()
{
    QFile header(QStringLiteral(TP_REPO_ROOT "/host/UpdateService.h"));
    QVERIFY(header.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(header.readAll());
    QVERIFY(!text.contains(QStringLiteral("0.6.0")));
    QVERIFY(!text.contains(QStringLiteral("m_currentVersionCode{600}")));
}

void TstUpdateService::appStampComesFromProjectVersion()
{
    QFile hostCmake(QStringLiteral(TP_REPO_ROOT "/host/CMakeLists.txt"));
    QVERIFY(hostCmake.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(QString::fromUtf8(hostCmake.readAll())
                .contains(QStringLiteral("TP_APP_VERSION=\"${PROJECT_VERSION}\"")));

    QFile appCmake(QStringLiteral(TP_REPO_ROOT "/app/CMakeLists.txt"));
    QVERIFY(appCmake.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(QString::fromUtf8(appCmake.readAll())
                .contains(QStringLiteral("TP_APP_VERSION=\"${PROJECT_VERSION}\"")));

    QFile mainCpp(QStringLiteral(TP_REPO_ROOT "/app/main.cpp"));
    QVERIFY(mainCpp.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString mainText = QString::fromUtf8(mainCpp.readAll());
    QVERIFY(mainText.contains(QStringLiteral("TP_APP_VERSION")));
    QVERIFY(!mainText.contains(QStringLiteral("setApplicationVersion(QStringLiteral(\"0.")));

    QFile rootCmake(QStringLiteral(TP_REPO_ROOT "/CMakeLists.txt"));
    QVERIFY(rootCmake.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(QString::fromUtf8(rootCmake.readAll())
                .contains(QStringLiteral("math(EXPR TP_VERSION_CODE")));
}

QTEST_MAIN(TstUpdateService)
#include "tst_update_service.moc"
