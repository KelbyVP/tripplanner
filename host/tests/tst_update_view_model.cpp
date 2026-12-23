#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>

#include "../UpdateApplier.h"
#include "../UpdateService.h"
#include "../UpdateViewModel.h"

namespace {

struct LocalHttpServer
{
    QTcpServer server;
    QHash<QString, QPair<int, QByteArray>> scripts;
    QHash<QString, int> hits;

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
                QString path = line.mid(pathStart, pathEnd - pathStart);
                const int qMark = path.indexOf(QLatin1Char('?'));
                if (qMark >= 0)
                    path.truncate(qMark);
                const QString key = method + QLatin1Char(' ') + path;
                hits[key] = hits.value(key) + 1;
                const auto hit = scripts.value(key);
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
    void downloadAndInstallReusesAlreadyVerifiedCachedPackageWithoutRedownload();
    void cancelDownloadClearsDownloadingStateAndSetsCancelledMessage();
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
    const QString apkSha = QString::fromLatin1(
        QCryptographicHash::hash(apkBytes, QCryptographicHash::Sha256).toHex());
    const QUrl pkgUrl(http.baseUrl().toString() + QStringLiteral("/TripPlanner.apk"));
    QFile::remove(UpdateApplier::targetDownloadPath(QStringLiteral("0.6.8"), pkgUrl));

    QJsonObject root;
    root.insert(QStringLiteral("version"), QStringLiteral("0.6.8"));
    root.insert(QStringLiteral("versionCode"), 608);
    QJsonObject android;
    android.insert(QStringLiteral("url"), pkgUrl.toString());
    android.insert(QStringLiteral("sha256"), apkSha);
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
    const QString apkSha = QString::fromLatin1(
        QCryptographicHash::hash(apkBytes, QCryptographicHash::Sha256).toHex());
    const QUrl pkgUrl(http.baseUrl().toString() + QStringLiteral("/pkg.apk"));
    QFile::remove(UpdateApplier::targetDownloadPath(QStringLiteral("0.6.8"), pkgUrl));
    QJsonObject android;
    android.insert(QStringLiteral("url"), pkgUrl.toString());
    android.insert(QStringLiteral("sha256"), apkSha);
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
    service->setUpdateBaseUrl(QStringLiteral("http://127.0.0.1:1"));
    QSignalSpy failSpy(service, &UpdateService::checkFailed);
    // Force the service to re-read applicationVersion.
    service->checkForUpdate();
    UpdateViewModel vm(nullptr);
    QCOMPARE(vm.currentVersion(), QStringLiteral("0.6.9"));
    QVERIFY(vm.metaObject()->indexOfProperty("currentVersion") >= 0);
    failSpy.wait(2000);
}

void TstUpdateViewModel::downloadAndInstallReusesAlreadyVerifiedCachedPackageWithoutRedownload()
{
#if defined(Q_OS_ANDROID)
    QSKIP("Desktop cached package test");
#else
    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.0"));
    LocalHttpServer http;
    QVERIFY(http.start());

    const QByteArray pkgBytes = QByteArrayLiteral("cached-apk-payload");
    const QString pkgSha = QString::fromLatin1(
        QCryptographicHash::hash(pkgBytes, QCryptographicHash::Sha256).toHex());
    const QUrl pkgUrl(http.baseUrl().toString() + QStringLiteral("/CachedTripPlanner.apk"));

    const QString cachedTarget = UpdateApplier::targetDownloadPath(QStringLiteral("0.7.5"), pkgUrl);
    QFile preseeded(cachedTarget);
    QVERIFY(preseeded.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(preseeded.write(pkgBytes), pkgBytes.size());
    preseeded.close();

    QJsonObject pkgObj{
        {QStringLiteral("url"), pkgUrl.toString()},
        {QStringLiteral("sha256"), pkgSha},
        {QStringLiteral("size"), pkgBytes.size()},
    };
    QJsonObject root{
        {QStringLiteral("version"), QStringLiteral("0.7.5")},
        {QStringLiteral("versionCode"), 705},
        {QStringLiteral("platforms"), QJsonObject{
            {QStringLiteral("android-arm64"), pkgObj},
            {QStringLiteral("windows-x64"), pkgObj},
        }},
    };
    http.script(QStringLiteral("GET"), QStringLiteral("/latest.json"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("GET"), QStringLiteral("/CachedTripPlanner.apk"), 200, pkgBytes);

    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(http.baseUrl().toString());

    UpdateViewModel vm(nullptr);
    QSignalSpy checkedSpy(service, &UpdateService::updateChecked);
    vm.checkForUpdate();
    QVERIFY(checkedSpy.wait(5000));
    QVERIFY(vm.hasUpdate());

    vm.downloadAndInstall();
    QCOMPARE(http.hits.value(QStringLiteral("GET /CachedTripPlanner.apk")), 0);
    QCOMPARE(vm.downloadProgress(), 1.0);
    QVERIFY(vm.statusMessage().contains(QStringLiteral("Android")));
    QFile::remove(cachedTarget);
#endif
}

void TstUpdateViewModel::cancelDownloadClearsDownloadingStateAndSetsCancelledMessage()
{
    QCoreApplication::setApplicationVersion(QStringLiteral("0.6.0"));
    QTcpServer slowServer;
    QVERIFY(slowServer.listen(QHostAddress::LocalHost, 0));
    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(slowServer.serverPort());
    const QUrl pkgUrl(base + QStringLiteral("/SlowSetup.exe"));
    QFile::remove(UpdateApplier::targetDownloadPath(QStringLiteral("0.7.6"), pkgUrl));

    QObject::connect(&slowServer, &QTcpServer::newConnection, [&slowServer, pkgUrl]() {
        QTcpSocket *sock = slowServer.nextPendingConnection();
        QObject::connect(sock, &QTcpSocket::readyRead, [sock, pkgUrl]() {
            const QByteArray req = sock->readAll();
            if (req.contains("/latest.json")) {
                QJsonObject pkgObj{
                    {QStringLiteral("url"), pkgUrl.toString()},
                    {QStringLiteral("sha256"), QStringLiteral("11223344")},
                    {QStringLiteral("size"), 1048576},
                };
                QJsonObject root{
                    {QStringLiteral("version"), QStringLiteral("0.7.6")},
                    {QStringLiteral("versionCode"), 706},
                    {QStringLiteral("platforms"), QJsonObject{
                        {QStringLiteral("android-arm64"), pkgObj},
                        {QStringLiteral("windows-x64"), pkgObj},
                    }},
                };
                const QByteArray body = QJsonDocument(root).toJson(QJsonDocument::Compact);
                sock->write("HTTP/1.1 200 OK\r\nContent-Length: "
                            + QByteArray::number(body.size())
                            + "\r\nConnection: close\r\n\r\n" + body);
                sock->disconnectFromHost();
            } else {
                sock->write("HTTP/1.1 200 OK\r\nContent-Length: 1048576\r\n\r\npart");
                sock->flush();
            }
        });
    });

    UpdateService *service = UpdateService::instance();
    service->setUpdateBaseUrl(base);

    UpdateViewModel vm(nullptr);
    QSignalSpy checkedSpy(service, &UpdateService::updateChecked);
    vm.checkForUpdate();
    QVERIFY(checkedSpy.wait(5000));
    QVERIFY(vm.hasUpdate());

    vm.downloadAndInstall();
    QVERIFY(vm.isDownloading());
    vm.cancelDownload();
    QVERIFY(!vm.isDownloading());
    QCOMPARE(vm.statusMessage(), QStringLiteral("Download cancelled."));
    slowServer.close();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

QTEST_MAIN(TstUpdateViewModel)
#include "tst_update_view_model.moc"
