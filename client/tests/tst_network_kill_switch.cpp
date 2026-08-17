// Direct-link CMake assert and the QML Image kill switch.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>

#include "AssetChannel.h"
#include "AssetSession.h"
#include "DayIdentityCache.h"
#include "FakeArtworkTransport.h"
#include "FixtureTrip.h"
#include "ITripRepository.h"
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
    void sessionOwnsIdleRepositoryWhenEnvEmpty();
    void configureFromEnvironmentCopiesTripPick();
    void configureFromEnvironmentDoesNotMoveProcessFixture();
    void captionChannelAliasesChannel();
    void liveAssetsWiresSharedChannels();
    void liveAssetsIdleLookLockKeepsHalifaxManifests();
    void killSwitchNullEngineIsQuiet();
    void remoteImageAbortBeforeFinish();
    void blockedReplyAbortAndReadData();

    void remoteImageReachesError();

private:
    static QString clientRoot();
    static QByteArray readCmake();
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripByIdPath = QStringLiteral("/api/collections/trips/records/trip1");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");

void scriptReply(FakeAssetTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

QJsonObject tripObject()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip1"));
    trip.insert(QStringLiteral("name"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonObject dayObject(const QString &date, const QString &kind,
                      const QString &port, const QString &country, int offset)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("d-") + date);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("port_name"), port);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("esc-scope"));
    day.insert(QStringLiteral("ship_time_offset_min"), offset);
    return day;
}

QByteArray daysListBody(const QJsonArray &items)
{
    QJsonObject list;
    list.insert(QStringLiteral("items"), items);
    list.insert(QStringLiteral("page"), 1);
    list.insert(QStringLiteral("perPage"), 50);
    list.insert(QStringLiteral("totalPages"), 1);
    list.insert(QStringLiteral("totalItems"), items.size());
    return QJsonDocument(list).toJson(QJsonDocument::Compact);
}

void scriptTripByIdHappyPath(FakeAssetTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    scriptReply(fake, QStringLiteral("GET"), kTripByIdPath, 200,
                QJsonDocument(tripObject()).toJson(QJsonDocument::Compact));
    QJsonArray items;
    items.append(dayObject(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                           QStringLiteral("Halifax"), QStringLiteral("Canada"), 360));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, daysListBody(items));
}

void scriptTripByIdEmbarkAndHalifax(FakeAssetTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    scriptReply(fake, QStringLiteral("GET"), kTripByIdPath, 200,
                QJsonDocument(tripObject()).toJson(QJsonDocument::Compact));
    QJsonArray items;
    items.append(dayObject(QStringLiteral("2026-09-26"), QStringLiteral("embark"),
                           QStringLiteral("New York"), QStringLiteral("USA"), 0));
    items.append(dayObject(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                           QStringLiteral("Halifax"), QStringLiteral("Canada"), 360));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, daysListBody(items));
}

QString sessionDaysRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/days/");
}

DayIdentitySnapshot plantedLastGood()
{
    DayIdentitySnapshot snap;
    snap.trip.id = QStringLiteral("trip1");
    snap.trip.ship = QStringLiteral("Norwegian Escape");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    snap.trip.dayCount = 17;
    snap.liveDate = QDate(2026, 10, 12);
    DayIdentityRow row;
    row.id = QStringLiteral("d-2026-10-12");
    row.date = QDate(2026, 10, 12);
    row.kind = QStringLiteral("disembark");
    row.portName = QStringLiteral("Barcelona");
    row.country = QStringLiteral("Spain");
    snap.days.push_back(row);
    return snap;
}

void settle(AssetChannel *channel)
{
    for (int i = 0; i < 400 && channel && channel->hasInFlightRequest(); ++i)
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

} // namespace

void TstNetworkKillSwitch::init()
{
    QStandardPaths::setTestModeEnabled(true);
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");
    TodayViewModel::setSharedChannels(nullptr, nullptr);
    TodayViewModel::setSharedTripRepository(nullptr);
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

void TstNetworkKillSwitch::sessionOwnsIdleRepositoryWhenEnvEmpty()
{
    QVERIFY(DayIdentityCache(sessionDaysRoot()).write(plantedLastGood()));

    FakeAssetTransport fake;
    scriptTripByIdHappyPath(fake);
    AssetSession session(fake);
    QVERIFY(session.tripRepository());
    session.configureFromEnvironment();
    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);
    QCOMPARE(repo->state(), SyncState::Idle);
    QCOMPARE(repo->source(), Source::Fixture);
    QCOMPARE(repo->snapshot().visible.shipShortName, QStringLiteral("Escape"));
    QCOMPARE(repo->snapshot().visible.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(session.channel()->identityState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(session.channel()->token().isEmpty());
}

void TstNetworkKillSwitch::configureFromEnvironmentCopiesTripPick()
{
    qputenv("TP_URL", "http://artwork-channel.test");
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_TRIP_ID", "trip1");
    qputenv("TP_TRIP_RESERVATION", "65851725");
    qputenv("TP_LIVE_DATE", "2026-09-28");

    FakeAssetTransport fake;
    scriptTripByIdHappyPath(fake);
    AssetSession session(fake);
    QVERIFY(session.tripRepository());
    session.configureFromEnvironment();
    settle(session.channel());

    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);
    QCOMPARE(repo->state(), SyncState::Ready);
    QCOMPARE(repo->source(), Source::Live);
    QVERIFY(repo->visibleDay());
    QCOMPARE(repo->visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo->snapshot().visible.liveDate, QDate(2026, 9, 28));
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripByIdPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 0);
    QCOMPARE(session.channel()->password(), QStringLiteral("env-secret"));

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");
}

void TstNetworkKillSwitch::configureFromEnvironmentDoesNotMoveProcessFixture()
{
    FixtureTrip *process = FixtureTrip::instance();
    QVERIFY(process);
    QVERIFY(process->selectDate(QDate(2026, 9, 28)));
    QCOMPARE(process->data().date, QDate(2026, 9, 28));

    qputenv("TP_URL", "http://artwork-channel.test");
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_TRIP_ID", "trip1");
    qputenv("TP_LIVE_DATE", "2026-09-26");

    FakeAssetTransport fake;
    scriptTripByIdEmbarkAndHalifax(fake);
    AssetSession session(fake);
    session.configureFromEnvironment();
    settle(session.channel());

    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);
    QCOMPARE(repo->state(), SyncState::Ready);
    QVERIFY(repo->selectDate(QDate(2026, 9, 26)));
    QVERIFY(repo->visibleDay());
    QCOMPARE(repo->visibleDay()->date, QDate(2026, 9, 26));
    QCOMPARE(process->data().date, QDate(2026, 9, 28));

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_LIVE_DATE");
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
    TodayViewModel::setSharedTripRepository(nullptr);
    delete today;
}

void TstNetworkKillSwitch::liveAssetsIdleLookLockKeepsHalifaxManifests()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    LiveAssets assets;
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.830fb332.webp"));
    QCOMPARE(today->postcardCaption(), QStringLiteral("Lobster boats on the harbor."));
    TodayViewModel::setSharedChannels(nullptr, nullptr);
    TodayViewModel::setSharedTripRepository(nullptr);
    delete today;
}

void TstNetworkKillSwitch::killSwitchNullEngineIsQuiet()
{
    QVERIFY(tpInstallQmlNetworkKillSwitch(nullptr) == nullptr);
}

void TstNetworkKillSwitch::blockedReplyAbortAndReadData()
{
    TpQmlKillSwitch killSwitch;
    QQmlEngine engine;
    killSwitch.reset(tpInstallQmlNetworkKillSwitch(&engine));
    QVERIFY(killSwitch);
    QNetworkAccessManager *nam = killSwitch->create(&engine);
    QVERIFY(nam);
    QNetworkReply *reply = nam->get(QNetworkRequest(
        QUrl(QStringLiteral("http://127.0.0.1:1/blocked"))));
    QVERIFY(reply);
    QVERIFY(!reply->isFinished());
    QCOMPARE(reply->read(8), QByteArray());
    reply->abort();
    QVERIFY(reply->isFinished());
    reply->abort();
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
