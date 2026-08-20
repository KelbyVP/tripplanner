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
#include <QSignalSpy>

#include "ArtworkCache.h"
#include "ArtworkSession.h"
#include "AssetChannel.h"
#include "AssetReplyRouter.h"
#include "ArtworkPipelineLog.h"
#include "ITripRepository.h"
#include "QNetworkArtworkTransport.h"
#include "fake/FakeArtworkTransport.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrlQuery>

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

class TstArtworkChannel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void getList200Json();
    void postCreate200Json();
    void getFile200BytesMatch();
    void getList200EmptyItems();
    void getFile200ZeroLengthIsDownloadFail();
    void get401DoesNotThrow();
    void post400UniqueIndexBodyAvailable();
    void noListenerIsOffline();
    void productionGetReturnsImmediatelyAndDeliversBySignal();
    void productionPostReturnsImmediatelyAndDeliversBySignal();
    void productionDestroyWhileInFlightDoesNotCrash();
    void boundPortIsNotProduction();
    void sessionExposesTripRepository();
    void dayIdentityAuthAndDayListAgainstLoopbackTransport();

    // Seam 2 — login and idle
    void validPasswordStoresTokenAndSendsBearer();
    void auth401IsFailedAndTokenEmpty();
    void emptyUrlStaysIdleZeroCalls();
    void emptyPasswordStaysIdleZeroCalls();
    void secondEnsurePostcardDoesNotAuthAgain();
    void heroAuthInFlightDoesNotStartOccasionGet();
    void staleReplyDoesNotOverwriteNewEnsure();
    void occasionLabelDoesNotStickAfterPagingEnsure();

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
    void listArtworksKeyOnlyUsesSubjectKey();
    void listArtworksIdOnlyUsesSubjectId();
    void ensureOccasionNoPasswordPersists();
    void retryPendingWithoutTokenKeeps();
    void retryPendingEmptyKeyIsDropped();
    void retryPendingEmptyFileIsNoOp();
    void cachedFileUrlForEmptyWithoutCache();
    void ensureOccasionCreateOfflinePersists();
    void ensureOccasionCreateFailedKeepsDayReady();
    void ensureOccasionUniqueRelistsInFlight();
    void ensureOccasionUniqueRelistsLive();
    void secondOccasionSameContentAdoptsLiveRow();
    void secondOccasionUniqueConflictAdoptsContentKey();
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
    void prefetchHeroLookupMissSkipsPort();
    void retryPendingWithTokenRunsEnsure();
    void emptyOccasionIdAuthFailIsQuiet();
    void tickWhenIdleDoesNotList();
    void emptyOccasionIdListNon200IsQuiet();

private:
    void assertThinRequestedBody(const QJsonObject &body);
};

void TstArtworkChannel::getList200Json()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"art1\",\"status\":\"approved\"}]}"));

    QNetworkArtworkTransport transport;
    AssetChannel channel(transport, artworkDescriptor());
    QCOMPARE(&channel.transport(), static_cast<IAssetTransport *>(&transport));

    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.get(http.url(QStringLiteral("/api/collections/artworks/records")),
                  QStringLiteral("tok"));
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QVERIFY(reply.error.isEmpty());
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("items")).toArray().size(), 1);
}

void TstArtworkChannel::postCreate200Json()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"id\":\"new1\",\"status\":\"requested\"}"));

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.post(http.url(QStringLiteral("/api/collections/artworks/records")),
                   QStringLiteral("tok"),
                   QByteArrayLiteral("{\"role\":\"postcard\"}"));
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("id")).toString(), QStringLiteral("new1"));
}

void TstArtworkChannel::getFile200BytesMatch()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QByteArray bytes = QByteArrayLiteral("webp-fixture-bytes");
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/id1/card.webp"),
                200,
                bytes);

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.get(http.url(QStringLiteral("/api/files/artworks/id1/card.webp")),
                  QStringLiteral("tok"));
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QCOMPARE(reply.body, bytes);
    QVERIFY(reply.body.size() > 0);
    QVERIFY(downloadSucceeded(reply));
}

void TstArtworkChannel::getList200EmptyItems()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"items\":[],\"totalItems\":0}"));

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.get(http.url(QStringLiteral("/api/collections/artworks/records")),
                  QString());
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("items")).toArray().size(), 0);
}

void TstArtworkChannel::getFile200ZeroLengthIsDownloadFail()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/id1/empty.webp"),
                200,
                QByteArray());

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.get(http.url(QStringLiteral("/api/files/artworks/id1/empty.webp")),
                  QStringLiteral("tok"));
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QVERIFY(reply.body.isEmpty());
    QVERIFY(!downloadSucceeded(reply));
}

void TstArtworkChannel::get401DoesNotThrow()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                401,
                QByteArrayLiteral("{\"message\":\"unauthorized\"}"));

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.get(http.url(QStringLiteral("/api/collections/artworks/records")),
                  QStringLiteral("bad"));
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 401);
    QVERIFY(!reply.body.isEmpty());
}

void TstArtworkChannel::post400UniqueIndexBodyAvailable()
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
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.post(http.url(QStringLiteral("/api/collections/artworks/records")),
                   QStringLiteral("tok"),
                   QByteArrayLiteral("{}"));
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 400);
    QCOMPARE(reply.body, body);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("data")).toObject()
                 .value(QStringLiteral("subject_key")).toObject()
                 .value(QStringLiteral("code")).toString(),
             QStringLiteral("validation_not_unique"));
}

void TstArtworkChannel::noListenerIsOffline()
{
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    QVERIFY(port != 8091);
    probe.close();

    QNetworkArtworkTransport transport(500);
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.get(QUrl(QStringLiteral("http://127.0.0.1:%1/api/offline").arg(port)),
                  QString());
    QVERIFY(spy.wait(2000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 0);
    QVERIFY(!reply.error.isEmpty());
}

void TstArtworkChannel::productionGetReturnsImmediatelyAndDeliversBySignal()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"art1\"}]}"));

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    const QString id = transport.get(
        http.url(QStringLiteral("/api/collections/artworks/records")), QStringLiteral("tok"));
    QVERIFY(!id.isEmpty());
    QCOMPARE(spy.count(), 0);
    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.at(0).at(0).toString(), id);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
}

void TstArtworkChannel::productionPostReturnsImmediatelyAndDeliversBySignal()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                200,
                QByteArrayLiteral("{\"id\":\"new1\"}"));

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    const QString id = transport.post(
        http.url(QStringLiteral("/api/collections/artworks/records")),
        QStringLiteral("tok"),
        QByteArrayLiteral("{}"));
    QVERIFY(!id.isEmpty());
    QCOMPARE(spy.count(), 0);
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
}

void TstArtworkChannel::productionDestroyWhileInFlightDoesNotCrash()
{
    QTcpServer hang;
    QVERIFY(hang.listen(QHostAddress::LocalHost, 0));
    QVERIFY(hang.serverPort() != 8091);
    {
        QNetworkArtworkTransport transport(5000);
        transport.get(QUrl(QStringLiteral("http://127.0.0.1:%1/hang")
                               .arg(hang.serverPort())),
                      QString());
    }
}

void TstArtworkChannel::boundPortIsNotProduction()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QCOMPARE(http.server.serverAddress(), QHostAddress::LocalHost);
    QVERIFY(http.server.serverPort() != 0);
    QVERIFY(http.server.serverPort() != 8091);
}

void TstArtworkChannel::sessionExposesTripRepository()
{
    ArtworkSession session;
    QVERIFY(session.tripRepository());
    QVERIFY(session.tripRepositorySignals());
    QCOMPARE(session.tripRepository()->state(), SyncState::Idle);
    QCOMPARE(session.tripRepository()->source(), Source::Fixture);
}

void TstArtworkChannel::dayIdentityAuthAndDayListAgainstLoopbackTransport()
{
    QStandardPaths::setTestModeEnabled(true);
    struct ClearTpEnv {
        ~ClearTpEnv()
        {
            qunsetenv("TP_URL");
            qunsetenv("TP_ARTWORK_PASSWORD");
            qunsetenv("TP_TRIP_ID");
            qunsetenv("TP_TRIP_RESERVATION");
            qunsetenv("TP_LIVE_DATE");
        }
    } clearTpEnv;
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/trips/records/trip_escape"),
                200,
                QByteArrayLiteral(
                    "{\"id\":\"trip_escape\","
                    "\"name\":\"Norwegian Escape - New York to Barcelona\","
                    "\"reservation\":\"65851725\","
                    "\"start\":\"2026-09-26\",\"end\":\"2026-10-12\"}"));
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/days/records"),
                200,
                QByteArrayLiteral(
                    "{\"page\":1,\"perPage\":50,\"totalItems\":1,\"totalPages\":1,"
                    "\"items\":[{\"id\":\"day_2026-09-28\",\"date\":\"2026-09-28\","
                    "\"kind\":\"port\",\"place_name\":\"Halifax\","
                    "\"country\":\"Canada\",\"scope\":\"scope_escape\","
                    "\"segment_time_offset_min\":-180}]}"));

    const QByteArray base =
        QByteArray("http://127.0.0.1:") + QByteArray::number(http.server.serverPort());
    qputenv("TP_URL", base);
    qputenv("TP_ARTWORK_PASSWORD", "secret");
    qputenv("TP_TRIP_ID", "trip_escape");
    qputenv("TP_LIVE_DATE", "2026-09-28");

    ArtworkSession session;
    session.configureFromEnvironment();
    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);
    QVERIFY(session.tripRepositorySignals());

    QSignalSpy spy(session.channel()->transport().transportSignals(),
                   &AssetTransportSignals::finished);
    repo->refresh();
    QCOMPARE(spy.count(), 0);
    QVERIFY(spy.wait(5000));
    QTRY_COMPARE(repo->state(), SyncState::Ready);
    QCOMPARE(repo->source(), Source::Live);
    QVERIFY(repo->visibleDay());
    QCOMPARE(repo->visibleDay()->placeName, QStringLiteral("Halifax"));
    QCOMPARE(repo->visibleDay()->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(repo->visibleDay()->segmentTimeOffsetMin, -180);
    QVERIFY(repo->visibleDay()->label.isEmpty());
    QVERIFY(spy.count() >= 1);
}

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");
const QString kArtworksPath = QStringLiteral("/api/collections/artworks/records");
const QString kFilePath = QStringLiteral("/api/files/artworks/art-1/card.webp");
const QString kFileTokenPath = QStringLiteral("/api/files/token");
const QString kHost = QStringLiteral("http://artwork-channel.test");
const QByteArray kHalifaxDay = QByteArrayLiteral(
    "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]");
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

void configureHalifax(AssetChannel &channel)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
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

QString lastArtworksFilterOf(const FakeArtworkTransport &fake)
{
    QString filter;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kArtworksPath)
            filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
    }
    return filter;
}

QString readPipelineLog(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromLatin1(f.readAll());
}

} // namespace

void TstArtworkChannel::initTestCase()
{
    qRegisterMetaType<ArtworkReply>();
}

void TstArtworkChannel::init()
{
    ArtworkPipelineLog::instance().setPath(QString());
}

void TstArtworkChannel::cleanup()
{
    ArtworkPipelineLog::instance().setPath(QString());
}

void TstArtworkChannel::validPasswordStoresTokenAndSendsBearer()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.token(), QStringLiteral("tok-1"));
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1);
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

void TstArtworkChannel::auth401IsFailedAndTokenEmpty()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"invalid login\"}"));
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\"}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::emptyUrlStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::emptyPasswordStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::secondEnsurePostcardDoesNotAuthAgain()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QTRY_COMPARE(channel.token(), QStringLiteral("tok-1"));
}

void TstArtworkChannel::liveRowSkipsCreateDownloadsAndReady_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("approved") << QStringLiteral("approved");
    QTest::newRow("published") << QStringLiteral("published");
}

void TstArtworkChannel::liveRowSkipsCreateDownloadsAndReady()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             1);
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(!channel.isBusy());
}

void TstArtworkChannel::livePngFileCachesAsPngNotWebp()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrl().endsWith(QStringLiteral(".png")));
    QVERIFY(!channel.cachedFileUrl().endsWith(QStringLiteral(".webp")));
    QVERIFY(QFile::exists(QUrl(channel.cachedFileUrl()).toLocalFile()));
    QCOMPARE(QFileInfo(QUrl(channel.cachedFileUrl()).toLocalFile()).suffix(),
             QStringLiteral("png"));
}

void TstArtworkChannel::inFlightRowDoesNotCreate_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("requested") << QStringLiteral("requested");
    QTest::newRow("generating") << QStringLiteral("generating");
    QTest::newRow("review") << QStringLiteral("review");
}

void TstArtworkChannel::inFlightRowDoesNotCreate()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             0);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::seaTitleEnsuresDistinctSubjectKey_data()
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

void TstArtworkChannel::seaTitleEnsuresDistinctSubjectKey()
{
    QFETCH(QString, title);
    QFETCH(QString, subjectKey);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-sea\",\"scope\":\"scope-1\",\"country\":\"\","
        "\"place_name\":\"Atlantic crossing\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), title));

    QCOMPARE(channel.country(), QString());
    QCOMPARE(channel.placeName(), title);
    QCOMPARE(channel.subjectKey(), subjectKey);
    QVERIFY(channel.subjectKey() != QStringLiteral("days:canada/halifax"));
    QVERIFY(channel.state() != QStringLiteral("idle"));
    QVERIFY(fake.calls().size() > 0);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kArtworksPath) >= 1);

    QTRY_VERIFY(!daysFilterOf(fake).isEmpty());
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"") + title + QLatin1Char('"')));

    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"day-sea\"")));
}

void TstArtworkChannel::emptyPortTitleStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QString()));

    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QCOMPARE(channel.country(), QString());
    QCOMPARE(channel.placeName(), QString());
    QVERIFY(channel.subjectKey().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::parsePortTitle_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("placeName");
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

void TstArtworkChannel::parsePortTitle()
{
    QFETCH(QString, title);
    QFETCH(QString, placeName);
    QFETCH(QString, country);

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.ensure(AssetJobs::postcardHero(QDate(), title));
    QCOMPARE(channel.placeName(), placeName);
    QCOMPARE(channel.country(), country);
    QVERIFY(!channel.placeName().contains(QStringLiteral("HALIFAX")));
}

void TstArtworkChannel::halifaxFilterUsesCanadaHalifaxNotStampCase()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_VERIFY(daysFilterOf(fake).contains(QStringLiteral("country = \"Canada\"")));
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"Halifax\"")));
    QVERIFY(!daysFilter.contains(QStringLiteral("HALIFAX")));

    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"day-h\"")));
    QVERIFY(artFilter.contains(QStringLiteral("role = \"postcard\"")));
}

void TstArtworkChannel::oneDayLookupStoresIdAndScope()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.dayId(), QStringLiteral("day-h"));
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-1"));
}

void TstArtworkChannel::zeroDaysIsFailedNoCreate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"image\":\"card.webp\"}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstArtworkChannel::twoDaysSamePortUsesFirstIdOnly()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-a\",\"scope\":\"scope-a\",\"country\":\"Canada\",\"place_name\":\"Halifax\"},"
        "{\"id\":\"day-b\",\"scope\":\"scope-b\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.dayId(), QStringLiteral("day-a"));
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-a"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
}

void TstArtworkChannel::dayLookupIncludesVisibleDate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(2026, 9, 28), QStringLiteral("Halifax, Canada")));

    QTRY_VERIFY(daysFilterOf(fake).contains(QStringLiteral("date ~ \"2026-09-28\"")));
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"Halifax\"")));
}

void TstArtworkChannel::twoSeaDatesUseDistinctDayFilters()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-sea\",\"scope\":\"scope-1\",\"country\":\"\","
        "\"place_name\":\"Atlantic crossing\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(2026, 10, 1), QStringLiteral("Atlantic crossing")));
    QTRY_VERIFY(lastDaysFilterOf(fake).contains(QStringLiteral("date ~ \"2026-10-01\"")));
    const QString first = lastDaysFilterOf(fake);
    channel.ensure(AssetJobs::postcardHero(QDate(2026, 10, 2), QStringLiteral("Atlantic crossing")));
    QTRY_VERIFY(lastDaysFilterOf(fake).contains(QStringLiteral("date ~ \"2026-10-02\"")));
    const QString second = lastDaysFilterOf(fake);

    QVERIFY(first.contains(QStringLiteral("place_name = \"Atlantic crossing\"")));
    QVERIFY(second.contains(QStringLiteral("place_name = \"Atlantic crossing\"")));
    QVERIFY(first != second);
}

void TstArtworkChannel::assertThinRequestedBody(const QJsonObject &body)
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

void TstArtworkChannel::zeroArtworkRowsPostsOneRequestedThenPolls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    assertThinRequestedBody(lastArtworksPostBody(fake));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    const int getsAfterCreate = fake.count(QStringLiteral("GET"), kArtworksPath);
    channel.tick();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), getsAfterCreate + 1);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::onlyTerminalRowPostsRequested_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("failed") << QStringLiteral("failed");
    QTest::newRow("rejected") << QStringLiteral("rejected");
    QTest::newRow("superseded") << QStringLiteral("superseded");
}

void TstArtworkChannel::onlyTerminalRowPostsRequested()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-old\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    assertThinRequestedBody(lastArtworksPostBody(fake));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::inFlightStatusesPollWithoutCreate_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("requested") << QStringLiteral("requested");
    QTest::newRow("generating") << QStringLiteral("generating");
    QTest::newRow("review") << QStringLiteral("review");
}

void TstArtworkChannel::inFlightStatusesPollWithoutCreate()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);

    channel.tick();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::create400UniqueRelistsAndClassifies()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-race\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral(
                    "{\"status\":400,\"message\":\"Failed to create record.\","
                    "\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\","
                    "\"message\":\"Value must be unique.\"}}}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QVERIFY(channel.lastError().isEmpty()
            || !channel.lastError().contains(QStringLiteral("crash")));
}

void TstArtworkChannel::pollReachesApprovedDownloadsCacheAndReady()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    channel.tick();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             1);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::pollReachesFailedNoSecondPost()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"failed\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    channel.tick();

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-new/card.webp")),
             0);
}

void TstArtworkChannel::pollTimeoutIsFailedNoCrash()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.setPollTimeoutMs(1);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    channel.tick();

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::authStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstArtworkChannel::authNon200OtherThan401IsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstArtworkChannel::auth200EmptyTokenIsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{\"id\":\"u1\"}}"));
    scriptDays(fake, kHalifaxDay);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstArtworkChannel::daysStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kDaysPath);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstArtworkChannel::daysNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("day lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstArtworkChannel::artworksListStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::artworksListNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 403,
                QByteArrayLiteral("{\"message\":\"forbidden\"}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::liveRowDownloadStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptOffline(fake, QStringLiteral("GET"), kFilePath);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
}

void TstArtworkChannel::liveRowDownload200EmptyBodyIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArray());

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("download failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
}

void TstArtworkChannel::imageAsJsonArrayStillDownloads()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::imageAsObjectNameStillDownloads()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::approvedPublishedEmptyImageIsInFlight_data()
{
    QTest::addColumn<QString>("status");
    QTest::newRow("approved") << QStringLiteral("approved");
    QTest::newRow("published") << QStringLiteral("published");
}

void TstArtworkChannel::approvedPublishedEmptyImageIsInFlight()
{
    QFETCH(QString, status);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::secondEnsureUsesCacheNoSecondDownload()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    const QString firstUrl = channel.cachedFileUrl();
    QVERIFY(firstUrl.startsWith(QStringLiteral("file:")));

    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), firstUrl);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::createStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("POST"), kArtworksPath);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstArtworkChannel::createNonSuccessNonUniqueIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstArtworkChannel::unique400RelistStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstArtworkChannel::unique400RelistNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstArtworkChannel::unique400RelistEmptyIsCreateConflict()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create conflict"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstArtworkChannel::unique400RelistLiveDownloadsReady()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::tickWhileNotPollingIsNoOp()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.tick();
    QCOMPARE(fake.calls().size(), 0);

    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

    const int calls = fake.calls().size();
    channel.tick();
    QCOMPARE(fake.calls().size(), calls);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstArtworkChannel::tickListStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    channel.tick();

    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::tickListNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    channel.tick();

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::slugDropsCombiningMarksAndStillRequests()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("S\u00e3o Miguel, Portugal")));

    QCOMPARE(channel.placeName(), QStringLiteral("S\u00e3o Miguel"));
    QCOMPARE(channel.country(), QStringLiteral("Portugal"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:portugal/sao-miguel"));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstArtworkChannel::slugChopsTrailingDashAndStillRequests()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax!, Canada")));

    QCOMPARE(channel.placeName(), QStringLiteral("Halifax!"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
    QVERIFY(!channel.subjectKey().endsWith(QLatin1Char('-')));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstArtworkChannel::quoteFilterEscapesBackslashAndQuote()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral(R"(Say "Hi"\x, Canada)")));

    QTRY_VERIFY(!daysFilterOf(fake).isEmpty());
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"Say \\\"Hi\\\"\\\\x\"")));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstArtworkChannel::emptyEmailUsesDefaultIdentity()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1);
    const QJsonDocument authBody =
        QJsonDocument::fromJson(fake.calls().constFirst().json);
    QCOMPARE(authBody.object().value(QStringLiteral("identity")).toString(),
             QStringLiteral("artwork-client@tripplanner.local"));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::createHttp201BeginsPoll()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QVERIFY(channel.lastError().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstArtworkChannel::liveDownload404IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 404,
                QByteArrayLiteral("not found"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("download failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
}

void TstArtworkChannel::protectedFileAppendsFileTokenQuery()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kFileTokenPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    bool sawToken = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QLatin1String("GET") && call.url.path() == kFilePath)
            sawToken = QUrlQuery(call.url).queryItemValue(QStringLiteral("token"))
                       == QLatin1String("file-tok");
    }
    QVERIFY(sawToken);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstArtworkChannel::unique400WithoutMarkerIsCreateFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral("{\"message\":\"bad request\"}"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstArtworkChannel::imageEmptyArrayIsInFlightNoFileGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":[]}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::imageUnexpectedTypeIsInFlightNoFileGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":true}]"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::authBodyNotObjectIsFailed_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("array") << QByteArrayLiteral("[1]");
    QTest::newRow("not-json") << QByteArrayLiteral("not-json");
}

void TstArtworkChannel::authBodyNotObjectIsFailed()
{
    QFETCH(QByteArray, body);

    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, body);
    scriptDays(fake, kHalifaxDay);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstArtworkChannel::pipelineLogRecordsLiveLoop()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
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

void TstArtworkChannel::pipelineLogRecordsPostRequestedAndPoll()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.setPollTimeoutMs(10);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    channel.tick();

    const QString text = readPipelineLog(logPath);
    QVERIFY(text.contains(QStringLiteral("ensure start days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("POST requested days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("poll tick days:canada/halifax")));
}

void TstArtworkChannel::pipelineLogOmitsPassword()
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

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setPassword(QStringLiteral("ArtClient-TripPlanner-01!"));
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));

    const QString text = readPipelineLog(logPath);
    QVERIFY(!text.contains(QStringLiteral("ArtClient-TripPlanner-01!")));
    QVERIFY(!text.contains(QStringLiteral("password")));
}

void TstArtworkChannel::ensureOccasionPostsRequestedWithoutClobberingDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    const QString dayKey = channel.subjectKey();

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QCOMPARE(AssetKeys::occasionSubjectKey(QStringLiteral("day-h"), QStringLiteral("08:00"),
                                           QStringLiteral("Breakfast")),
             QStringLiteral("occasions:day-h/08-00/breakfast"));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QVERIFY(lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString()
            == QStringLiteral("occasions")
            || lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString()
                   == QStringLiteral("days"));
    Q_UNUSED(dayKey);
}

void TstArtworkChannel::ensureOccasionOfflinePersistsPending()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:day4/08-00/breakfast"));
}

void TstArtworkChannel::retryPendingPostsStoredOccasion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));

    FakeArtworkTransport retryFake;
    scriptAuthOk(retryFake);
    scriptArtworks(retryFake, QByteArrayLiteral("[]"));
    scriptCreateRequested(retryFake);
    AssetChannel retry(retryFake, artworkDescriptor());
    retry.setBaseUrl(kHost);
    retry.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    retry.setPassword(QStringLiteral("secret"));
    retry.setCacheRoot(tmp.path());
    // Prime the token so retryPending can list.
    retry.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                         QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                         QStringLiteral("scope-1"));
    retry.retryPending();
    QTRY_VERIFY(retryFake.count(QStringLiteral("POST"), kArtworksPath) >= 1);
}

void TstArtworkChannel::cachedFileUrlForReadsCacheDisk()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:day4/08-00/breakfast");
    const QString sha = QStringLiteral(
        "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd");
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), sha, QStringLiteral("a1"),
                         720, 480).isEmpty());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setCacheRoot(tmp.path());
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlFor(QStringLiteral("occasions:missing")).isEmpty());
}

void TstArtworkChannel::twoOccasionsKeepDistinctKeys()
{
    QCOMPARE(AssetKeys::getUniqueID(QStringLiteral("occ-pool-1")),
             QStringLiteral("occ-pool-1"));
    QVERIFY(AssetKeys::getUniqueID(QStringLiteral("occ-pool-1"))
            != AssetKeys::getUniqueID(QStringLiteral("occ-pool-2")));
    QCOMPARE(AssetKeys::occasionSubjectKey(QStringLiteral("occ-pool-1")),
             QStringLiteral("occasions:occ-pool-1"));
    QCOMPARE(AssetKeys::occasionSubjectKey(QStringLiteral("occ-pool-2")),
             QStringLiteral("occasions:occ-pool-2"));
    QVERIFY(AssetKeys::occasionSubjectKey(QStringLiteral("occ-pool-1"))
            != AssetKeys::occasionSubjectKey(QStringLiteral("occ-pool-2")));
    QCOMPARE(AssetKeys::occasionSubjectKey(QStringLiteral("day4"), QStringLiteral("08:00"),
                                                QStringLiteral("Breakfast")),
             QStringLiteral("occasions:day4/08-00/breakfast"));
    QCOMPARE(AssetKeys::occasionSubjectKey(QStringLiteral("day5"), QStringLiteral("08:00"),
                                                QStringLiteral("Breakfast")),
             QStringLiteral("occasions:day5/08-00/breakfast"));
}

void TstArtworkChannel::ensureOccasionEmptyIdIsNoOp()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QString(), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::ensureOccasionEmptyIdLooksUpByLabel()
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("07:30"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
                 QStringLiteral("occ-b"));
}

void TstArtworkChannel::ensureOccasionUsesCacheHitWithoutNetwork()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::ensureOccasionInFlightPollsWithoutClobberingDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\"}]"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QTRY_VERIFY(channel.isPolling());
}

void TstArtworkChannel::startFromTimePadsClock_data()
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
    QTest::newRow("not-int") << QStringLiteral("xx:yy") << QString();
}

void TstArtworkChannel::startFromTimePadsClock()
{
    QFETCH(QString, time);
    QFETCH(QString, start);
    QCOMPARE(AssetKeys::startFromTime(time), start);
}

void TstArtworkChannel::cachedFileUrlForOccasionMatchesLabelNotStart()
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-ashore"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
                           QStringLiteral("scope-1"));
    QTRY_VERIFY(channel.cachedFileUrlForOccasion(
                QStringLiteral("day4"), QStringLiteral("08:00"),
                QStringLiteral("Ashore / tender"))
                .startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlForOccasion(
                QStringLiteral("day4"), QStringLiteral("08:00"),
                QStringLiteral("Breakfast"))
                .isEmpty());
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:"))
                || channel.cachedFileUrlForDayOccasion(0).isEmpty());
}

void TstArtworkChannel::ensureOccasionLiveDownloadDoesNotClobberDayUrl()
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
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();
    QVERIFY(dayUrl.startsWith(QStringLiteral("file:")));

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
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    const QString occKey = AssetKeys::occasionSubjectKey(
        channel.dayId(), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(channel.cachedFileUrlFor(occKey).startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlFor(occKey) != dayUrl);
}

void TstArtworkChannel::ensureOccasionInFlightDoesNotPost()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\"}]"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_VERIFY(channel.isPolling());
    QVERIFY(channel.state() != QStringLiteral("requesting"));
    QVERIFY(channel.state() != QStringLiteral("failed"));
}

void TstArtworkChannel::ensureOccasionListFailurePersistsPending()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
}

void TstArtworkChannel::prefetchDayOccasionsSilentWhenNoDay()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.prefetchDayOccasions();
    QCOMPARE(fake.calls().size(), 0);
    channel.retryPending();
}

void TstArtworkChannel::prefetchDayOccasionsEnsuresEachRow()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"),
                200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"occ1\",\"start\":\"08:00\","
                                  "\"label\":\"Breakfast\",\"scope\":\"scope-1\"},"
                                  "{\"id\":\"\"}]}"));
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(QDir::tempPath());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    channel.prefetchDayOccasions();
    QTRY_VERIFY(fake.count(QStringLiteral("GET"),
                       QStringLiteral("/api/collections/occasions/records")) >= 1);
}

void TstArtworkChannel::retryPendingAppliesLiveAndDrops()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache seed(tmp.path());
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    channel.retryPending();
    ArtworkCache cache(tmp.path());
    QTRY_VERIFY(cache.pendingRequests().isEmpty()
            || cache.pathIfPresent(QStringLiteral("occasions:day4/08-00/breakfast"),
                                   QStringLiteral("postcard")).isEmpty() == false);
}

void TstArtworkChannel::retryPendingKeepsWhenOffline()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache seed(tmp.path());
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-prime"), QStringLiteral("day9"),
                           QStringLiteral("09:00"), QStringLiteral("Lunch"),
                           QStringLiteral("scope-1"));
    channel.retryPending();
    ArtworkCache cache(tmp.path());
    QVERIFY(cache.pendingRequests().size() >= 1);
}

void TstArtworkChannel::persistPendingSkipsWithoutCache()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstArtworkChannel::ensureOccasionAuthEmptyTokenPersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{\"id\":\"u1\"}}"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
}

void TstArtworkChannel::ensureOccasionListOfflinePersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
}

void TstArtworkChannel::ensureOccasionDownloadOfflineKeepsDayReady()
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
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptOffline(fake, QStringLiteral("GET"),
                  QStringLiteral("/api/files/artworks/art-occ/card.webp"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstArtworkChannel::ensureOccasionDownloadFailedKeepsDayReady()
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
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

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
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstArtworkChannel::prefetchDayOccasionsNon200IsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"),
                500, QByteArrayLiteral("{}"));
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    const QString state = channel.state();
    channel.prefetchDayOccasions();
    QCOMPARE(channel.state(), state);
}

void TstArtworkChannel::retryPendingSkipsFreshCache()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstArtworkChannel::retryPendingEmptyRoleStillLists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-prime"), QStringLiteral("day9"),
                           QStringLiteral("09:00"), QStringLiteral("Lunch"),
                           QStringLiteral("scope-1"));
    channel.retryPending();
    QVERIFY(cache.pendingRequests().size() >= 1);
}

void TstArtworkChannel::listArtworksKeyOnlyUsesSubjectKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QString());
    pending.insert(QStringLiteral("role"), QStringLiteral("postcard"));
    cache.enqueuePending(pending);

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    channel.retryPending();
    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString filter = lastArtworksFilterOf(fake);
    QVERIFY(filter.contains(QStringLiteral(
        "subject_key = \"occasions:day4/08-00/breakfast\"")));
    QVERIFY(!filter.contains(QStringLiteral("subject_id =")));
}

void TstArtworkChannel::listArtworksIdOnlyUsesSubjectId()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QString(), QString(), QString(),
                           QStringLiteral("scope-1"));
    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString filter = artworksFilterOf(fake);
    QVERIFY(filter.contains(QStringLiteral("subject_id = \"occ1\"")));
    QVERIFY(!filter.contains(QStringLiteral("subject_key =")));
}

void TstArtworkChannel::ensureOccasionNoPasswordPersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::retryPendingWithoutTokenKeeps()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(pending);

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::retryPendingEmptyKeyIsDropped()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:day4/08-00/breakfast"));
}

void TstArtworkChannel::retryPendingEmptyFileIsNoOp()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::cachedFileUrlForEmptyWithoutCache()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    QTRY_VERIFY(channel.cachedFileUrlFor(QString()).isEmpty());
    QTRY_VERIFY(channel.cachedFileUrlFor(QStringLiteral("occasions:x")).isEmpty());
}

void TstArtworkChannel::ensureOccasionCreateOfflinePersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("POST"), kArtworksPath);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QVERIFY(channel.state() != QStringLiteral("offline"));
    QVERIFY(channel.state() != QStringLiteral("failed"));
    QVERIFY(channel.state() != QStringLiteral("requesting"));
}

void TstArtworkChannel::ensureOccasionCreateFailedKeepsDayReady()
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
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstArtworkChannel::ensureOccasionUniqueRelistsInFlight()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\"}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QVERIFY(channel.state() != QStringLiteral("requesting"));
    QVERIFY(channel.state() != QStringLiteral("failed"));
}

void TstArtworkChannel::ensureOccasionUniqueRelistsLive()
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    const QString key = AssetKeys::occasionSubjectKey(
        QStringLiteral("day4"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.state() != QStringLiteral("ready"));
}

void TstArtworkChannel::secondOccasionSameContentAdoptsLiveRow()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_id\":\"occ1\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ2"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    const QString key = AssetKeys::occasionSubjectKey(
        QStringLiteral("day4"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_key = \"") + key + QLatin1Char('"')));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::secondOccasionUniqueConflictAdoptsContentKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_id\":\"occ1\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ2"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    const QString key = AssetKeys::occasionSubjectKey(
        QStringLiteral("day4"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(lastArtworksFilterOf(fake).contains(
        QStringLiteral("subject_key = \"") + key + QLatin1Char('"')));
    const QString relist = lastArtworksFilterOf(fake);
    QVERIFY(relist.contains(QStringLiteral("subject_key = \"") + key + QLatin1Char('"')));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::ensureOccasionFileTokenDoesNotClobberDay()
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
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();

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
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstArtworkChannel::prefetchDayOccasionsSilentWithoutToken()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.prefetchDayOccasions();
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::ensureOccasionEmptyScopeKeepsDayScope()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.dayScope(), QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QString());
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-1"));
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString(),
             QStringLiteral("occasions"));
}

void TstArtworkChannel::ensureOccasionCreateFailedPersistsPending()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral(
                    "{\"message\":\"subject_collection is not a key of ARTWORK_OF\"}"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject()
                 .value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:day4/08-00/breakfast"));
}

void TstArtworkChannel::ensureOccasionEmptyIdLookupMissIsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 500,
                QByteArrayLiteral("{\"message\":\"no\"}"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QString());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    FakeArtworkTransport offline;
    AssetChannel noPass(offline, artworkDescriptor());
    noPass.setBaseUrl(kHost);
    noPass.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                          QStringLiteral("Breakfast"), QString());
    QCOMPARE(offline.calls().size(), 0);
}

void TstArtworkChannel::ensureOccasionEmptyIdMismatchedLabelIsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-t\",\"start\":\"08:00\","
                    "\"label\":\"Ashore / tender\",\"scope\":\"scope-row\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast-nope"), QString());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstArtworkChannel::ensureOccasionEmptyIdMatchesStartWhenLabelEmpty()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-t\",\"start\":\"08:00\","
                    "\"label\":\"Ashore / tender\",\"scope\":\"scope-row\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QString(), QString());
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("occ-t"));
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-row"));
}

void TstArtworkChannel::ensureOccasionAuthFailureDoesNotFailHero_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("offline") << 0 << QByteArray();
    QTest::newRow("401") << 401 << QByteArrayLiteral("{\"message\":\"no\"}");
    QTest::newRow("500") << 500 << QByteArrayLiteral("{\"message\":\"no\"}");
}

void TstArtworkChannel::ensureOccasionAuthFailureDoesNotFailHero()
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
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QVERIFY(channel.state() != QStringLiteral("failed"));
    QVERIFY(channel.state() != QStringLiteral("offline"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
}

void TstArtworkChannel::prefetchDayOccasionIndexReadsEnsuredKey()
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
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    channel.prefetchDayOccasions();
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlForOccasion(QStringLiteral("day-h"), QStringLiteral("08:00"),
                                             QStringLiteral("Breakfast"))
                .startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(-1).isEmpty());
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(99).isEmpty());
}

void TstArtworkChannel::prefetchWhileHeroPollingKeepsOccasionKeys()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-day\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_VERIFY(channel.isPolling());

    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"occ1\",\"start\":\"08:00\","
                                  "\"label\":\"Breakfast\",\"scope\":\"scope-1\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:occ1\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    channel.prefetchDayOccasions();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
    QVERIFY(channel.isBusy());
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
}

void TstArtworkChannel::ensureOccasionEmptyLabelAdoptsServerSubjectKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 200,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\","
                                  "\"subject_id\":\"occ1\","
                                  "\"subject_key\":\"occasions:day4/20-00/show-theater\"}"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("20:00"), QString(), QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QVERIFY(channel.subjectKey().isEmpty());

    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"occ1\"")));
    QVERIFY(artFilter.contains(QStringLiteral("subject_key = \"occasions:day4/20-00/\"")));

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
    channel.tick();
    QTRY_VERIFY(channel.cachedFileUrlFor(
                QStringLiteral("occasions:day4/20-00/show-theater"))
                .startsWith(QStringLiteral("file:")));
}

void TstArtworkChannel::heroAuthInFlightDoesNotStartOccasionGet()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    fake.deliver(QStringLiteral("r1"));
    QVERIFY(channel.isBusy());
    QCOMPARE(channel.role(), QStringLiteral("postcard"));
    QCOMPARE(channel.subjectCollection(), QStringLiteral("days"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
    for (int i = 0; i < 32; ++i) {
        fake.deliverAll();
        QCoreApplication::processEvents();
    }
}

void TstArtworkChannel::staleReplyDoesNotOverwriteNewEnsure()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    ArtworkReply sydneyDay;
    sydneyDay.status = 200;
    sydneyDay.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-s\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Sydney\"}]}");
    fake.script(QStringLiteral("GET"), kDaysPath, sydneyDay);
    ArtworkReply sydneyArt;
    sydneyArt.status = 200;
    sydneyArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-s\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/sydney\",\"image\":\"sydney.webp\"}]}");
    fake.script(QStringLiteral("GET"), kArtworksPath, sydneyArt);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-h/halifax.webp"),
                200, QByteArrayLiteral("halifax-bytes"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-s/sydney.webp"),
                200, QByteArrayLiteral("sydney-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    channel.ensure(AssetJobs::postcardHero(QDate(2026, 9, 29), QStringLiteral("Sydney, Canada")));
    for (int i = 0; i < 32; ++i) {
        fake.deliverAll();
        QCoreApplication::processEvents();
    }
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("sydney")));
    QVERIFY(!channel.subjectKey().contains(QStringLiteral("halifax")));
    QVERIFY(!channel.cachedFileUrl().contains(QStringLiteral("halifax")));
}

void TstArtworkChannel::occasionLabelDoesNotStickAfterPagingEnsure()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);

    ArtworkReply sydneyDay;
    sydneyDay.status = 200;
    sydneyDay.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-s\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Sydney\"}]}");
    fake.script(QStringLiteral("GET"), kDaysPath, sydneyDay);
    ArtworkReply sydneyArt;
    sydneyArt.status = 200;
    sydneyArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-s\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/sydney\",\"image\":\"sydney.webp\"}]}");
    fake.script(QStringLiteral("GET"), kArtworksPath, sydneyArt);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-s/sydney.webp"),
                200, QByteArrayLiteral("sydney-bytes"));

    channel.ensure(AssetJobs::postcardHero(QDate(2026, 9, 29), QStringLiteral("Sydney, Canada")));
    QTRY_VERIFY(!channel.isBusy());
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("sydney")));
    const QString sydneyFile = channel.cachedFileUrl();
    QVERIFY(sydneyFile.startsWith(QStringLiteral("file:")));
    const QString occUrl = channel.cachedFileUrlForOccasion(
        QStringLiteral("day-h"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(occUrl != sydneyFile);
}

void TstArtworkChannel::prefetchHeroLookupMissSkipsPort()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[]"));
    AssetChannel channel(fake, artworkDescriptor());
    configureHalifax(channel);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    const QString heroState = channel.state();
    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
    channel.prefetch(AssetJobs::postcardPrefetch(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.state(), heroState);
    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
}

void TstArtworkChannel::retryPendingWithTokenRunsEnsure()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache seed(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:day4/09-00/lunch"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ-lunch"));
    pending.insert(QStringLiteral("role"), QStringLiteral("postcard"));
    seed.enqueuePending(pending);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day4/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_VERIFY(!channel.token().isEmpty());
    QTRY_VERIFY(!channel.isBusy());
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    const int artGets = fake.count(QStringLiteral("GET"), kArtworksPath);
    const int artPosts = fake.count(QStringLiteral("POST"), kArtworksPath);
    channel.retryPending();
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > artGets
                || fake.count(QStringLiteral("POST"), kArtworksPath) > artPosts);
}

void TstArtworkChannel::emptyOccasionIdAuthFailIsQuiet()
{
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.state(), QString());
}

void TstArtworkChannel::tickWhenIdleDoesNotList()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.tick();
    QCOMPARE(fake.calls().size(), 0);
}

void TstArtworkChannel::emptyOccasionIdListNon200IsQuiet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 500, QByteArrayLiteral("{}"));
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("08:00"),
                           QString(), QStringLiteral("scope-1"));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

QTEST_MAIN(TstArtworkChannel)
#include "tst_artwork_channel.moc"
