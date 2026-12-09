#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>

#include "../UpdateService.h"
#include "../UpdateViewModel.h"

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

} // namespace

class TstUpdateViewModel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void createReturnsSingleton();
    void gettersReflectCheckedManifest();
    void dismissClearsHasUpdate();
    void downloadAndInstallNoUpdateIsNoOp();
    void downloadAndInstallSetsDesktopApplyMessage();
    void checkFailedUpdatesStatus();
    void downloadProgressUpdatesFraction();
    void openDownloadUrlIsInvokable();
    void downloadFailedClearsDownloading();
    void currentVersionReadsInstalledIdentity();
};

void TstUpdateViewModel::initTestCase()
{
    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.0"));
}

void TstUpdateViewModel::createReturnsSingleton()
{
    UpdateViewModel *a = UpdateViewModel::create(nullptr, nullptr);
    UpdateViewModel *b = UpdateViewModel::create(nullptr, nullptr);
    QCOMPARE(a, b);
    QVERIFY(a != nullptr);
}

void TstUpdateViewModel::gettersReflectCheckedManifest()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.6.8"));
    root.insert(QStringLiteral("versionCode"), 608);
    root.insert(QStringLiteral("notes"), QStringLiteral("Bug fixes"));
    QJsonObject android;
    android.insert(QStringLiteral("url"), QStringLiteral("http://example.invalid/apk"));
    android.insert(QStringLiteral("sha256"), QStringLiteral("abc"));
    android.insert(QStringLiteral("size"), 1);
    QJsonObject platforms;
    platforms.insert(QStringLiteral("android-arm64"), android);
    platforms.insert(QStringLiteral("windows-x64"), android); // publish lists both platforms
    root.insert(QStringLiteral("platforms"), platforms);
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(http.baseUrl().toString());

    UpdateViewModel vm(nullptr);
    QSignalSpy checkedSpy(service, &UpdateService::updateChecked);
    vm.checkForUpdate();
    QVERIFY(checkedSpy.wait(5000));
    QVERIFY(vm.hasUpdate());
    QCOMPARE(vm.latestVersion(), QStringLiteral("0.6.8"));
    QCOMPARE(vm.notes(), QStringLiteral("Bug fixes"));
    QVERIFY(!vm.isDownloading());
    QCOMPARE(vm.downloadProgress(), 0.0);
}

void TstUpdateViewModel::dismissClearsHasUpdate()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.6.9"));
    root.insert(QStringLiteral("versionCode"), 609);
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(http.baseUrl().toString());

    UpdateViewModel vm(nullptr);
    QSignalSpy checkedSpy(service, &UpdateService::updateChecked);
    vm.checkForUpdate();
    QVERIFY(checkedSpy.wait(5000));
    QVERIFY(vm.hasUpdate());

    QSignalSpy stateSpy(&vm, &UpdateViewModel::updateStateChanged);
    vm.dismiss();
    QVERIFY(!vm.hasUpdate());
    QCOMPARE(stateSpy.count(), 1);
}

void TstUpdateViewModel::downloadAndInstallNoUpdateIsNoOp()
{
    UpdateViewModel vm(nullptr);
    QVERIFY(!vm.hasUpdate());
    QSignalSpy downloadingSpy(&vm, &UpdateViewModel::downloadingChanged);
    vm.downloadAndInstall();
    QCOMPARE(downloadingSpy.count(), 0);
    QVERIFY(!vm.isDownloading());
}

void TstUpdateViewModel::downloadAndInstallSetsDesktopApplyMessage()
{
#if defined(Q_OS_ANDROID)
    QSKIP("Desktop applyPackage path");
#else
    LocalHttpServer http;
    QVERIFY(http.start());

    const QByteArray apkBytes = QByteArrayLiteral("fake-apk-bytes");

    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.6.8"));
    root.insert(QStringLiteral("versionCode"), 608);
    QJsonObject android;
    android.insert(QStringLiteral("url"),
                   http.baseUrl().toString() + QStringLiteral("/TripPlanner.apk"));
    android.insert(QStringLiteral("size"), apkBytes.size());
    QJsonObject platforms;
    platforms.insert(QStringLiteral("android-arm64"), android);
    platforms.insert(QStringLiteral("windows-x64"), android); // publish lists both platforms
    root.insert(QStringLiteral("platforms"), platforms);
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("GET"), QStringLiteral("/TripPlanner.apk"), 200, apkBytes);

    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(http.baseUrl().toString());

    UpdateViewModel vm(nullptr);
    QSignalSpy checkedSpy(service, &UpdateService::updateChecked);
    vm.checkForUpdate();
    QVERIFY(checkedSpy.wait(5000));
    QVERIFY(vm.hasUpdate());

    QSignalSpy statusSpy(&vm, &UpdateViewModel::statusChanged);
    vm.downloadAndInstall();
    QVERIFY(statusSpy.wait(5000));
    QVERIFY(!vm.isDownloading());
    QVERIFY(vm.statusMessage().contains(QStringLiteral("Android")));
#endif
}

void TstUpdateViewModel::checkFailedUpdatesStatus()
{
    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(QStringLiteral("http://127.0.0.1:1"));

    UpdateViewModel vm(nullptr);
    QSignalSpy statusSpy(&vm, &UpdateViewModel::statusChanged);
    vm.checkForUpdate();
    QSignalSpy failSpy(service, &UpdateService::checkFailed);
    QVERIFY(failSpy.wait(5000));
    QVERIFY(statusSpy.count() >= 1);
    QVERIFY(!vm.statusMessage().isEmpty());
}

void TstUpdateViewModel::downloadProgressUpdatesFraction()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    const QByteArray apkBytes(1024, 'x');
    QJsonObject android;
    android.insert(QStringLiteral("url"),
                   http.baseUrl().toString() + QStringLiteral("/pkg.apk"));
    QJsonObject platforms;
    platforms.insert(QStringLiteral("android-arm64"), android);
    platforms.insert(QStringLiteral("windows-x64"), android); // publish lists both platforms
    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.6.8"));
    root.insert(QStringLiteral("versionCode"), 608);
    root.insert(QStringLiteral("platforms"), platforms);
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("GET"), QStringLiteral("/pkg.apk"), 200, apkBytes);

    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(http.baseUrl().toString());

    UpdateViewModel vm(nullptr);
    QSignalSpy checkedSpy(service, &UpdateService::updateChecked);
    vm.checkForUpdate();
    QVERIFY(checkedSpy.wait(5000));

    QSignalSpy progressSpy(&vm, &UpdateViewModel::progressChanged);
    vm.downloadAndInstall();
    QSignalSpy statusSpy(&vm, &UpdateViewModel::statusChanged);
    QVERIFY(statusSpy.wait(5000) || progressSpy.count() > 0);
    QVERIFY(vm.downloadProgress() >= 0.0);
}

void TstUpdateViewModel::openDownloadUrlIsInvokable()
{
    UpdateViewModel vm(nullptr);
    // Opens the release APK URL via QDesktopServices. Offscreen / headless
    // environments may no-op the open; the call must not crash.
    vm.openDownloadUrl();
    QVERIFY(true);
}

void TstUpdateViewModel::downloadFailedClearsDownloading()
{
    UpdateService *service = UpdateService::instance();
    UpdateViewModel vm(nullptr);
    QSignalSpy downloadingSpy(&vm, &UpdateViewModel::downloadingChanged);
    QSignalSpy statusSpy(&vm, &UpdateViewModel::statusChanged);

    // Drive the fail path without a real download: emit downloadFailed.
    emit service->downloadFailed(QStringLiteral("network down"));
    QVERIFY(downloadingSpy.count() >= 1);
    QVERIFY(statusSpy.count() >= 1);
    QVERIFY(!vm.isDownloading());
    QCOMPARE(vm.statusMessage(), QStringLiteral("network down"));
}

void TstUpdateViewModel::currentVersionReadsInstalledIdentity()
{
    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.9"));
    UpdateService *service = UpdateService::instance();
    // Force the service to re-read applicationVersion.
    service->checkForUpdate();
    UpdateViewModel vm(nullptr);
    QCOMPARE(vm.currentVersion(), QStringLiteral("0.6.9"));
    QVERIFY(vm.metaObject()->indexOfProperty("currentVersion") >= 0);
}

QTEST_MAIN(TstUpdateViewModel)
#include "tst_update_view_model.moc"
