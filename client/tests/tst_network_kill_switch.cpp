// Direct-link CMake assert and the QML Image kill switch.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHostAddress>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>

#include "AssetChannel.h"
#include "AssetSession.h"
#include "FakeArtworkTransport.h"
#include "LiveAssets.h"
#include "QmlNetworkKillSwitch.h"
#include "TodayViewModel.h"

class TstNetworkKillSwitch : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void coreDeclaresNoDirectNetworkLink();
    void domainDeclaresNoDirectNetworkLink();
    void networkTargetDeclaresTheNetworkLink();
    void cmakeAssertsDirectLinksOnly();
    void todayCreateDoesNotNameTheSession();

    void envEmailOverrideStaysIdleWhenUrlAndPasswordUnset();
    void configureFromEnvironmentCopiesUrlAndPassword();
    void captionChannelAliasesChannel();
    void liveAssetsWiresSharedChannels();
    void killSwitchNullEngineIsQuiet();
    void remoteImageAbortBeforeFinish();

    void remoteImageReachesError();

private:
    static QString clientRoot();
    static QByteArray readCmake();
};

void TstNetworkKillSwitch::init()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    TodayViewModel::setSharedChannels(nullptr, nullptr);
}

QString TstNetworkKillSwitch::clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

QByteArray TstNetworkKillSwitch::readCmake()
{
    QFile f(QDir(clientRoot()).filePath(QStringLiteral("CMakeLists.txt")));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

void TstNetworkKillSwitch::coreDeclaresNoDirectNetworkLink()
{
    const QByteArray text = readCmake();
    QVERIFY(!text.isEmpty());
    const QRegularExpression coreNet(
        QStringLiteral("target_link_libraries\\s*\\(\\s*TripPlannerCore[^)]*Qt6::Network"));
    QVERIFY2(!coreNet.match(QString::fromUtf8(text)).hasMatch(),
             "TripPlannerCore must not declare a direct Qt6::Network link");
}

void TstNetworkKillSwitch::domainDeclaresNoDirectNetworkLink()
{
    const QByteArray text = readCmake();
    QVERIFY(text.contains("TripPlannerDomain"));
    const QRegularExpression domainNet(
        QStringLiteral("target_link_libraries\\s*\\(\\s*TripPlannerDomain[^)]*Qt6::Network"));
    QVERIFY2(!domainNet.match(QString::fromUtf8(text)).hasMatch(),
             "TripPlannerDomain must not declare a direct Qt6::Network link");
}

void TstNetworkKillSwitch::networkTargetDeclaresTheNetworkLink()
{
    const QByteArray text = readCmake();
    QVERIFY2(text.contains("TripPlannerNetwork"),
             "TripPlannerNetwork target is missing");
    QVERIFY2(text.contains("src/network/"),
             "TripPlannerNetwork sources must live under src/network/");
    const QRegularExpression netLink(
        QStringLiteral("target_link_libraries\\s*\\(\\s*TripPlannerNetwork[^)]*Qt6::Network"));
    QVERIFY2(netLink.match(QString::fromUtf8(text)).hasMatch(),
             "TripPlannerNetwork must declare Qt6::Network");
}

void TstNetworkKillSwitch::cmakeAssertsDirectLinksOnly()
{
    const QByteArray text = readCmake();
    QVERIFY2(text.contains("LINK_LIBRARIES"),
             "CMake must inspect LINK_LIBRARIES");
    QVERIFY2(text.contains("INTERFACE_LINK_LIBRARIES"),
             "CMake must inspect INTERFACE_LINK_LIBRARIES");
    QVERIFY2(!text.contains("INTERFACE_LINK_LIBRARIES_DIRECT"),
             "do not invent a CMake property");
}

void TstNetworkKillSwitch::todayCreateDoesNotNameTheSession()
{
    QFile f(QDir(clientRoot()).filePath(QStringLiteral("src/TodayViewModel.cpp")));
    QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString src = QString::fromUtf8(f.readAll());
    QVERIFY(!src.contains(QStringLiteral("ArtworkSession")));
    QVERIFY(!src.contains(QStringLiteral("AssetSession")));
    QVERIFY(!src.contains(QStringLiteral("QNetworkAssetTransport")));
}

void TstNetworkKillSwitch::envEmailOverrideStaysIdleWhenUrlAndPasswordUnset()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qputenv("TP_ARTWORK_EMAIL", "override@tripplanner.local");

    FakeAssetTransport fake;
    AssetSession session(fake);
    session.configureFromEnvironment();
    QVERIFY(session.channel());
    QCOMPARE(session.channel()->password(), QString());
    session.channel()->ensurePostcard();
    QCOMPARE(session.channel()->artworkState(), QStringLiteral("idle"));
    QCOMPARE(session.channel()->token(), QString());

    qunsetenv("TP_ARTWORK_EMAIL");
}

void TstNetworkKillSwitch::configureFromEnvironmentCopiesUrlAndPassword()
{
    qputenv("TP_URL", "http://artwork-channel.test");
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");

    FakeAssetTransport fake;
    AssetSession session(fake);
    session.configureFromEnvironment();
    QVERIFY(session.channel());
    QCOMPARE(session.channel()->password(), QStringLiteral("env-secret"));

    session.channel()->ensurePostcard();
    QCOMPARE(session.channel()->password(), QStringLiteral("env-secret"));
    QVERIFY(!session.channel()->password().isEmpty());

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
}

void TstNetworkKillSwitch::captionChannelAliasesChannel()
{
    FakeAssetTransport fake;
    AssetSession session(fake);
    QCOMPARE(session.captionChannel(), session.channel());
}

void TstNetworkKillSwitch::liveAssetsWiresSharedChannels()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    LiveAssets assets;
    QVERIFY(assets.session.channel());
    QCOMPARE(assets.session.captionChannel(), assets.session.channel());
    QCOMPARE(assets.session.channel()->password(), QString());
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    today->setArtworkState(QStringLiteral("failed"));
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    TodayViewModel::setSharedChannels(nullptr, nullptr);
    delete today;
}

void TstNetworkKillSwitch::killSwitchNullEngineIsQuiet()
{
    QVERIFY(tpInstallQmlNetworkKillSwitch(nullptr) == nullptr);
}

void TstNetworkKillSwitch::remoteImageAbortBeforeFinish()
{
    TpQmlKillSwitch killSwitch;
    QQmlEngine engine;
    killSwitch.reset(tpInstallQmlNetworkKillSwitch(&engine));
    QQmlComponent component(&engine);
    component.setData(
        QByteArrayLiteral("import QtQuick\nImage { source: \"http://127.0.0.1:1/x.webp\" }\n"),
        QUrl(QStringLiteral("qrc:/kill-switch-abort.qml")));
    QVERIFY2(!component.isError(), qPrintable(component.errorString()));
    QObject *obj = component.create();
    QVERIFY(obj);
    delete obj;
}

void TstNetworkKillSwitch::remoteImageReachesError()
{
    QFile plate(QDir(clientRoot()).filePath(
        QStringLiteral("assets/placeholders/plate_port.webp")));
    QVERIFY(plate.open(QIODevice::ReadOnly));
    const QByteArray body = plate.readAll();
    QVERIFY(!body.isEmpty());

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QObject::connect(&server, &QTcpServer::newConnection, [&]() {
        QTcpSocket *sock = server.nextPendingConnection();
        QObject::connect(sock, &QTcpSocket::readyRead, [sock, body]() {
            const QByteArray header =
                QByteArrayLiteral("HTTP/1.1 200 OK\r\nContent-Type: image/webp\r\nContent-Length: ")
                + QByteArray::number(body.size())
                + QByteArrayLiteral("\r\nConnection: close\r\n\r\n");
            sock->write(header);
            sock->write(body);
            sock->disconnectFromHost();
        });
    });

    const QByteArray url =
        QByteArrayLiteral("http://127.0.0.1:")
        + QByteArray::number(server.serverPort())
        + QByteArrayLiteral("/plate.webp");

    TpQmlKillSwitch killSwitch;
    QQmlEngine engine;
    killSwitch.reset(tpInstallQmlNetworkKillSwitch(&engine));
    QQmlComponent component(&engine);
    component.setData(
        QByteArrayLiteral("import QtQuick\nImage { source: \"") + url + QByteArrayLiteral("\" }\n"),
        QUrl(QStringLiteral("qrc:/kill-switch.qml")));
    QVERIFY2(!component.isError(), qPrintable(component.errorString()));
    QScopedPointer<QObject> obj(component.create());
    QVERIFY(obj);
    // Image.Error. The server would serve a valid plate if the factory leaked.
    QTRY_COMPARE(obj->property("status").toInt(), 3);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TstNetworkKillSwitch tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_network_kill_switch.moc"
