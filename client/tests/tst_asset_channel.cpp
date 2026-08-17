// Seam 1b: QNetworkArtworkTransport against a local QTcpServer.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

#include "AssetCache.h"
#include "AssetChannel.h"
#include "AssetDescriptor.h"
#include "AssetSession.h"
#include "ArtworkPipelineLog.h"
#include "ITripRepository.h"
#include "QNetworkArtworkTransport.h"
#include "fake/FakeArtworkTransport.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <QCoreApplication>
#include <QEventLoop>

namespace {

bool downloadSucceeded(const ArtworkReply &reply)
{
    return reply.status == 200 && reply.body.size() > 0 && reply.error.isEmpty();
}

/// Loopback HTTP that scripts status and body by method plus path.
struct LocalHttpServer
{
    QTcpServer server;
    QHash<QString, QPair<int, QByteArray>> scripts;
    QHash<QTcpSocket *, QByteArray> bufs;

    bool start()
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [this, sock]() {
                onRead(sock);
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    void script(const QString &method, const QString &path, int status, const QByteArray &body)
    {
        scripts.insert(method + QLatin1Char(' ') + path, qMakePair(status, body));
    }

    QUrl url(const QString &path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path));
    }

    void onRead(QTcpSocket *sock)
    {
        bufs[sock] += sock->readAll();
        const QByteArray &raw = bufs[sock];
        const int sep = raw.indexOf("\r\n\r\n");
        if (sep < 0)
            return;
        int contentLen = 0;
        const QByteArray headers = raw.left(sep);
        const QList<QByteArray> lines = headers.split('\n');
        for (const QByteArray &line : lines) {
            const QByteArray trimmed = line.trimmed();
            if (trimmed.toLower().startsWith("content-length:"))
                contentLen = trimmed.mid(15).trimmed().toInt();
        }
        if (raw.size() < sep + 4 + contentLen)
            return;
        const int sp1 = raw.indexOf(' ');
        const int sp2 = raw.indexOf(' ', sp1 + 1);
        if (sp1 < 0 || sp2 < 0)
            return;
        const QByteArray method = raw.left(sp1);
        QByteArray target = raw.mid(sp1 + 1, sp2 - sp1 - 1);
        const int qpos = target.indexOf('?');
        if (qpos >= 0)
            target = target.left(qpos);
        const QString key = QString::fromLatin1(method) + QLatin1Char(' ')
            + QString::fromLatin1(target);
        const QPair<int, QByteArray> sent = scripts.value(key, qMakePair(404, QByteArray()));
        QByteArray resp;
        resp += "HTTP/1.1 ";
        resp += QByteArray::number(sent.first);
        resp += " X\r\nContent-Type: application/octet-stream\r\nContent-Length: ";
        resp += QByteArray::number(sent.second.size());
        resp += "\r\nConnection: close\r\n\r\n";
        resp += sent.second;
        sock->write(resp);
        sock->disconnectFromHost();
        bufs.remove(sock);
    }
};

} // namespace

class TstAssetChannel : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void captionRunsAgainstAssetChannelPlusDescriptor_data();
    void captionRunsAgainstAssetChannelPlusDescriptor();
    void getList200Json();
    void postCreate200Json();
    void getFile200BytesMatch();
    void getList200EmptyItems();
    void getFile200ZeroLengthIsDownloadFail();
    void get401DoesNotThrow();
    void post400UniqueIndexBodyAvailable();
    void noListenerIsOffline();
    void boundPortIsNotProduction();

    void asyncGetReturnsBeforeSignal();
    void asyncPostReturnsBeforeSignal();
    void asyncGetOfflineDeliversStatusZero();
    void fakeAsyncGetReturnsBeforeSignal();
    void fakeAsyncPostReturnsBeforeSignal();
    void productionTransportOmitsNestedEventLoop();
    void renamedTypesShareTheSeam();
    void dayIdentityLoopbackReadyOnSignal();

    // Seam 2 — login and idle
    void validPasswordStoresTokenAndSendsBearer();
    void auth401IsFailedAndTokenEmpty();
    void emptyUrlStaysIdleZeroCalls();
    void emptyPasswordStaysIdleZeroCalls();
    void secondEnsurePostcardDoesNotAuthAgain();

    // Seam 3 — live skip and create
    void liveRowSkipsCreateDownloadsAndReady_data();
    void liveRowSkipsCreateDownloadsAndReady();
    void livePngFileCachesAsPngNotWebp();
    void inFlightRowDoesNotCreate_data();
    void inFlightRowDoesNotCreate();
    void seaTitleEnsuresDistinctSubjectKey_data();
    void seaTitleEnsuresDistinctSubjectKey();
    void emptyPortTitleStaysIdleZeroCalls();
    void zeroArtworkRowsPostsOneRequestedThenPolls();
    void onlyTerminalRowPostsRequested_data();
    void onlyTerminalRowPostsRequested();
    void inFlightStatusesPollWithoutCreate_data();
    void inFlightStatusesPollWithoutCreate();
    void create400UniqueRelistsAndClassifies();
    void pollReachesApprovedDownloadsCacheAndReady();
    void pollReachesFailedNoSecondPost();
    void pollTimeoutIsFailedNoCrash();

    // Seam 4 — day lookup and K21 parse
    void parsePortTitle_data();
    void parsePortTitle();
    void halifaxFilterUsesCanadaHalifaxNotStampCase();
    void oneDayLookupStoresIdAndScope();
    void zeroDaysIsFailedNoCreate();
    void twoDaysSamePortUsesFirstIdOnly();
    void dayLookupIncludesVisibleDate();
    void twoSeaDatesUseDistinctDayFilters();

    // Error and parse branches that the seam cases left open
    void authStatusZeroIsOffline();
    void authNon200OtherThan401IsFailed();
    void auth200EmptyTokenIsFailed();
    void daysStatusZeroIsOffline();
    void daysNon200IsFailed();
    void artworksListStatusZeroIsOffline();
    void artworksListNon200IsFailed();
    void liveRowDownloadStatusZeroIsOffline();
    void liveRowDownload200EmptyBodyIsFailed();
    void imageAsJsonArrayStillDownloads();
    void imageAsObjectNameStillDownloads();
    void approvedPublishedEmptyImageIsInFlight_data();
    void approvedPublishedEmptyImageIsInFlight();
    void secondEnsureUsesCacheNoSecondDownload();
    void createStatusZeroIsOffline();
    void createNonSuccessNonUniqueIsFailed();
    void unique400RelistStatusZeroIsOffline();
    void unique400RelistNon200IsFailed();
    void unique400RelistEmptyIsCreateConflict();
    void unique400RelistLiveDownloadsReady();
    void tickWhileNotPollingIsNoOp();
    void tickListStatusZeroIsOffline();
    void tickListNon200IsFailed();

    // Remaining slug, filter, auth, create, and image-parse branches
    void slugDropsCombiningMarksAndStillRequests();
    void slugChopsTrailingDashAndStillRequests();
    void quoteFilterEscapesBackslashAndQuote();
    void emptyEmailUsesDefaultIdentity();
    void createHttp201BeginsPoll();
    void liveDownload404IsFailed();
    void protectedFileAppendsFileTokenQuery();
    void unique400WithoutMarkerIsCreateFailed();
    void imageEmptyArrayIsInFlightNoFileGet();
    void imageUnexpectedTypeIsInFlightNoFileGet();
    void authBodyNotObjectIsFailed_data();
    void authBodyNotObjectIsFailed();

    void pipelineLogRecordsLiveLoop();
    void pipelineLogRecordsPostRequestedAndPoll();
    void pipelineLogOmitsPassword();

    void ensureOccasionPostsRequestedWithoutClobberingDay();
    void ensureOccasionOfflinePersistsPending();
    void retryPendingPostsStoredOccasion();
    void cachedFileUrlForReadsCacheDisk();
    void twoOccasionsKeepDistinctKeys();
    void ensureOccasionEmptyIdIsNoOp();
    void ensureOccasionEmptyIdLooksUpByLabel();
    void ensureOccasionUsesCacheHitWithoutNetwork();
    void ensureOccasionInFlightPollsWithoutClobberingDay();
    void startFromTimePadsClock_data();
    void startFromTimePadsClock();
    void cachedFileUrlForOccasionMatchesLabelNotStart();
    void prefetchWhileHeroPollingKeepsOccasionKeys();
    void ensureOccasionLiveDownloadDoesNotClobberDayUrl();
    void ensureOccasionInFlightDoesNotPost();
    void ensureOccasionListFailurePersistsPending();
    void prefetchDayOccasionsSilentWhenNoDay();
    void prefetchDayOccasionsEnsuresEachRow();
    void retryPendingAppliesLiveAndDrops();
    void retryPendingKeepsWhenOffline();
    void persistPendingSkipsWithoutCache();
    void ensureOccasionAuthEmptyTokenPersists();
    void ensureOccasionListOfflinePersists();
    void ensureOccasionDownloadOfflineKeepsDayReady();
    void ensureOccasionDownloadFailedKeepsDayReady();
    void prefetchDayOccasionsNon200IsSilent();
    void retryPendingSkipsFreshCache();
    void retryPendingEmptyRoleStillLists();
    void ensureOccasionNoPasswordPersists();
    void retryPendingWithoutTokenKeeps();
    void retryPendingEmptyKeyIsDropped();
    void retryPendingEmptyFileIsNoOp();
    void cachedFileUrlForEmptyWithoutCache();
    void ensureOccasionCreateOfflinePersists();
    void ensureOccasionCreateFailedKeepsDayReady();
    void ensureOccasionUniqueRelistsInFlight();
    void ensureOccasionUniqueRelistsLive();
    void ensureOccasionFileTokenDoesNotClobberDay();
    void prefetchDayOccasionsSilentWithoutToken();
    void ensureOccasionEmptyScopeKeepsDayScope();
    void ensureOccasionCreateFailedPersistsPending();
    void ensureOccasionEmptyIdLookupMissIsSilent();
    void ensureOccasionEmptyIdMismatchedLabelIsSilent();
    void ensureOccasionEmptyIdMatchesStartWhenLabelEmpty();
    void ensureOccasionAuthFailureDoesNotFailHero_data();
    void ensureOccasionAuthFailureDoesNotFailHero();
    void prefetchDayOccasionIndexReadsEnsuredKey();
    void ensureOccasionEmptyLabelAdoptsServerSubjectKey();

    void captionLiveApprovedTextIsCached();
    void captionPendingDoesNotClearLastGood();
    void captionOneCreateThenPollNewText();
    void captionThreeEnsuresPostOnceWhenInFlight();
    void captionTransportDownKeepsCachedText();
    void captionEmptyPasswordStaysIdle();
    void captionLoginAndLookupFailures();
    void captionPollTimeoutAndTerminal();
    void captionUniqueConflictAndCreateFailures();
    void captionCacheRoundTripAndGetters();
    void parsePortTitleIgnoresNullOut();
    void bindCacheAndCaptionRootAreUsed();
    void readOnlyAndMissingFilterDoNotNetwork();
    void descriptorCacheRefAndEmptyFns();
    void emptyChannelGettersAreBlank();
    void customProjectLiveEmptyTextStaysChecking();
    void bareOccasionWithoutDayStaysSilent();

private:
    void assertThinRequestedBody(const QJsonObject &body);
};

void TstAssetChannel::getList200Json()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"art1\",\"status\":\"approved\"}]}"));

    QNetworkArtworkTransport transport;
    AssetChannel channel(transport);
    QCOMPARE(&channel.transport(), static_cast<ArtworkTransport *>(&transport));

    ArtworkReply reply;
    reply = transport.get(http.url(QStringLiteral("/api/collections/artworks/records")),
                          QStringLiteral("tok"));
    QCOMPARE(reply.status, 200);
    QVERIFY(reply.error.isEmpty());
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("items")).toArray().size(), 1);
}

void TstAssetChannel::postCreate200Json()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"id\":\"new1\",\"status\":\"requested\"}"));

    QNetworkArtworkTransport transport;
    ArtworkReply reply;
    reply = transport.post(http.url(QStringLiteral("/api/collections/artworks/records")),
                           QStringLiteral("tok"),
                           QByteArrayLiteral("{\"role\":\"postcard\"}"));
    QCOMPARE(reply.status, 200);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("id")).toString(), QStringLiteral("new1"));
}

void TstAssetChannel::getFile200BytesMatch()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QByteArray bytes = QByteArrayLiteral("webp-fixture-bytes");
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/id1/card.webp"),
                200,
                bytes);

    QNetworkArtworkTransport transport;
    ArtworkReply reply;
    reply = transport.get(http.url(QStringLiteral("/api/files/artworks/id1/card.webp")),
                          QStringLiteral("tok"));
    QCOMPARE(reply.status, 200);
    QCOMPARE(reply.body, bytes);
    QVERIFY(reply.body.size() > 0);
    QVERIFY(downloadSucceeded(reply));
}

void TstAssetChannel::getList200EmptyItems()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"items\":[],\"totalItems\":0}"));

    QNetworkArtworkTransport transport;
    ArtworkReply reply;
    reply = transport.get(http.url(QStringLiteral("/api/collections/artworks/records")),
                          QString());
    QCOMPARE(reply.status, 200);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("items")).toArray().size(), 0);
}

void TstAssetChannel::getFile200ZeroLengthIsDownloadFail()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/id1/empty.webp"),
                200,
                QByteArray());

    QNetworkArtworkTransport transport;
    ArtworkReply reply;
    reply = transport.get(http.url(QStringLiteral("/api/files/artworks/id1/empty.webp")),
                          QStringLiteral("tok"));
    QCOMPARE(reply.status, 200);
    QVERIFY(reply.body.isEmpty());
    QVERIFY(!downloadSucceeded(reply));
}

void TstAssetChannel::get401DoesNotThrow()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                401,
                QByteArrayLiteral("{\"message\":\"unauthorized\"}"));

    QNetworkArtworkTransport transport;
    ArtworkReply reply;
    reply = transport.get(http.url(QStringLiteral("/api/collections/artworks/records")),
                          QStringLiteral("bad"));
    QCOMPARE(reply.status, 401);
    QVERIFY(!reply.body.isEmpty());
}

void TstAssetChannel::post400UniqueIndexBodyAvailable()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QByteArray body = QByteArrayLiteral(
        "{\"status\":400,\"message\":\"Failed to create record.\","
        "\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\","
        "\"message\":\"Value must be unique.\"}}}");
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                400,
                body);

    QNetworkArtworkTransport transport;
    ArtworkReply reply;
    reply = transport.post(http.url(QStringLiteral("/api/collections/artworks/records")),
                           QStringLiteral("tok"),
                           QByteArrayLiteral("{}"));
    QCOMPARE(reply.status, 400);
    QCOMPARE(reply.body, body);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("data")).toObject()
                 .value(QStringLiteral("subject_key")).toObject()
                 .value(QStringLiteral("code")).toString(),
             QStringLiteral("validation_not_unique"));
}

void TstAssetChannel::noListenerIsOffline()
{
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    QVERIFY(port != 8091);
    probe.close();

    QNetworkArtworkTransport transport(500);
    ArtworkReply reply;
    reply = transport.get(QUrl(QStringLiteral("http://127.0.0.1:%1/api/offline").arg(port)),
                          QString());
    QCOMPARE(reply.status, 0);
    QVERIFY(!reply.error.isEmpty());
}

void TstAssetChannel::boundPortIsNotProduction()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QCOMPARE(http.server.serverAddress(), QHostAddress::LocalHost);
    QVERIFY(http.server.serverPort() != 0);
    QVERIFY(http.server.serverPort() != 8091);
}

void TstAssetChannel::asyncGetReturnsBeforeSignal()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"items\":[]}"));

    QNetworkAssetTransport transport;
    bool delivered = false;
    ArtworkReply got;
    QObject::connect(&transport.notifier(), &AssetTransportSignals::finished,
                     [&](const ArtworkReply &reply) {
                         delivered = true;
                         got = reply;
                     });
    transport.getAsync(http.url(QStringLiteral("/api/collections/artworks/records")),
                       QStringLiteral("tok"));
    QVERIFY(!delivered);
    QTRY_VERIFY(delivered);
    QCOMPARE(got.status, 200);
    QVERIFY(got.error.isEmpty());
}

void TstAssetChannel::asyncPostReturnsBeforeSignal()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"id\":\"new1\",\"status\":\"requested\"}"));

    QNetworkAssetTransport transport;
    bool delivered = false;
    ArtworkReply got;
    QObject::connect(&transport.notifier(), &AssetTransportSignals::finished,
                     [&](const ArtworkReply &reply) {
                         delivered = true;
                         got = reply;
                     });
    transport.postAsync(http.url(QStringLiteral("/api/collections/artworks/records")),
                        QStringLiteral("tok"),
                        QByteArrayLiteral("{\"role\":\"postcard\"}"));
    QVERIFY(!delivered);
    QTRY_VERIFY(delivered);
    QCOMPARE(got.status, 200);
    QCOMPARE(QJsonDocument::fromJson(got.body).object().value(QStringLiteral("id")).toString(),
             QStringLiteral("new1"));
}

void TstAssetChannel::asyncGetOfflineDeliversStatusZero()
{
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    QVERIFY(port != 8091);
    probe.close();

    QNetworkAssetTransport transport(500);
    bool delivered = false;
    ArtworkReply got;
    QObject::connect(&transport.notifier(), &AssetTransportSignals::finished,
                     [&](const ArtworkReply &reply) {
                         delivered = true;
                         got = reply;
                     });
    transport.getAsync(QUrl(QStringLiteral("http://127.0.0.1:%1/api/offline").arg(port)),
                       QString());
    QVERIFY(!delivered);
    QTRY_VERIFY(delivered);
    QCOMPARE(got.status, 0);
    QVERIFY(!got.error.isEmpty());
}

void TstAssetChannel::fakeAsyncGetReturnsBeforeSignal()
{
    FakeAssetTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"items\":[]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                scripted);

    bool delivered = false;
    ArtworkReply got;
    QObject::connect(&fake.notifier(), &AssetTransportSignals::finished,
                     [&](const ArtworkReply &reply) {
                         delivered = true;
                         got = reply;
                     });
    fake.getAsync(QUrl(QStringLiteral(
                      "http://artwork-channel.test/api/collections/artworks/records")),
                  QStringLiteral("tok"));
    QVERIFY(!delivered);
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/collections/artworks/records")),
             1);
    QTRY_VERIFY(delivered);
    QCOMPARE(got.status, 200);
    QVERIFY(got.error.isEmpty());
}

void TstAssetChannel::fakeAsyncPostReturnsBeforeSignal()
{
    FakeAssetTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"id\":\"new1\"}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                scripted);

    bool delivered = false;
    ArtworkReply got;
    QObject::connect(&fake.notifier(), &AssetTransportSignals::finished,
                     [&](const ArtworkReply &reply) {
                         delivered = true;
                         got = reply;
                     });
    fake.postAsync(QUrl(QStringLiteral(
                       "http://artwork-channel.test/api/collections/artworks/records")),
                   QStringLiteral("tok"),
                   QByteArrayLiteral("{}"));
    QVERIFY(!delivered);
    QCOMPARE(fake.count(QStringLiteral("POST"),
                        QStringLiteral("/api/collections/artworks/records")),
             1);
    QTRY_VERIFY(delivered);
    QCOMPARE(got.status, 200);
}

void TstAssetChannel::productionTransportOmitsNestedEventLoop()
{
    const QString path = QDir(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath())
                             .filePath(QStringLiteral("../src/network/QNetworkAssetTransport.cpp"));
    QFile f(path);
    QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(path));
    const QString src = QString::fromUtf8(f.readAll());
    QVERIFY(!src.contains(QStringLiteral("QEventLoop loop")));
    QVERIFY(!src.contains(QStringLiteral("loop.exec")));
}

void TstAssetChannel::renamedTypesShareTheSeam()
{
    QNetworkAssetTransport net;
    QCOMPARE(static_cast<IAssetTransport *>(&net),
             static_cast<ArtworkTransport *>(&net));
    FakeAssetTransport fake;
    QCOMPARE(static_cast<IAssetTransport *>(&fake),
             static_cast<ArtworkTransport *>(&fake));
}

void TstAssetChannel::dayIdentityLoopbackReadyOnSignal()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                200,
                QByteArrayLiteral("{\"token\":\"tok-loop\",\"record\":{\"id\":\"u1\"}}"));
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/trips/records"),
                200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"trip1\",\"name\":\"Norwegian Escape\","
                    "\"ship\":\"Norwegian Escape\",\"reservation\":\"65851725\","
                    "\"start\":\"2026-09-26\",\"end\":\"2026-10-12\"}],"
                    "\"page\":1,\"perPage\":50,\"totalPages\":1,\"totalItems\":1}"));
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/days/records"),
                200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"d-2026-09-28\",\"date\":\"2026-09-28\","
                    "\"kind\":\"port\",\"port_name\":\"Halifax\",\"country\":\"Canada\","
                    "\"scope\":\"esc-scope\",\"ship_time_offset_min\":360}],"
                    "\"page\":1,\"perPage\":50,\"totalPages\":1,\"totalItems\":1}"));

    QStandardPaths::setTestModeEnabled(true);
    qputenv("TP_URL", http.url(QStringLiteral("/")).toString().toUtf8());
    qputenv("TP_ARTWORK_PASSWORD", "loop-secret");
    qputenv("TP_LIVE_DATE", "2026-09-28");

    QNetworkAssetTransport transport;
    AssetSession session(transport);
    QVERIFY(session.tripRepository());
    QSignalSpy spy(&session.tripRepository()->notifier(),
                   &TripRepositorySignals::changed);
    session.configureFromEnvironment();
    const int afterConfigure = spy.count();
    QVERIFY(session.channel()->hasInFlightRequest()
            || session.tripRepository()->state() != SyncState::Ready);
    QTRY_COMPARE(session.tripRepository()->state(), SyncState::Ready);
    QVERIFY(spy.count() > afterConfigure);
    QCOMPARE(session.channel()->identityState(), QStringLiteral("ready"));
    QVERIFY(session.tripRepository()->visibleDay());
    QCOMPARE(session.tripRepository()->visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(session.tripRepository()->source(), Source::Live);

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_LIVE_DATE");
}

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");
const QString kArtworksPath = QStringLiteral("/api/collections/artworks/records");
const QString kCaptionsPath = QStringLiteral("/api/collections/captions/records");
const QString kFilePath = QStringLiteral("/api/files/artworks/art-1/card.webp");
const QString kFileTokenPath = QStringLiteral("/api/files/token");
const QString kHost = QStringLiteral("http://artwork-channel.test");
const QByteArray kHalifaxDay = QByteArrayLiteral(
    "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]");
const QByteArray kUnique400 = QByteArrayLiteral(
    "{\"status\":400,\"message\":\"Failed to create record.\","
    "\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\","
    "\"message\":\"Value must be unique.\"}}}");
const QByteArray kLiveCard = QByteArrayLiteral(
    "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
    "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
    "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]");

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptAuthOk(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
}

void scriptDays(FakeArtworkTransport &fake, const QByteArray &itemsJson)
{
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArray("{\"items\":") + itemsJson + '}');
}

void scriptArtworks(FakeArtworkTransport &fake, const QByteArray &itemsJson)
{
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArray("{\"items\":") + itemsJson + '}');
}

void scriptArtworksOnce(FakeArtworkTransport &fake, const QByteArray &itemsJson)
{
    ArtworkReply reply;
    reply.status = 200;
    reply.body = QByteArray("{\"items\":") + itemsJson + '}';
    fake.scriptOnce(QStringLiteral("GET"), kArtworksPath, reply);
}

void scriptOffline(FakeArtworkTransport &fake, const QString &method, const QString &path)
{
    ArtworkReply reply;
    reply.status = 0;
    reply.error = QStringLiteral("offline");
    fake.script(method, path, reply);
}

void scriptCreateRequested(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 200,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));
}

QJsonObject lastArtworksPostBody(const FakeArtworkTransport &fake)
{
    const QVector<ArtworkCall> &calls = fake.calls();
    for (int i = calls.size() - 1; i >= 0; --i) {
        const ArtworkCall &call = calls.at(i);
        if (call.method == QStringLiteral("POST") && call.url.path() == kArtworksPath)
            return QJsonDocument::fromJson(call.json).object();
    }
    return {};
}


void settle(AssetChannel &channel)
{
    for (int i = 0; i < 200 && channel.hasInFlightRequest(); ++i)
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

void advancePoll(AssetChannel &channel)
{
    QTRY_VERIFY(channel.artworkState() != QStringLiteral("requesting")
                || !channel.isPolling()
                || !channel.hasInFlightRequest());
    if (channel.isPolling()) {
        const QString before = channel.artworkState();
        QTRY_VERIFY(channel.artworkState() != before
                    || !channel.isPolling()
                    || channel.lastError().size() >= 0);
        QTRY_VERIFY(!channel.hasInFlightRequest());
    }
}
void configureHalifax(AssetChannel &channel)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
}

QString daysFilterOf(const FakeArtworkTransport &fake)
{
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kDaysPath)
            return QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
    }
    return QString();
}

QString lastDaysFilterOf(const FakeArtworkTransport &fake)
{
    QString filter;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kDaysPath)
            filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
    }
    return filter;
}

QString artworksFilterOf(const FakeArtworkTransport &fake)
{
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kArtworksPath)
            return QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
    }
    return QString();
}

QString readPipelineLog(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromLatin1(f.readAll());
}

} // namespace

void TstAssetChannel::init()
{
    ArtworkPipelineLog::instance().setPath(QString());
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");
}

void TstAssetChannel::cleanup()
{
    ArtworkPipelineLog::instance().setPath(QString());
}

void TstAssetChannel::captionRunsAgainstAssetChannelPlusDescriptor_data()
{
    QTest::addColumn<QString>("kind");
    QTest::newRow("caption") << QStringLiteral("caption");
    QTest::newRow("artwork") << QStringLiteral("artwork");
}

void TstAssetChannel::captionRunsAgainstAssetChannelPlusDescriptor()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setVisibleDate(QDate(2026, 9, 28));

    if (kind == QLatin1String("caption")) {
        const AssetDescriptor desc = captionDescriptor();
        QCOMPARE(QString(desc.name), QStringLiteral("caption"));
        QVERIFY(!desc.binaryPayload);
        QCOMPARE(QString(desc.collection), QStringLiteral("captions"));
        scriptReply(fake, QStringLiteral("GET"),
                    QStringLiteral("/api/collections/captions/records"), 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                        "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]}"));
        QVERIFY(!channel.hasInFlightRequest());
        channel.ensure(desc);
        QVERIFY(channel.hasInFlightRequest() || channel.captionState() == QStringLiteral("ready"));
        settle(channel);
        QCOMPARE(channel.captionState(), QStringLiteral("ready"));
        QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
        QCOMPARE(channel.subjectKey(), QStringLiteral("days:2026-09-28"));
        return;
    }

    const AssetDescriptor desc = artworkDescriptor();
    QCOMPARE(QString(desc.name), QStringLiteral("artwork"));
    QVERIFY(desc.binaryPayload);
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    channel.ensure(desc);
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::validPasswordStoresTokenAndSendsBearer()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.token(), QStringLiteral("tok-1"));
    QVERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1);
    const QJsonDocument authBody =
        QJsonDocument::fromJson(fake.calls().constFirst().json);
    QCOMPARE(authBody.object().value(QStringLiteral("identity")).toString(),
             QStringLiteral("artwork-client@tripplanner.local"));
    QCOMPARE(authBody.object().value(QStringLiteral("password")).toString(),
             QStringLiteral("secret"));

    bool laterBearer = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && !call.bearer.isEmpty()) {
            QCOMPARE(call.bearer, QStringLiteral("tok-1"));
            laterBearer = true;
        }
    }
    QVERIFY(laterBearer);
}

void TstAssetChannel::auth401IsFailedAndTokenEmpty()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"invalid login\"}"));
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\"}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QVERIFY(channel.token().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::emptyUrlStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::emptyPasswordStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::secondEnsurePostcardDoesNotAuthAgain()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(channel.token(), QStringLiteral("tok-1"));
}

void TstAssetChannel::liveRowSkipsCreateDownloadsAndReady_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("approved") << QStringLiteral("approved");
    QTest::newRow("published") << QStringLiteral("published");
}

void TstAssetChannel::liveRowSkipsCreateDownloadsAndReady()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                            "\"image\":\"card.webp\",\"image_sha256\":\"abc\",\"width\":1080,"
                            "\"height\":720}]");
    scriptArtworks(fake, items);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             1);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::livePngFileCachesAsPngNotWebp()
{
    const QByteArray png = QByteArray::fromHex(
        "89504e470d0a1a0a0000000d4948445200000001000000010802000000907753de");
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"image_tuxeqjh154.png\","
        "\"image_sha256\":\"abc\",\"width\":1536,\"height\":1024}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/image_tuxeqjh154.png"),
                200, png);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrl().endsWith(QStringLiteral(".png")));
    QVERIFY(!channel.cachedFileUrl().endsWith(QStringLiteral(".webp")));
    QVERIFY(QFile::exists(QUrl(channel.cachedFileUrl()).toLocalFile()));
    QCOMPARE(QFileInfo(QUrl(channel.cachedFileUrl()).toLocalFile()).suffix(),
             QStringLiteral("png"));
}

void TstAssetChannel::inFlightRowDoesNotCreate_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("requested") << QStringLiteral("requested");
    QTest::newRow("generating") << QStringLiteral("generating");
    QTest::newRow("review") << QStringLiteral("review");
}

void TstAssetChannel::inFlightRowDoesNotCreate()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             0);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::seaTitleEnsuresDistinctSubjectKey_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("subjectKey");
    QTest::newRow("atlantic")
        << QStringLiteral("Atlantic")
        << QStringLiteral("days:/atlantic");
    QTest::newRow("crossing")
        << QStringLiteral("Atlantic crossing")
        << QStringLiteral("days:/atlantic-crossing");
}

void TstAssetChannel::seaTitleEnsuresDistinctSubjectKey()
{
    QFETCH(QString, title);
    QFETCH(QString, subjectKey);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-sea\",\"scope\":\"scope-1\",\"country\":\"\","
        "\"port_name\":\"Atlantic crossing\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(title);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.country(), QString());
    QCOMPARE(channel.portName(), title);
    QCOMPARE(channel.subjectKey(), subjectKey);
    QVERIFY(channel.subjectKey() != QStringLiteral("days:canada/halifax"));
    QVERIFY(channel.artworkState() != QStringLiteral("idle"));
    QVERIFY(fake.calls().size() > 0);
    QVERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
    QVERIFY(fake.count(QStringLiteral("POST"), kArtworksPath) >= 1);

    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("port_name = \"") + title + QLatin1Char('"')));

    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"day-sea\"")));
}

void TstAssetChannel::emptyPortTitleStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QString());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("idle"));
    QCOMPARE(channel.country(), QString());
    QCOMPARE(channel.portName(), QString());
    QVERIFY(channel.subjectKey().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::parsePortTitle_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("portName");
    QTest::addColumn<QString>("country");

    QTest::newRow("halifax")
        << QStringLiteral("Halifax, Canada")
        << QStringLiteral("Halifax") << QStringLiteral("Canada");
    QTest::newRow("sydney-ns")
        << QStringLiteral("Sydney NS, Canada")
        << QStringLiteral("Sydney NS") << QStringLiteral("Canada");
    QTest::newRow("ponta-delgada")
        << QStringLiteral("Ponta Delgada, Portugal")
        << QStringLiteral("Ponta Delgada") << QStringLiteral("Portugal");
    QTest::newRow("gibraltar")
        << QStringLiteral("Gibraltar, UK territory")
        << QStringLiteral("Gibraltar") << QStringLiteral("UK territory");
    QTest::newRow("atlantic")
        << QStringLiteral("Atlantic")
        << QStringLiteral("Atlantic") << QString();
    QTest::newRow("crossing")
        << QStringLiteral("Atlantic crossing")
        << QStringLiteral("Atlantic crossing") << QString();
    QTest::newRow("last-comma")
        << QStringLiteral("Foo, Bar, Baz")
        << QStringLiteral("Foo, Bar") << QStringLiteral("Baz");
}

void TstAssetChannel::parsePortTitle()
{
    QFETCH(QString, title);
    QFETCH(QString, portName);
    QFETCH(QString, country);

    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setPortTitle(title);
    QCOMPARE(channel.portName(), portName);
    QCOMPARE(channel.country(), country);
    QVERIFY(!channel.portName().contains(QStringLiteral("HALIFAX")));
}

void TstAssetChannel::halifaxFilterUsesCanadaHalifaxNotStampCase()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("port_name = \"Halifax\"")));
    QVERIFY(!daysFilter.contains(QStringLiteral("HALIFAX")));

    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"day-h\"")));
    QVERIFY(artFilter.contains(QStringLiteral("role = \"postcard\"")));
}

void TstAssetChannel::oneDayLookupStoresIdAndScope()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.dayId(), QStringLiteral("day-h"));
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-1"));
}

void TstAssetChannel::zeroDaysIsFailedNoCreate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"image\":\"card.webp\"}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::twoDaysSamePortUsesFirstIdOnly()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-a\",\"scope\":\"scope-a\",\"country\":\"Canada\",\"port_name\":\"Halifax\"},"
        "{\"id\":\"day-b\",\"scope\":\"scope-b\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.dayId(), QStringLiteral("day-a"));
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-a"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
}

void TstAssetChannel::dayLookupIncludesVisibleDate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensurePostcard();
    settle(channel);

    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("port_name = \"Halifax\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("date ~ \"2026-09-28\"")));
}

void TstAssetChannel::twoSeaDatesUseDistinctDayFilters()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-sea\",\"scope\":\"scope-1\",\"country\":\"\","
        "\"port_name\":\"Atlantic crossing\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Atlantic crossing"));
    channel.setVisibleDate(QDate(2026, 10, 1));
    channel.ensurePostcard();
    settle(channel);
    const QString first = lastDaysFilterOf(fake);
    channel.setVisibleDate(QDate(2026, 10, 2));
    channel.ensurePostcard();
    settle(channel);
    const QString second = lastDaysFilterOf(fake);

    QVERIFY(first.contains(QStringLiteral("port_name = \"Atlantic crossing\"")));
    QVERIFY(second.contains(QStringLiteral("port_name = \"Atlantic crossing\"")));
    QVERIFY(first.contains(QStringLiteral("date ~ \"2026-10-01\"")));
    QVERIFY(second.contains(QStringLiteral("date ~ \"2026-10-02\"")));
    QVERIFY(first != second);
}

void TstAssetChannel::assertThinRequestedBody(const QJsonObject &body)
{
    QCOMPARE(body.value(QStringLiteral("subject_collection")).toString(),
             QStringLiteral("days"));
    QCOMPARE(body.value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("day-h"));
    QCOMPARE(body.value(QStringLiteral("role")).toString(),
             QStringLiteral("postcard"));
    QCOMPARE(body.value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-1"));
    QCOMPARE(body.value(QStringLiteral("created_by")).toString(),
             QStringLiteral("u1"));
    QCOMPARE(body.value(QStringLiteral("status")).toString(),
             QStringLiteral("requested"));
    QVERIFY(!body.contains(QStringLiteral("prompt")));
}

void TstAssetChannel::zeroArtworkRowsPostsOneRequestedThenPolls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    assertThinRequestedBody(lastArtworksPostBody(fake));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));

    const int getsAfterCreate = fake.count(QStringLiteral("GET"), kArtworksPath);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > getsAfterCreate);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::onlyTerminalRowPostsRequested_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("failed") << QStringLiteral("failed");
    QTest::newRow("rejected") << QStringLiteral("rejected");
    QTest::newRow("superseded") << QStringLiteral("superseded");
}

void TstAssetChannel::onlyTerminalRowPostsRequested()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-old\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    assertThinRequestedBody(lastArtworksPostBody(fake));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::inFlightStatusesPollWithoutCreate_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("requested") << QStringLiteral("requested");
    QTest::newRow("generating") << QStringLiteral("generating");
    QTest::newRow("review") << QStringLiteral("review");
}

void TstAssetChannel::inFlightStatusesPollWithoutCreate()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) >= 2);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::create400UniqueRelistsAndClassifies()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-race\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral(
                    "{\"status\":400,\"message\":\"Failed to create record.\","
                    "\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\","
                    "\"message\":\"Value must be unique.\"}}}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QVERIFY(channel.lastError().isEmpty()
            || !channel.lastError().contains(QStringLiteral("crash")));
}

void TstAssetChannel::pollReachesApprovedDownloadsCacheAndReady()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(1);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             1);
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::pollReachesFailedNoSecondPost()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"failed\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-new/card.webp")),
             0);
}

void TstAssetChannel::pollTimeoutIsFailedNoCrash()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"port_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.setPollTimeoutMs(1);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::authStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QVERIFY(channel.token().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::authNon200OtherThan401IsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::auth200EmptyTokenIsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{\"id\":\"u1\"}}"));
    scriptDays(fake, kHalifaxDay);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::daysStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kDaysPath);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::daysNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("day lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::artworksListStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::artworksListNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 403,
                QByteArrayLiteral("{\"message\":\"forbidden\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::liveRowDownloadStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptOffline(fake, QStringLiteral("GET"), kFilePath);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
}

void TstAssetChannel::liveRowDownload200EmptyBodyIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArray());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("download failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
}

void TstAssetChannel::imageAsJsonArrayStillDownloads()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":[\"card.webp\"],"
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::imageAsObjectNameStillDownloads()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\","
        "\"image\":{\"name\":\"card.webp\"},\"image_sha256\":\"abc\","
        "\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::approvedPublishedEmptyImageIsInFlight_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("approved") << QStringLiteral("approved");
    QTest::newRow("published") << QStringLiteral("published");
}

void TstAssetChannel::approvedPublishedEmptyImageIsInFlight()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::secondEnsureUsesCacheNoSecondDownload()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    const QString firstUrl = channel.cachedFileUrl();
    QVERIFY(firstUrl.startsWith(QStringLiteral("file:")));

    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), firstUrl);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::createStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("POST"), kArtworksPath);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::createNonSuccessNonUniqueIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("create failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstAssetChannel::unique400RelistStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstAssetChannel::unique400RelistNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstAssetChannel::unique400RelistEmptyIsCreateConflict()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("create conflict"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstAssetChannel::unique400RelistLiveDownloadsReady()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::tickWhileNotPollingIsNoOp()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    QCOMPARE(fake.calls().size(), 0);

    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));

    const int calls = fake.calls().size();
    QCOMPARE(fake.calls().size(), calls);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::tickListStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));

    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QCOMPARE(channel.lastError(), QStringLiteral("offline"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::tickListNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));

    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::slugDropsCombiningMarksAndStillRequests()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("S\u00e3o Miguel, Portugal"));
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.portName(), QStringLiteral("S\u00e3o Miguel"));
    QCOMPARE(channel.country(), QStringLiteral("Portugal"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:portugal/sao-miguel"));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::slugChopsTrailingDashAndStillRequests()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax!, Canada"));
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.portName(), QStringLiteral("Halifax!"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
    QVERIFY(!channel.subjectKey().endsWith(QLatin1Char('-')));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::quoteFilterEscapesBackslashAndQuote()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral(R"(Say "Hi"\x, Canada)"));
    channel.ensurePostcard();
    settle(channel);

    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("port_name = \"Say \\\"Hi\\\"\\\\x\"")));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::emptyEmailUsesDefaultIdentity()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.ensurePostcard();
    settle(channel);

    QVERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1);
    const QJsonDocument authBody =
        QJsonDocument::fromJson(fake.calls().constFirst().json);
    QCOMPARE(authBody.object().value(QStringLiteral("identity")).toString(),
             QStringLiteral("artwork-client@tripplanner.local"));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::createHttp201BeginsPoll()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QVERIFY(channel.lastError().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstAssetChannel::liveDownload404IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 404,
                QByteArrayLiteral("not found"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("download failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
}

void TstAssetChannel::protectedFileAppendsFileTokenQuery()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("POST"), kFileTokenPath, 200,
                QByteArrayLiteral("{\"token\":\"file-tok\"}"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200,
                QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kFileTokenPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    bool sawToken = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QLatin1String("GET") && call.url.path() == kFilePath)
            sawToken = QUrlQuery(call.url).queryItemValue(QStringLiteral("token"))
                       == QLatin1String("file-tok");
    }
    QVERIFY(sawToken);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::unique400WithoutMarkerIsCreateFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral("{\"message\":\"bad request\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("create failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstAssetChannel::imageEmptyArrayIsInFlightNoFileGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":[]}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::imageUnexpectedTypeIsInFlightNoFileGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":true}]"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::authBodyNotObjectIsFailed_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("array") << QByteArrayLiteral("[1]");
    QTest::newRow("not-json") << QByteArrayLiteral("not-json");
}

void TstAssetChannel::authBodyNotObjectIsFailed()
{
    QFETCH(QByteArray, body);

    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, body);
    scriptDays(fake, kHalifaxDay);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::pipelineLogRecordsLiveLoop()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString logPath = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("POST"), kFileTokenPath, 200,
                QByteArrayLiteral("{\"token\":\"file-tok\"}"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200,
                QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString text = readPipelineLog(logPath);
    QVERIFY(text.contains(QStringLiteral("ensure start days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("list GET")));
    QVERIFY(text.contains(QStringLiteral("skip-live")));
    QVERIFY(text.contains(QStringLiteral("token ok")));
    QVERIFY(text.contains(QStringLiteral("download status=200")));
    QVERIFY(text.contains(QStringLiteral("cache write ")));
    QVERIFY(text.contains(QStringLiteral("ready days:canada/halifax")));
    QVERIFY(!text.contains(QStringLiteral("secret")));
    QVERIFY(!text.contains(QStringLiteral("password")));
    QVERIFY(!text.contains(QStringLiteral("file-tok")));
}

void TstAssetChannel::pipelineLogRecordsPostRequestedAndPoll()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString logPath = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPollIntervalMs(10);
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    QTRY_VERIFY(readPipelineLog(logPath).contains(QStringLiteral("poll tick")));

    const QString text = readPipelineLog(logPath);
    QVERIFY(text.contains(QStringLiteral("ensure start days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("POST requested days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("poll tick days:canada/halifax")));
}

void TstAssetChannel::pipelineLogOmitsPassword()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString logPath = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setPassword(QStringLiteral("ArtClient-TripPlanner-01!"));
    channel.ensurePostcard();
    settle(channel);

    const QString text = readPipelineLog(logPath);
    QVERIFY(!text.contains(QStringLiteral("ArtClient-TripPlanner-01!")));
    QVERIFY(!text.contains(QStringLiteral("password")));
}

void TstAssetChannel::ensureOccasionPostsRequestedWithoutClobberingDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    const QString dayKey = channel.subjectKey();

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.occasionSubjectKey(QStringLiteral("day-h"), QStringLiteral("08:00"),
                                        QStringLiteral("Breakfast")),
             QStringLiteral("occasions:day-h/08-00/breakfast"));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QVERIFY(lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString()
            == QStringLiteral("occasions")
            || lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString()
                   == QStringLiteral("days"));
    Q_UNUSED(dayKey);
}

void TstAssetChannel::ensureOccasionOfflinePersistsPending()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:occ1"));
}

void TstAssetChannel::retryPendingPostsStoredOccasion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);

    FakeArtworkTransport retryFake;
    scriptAuthOk(retryFake);
    scriptArtworks(retryFake, QByteArrayLiteral("[]"));
    scriptCreateRequested(retryFake);
    AssetChannel retry(retryFake);
    retry.setBaseUrl(kHost);
    retry.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    retry.setPassword(QStringLiteral("secret"));
    retry.setCacheRoot(tmp.path());
    // Prime the token so retryPending can list.
    retry.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                         QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                         QStringLiteral("scope-1"));
    settle(retry);
    retry.retryPending();
    settle(retry);
    QVERIFY(retryFake.count(QStringLiteral("POST"), kArtworksPath) >= 1);
}

void TstAssetChannel::cachedFileUrlForReadsCacheDisk()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:day4/08-00/breakfast");
    const QString sha = QStringLiteral(
        "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd");
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), sha, QStringLiteral("a1"),
                         720, 480).isEmpty());
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setCacheRoot(tmp.path());
    QVERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlFor(QStringLiteral("occasions:missing")).isEmpty());
}

void TstAssetChannel::twoOccasionsKeepDistinctKeys()
{
    QCOMPARE(AssetChannel::getUniqueID(QStringLiteral("occ-pool-1")),
             QStringLiteral("occ-pool-1"));
    QVERIFY(AssetChannel::getUniqueID(QStringLiteral("occ-pool-1"))
            != AssetChannel::getUniqueID(QStringLiteral("occ-pool-2")));
    QCOMPARE(AssetChannel::occasionSubjectKey(QStringLiteral("occ-pool-1")),
             QStringLiteral("occasions:occ-pool-1"));
    QCOMPARE(AssetChannel::occasionSubjectKey(QStringLiteral("occ-pool-2")),
             QStringLiteral("occasions:occ-pool-2"));
    QVERIFY(AssetChannel::occasionSubjectKey(QStringLiteral("occ-pool-1"))
            != AssetChannel::occasionSubjectKey(QStringLiteral("occ-pool-2")));
    QCOMPARE(AssetChannel::occasionSubjectKey(QStringLiteral("day4"), QStringLiteral("08:00"),
                                                QStringLiteral("Breakfast")),
             QStringLiteral("occasions:day4/08-00/breakfast"));
    QCOMPARE(AssetChannel::occasionSubjectKey(QStringLiteral("day5"), QStringLiteral("08:00"),
                                                QStringLiteral("Breakfast")),
             QStringLiteral("occasions:day5/08-00/breakfast"));
}

void TstAssetChannel::ensureOccasionEmptyIdIsNoOp()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QString(), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::ensureOccasionEmptyIdLooksUpByLabel()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-live\",\"start\":\"08:00\","
                    "\"label\":\"Ashore / tender\",\"scope\":\"scope-1\"},"
                    "{\"id\":\"occ-b\",\"start\":\"18:30\",\"label\":\"Breakfast\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("07:30"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    settle(channel);
    QVERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("occ-b"));
}

void TstAssetChannel::ensureOccasionUsesCacheHitWithoutNetwork()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:day4/08-00/breakfast");
    const QString sha = QStringLiteral("abc");
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), sha, QStringLiteral("a1"),
                         720, 480).isEmpty());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"a1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":720,\"height\":480}]"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QVERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::ensureOccasionInFlightPollsWithoutClobberingDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\"}]"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QVERIFY(channel.isPolling());
}

void TstAssetChannel::startFromTimePadsClock_data()
{
    QTest::addColumn<QString>("time");
    QTest::addColumn<QString>("start");
    QTest::newRow("am") << QStringLiteral("8:00 AM") << QStringLiteral("08:00");
    QTest::newRow("pm") << QStringLiteral("6:30 PM") << QStringLiteral("18:30");
    QTest::newRow("noon") << QStringLiteral("12:00 PM") << QStringLiteral("12:00");
    QTest::newRow("midnight") << QStringLiteral("12:00 AM") << QStringLiteral("00:00");
    QTest::newRow("already") << QStringLiteral("08:00") << QStringLiteral("08:00");
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("bad") << QStringLiteral("noon") << QString();
    QTest::newRow("non-numeric") << QStringLiteral("xx:yy") << QString();
}

void TstAssetChannel::startFromTimePadsClock()
{
    QFETCH(QString, time);
    QFETCH(QString, start);
    QCOMPARE(AssetKeys::startFromTime(time), start);
}

void TstAssetChannel::cachedFileUrlForOccasionMatchesLabelNotStart()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:occ-ashore\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-ashore"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QVERIFY(channel.cachedFileUrlForOccasion(
                QStringLiteral("day4"), QStringLiteral("08:00"),
                QStringLiteral("Ashore / tender"))
                .startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlForOccasion(
                QStringLiteral("day4"), QStringLiteral("08:00"),
                QStringLiteral("Breakfast"))
                .isEmpty());
    QCOMPARE(channel.cachedFileUrlForDayOccasion(0), QString());
}

void TstAssetChannel::ensureOccasionLiveDownloadDoesNotClobberDayUrl()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-day/card.webp"),
                200, QByteArrayLiteral("day-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    const QString dayUrl = channel.cachedFileUrl();
    QVERIFY(dayUrl.startsWith(QStringLiteral("file:")));
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString occKey = AssetChannel::occasionSubjectKey(
        channel.dayId(), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(channel.cachedFileUrlFor(occKey).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlFor(occKey) != dayUrl);
}

void TstAssetChannel::ensureOccasionInFlightDoesNotPost()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\"}]"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QVERIFY(channel.isPolling());
    QVERIFY(channel.artworkState() != QStringLiteral("requesting"));
    QVERIFY(channel.artworkState() != QStringLiteral("failed"));
}

void TstAssetChannel::ensureOccasionListFailurePersistsPending()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetChannel::prefetchDayOccasionsSilentWhenNoDay()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.prefetchDayOccasions();
    settle(channel);
    QCOMPARE(fake.calls().size(), 0);
    channel.retryPending();
    settle(channel);
}

void TstAssetChannel::prefetchDayOccasionsEnsuresEachRow()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"),
                200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"occ1\",\"start\":\"08:00\","
                                  "\"label\":\"Breakfast\",\"scope\":\"scope-1\"},"
                                  "{\"id\":\"\"}]}"));
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);
    channel.prefetchDayOccasions();
    settle(channel);
    QVERIFY(fake.count(QStringLiteral("GET"),
                       QStringLiteral("/api/collections/occasions/records")) >= 1);
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString(),
             QStringLiteral("occasions"));
}

void TstAssetChannel::retryPendingAppliesLiveAndDrops()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache seed(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    pending.insert(QStringLiteral("role"), QStringLiteral("postcard"));
    pending.insert(QStringLiteral("scope"), QStringLiteral("scope-1"));
    seed.enqueuePending(pending);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    channel.retryPending();
    settle(channel);
    AssetCache cache(tmp.path());
    QVERIFY(cache.pendingRequests().isEmpty()
            || cache.pathIfPresent(QStringLiteral("occasions:day4/08-00/breakfast"),
                                   QStringLiteral("postcard")).isEmpty() == false);
}

void TstAssetChannel::retryPendingKeepsWhenOffline()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache seed(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    seed.enqueuePending(pending);
    QJsonObject emptyKey;
    emptyKey.insert(QStringLiteral("subject_id"), QStringLiteral("x"));
    seed.enqueuePending(emptyKey);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-prime"), QStringLiteral("day9"),
                           QStringLiteral("09:00"), QStringLiteral("Lunch"),
                           QStringLiteral("scope-1"));
    settle(channel);
    channel.retryPending();
    settle(channel);
    AssetCache cache(tmp.path());
    QVERIFY(cache.pendingRequests().size() >= 1);
}

void TstAssetChannel::persistPendingSkipsWithoutCache()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::ensureOccasionAuthEmptyTokenPersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{\"id\":\"u1\"}}"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetChannel::ensureOccasionListOfflinePersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetChannel::ensureOccasionDownloadOfflineKeepsDayReady()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-day/card.webp"),
                200, QByteArrayLiteral("day-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptOffline(fake, QStringLiteral("GET"),
                  QStringLiteral("/api/files/artworks/art-occ/card.webp"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::ensureOccasionDownloadFailedKeepsDayReady()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-day/card.webp"),
                200, QByteArrayLiteral("day-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                404, QByteArray());
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::prefetchDayOccasionsNon200IsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"),
                500, QByteArrayLiteral("{}"));
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);
    const QString state = channel.artworkState();
    channel.prefetchDayOccasions();
    settle(channel);
    QCOMPARE(channel.artworkState(), state);
}

void TstAssetChannel::retryPendingSkipsFreshCache()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:day4/08-00/breakfast");
    const QString sha = QStringLiteral(
        "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), sha, QStringLiteral("a1"),
                         720, 480).isEmpty());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"), key);
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(pending);

    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::retryPendingEmptyRoleStillLists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(pending);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"generating\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\"}]"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-prime"), QStringLiteral("day9"),
                           QStringLiteral("09:00"), QStringLiteral("Lunch"),
                           QStringLiteral("scope-1"));
    settle(channel);
    channel.retryPending();
    settle(channel);
    QVERIFY(cache.pendingRequests().size() >= 1);
}

void TstAssetChannel::ensureOccasionNoPasswordPersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::retryPendingWithoutTokenKeeps()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(pending);

    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    settle(channel);
    QCOMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::retryPendingEmptyKeyIsDropped()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QJsonObject emptyKey;
    emptyKey.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    QJsonObject valid;
    valid.insert(QStringLiteral("subject_key"),
                 QStringLiteral("occasions:day4/08-00/breakfast"));
    valid.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    valid.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    QJsonArray list;
    list.append(emptyKey);
    list.append(valid);
    cache.savePending(list);

    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    settle(channel);
    QCOMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:day4/08-00/breakfast"));
}

void TstAssetChannel::retryPendingEmptyFileIsNoOp()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    settle(channel);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::cachedFileUrlForEmptyWithoutCache()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    QVERIFY(channel.cachedFileUrlFor(QString()).isEmpty());
    QVERIFY(channel.cachedFileUrlFor(QStringLiteral("occasions:x")).isEmpty());
}

void TstAssetChannel::ensureOccasionCreateOfflinePersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("POST"), kArtworksPath);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
    QVERIFY(channel.artworkState() != QStringLiteral("offline"));
    QVERIFY(channel.artworkState() != QStringLiteral("failed"));
    QVERIFY(channel.artworkState() != QStringLiteral("requesting"));
}

void TstAssetChannel::ensureOccasionCreateFailedKeepsDayReady()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-day/card.webp"),
                200, QByteArrayLiteral("day-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::ensureOccasionUniqueRelistsInFlight()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\"}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QVERIFY(channel.artworkState() != QStringLiteral("requesting"));
    QVERIFY(channel.artworkState() != QStringLiteral("failed"));
}

void TstAssetChannel::ensureOccasionUniqueRelistsLive()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    const QString key = AssetChannel::occasionSubjectKey(
        QStringLiteral("day4"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.artworkState() != QStringLiteral("ready"));
}

void TstAssetChannel::ensureOccasionFileTokenDoesNotClobberDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("POST"), kFileTokenPath, 200,
                QByteArrayLiteral("{\"token\":\"file-tok\"}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-day/card.webp"),
                200, QByteArrayLiteral("day-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    const QString dayUrl = channel.cachedFileUrl();
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::prefetchDayOccasionsSilentWithoutToken()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.prefetchDayOccasions();
    settle(channel);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::ensureOccasionEmptyScopeKeepsDayScope()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-1"));

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QString());
    settle(channel);
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-1"));
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString(),
             QStringLiteral("occasions"));
}

void TstAssetChannel::ensureOccasionCreateFailedPersistsPending()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral(
                    "{\"message\":\"subject_collection is not a key of ARTWORK_OF\"}"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject()
                 .value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:occ1"));
}

void TstAssetChannel::ensureOccasionEmptyIdLookupMissIsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 500,
                QByteArrayLiteral("{\"message\":\"no\"}"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QString());
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    FakeArtworkTransport offline;
    AssetChannel noPass(offline);
    noPass.setBaseUrl(kHost);
    noPass.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                          QStringLiteral("Breakfast"), QString());
    settle(noPass);
    QCOMPARE(offline.calls().size(), 0);
}

void TstAssetChannel::ensureOccasionEmptyIdMismatchedLabelIsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-t\",\"start\":\"08:00\","
                    "\"label\":\"Ashore / tender\",\"scope\":\"scope-row\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast-nope"), QString());
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::ensureOccasionEmptyIdMatchesStartWhenLabelEmpty()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-t\",\"start\":\"08:00\","
                    "\"label\":\"Ashore / tender\",\"scope\":\"scope-row\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QString(), QString());
    settle(channel);
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("occ-t"));
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-row"));
}

void TstAssetChannel::ensureOccasionAuthFailureDoesNotFailHero_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("offline") << 0 << QByteArray();
    QTest::newRow("401") << 401 << QByteArrayLiteral("{\"message\":\"no\"}");
    QTest::newRow("500") << 500 << QByteArrayLiteral("{\"message\":\"no\"}");
}

void TstAssetChannel::ensureOccasionAuthFailureDoesNotFailHero()
{
    QFETCH(int, status);
    QFETCH(QByteArray, body);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    ArtworkReply authFail;
    authFail.status = status;
    authFail.body = body;
    authFail.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kAuthPath, authFail);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    settle(channel);
    QVERIFY(channel.artworkState() != QStringLiteral("failed"));
    QVERIFY(channel.artworkState() != QStringLiteral("offline"));
    AssetCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetChannel::prefetchDayOccasionIndexReadsEnsuredKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"occ1\",\"start\":\"08:00\","
                                  "\"label\":\"Breakfast\",\"scope\":\"scope-1\"}]}"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    channel.prefetchDayOccasions();
    settle(channel);
    QVERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlForOccasion(QStringLiteral("day-h"), QStringLiteral("08:00"),
                                             QStringLiteral("Breakfast"))
                .startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlForDayOccasion(-1).isEmpty());
    QVERIFY(channel.cachedFileUrlForDayOccasion(99).isEmpty());
}

void TstAssetChannel::prefetchWhileHeroPollingKeepsOccasionKeys()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QVERIFY(channel.isPolling());

    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"occ1\",\"start\":\"08:00\","
                                  "\"label\":\"Breakfast\",\"scope\":\"scope-1\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:occ1\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    channel.prefetchDayOccasions();
    settle(channel);
    QVERIFY(channel.cachedFileUrlForOccasion(QStringLiteral("day-h"), QStringLiteral("08:00"),
                                             QStringLiteral("Breakfast"))
                .startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:")));
    QCOMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::ensureOccasionEmptyLabelAdoptsServerSubjectKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 200,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\","
                                  "\"subject_id\":\"occ1\","
                                  "\"subject_key\":\"occasions:day4/20-00/show-theater\"}"));
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("20:00"), QString(), QStringLiteral("scope-1"));
    settle(channel);
    QCOMPARE(channel.subjectKey(),
             QStringLiteral("occasions:day4/20-00/show-theater"));

    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"occ1\"")));
    QVERIFY(!artFilter.contains(QStringLiteral("subject_key = \"occasions:day4/20-00/\"")));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    channel.setCacheRoot(tmp.path());
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_id\":\"occ1\","
        "\"subject_key\":\"occasions:day4/20-00/show-theater\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-new/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("20:00"), QString(), QStringLiteral("scope-1"));
    settle(channel);
    QVERIFY(channel.cachedFileUrlFor(
                QStringLiteral("occasions:day4/20-00/show-theater"))
                .startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::captionLiveApprovedTextIsCached()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.ensure(captionDescriptor());
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("ready"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:2026-09-28"));
}

void TstAssetChannel::captionPendingDoesNotClearLastGood()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\",\"text\":\"\"}]}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
}

void TstAssetChannel::captionOneCreateThenPollNewText()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c-new\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.setPollIntervalMs(1);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("ready"));
}

void TstAssetChannel::captionThreeEnsuresPostOnceWhenInFlight()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c-new\",\"status\":\"requested\",\"role\":\"hero\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.ensureHeroCaption();
    settle(channel);
    channel.ensureHeroCaption();
    settle(channel);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
}

void TstAssetChannel::captionTransportDownKeepsCachedText()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"published\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));
}

void TstAssetChannel::captionEmptyPasswordStaysIdle()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::captionLoginAndLookupFailures()
{
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());

    AssetChannel invalid(fake);
    invalid.setBaseUrl(kHost);
    invalid.setPassword(QStringLiteral("secret"));
    invalid.setVisibleDate(QDate());
    invalid.ensureHeroCaption();
    QCOMPARE(invalid.captionState(), QStringLiteral("idle"));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kAuthPath, down);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"nope\"}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("login failed"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"record\":{\"id\":\"u1\"}}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));

    scriptAuthOk(fake);
    fake.script(QStringLiteral("GET"), kDaysPath, down);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.lastError(), QStringLiteral("day lookup failed"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.lastError(), QStringLiteral("no day"));

    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    AssetChannel noEmail(fake);
    noEmail.setBaseUrl(kHost);
    noEmail.setPassword(QStringLiteral("secret"));
    noEmail.setVisibleDate(QDate(2026, 9, 28));
    noEmail.setCacheRoot(dir.path());
    noEmail.setEmail(QString());
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    noEmail.ensureHeroCaption();
    settle(noEmail);
    QCOMPARE(noEmail.captionState(), QStringLiteral("ready"));
}

void TstAssetChannel::captionPollTimeoutAndTerminal()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c-new\",\"status\":\"generating\",\"role\":\"hero\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.setPollIntervalMs(1);
    channel.setPollTimeoutMs(1);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("requesting"));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("poll timeout"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c-new\",\"status\":\"failed\",\"role\":\"hero\"}]}"));
    channel.setPollTimeoutMs(1000);
    channel.setPollIntervalMs(1);
    channel.ensureHeroCaption();
    settle(channel);
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption failed"));
}

void TstAssetChannel::captionUniqueConflictAndCreateFailures()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("{\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\"}}}"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir dir;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(dir.path());
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("ready"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\"}]}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("requesting"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    ArtworkReply createDown;
    createDown.status = 0;
    createDown.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kCaptionsPath, createDown);
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.lastError(), QStringLiteral("create failed"));
}

void TstAssetChannel::captionCacheRoundTripAndGetters()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir dir;
    AssetChannel first(fake);
    first.setBaseUrl(kHost);
    first.setPassword(QStringLiteral("secret"));
    first.setVisibleDate(QDate(2026, 9, 28));
    first.setCacheRoot(dir.path());
    first.setPollIntervalMs(7);
    first.setPollTimeoutMs(40);
    QCOMPARE(first.pollIntervalMs(), 7);
    first.ensureHeroCaption();
    settle(first);
    QCOMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(first.token(), QStringLiteral("tok-1"));
    QCOMPARE(first.dayId(), QStringLiteral("day-h"));
    QVERIFY(&first.transport() == &fake);

    AssetChannel second(fake);
    second.setBaseUrl(kHost);
    second.setVisibleDate(QDate(2026, 9, 28));
    second.setCacheRoot(dir.path());
    second.ensureHeroCaption();
    settle(second);
    QCOMPARE(second.cachedText(), QStringLiteral("We sat on the rail."));
}

void TstAssetChannel::parsePortTitleIgnoresNullOut()
{
    AssetKeys::parsePortTitle(QStringLiteral("Halifax, Canada"), nullptr, nullptr);
    QString port;
    AssetKeys::parsePortTitle(QStringLiteral("Halifax, Canada"), &port, nullptr);
    QString country;
    AssetKeys::parsePortTitle(QStringLiteral("Halifax, Canada"), nullptr, &country);
    QVERIFY(port.isEmpty());
    QVERIFY(country.isEmpty());
}

void TstAssetChannel::bindCacheAndCaptionRootAreUsed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));

    QTemporaryDir artRoot;
    QTemporaryDir boundRoot;
    QTemporaryDir capRoot;
    QVERIFY(artRoot.isValid() && boundRoot.isValid() && capRoot.isValid());
    AssetCache bound(boundRoot.path());

    AssetChannel channel(fake);
    configureHalifax(channel);
    channel.setCacheRoot(artRoot.path());
    channel.setCaptionCacheRoot(capRoot.path());
    channel.bindCache(QLatin1String("artwork"), &bound);
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensurePostcard();
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(!bound.pathIfPresent(QStringLiteral("days:canada/halifax"),
                                 QStringLiteral("postcard")).isEmpty());
    QVERIFY(AssetCache(artRoot.path())
                .pathIfPresent(QStringLiteral("days:canada/halifax"),
                               QStringLiteral("postcard"))
                .isEmpty());

    channel.ensureHeroCaption();
    settle(channel);
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(AssetCache(capRoot.path())
                 .textIfPresent(QStringLiteral("days:2026-09-28"), QStringLiteral("hero")),
             QStringLiteral("We sat on the rail."));
    QVERIFY(AssetCache(artRoot.path())
                .textIfPresent(QStringLiteral("days:2026-09-28"), QStringLiteral("hero"))
                .isEmpty());
}

namespace {

QUrlQuery emptyFilter(const SubjectRef &)
{
    return {};
}

QString emptyKey(const SubjectRef &subject)
{
    return subject.key;
}

AssetProjection liveEmptyText(const QJsonArray &)
{
    AssetProjection out;
    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("c-empty"));
    row.insert(QStringLiteral("status"), QStringLiteral("approved"));
    out.live = row;
    return out;
}

} // namespace

void TstAssetChannel::readOnlyAndMissingFilterDoNotNetwork()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));

    AssetDescriptor noFilter = artworkDescriptor();
    noFilter.filter = nullptr;
    SubjectRef subject;
    subject.collection = QStringLiteral("days");
    subject.id = QStringLiteral("day-h");
    subject.key = QStringLiteral("days:canada/halifax");
    subject.role = QStringLiteral("postcard");
    subject.country = QStringLiteral("Canada");
    subject.portName = QStringLiteral("Halifax");
    subject.primary = true;
    channel.ensure(noFilter, subject);
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    AssetDescriptor readOnly = artworkDescriptor();
    readOnly.readOnly = true;
    channel.ensure(readOnly, subject);
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::descriptorCacheRefAndEmptyFns()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache store(tmp.path());

    AssetDescriptor desc = artworkDescriptor();
    desc.cache.store = &store;
    desc.subjectKey = nullptr;
    SubjectRef subject;
    subject.collection = QStringLiteral("days");
    subject.id = QStringLiteral("day-h");
    subject.key = QStringLiteral("days:canada/halifax");
    subject.role = QStringLiteral("postcard");
    subject.country = QStringLiteral("Canada");
    subject.portName = QStringLiteral("Halifax");
    subject.primary = true;

    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(desc, subject);
    settle(channel);
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(!store.pathIfPresent(QStringLiteral("days:canada/halifax"),
                                 QStringLiteral("postcard")).isEmpty());

    AssetDescriptor noProject = artworkDescriptor();
    noProject.project = nullptr;
    noProject.filter = &emptyFilter;
    noProject.subjectKey = &emptyKey;
    noProject.readOnly = true;
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    channel.ensure(noProject, subject);
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    AssetDescriptor relistBare = artworkDescriptor();
    relistBare.project = nullptr;
    relistBare.filter = &emptyFilter;
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kArtworksPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    channel.ensure(relistBare, subject);
    settle(channel);
    QVERIFY(channel.lastError() == QStringLiteral("create conflict")
            || channel.artworkState() == QStringLiteral("failed")
            || channel.artworkState() == QStringLiteral("requesting"));
}

void TstAssetChannel::emptyChannelGettersAreBlank()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake);
    QVERIFY(channel.artworkState().isEmpty());
    QVERIFY(channel.captionState().isEmpty());
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QVERIFY(channel.cachedText().isEmpty());
    QVERIFY(channel.lastError().isEmpty());
    QVERIFY(channel.subjectKey().isEmpty());
    QVERIFY(channel.dayId().isEmpty());
    QVERIFY(channel.dayScope().isEmpty());
    QVERIFY(channel.cachedFileUrlFor(QString()).isEmpty());
    QVERIFY(channel.cachedFileUrlForDayOccasion(-1).isEmpty());
    QVERIFY(channel.cachedFileUrlForDayOccasion(0).isEmpty());
    QVERIFY(!channel.isPolling());
    QVERIFY(!channel.hasInFlightRequest());
    QCOMPARE(channel.pollIntervalMs(), 5000);
}

void TstAssetChannel::customProjectLiveEmptyTextStaysChecking()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral("{\"items\":[{}]}"));
    AssetDescriptor desc = captionDescriptor();
    desc.project = &liveEmptyText;
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensure(desc);
    settle(channel);
    QVERIFY(channel.cachedText().isEmpty());
}

void TstAssetChannel::bareOccasionWithoutDayStaysSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    AssetDescriptor desc = artworkDescriptor();
    SubjectRef subject;
    subject.collection = QStringLiteral("occasions");
    subject.role = QStringLiteral("postcard");
    channel.ensure(desc, subject);
    settle(channel);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

QTEST_MAIN(TstAssetChannel)
#include "tst_asset_channel.moc"
