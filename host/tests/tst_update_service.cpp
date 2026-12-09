#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "../UpdateService.h"

namespace {

struct LocalHttpServer
{
    QTcpServer server;
    QHash<QString, QPair<int, QByteArray>> scripts;

    bool start()
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [this, sock]() {
                const QByteArray req = sock->readAll();
                const int lineEnd = req.indexOf("\r\n");
                const QString line = QString::fromLatin1(req.left(lineEnd));
                const int space = line.indexOf(QLatin1Char(' '));
                const QString method = line.left(space);
                const int pathStart = space + 1;
                const int pathEnd = line.indexOf(QLatin1Char(' '), pathStart);
                const QString path = line.mid(pathStart, pathEnd - pathStart);
                const auto hit = scripts.value(method + QLatin1Char(' ') + path);
                const int status = hit.first ? hit.first : 404;
                const QByteArray body = hit.second;
                const QByteArray hdr = QByteArrayLiteral("HTTP/1.1 ")
                    + QByteArray::number(status) + QByteArrayLiteral(" OK\r\n")
                    + QByteArrayLiteral("Content-Length: ") + QByteArray::number(body.size())
                    + QByteArrayLiteral("\r\nConnection: close\r\n\r\n");
                sock->write(hdr + body);
                sock->disconnectFromHost();
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    QUrl baseUrl() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()));
    }

    void script(const QString &method, const QString &path, int status, const QByteArray &body)
    {
        scripts.insert(method + QLatin1Char(' ') + path, qMakePair(status, body));
    }
};

QJsonObject sampleManifest(const QString &version, int code, const QUrl &apkUrl, const QString &sha256)
{
    QJsonObject root;
    root.insert(QStringLiteral("version"), version);
    root.insert(QStringLiteral("versionCode"), code);
    QJsonObject android;
    android.insert(QStringLiteral("url"), apkUrl.toString());
    if (!sha256.isEmpty())
        android.insert(QStringLiteral("sha256"), sha256);
    android.insert(QStringLiteral("size"), 4);
    QJsonObject platforms;
    platforms.insert(QStringLiteral("android-arm64"), android);
    root.insert(QStringLiteral("platforms"), platforms);
    return root;
}

// A real publish (app/tools/publish-release.ps1) lists every platform, and the
// client only reports an update when the manifest carries an artifact for the
// platform it runs on. Tests that expect an update on any host mirror the
// Android artifact under windows-x64 so they hold on the Windows gate too.
QJsonObject withWindowsMirror(QJsonObject root)
{
    QJsonObject platforms = root.value(QStringLiteral("platforms")).toObject();
    platforms.insert(QStringLiteral("windows-x64"), platforms.value(QStringLiteral("android-arm64")));
    root.insert(QStringLiteral("platforms"), platforms);
    return root;
}

} // namespace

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
    void checkForUpdateReadsLatestJson();
    void checkForUpdateFailsOnBadJson();
    void checkForUpdateUsesApkUrlFallback();
    void downloadUpdateWritesVerifiedFile();
    void downloadUpdateRejectsChecksumMismatch();
    void downloadUpdateRejectsInvalidUrl();
    void checkForUpdateNetworkFailure();
    void isUpdateAvailableUsesVersionCodeOnly();
    void downloadUpdateNetworkFailure();
    void updateServiceInstanceSingleton();
    void checkForUpdateReportsNoUpdateWhenCurrent();
    void blankVersionsAreNotAnUpdate();
    void trailingSlashStillReadsLatestJson();
    void downloadUpdateRejectsUnwritablePart();
    void downloadUpdateRejectsRenameOntoDirectory();
    void manifestParsesWindowsAndAndroidPlatformArtifacts();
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
    QVERIFY(text.contains(QStringLiteral("Get-VersionCode")));

    QFile formula(QStringLiteral(TP_REPO_ROOT "/app/tools/version-code.ps1"));
    QVERIFY(formula.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString formulaText = QString::fromUtf8(formula.readAll());
    QVERIFY(formulaText.contains(QStringLiteral("TP_VERSION_CODE")));
    QVERIFY(formulaText.contains(QStringLiteral("PROJECT_VERSION_MAJOR")));

    QFile cmake(QStringLiteral(TP_REPO_ROOT "/CMakeLists.txt"));
    QVERIFY(cmake.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString cmakeText = QString::fromUtf8(cmake.readAll());
    QVERIFY(cmakeText.contains(QStringLiteral(
        "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")));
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

    UpdateInfo newer;
    newer.version = QStringLiteral("0.6.9");
    newer.versionCode = 609;
    QVERIFY(UpdateService::isUpdateAvailable(newer, QStringLiteral("0.6.8"), 608));
    QVERIFY(!UpdateService::isUpdateAvailable(newer, QStringLiteral("0.6.9"), 609));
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

    // One literal. A split "https:" + "//..." is how this URL used to walk
    // past the no-network grep, and the gate has to name the file and why.
    QVERIFY(text.contains(QStringLiteral(
        "https://pb.rock-my-retirement.com/updates-tripplanner")));
    QVERIFY(!text.contains(QStringLiteral("QStringLiteral(\"https:\")")));

    QFile gate(QStringLiteral(TP_REPO_ROOT "/tools/gates/ui-static.ps1"));
    QVERIFY(gate.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString gateText = QString::fromUtf8(gate.readAll());
    QVERIFY(gateText.contains(QStringLiteral("host\\UpdateService.h")));
    QVERIFY(gateText.contains(QStringLiteral("_ANDROID_OPENSSL_URL")));
    QVERIFY(gateText.contains(QStringLiteral("update feed")));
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

    QFile mainCpp(QStringLiteral(TP_REPO_ROOT "/app/AppServices.cpp"));
    QVERIFY(mainCpp.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString mainText = QString::fromUtf8(mainCpp.readAll());
    QVERIFY(mainText.contains(QStringLiteral("TP_APP_VERSION")));
    QVERIFY(!mainText.contains(QStringLiteral("setApplicationVersion(QStringLiteral(\"0.")));

    QFile rootCmake(QStringLiteral(TP_REPO_ROOT "/CMakeLists.txt"));
    QVERIFY(rootCmake.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(QString::fromUtf8(rootCmake.readAll())
                .contains(QStringLiteral("math(EXPR TP_VERSION_CODE")));
}

void TstUpdateService::checkForUpdateReadsLatestJson()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    const QUrl apkUrl = http.baseUrl().resolved(QUrl(QStringLiteral("/app.apk")));
    const QJsonObject root = withWindowsMirror(sampleManifest(QStringLiteral("0.6.8"), 608, apkUrl, QString()));
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.0"));
    UpdateService service;
    service.setUpdateBaseUrl(http.baseUrl().toString());

    bool available = false;
    UpdateInfo info;
    QObject::connect(&service, &UpdateService::updateChecked, [&](bool ok, const UpdateInfo &remote) {
        available = ok;
        info = remote;
    });
    QSignalSpy spy(&service, &UpdateService::updateChecked);
    service.checkForUpdate();
    QVERIFY(spy.wait(5000));
    QVERIFY(available);
    QCOMPARE(info.version, QStringLiteral("0.6.8"));
    QCOMPARE(info.androidArtifact.url, apkUrl);
}

void TstUpdateService::checkForUpdateFailsOnBadJson()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QByteArrayLiteral("not-json"));

    UpdateService service;
    service.setUpdateBaseUrl(http.baseUrl().toString());

    QSignalSpy failSpy(&service, &UpdateService::checkFailed);
    service.checkForUpdate();
    QVERIFY(failSpy.wait(5000));
    QCOMPARE(failSpy.at(0).at(0).toString(), QStringLiteral("Invalid JSON in manifest"));
}

void TstUpdateService::checkForUpdateUsesApkUrlFallback()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.6.8"));
    root.insert(QStringLiteral("versionCode"), 608);
    root.insert(QStringLiteral("apkUrl"), http.baseUrl().toString() + QStringLiteral("/legacy.apk"));
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.0"));
    UpdateService service;
    service.setUpdateBaseUrl(http.baseUrl().toString());

    UpdateInfo info;
    QObject::connect(&service, &UpdateService::updateChecked, [&](bool, const UpdateInfo &remote) {
        info = remote;
    });
    QSignalSpy spy(&service, &UpdateService::updateChecked);
    service.checkForUpdate();
    QVERIFY(spy.wait(5000));
    QVERIFY(info.androidArtifact.url.toString().endsWith(QStringLiteral("/legacy.apk")));
}

void TstUpdateService::downloadUpdateWritesVerifiedFile()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    const QByteArray payload = QByteArrayLiteral("apk-payload");
    const QString sha = QString::fromLatin1(
        QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex()).toLower();
    http.script(QStringLiteral("GET"), QStringLiteral("/pkg.apk"), 200, payload);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("TripPlanner-0.6.8.apk"));

    UpdateService service;
    UpdateArtifact artifact;
    artifact.url = http.baseUrl().resolved(QUrl(QStringLiteral("/pkg.apk")));
    artifact.sha256 = sha;
    artifact.size = payload.size();

    QSignalSpy progressSpy(&service, &UpdateService::downloadProgress);
    QSignalSpy doneSpy(&service, &UpdateService::downloadFinished);
    service.downloadUpdate(artifact, target);
    QVERIFY(doneSpy.wait(5000));
    QCOMPARE(doneSpy.at(0).at(0).toString(), target);
    QVERIFY(QFile::exists(target));
    QFile written(target);
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), payload);
    QVERIFY(progressSpy.count() >= 0);
}

void TstUpdateService::downloadUpdateRejectsChecksumMismatch()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/bad.apk"), 200,
                QByteArrayLiteral("wrong-bytes"));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("bad.apk"));

    UpdateService service;
    UpdateArtifact artifact;
    artifact.url = http.baseUrl().resolved(QUrl(QStringLiteral("/bad.apk")));
    artifact.sha256 = QStringLiteral("deadbeef");

    QSignalSpy failSpy(&service, &UpdateService::downloadFailed);
    service.downloadUpdate(artifact, target);
    QVERIFY(failSpy.wait(5000));
    QCOMPARE(failSpy.at(0).at(0).toString(), QStringLiteral("SHA-256 checksum mismatch"));
    QVERIFY(!QFile::exists(target));
}

void TstUpdateService::downloadUpdateRejectsInvalidUrl()
{
    UpdateService service;
    UpdateArtifact artifact;
    artifact.url = QUrl();

    QSignalSpy failSpy(&service, &UpdateService::downloadFailed);
    service.downloadUpdate(artifact, QStringLiteral("/tmp/nowhere.apk"));
    QCOMPARE(failSpy.count(), 1);
    QCOMPARE(failSpy.at(0).at(0).toString(), QStringLiteral("Invalid download URL"));
}

void TstUpdateService::checkForUpdateNetworkFailure()
{
    UpdateService service;
    service.setUpdateBaseUrl(QStringLiteral("http://127.0.0.1:1"));

    QSignalSpy failSpy(&service, &UpdateService::checkFailed);
    service.checkForUpdate();
    QVERIFY(failSpy.wait(5000));
    QVERIFY(!failSpy.at(0).at(0).toString().isEmpty());
}

void TstUpdateService::isUpdateAvailableUsesVersionCodeOnly()
{
    UpdateInfo remote;
    remote.version = QString();
    remote.versionCode = 700;

    QVERIFY(UpdateService::isUpdateAvailable(remote, QString(), 600));
    QVERIFY(!UpdateService::isUpdateAvailable(remote, QString(), 700));
}

void TstUpdateService::downloadUpdateNetworkFailure()
{
    UpdateService service;
    UpdateArtifact artifact;
    artifact.url = QUrl(QStringLiteral("http://127.0.0.1:1/missing.apk"));

    QSignalSpy failSpy(&service, &UpdateService::downloadFailed);
    service.downloadUpdate(artifact, QStringLiteral("/tmp/tp-missing.apk"));
    QVERIFY(failSpy.wait(5000));
    QVERIFY(!failSpy.at(0).at(0).toString().isEmpty());
}

void TstUpdateService::updateServiceInstanceSingleton()
{
    UpdateService *a = UpdateService::instance();
    UpdateService *b = UpdateService::instance();
    QCOMPARE(a, b);
}

void TstUpdateService::checkForUpdateReportsNoUpdateWhenCurrent()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    const QJsonObject root = withWindowsMirror(sampleManifest(QStringLiteral("0.6.8"), 608, http.baseUrl(), QString()));
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.8"));
    UpdateService service;
    service.setUpdateBaseUrl(http.baseUrl().toString());

    bool available = true;
    QObject::connect(&service, &UpdateService::updateChecked, [&](bool ok, const UpdateInfo &) {
        available = ok;
    });
    QSignalSpy spy(&service, &UpdateService::updateChecked);
    service.checkForUpdate();
    QVERIFY(spy.wait(5000));
    QVERIFY(!available);
}

void TstUpdateService::blankVersionsAreNotAnUpdate()
{
    UpdateInfo remote;
    QVERIFY(!UpdateService::isUpdateAvailable(remote, QString(), 0));
    QVERIFY(!UpdateService::isUpdateAvailable(remote, QString(), -1));
}

void TstUpdateService::trailingSlashStillReadsLatestJson()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QJsonObject root = withWindowsMirror(sampleManifest(QStringLiteral("0.6.8"), 608, http.baseUrl(), QString()));
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.0"));
    UpdateService service;
    service.setUpdateBaseUrl(http.baseUrl().toString() + QStringLiteral("/"));

    QSignalSpy spy(&service, &UpdateService::updateChecked);
    service.checkForUpdate();
    QVERIFY(spy.wait(5000));
    QVERIFY(spy.at(0).at(0).toBool());
}

void TstUpdateService::downloadUpdateRejectsUnwritablePart()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/pkg.apk"), 200, QByteArrayLiteral("apk"));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("out.apk"));
    QVERIFY(QDir().mkpath(target + QStringLiteral(".part")));

    UpdateService service;
    UpdateArtifact artifact;
    artifact.url = http.baseUrl().resolved(QUrl(QStringLiteral("/pkg.apk")));

    QSignalSpy failSpy(&service, &UpdateService::downloadFailed);
    service.downloadUpdate(artifact, target);
    QCOMPARE(failSpy.count(), 1);
    QCOMPARE(failSpy.at(0).at(0).toString(), QStringLiteral("Cannot write to target file"));
}

void TstUpdateService::downloadUpdateRejectsRenameOntoDirectory()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QByteArray payload = QByteArrayLiteral("apk-payload");
    http.script(QStringLiteral("GET"), QStringLiteral("/pkg.apk"), 200, payload);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("held"));
    QVERIFY(QDir().mkpath(target));
    QFile keep(target + QStringLiteral("/keep"));
    QVERIFY(keep.open(QIODevice::WriteOnly));
    keep.write("x");
    keep.close();

    UpdateService service;
    UpdateArtifact artifact;
    artifact.url = http.baseUrl().resolved(QUrl(QStringLiteral("/pkg.apk")));

    QSignalSpy failSpy(&service, &UpdateService::downloadFailed);
    service.downloadUpdate(artifact, target);
    QVERIFY(failSpy.wait(5000));
    QCOMPARE(failSpy.at(0).at(0).toString(), QStringLiteral("Failed to rename downloaded file"));
}

void TstUpdateService::manifestParsesWindowsAndAndroidPlatformArtifacts()
{
    QJsonObject android;
    android.insert(QStringLiteral("url"), QStringLiteral("https://example.com/tp.apk"));
    android.insert(QStringLiteral("sha256"), QStringLiteral("AA11"));
    android.insert(QStringLiteral("size"), 1234);
    QJsonObject windows;
    windows.insert(QStringLiteral("url"), QStringLiteral("https://example.com/tp-win64.exe"));
    windows.insert(QStringLiteral("sha256"), QStringLiteral("BB22"));
    windows.insert(QStringLiteral("size"), 5678);
    QJsonObject platforms;
    platforms.insert(QStringLiteral("android-arm64"), android);
    platforms.insert(QStringLiteral("windows-x64"), windows);
    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.7.0"));
    root.insert(QStringLiteral("versionCode"), 700);
    root.insert(QStringLiteral("platforms"), platforms);

    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.41"));
    UpdateService svc;
    svc.setUpdateBaseUrl(http.baseUrl().toString());
    UpdateInfo captured;
    bool gotSignal = false;
    QObject::connect(&svc, &UpdateService::updateChecked, [&captured, &gotSignal](bool, const UpdateInfo &info) {
        captured = info;
        gotSignal = true;
    });
    QSignalSpy spy(&svc, &UpdateService::updateChecked);
    svc.checkForUpdate();
    QVERIFY(spy.wait(5000));
    QVERIFY(gotSignal);
    QCOMPARE(captured.androidArtifact.url, QUrl(QStringLiteral("https://example.com/tp.apk")));
    QCOMPARE(captured.androidArtifact.sha256, QStringLiteral("aa11"));
    QCOMPARE(captured.windowsArtifact.url, QUrl(QStringLiteral("https://example.com/tp-win64.exe")));
    QCOMPARE(captured.windowsArtifact.sha256, QStringLiteral("bb22"));
    QVERIFY(UpdateService::isUpdateAvailableForPlatform(captured, QStringLiteral("0.6.41"), 641, UpdatePlatform::AndroidArm64));
    QVERIFY(UpdateService::isUpdateAvailableForPlatform(captured, QStringLiteral("0.6.41"), 641, UpdatePlatform::WindowsX64));

    UpdateInfo androidOnly;
    androidOnly.version = QStringLiteral("0.7.0");
    androidOnly.versionCode = 700;
    androidOnly.androidArtifact = captured.androidArtifact;
    QVERIFY(UpdateService::isUpdateAvailableForPlatform(androidOnly, QStringLiteral("0.6.41"), 641, UpdatePlatform::AndroidArm64));
    QVERIFY(!UpdateService::isUpdateAvailableForPlatform(androidOnly, QStringLiteral("0.6.41"), 641, UpdatePlatform::WindowsX64));
}

QTEST_MAIN(TstUpdateService)
#include "tst_update_service.moc"
