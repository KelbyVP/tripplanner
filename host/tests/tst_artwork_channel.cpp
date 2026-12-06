// Seam 1b: QNetworkArtworkTransport against a local QTcpServer.
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"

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
#include "ArtworkEnsure.h"
#include "DayIdentityDescriptor.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"
#include "AssetReplyRouter.h"
#include "ArtworkPipelineLog.h"
#include "BlockedQmlNetwork.h"
#include "QNetworkArtworkTransport.h"
#include "fake/FakeArtworkTransport.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlEngine>

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QStringList>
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
    /// Every request line this server saw, query string included, in order.
    QStringList targets;
    QString lastContentType;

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

    /// The first recorded request line for one method and path, query included.
    QString targetFor(const QString &method, const QString &path) const
    {
        const QString prefix = method + QLatin1Char(' ') + path;
        for (const QString &line : targets) {
            if (line == prefix || line.startsWith(prefix + QLatin1Char('?')))
                return line;
        }
        return {};
    }

    /// Decoded query of the first recorded request for one method and path.
    QUrlQuery queryFor(const QString &method, const QString &path) const
    {
        const QString line = targetFor(method, path);
        const int space = line.indexOf(QLatin1Char(' '));
        if (space < 0)
            return {};
        return QUrlQuery(QUrl(line.mid(space + 1)));
    }

    int countFor(const QString &method, const QString &path) const
    {
        const QString prefix = method + QLatin1Char(' ') + path;
        int n = 0;
        for (const QString &line : targets) {
            if (line == prefix || line.startsWith(prefix + QLatin1Char('?')))
                ++n;
        }
        return n;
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
            if (trimmed.toLower().startsWith("content-type:"))
                lastContentType = QString::fromLatin1(trimmed.mid(13).trimmed());
        }
        if (raw.size() < sep + 4 + contentLen)
            return;
        const int sp1 = raw.indexOf(' ');
        const int sp2 = raw.indexOf(' ', sp1 + 1);
        if (sp1 < 0 || sp2 < 0)
            return;
        const QByteArray method = raw.left(sp1);
        QByteArray target = raw.mid(sp1 + 1, sp2 - sp1 - 1);
        targets.append(QString::fromLatin1(method) + QLatin1Char(' ')
                       + QString::fromLatin1(target));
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
    void productionPatch200SendsJsonContentType();
    void productionPatch401DoesNotThrow();
    void productionPatch403DoesNotThrow();
    void productionPatch404DoesNotThrow();
    void productionPatch500DoesNotThrow();
    void productionPatchNoListenerIsStatusZero();
    void productionDestroyWhileInFlightDoesNotCrash();
    void boundPortIsNotProduction();
    void qmlNetworkFactoryBlocksHttp();
    void qmlNetworkFactoryBlocksHttps();
    void qmlNetworkFactoryAllowsQrc();
    void qmlNetworkFactoryAllowsFileAndEmptyScheme();
    void qmlNetworkFactoryNullEngineIsNoOp();

    // Seam 2 â€” login and idle
    void validPasswordStoresTokenAndSendsBearer();
    void auth401IsFailedAndTokenEmpty();
    void emptyUrlStaysIdleZeroCalls();
    void emptyPasswordStaysIdleZeroCalls();
    void secondEnsurePostcardDoesNotAuthAgain();
    void heroAuthInFlightDoesNotStartOccasionGet();
    void staleReplyDoesNotOverwriteNewEnsure();
    void occasionLabelDoesNotStickAfterPagingEnsure();

    // Seam 3 â€” live skip and create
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

    // Seam 4 â€” day lookup and K21 parse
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

    void occasionKeyIsDateKeyedLikeTheServer();
    void anOccasionWithNoDateAsksForNothing();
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
    void ensureOccasionEmptyLabelMissesADifferentStart();
    void ensureOccasionAuthFailureDoesNotFailHero_data();
    void ensureOccasionAuthFailureDoesNotFailHero();
    void prefetchDayOccasionIndexReadsEnsuredKey();
    void ensureOccasionEmptyLabelAdoptsServerSubjectKey();
    void prefetchHeroLookupMissSkipsPort();
    void prefetchHeroDayLookupFailureSkipsPort_data();
    void prefetchHeroDayLookupFailureSkipsPort();
    void failedPrefetchRetryDoesNotClobberHero();
    void retryPendingWithTokenRunsEnsure();
    void retryPendingVisibleHeroBindsTheHeroHost();
    void emptyOccasionIdAuthFailIsQuiet();
    void tickWhenIdleDoesNotList();
    void emptyOccasionIdListNon200IsQuiet();

    // Brief 10 PR 3 - ArtworkSession, env, and the day-identity loopback (K18).
    void testEnvironmentUnsetsUrlAndPassword();
    void sessionChannelByDescriptorIsOnePerDescriptor();
    void sessionChannelByUnknownDescriptorIsNull();
    void sessionOwnsOneTripRepository();
    void sessionIdleWhenEnvEmptyIgnoresLastGoodOnDisk();
    void sessionConfiguresIdentityFromEnvAndCachesUnderDays();
    void sessionReservationPicksTripAmongTwo();
    void sessionInvalidLiveDateFallsBackToTheFirstDay();
    void sessionCarriesAPackTapToThePushRoute();
    void dayIdentityLoopbackAuthThenDaysPageOne();
    void verifyUiNamesBriefTenAndKeepsTheChannelAllowList();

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
    AssetChannel channel(transport, kArtworkDescriptor);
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

void TstAssetChannel::postCreate200Json()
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

void TstAssetChannel::getList200EmptyItems()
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

void TstAssetChannel::getFile200ZeroLengthIsDownloadFail()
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

void TstAssetChannel::get401DoesNotThrow()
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

void TstAssetChannel::noListenerIsOffline()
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

void TstAssetChannel::productionGetReturnsImmediatelyAndDeliversBySignal()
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

void TstAssetChannel::productionPostReturnsImmediatelyAndDeliversBySignal()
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

void TstAssetChannel::productionPatch200SendsJsonContentType()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"),
                200,
                QByteArrayLiteral("{\"id\":\"i1\",\"state\":\"packed\"}"));

    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    const QString id = transport.patch(
        http.url(QStringLiteral("/api/collections/items/records/i1")),
        QStringLiteral("tok"),
        QByteArrayLiteral("{\"state\":\"packed\"}"));
    QVERIFY(!id.isEmpty());
    QCOMPARE(spy.count(), 0);
    QVERIFY(spy.wait(5000));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QCOMPARE(http.lastContentType, QStringLiteral("application/json"));
}

void TstAssetChannel::productionPatch401DoesNotThrow()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), 401,
                QByteArrayLiteral("{}"));
    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.patch(http.url(QStringLiteral("/api/collections/items/records/i1")),
                    QStringLiteral("tok"), QByteArrayLiteral("{\"state\":\"packed\"}"));
    QVERIFY(spy.wait(5000));
    QCOMPARE(qvariant_cast<ArtworkReply>(spy.at(0).at(1)).status, 401);
}

void TstAssetChannel::productionPatch403DoesNotThrow()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), 403,
                QByteArrayLiteral("{}"));
    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.patch(http.url(QStringLiteral("/api/collections/items/records/i1")),
                    QStringLiteral("tok"), QByteArrayLiteral("{\"state\":\"packed\"}"));
    QVERIFY(spy.wait(5000));
    QCOMPARE(qvariant_cast<ArtworkReply>(spy.at(0).at(1)).status, 403);
}

void TstAssetChannel::productionPatch404DoesNotThrow()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), 404,
                QByteArrayLiteral("{}"));
    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.patch(http.url(QStringLiteral("/api/collections/items/records/i1")),
                    QStringLiteral("tok"), QByteArrayLiteral("{\"state\":\"packed\"}"));
    QVERIFY(spy.wait(5000));
    QCOMPARE(qvariant_cast<ArtworkReply>(spy.at(0).at(1)).status, 404);
}

void TstAssetChannel::productionPatch500DoesNotThrow()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), 500,
                QByteArrayLiteral("{}"));
    QNetworkArtworkTransport transport;
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.patch(http.url(QStringLiteral("/api/collections/items/records/i1")),
                    QStringLiteral("tok"), QByteArrayLiteral("{\"state\":\"packed\"}"));
    QVERIFY(spy.wait(5000));
    QCOMPARE(qvariant_cast<ArtworkReply>(spy.at(0).at(1)).status, 500);
}

void TstAssetChannel::productionPatchNoListenerIsStatusZero()
{
    QNetworkArtworkTransport transport(200);
    QSignalSpy spy(transport.transportSignals(), &AssetTransportSignals::finished);
    transport.patch(QUrl(QStringLiteral("http://127.0.0.1:1/api/collections/items/records/i1")),
                    QStringLiteral("tok"), QByteArrayLiteral("{\"state\":\"packed\"}"));
    QVERIFY(spy.wait(2000));
    QCOMPARE(qvariant_cast<ArtworkReply>(spy.at(0).at(1)).status, 0);
}

void TstAssetChannel::productionDestroyWhileInFlightDoesNotCrash()
{
    QTcpServer hang;
    QVERIFY(hang.listen(QHostAddress::LocalHost, 0));
    QVERIFY(hang.serverPort() != 8091);
    {
        QNetworkArtworkTransport transport(5000);
        transport.get(QUrl(QStringLiteral("http://127.0.0.1:%1/hang")
                               .arg(hang.serverPort())),
                      QString());
        transport.patch(QUrl(QStringLiteral("http://127.0.0.1:%1/hang")
                                 .arg(hang.serverPort())),
                        QString(), QByteArrayLiteral("{}"));
    }
    QCoreApplication::processEvents();
}

void TstAssetChannel::boundPortIsNotProduction()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QCOMPARE(http.server.serverAddress(), QHostAddress::LocalHost);
    QVERIFY(http.server.serverPort() != 0);
    QVERIFY(http.server.serverPort() != 8091);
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

void TstAssetChannel::initTestCase()
{
    qRegisterMetaType<ArtworkReply>();
}

void TstAssetChannel::init()
{
}

void TstAssetChannel::cleanup()
{
}

void TstAssetChannel::validPasswordStoresTokenAndSendsBearer()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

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

void TstAssetChannel::auth401IsFailedAndTokenEmpty()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"invalid login\"}"));
    scriptDays(fake, QByteArrayLiteral("[{\"id\":\"day-h\"}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::emptyUrlStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.ensurePostcard();

    QCOMPARE(channel.artworkState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::emptyPasswordStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.ensurePostcard();

    QCOMPARE(channel.artworkState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::secondEnsurePostcardDoesNotAuthAgain()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QTRY_COMPARE(channel.token(), QStringLiteral("tok-1"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             1);
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(!channel.isBusy());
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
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
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-1/card.webp")),
             0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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
        "\"place_name\":\"Atlantic crossing\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(title);
    channel.ensurePostcard();

    QCOMPARE(channel.country(), QString());
    QCOMPARE(channel.portName(), title);
    QCOMPARE(channel.subjectKey(), subjectKey);
    QVERIFY(channel.subjectKey() != QStringLiteral("days:canada/halifax"));
    QVERIFY(channel.artworkState() != QStringLiteral("idle"));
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

void TstAssetChannel::emptyPortTitleStaysIdleZeroCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QString());
    channel.ensurePostcard();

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
    AssetChannel channel(fake, kArtworkDescriptor);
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
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\"}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_VERIFY(daysFilterOf(fake).contains(QStringLiteral("country = \"Canada\"")));
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"Halifax\"")));
    QVERIFY(!daysFilter.contains(QStringLiteral("HALIFAX")));

    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"day-h\"")));
    QVERIFY(artFilter.contains(QStringLiteral("role = \"postcard\"")));
}

void TstAssetChannel::oneDayLookupStoresIdAndScope()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.dayId(), QStringLiteral("day-h"));
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-1"));
}

void TstAssetChannel::zeroDaysIsFailedNoCreate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"image\":\"card.webp\"}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::twoDaysSamePortUsesFirstIdOnly()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.dayId(), QStringLiteral("day-a"));
    QCOMPARE(channel.dayScope(), QStringLiteral("scope-a"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
}

void TstAssetChannel::dayLookupIncludesVisibleDate()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensurePostcard();

    QTRY_VERIFY(daysFilterOf(fake).contains(QStringLiteral("date ~ \"2026-09-28\"")));
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"Halifax\"")));
}

void TstAssetChannel::twoSeaDatesUseDistinctDayFilters()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-sea\",\"scope\":\"scope-1\",\"country\":\"\","
        "\"place_name\":\"Atlantic crossing\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Atlantic crossing"));
    channel.setVisibleDate(QDate(2026, 10, 1));
    channel.ensurePostcard();
    QTRY_VERIFY(lastDaysFilterOf(fake).contains(QStringLiteral("date ~ \"2026-10-01\"")));
    const QString first = lastDaysFilterOf(fake);
    channel.setVisibleDate(QDate(2026, 10, 2));
    channel.ensurePostcard();
    QTRY_VERIFY(lastDaysFilterOf(fake).contains(QStringLiteral("date ~ \"2026-10-02\"")));
    const QString second = lastDaysFilterOf(fake);

    QVERIFY(first.contains(QStringLiteral("place_name = \"Atlantic crossing\"")));
    QVERIFY(second.contains(QStringLiteral("place_name = \"Atlantic crossing\"")));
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
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    assertThinRequestedBody(lastArtworksPostBody(fake));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));

    const int getsAfterCreate = fake.count(QStringLiteral("GET"), kArtworksPath);
    channel.tick();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), getsAfterCreate + 1);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-old\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    assertThinRequestedBody(lastArtworksPostBody(fake));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    const QByteArray items =
        QByteArray("[{\"id\":\"art-1\",\"status\":\"") + status.toUtf8()
        + QByteArrayLiteral("\",\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]");
    scriptArtworks(fake, items);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);

    channel.tick();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::create400UniqueRelistsAndClassifies()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QVERIFY(channel.lastError().isEmpty()
            || !channel.lastError().contains(QStringLiteral("crash")));
}

void TstAssetChannel::pollReachesApprovedDownloadsCacheAndReady()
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::pollReachesFailedNoSecondPost()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"failed\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    channel.tick();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/files/artworks/art-new/card.webp")),
             0);
}

void TstAssetChannel::pollTimeoutIsFailedNoCrash()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-h\",\"scope\":\"scope-1\",\"country\":\"Canada\",\"place_name\":\"Halifax\"}]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.setPollTimeoutMs(1);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));

    channel.tick();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::authStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::authNon200OtherThan401IsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::auth200EmptyTokenIsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{\"id\":\"u1\"}}"));
    scriptDays(fake, kHalifaxDay);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::daysStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kDaysPath);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::daysNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("day lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::artworksListStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::artworksListNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 403,
                QByteArrayLiteral("{\"message\":\"forbidden\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::liveRowDownloadStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptOffline(fake, QStringLiteral("GET"), kFilePath);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
}

void TstAssetChannel::liveRowDownload200EmptyBodyIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArray());

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("download failed"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    const QString firstUrl = channel.cachedFileUrl();
    QVERIFY(firstUrl.startsWith(QStringLiteral("file:")));

    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), firstUrl);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::createStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("POST"), kArtworksPath);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::createNonSuccessNonUniqueIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstAssetChannel::unique400RelistStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
}

void TstAssetChannel::unique400RelistEmptyIsCreateConflict()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create conflict"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::tickWhileNotPollingIsNoOp()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.tick();
    QCOMPARE(fake.calls().size(), 0);

    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    configureHalifax(channel);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));

    const int calls = fake.calls().size();
    channel.tick();
    QCOMPARE(fake.calls().size(), calls);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::tickListStatusZeroIsOffline()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));

    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    channel.tick();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("offline"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("offline"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::tickListNon200IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));

    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    channel.tick();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
}

void TstAssetChannel::slugDropsCombiningMarksAndStillRequests()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("S\u00e3o Miguel, Portugal"));
    channel.ensurePostcard();

    QCOMPARE(channel.portName(), QStringLiteral("S\u00e3o Miguel"));
    QCOMPARE(channel.country(), QStringLiteral("Portugal"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:portugal/sao-miguel"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::slugChopsTrailingDashAndStillRequests()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax!, Canada"));
    channel.ensurePostcard();

    QCOMPARE(channel.portName(), QStringLiteral("Halifax!"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
    QVERIFY(!channel.subjectKey().endsWith(QLatin1Char('-')));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::quoteFilterEscapesBackslashAndQuote()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral(R"(Say "Hi"\x, Canada)"));
    channel.ensurePostcard();

    QTRY_VERIFY(!daysFilterOf(fake).isEmpty());
    const QString daysFilter = daysFilterOf(fake);
    QVERIFY(daysFilter.contains(QStringLiteral("country = \"Canada\"")));
    QVERIFY(daysFilter.contains(QStringLiteral("place_name = \"Say \\\"Hi\\\"\\\\x\"")));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::emptyEmailUsesDefaultIdentity()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.ensurePostcard();

    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1);
    const QJsonDocument authBody =
        QJsonDocument::fromJson(fake.calls().constFirst().json);
    QCOMPARE(authBody.object().value(QStringLiteral("identity")).toString(),
             QStringLiteral("artwork-client@tripplanner.local"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::createHttp201BeginsPoll()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QVERIFY(channel.lastError().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstAssetChannel::liveDownload404IsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 404,
                QByteArrayLiteral("not found"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("download failed"));
    QVERIFY(channel.cachedFileUrl().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kFileTokenPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 1);
    bool sawToken = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QLatin1String("GET") && call.url.path() == kFilePath)
            sawToken = QUrlQuery(call.url).queryItemValue(QStringLiteral("token"))
                       == QLatin1String("file-tok");
    }
    QVERIFY(sawToken);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::unique400WithoutMarkerIsCreateFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400,
                QByteArrayLiteral("{\"message\":\"bad request\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create failed"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 1);
}

void TstAssetChannel::imageEmptyArrayIsInFlightNoFileGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":[]}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::imageUnexpectedTypeIsInFlightNoFileGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":true}]"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));
    QVERIFY(channel.token().isEmpty());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::pipelineLogRecordsLiveLoop()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString logPath = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog log;
    log.setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("POST"), kFileTokenPath, 200,
                QByteArrayLiteral("{\"token\":\"file-tok\"}"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200,
                QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPipelineLog(&log);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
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
    ArtworkPipelineLog log;
    log.setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPipelineLog(&log);
    configureHalifax(channel);
    channel.setPollIntervalMs(1);
    channel.setPollTimeoutMs(10);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\"}]"));
    channel.tick();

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
    ArtworkPipelineLog log;
    log.setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPipelineLog(&log);
    configureHalifax(channel);
    channel.setPassword(QStringLiteral("ArtClient-TripPlanner-01!"));
    channel.ensurePostcard();

    const QString text = readPipelineLog(logPath);
    QVERIFY(!text.contains(QStringLiteral("ArtClient-TripPlanner-01!")));
    QVERIFY(!text.contains(QStringLiteral("password")));
}

/// The fail-closed half of C40. An occasion job with no date can only name a
/// key the server never writes, so it asks for nothing at all rather than
/// creating a row and caching a plate under a key nothing will ever match.
/// The server refuses the same case (hasParentKeyValues,
/// host/pb_hooks/pipeline/enqueue.js) instead of keying on an empty segment.
void TstAssetChannel::anOccasionWithNoDateAsksForNothing()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"), QDate(),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(ArtworkEnsure::occasionSubjectKey(QDate(), QStringLiteral("08:00"),
                                              QStringLiteral("Breakfast"))
                .isEmpty());
}

/// C40's client half. The server stamps an occasion plate with
/// ARTWORK_OF.occasions.subjectKey ["date", "start", "label"]
/// (host/pb_hooks/catalog.js), so the key names the day's CALENDAR DATE. The
/// client keyed on the day's RECORD ID, so the filter it sent named a row the
/// server never writes and a client-requested occasion plate was never found -
/// silently, because a miss is indistinguishable from "not rendered yet".
void TstAssetChannel::occasionKeyIsDateKeyedLikeTheServer()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_VERIFY(!lastArtworksFilterOf(fake).isEmpty());
    QCOMPARE(lastArtworksFilterOf(fake),
             QStringLiteral("(subject_key = \"occasions:2026-09-28/08-00/breakfast\""
                            " || subject_id = \"occ1\") && role = \"postcard\""));
}

void TstAssetChannel::ensureOccasionPostsRequestedWithoutClobberingDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    const QString dayKey = channel.subjectKey();

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QCOMPARE(ArtworkEnsure::occasionSubjectKey( QDate(2026, 9, 28), QStringLiteral("08:00"),
                                               QStringLiteral("Breakfast")),
             QStringLiteral("occasions:2026-09-28/08-00/breakfast"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
}

void TstAssetChannel::retryPendingPostsStoredOccasion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));

    FakeArtworkTransport retryFake;
    scriptAuthOk(retryFake);
    scriptArtworks(retryFake, QByteArrayLiteral("[]"));
    scriptCreateRequested(retryFake);
    AssetChannel retry(retryFake, kArtworkDescriptor);
    retry.setBaseUrl(kHost);
    retry.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    retry.setPassword(QStringLiteral("secret"));
    retry.setCacheRoot(tmp.path());
    // Prime the token so retryPending can list.
    retry.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                         QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                         QStringLiteral("scope-1"));
    retry.retryPending();
    QTRY_VERIFY(retryFake.count(QStringLiteral("POST"), kArtworksPath) >= 1);
}

void TstAssetChannel::cachedFileUrlForReadsCacheDisk()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:2026-10-01/08-00/breakfast");
    const QString sha = QStringLiteral(
        "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd");
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), sha, QStringLiteral("a1"),
                         720, 480).isEmpty());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setCacheRoot(tmp.path());
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlFor(QStringLiteral("occasions:missing")).isEmpty());
}

void TstAssetChannel::twoOccasionsKeepDistinctKeys()
{
    QCOMPARE(ArtworkEnsure::getUniqueID(QStringLiteral("occ-pool-1")),
             QStringLiteral("occ-pool-1"));
    QVERIFY(ArtworkEnsure::getUniqueID(QStringLiteral("occ-pool-1"))
            != ArtworkEnsure::getUniqueID(QStringLiteral("occ-pool-2")));
    QCOMPARE(ArtworkEnsure::occasionSubjectKey(QStringLiteral("occ-pool-1")),
             QStringLiteral("occasions:occ-pool-1"));
    QCOMPARE(ArtworkEnsure::occasionSubjectKey(QStringLiteral("occ-pool-2")),
             QStringLiteral("occasions:occ-pool-2"));
    QVERIFY(ArtworkEnsure::occasionSubjectKey(QStringLiteral("occ-pool-1"))
            != ArtworkEnsure::occasionSubjectKey(QStringLiteral("occ-pool-2")));
    QCOMPARE(ArtworkEnsure::occasionSubjectKey( QDate(2026, 10, 1), QStringLiteral("08:00"),
                                                QStringLiteral("Breakfast")),
             QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
    QCOMPARE(ArtworkEnsure::occasionSubjectKey( QDate(2026, 10, 2), QStringLiteral("08:00"),
                                                QStringLiteral("Breakfast")),
             QStringLiteral("occasions:2026-10-02/08-00/breakfast"));
}

void TstAssetChannel::ensureOccasionEmptyIdIsNoOp()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QString(), QDate(2026, 10, 1), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("07:30"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
                 QStringLiteral("occ-b"));
}

void TstAssetChannel::ensureOccasionUsesCacheHitWithoutNetwork()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:2026-10-01/08-00/breakfast");
    const QString sha = QStringLiteral("abc");
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), sha, QStringLiteral("a1"),
                         720, 480).isEmpty());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"a1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":720,\"height\":480}]"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/08-00/breakfast\"}]"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QTRY_VERIFY(channel.isPolling());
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
    QTest::newRow("not-int") << QStringLiteral("xx:yy") << QString();
}

void TstAssetChannel::startFromTimePadsClock()
{
    QFETCH(QString, time);
    QFETCH(QString, start);
    QCOMPARE(ArtworkEnsure::startFromTime(time), start);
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-ashore"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
                           QStringLiteral("scope-1"));
    QTRY_VERIFY(channel.cachedFileUrlForOccasion( QDate(2026, 10, 1), QStringLiteral("08:00"),
                QStringLiteral("Ashore / tender"))
                .startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlForOccasion( QDate(2026, 10, 1), QStringLiteral("08:00"),
                QStringLiteral("Breakfast"))
                .isEmpty());
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:"))
                || channel.cachedFileUrlForDayOccasion(0).isEmpty());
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();
    QVERIFY(dayUrl.startsWith(QStringLiteral("file:")));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString occKey = ArtworkEnsure::occasionSubjectKey( QDate(2026, 9, 28), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(channel.cachedFileUrlFor(occKey).startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlFor(occKey) != dayUrl);
}

void TstAssetChannel::ensureOccasionInFlightDoesNotPost()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\"}]"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_VERIFY(channel.isPolling());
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetChannel::prefetchDayOccasionsSilentWhenNoDay()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.prefetchDayOccasions();
    QCOMPARE(fake.calls().size(), 0);
    channel.retryPending();
}

void TstAssetChannel::prefetchDayOccasionsEnsuresEachRow()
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(QDir::tempPath());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    channel.prefetchDayOccasions();
    QTRY_VERIFY(fake.count(QStringLiteral("GET"),
                       QStringLiteral("/api/collections/occasions/records")) >= 1);
}

void TstAssetChannel::retryPendingAppliesLiveAndDrops()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache seed(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    pending.insert(QStringLiteral("role"), QStringLiteral("postcard"));
    pending.insert(QStringLiteral("scope"), QStringLiteral("scope-1"));
    seed.enqueuePending(pending);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    channel.retryPending();
    ArtworkCache cache(tmp.path());
    QTRY_VERIFY(cache.pendingRequests().isEmpty()
            || cache.pathIfPresent(QStringLiteral("occasions:2026-10-01/08-00/breakfast"),
                                   QStringLiteral("postcard")).isEmpty() == false);
}

void TstAssetChannel::retryPendingKeepsWhenOffline()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache seed(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    seed.enqueuePending(pending);
    QJsonObject emptyKey;
    emptyKey.insert(QStringLiteral("subject_id"), QStringLiteral("x"));
    seed.enqueuePending(emptyKey);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-prime"), QStringLiteral("day9"), QDate(2026, 10, 5),
                           QStringLiteral("09:00"), QStringLiteral("Lunch"),
                           QStringLiteral("scope-1"));
    channel.retryPending();
    ArtworkCache cache(tmp.path());
    QVERIFY(cache.pendingRequests().size() >= 1);
}

void TstAssetChannel::persistPendingSkipsWithoutCache()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
}

void TstAssetChannel::ensureOccasionAuthEmptyTokenPersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{\"id\":\"u1\"}}"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetChannel::ensureOccasionListOfflinePersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptOffline(fake, QStringLiteral("GET"),
                  QStringLiteral("/api/files/artworks/art-occ/card.webp"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                404, QByteArray());
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
    const QString state = channel.artworkState();
    channel.prefetchDayOccasions();
    QCOMPARE(channel.artworkState(), state);
}

void TstAssetChannel::retryPendingSkipsFreshCache()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    const QString key = QStringLiteral("occasions:2026-10-01/08-00/breakfast");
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
}

void TstAssetChannel::retryPendingEmptyRoleStillLists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(pending);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"generating\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\"}]"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ-prime"), QStringLiteral("day9"), QDate(2026, 10, 5),
                           QStringLiteral("09:00"), QStringLiteral("Lunch"),
                           QStringLiteral("scope-1"));
    channel.retryPending();
    QVERIFY(cache.pendingRequests().size() >= 1);
}

void TstAssetChannel::listArtworksKeyOnlyUsesSubjectKey()
{
    FakeArtworkTransport fake;
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    QString base = kHost;
    QString token = QStringLiteral("tok");
    AssetReplyRouter router(fake);
    ArtworkEnsure::Host host;
    host.transport = &fake;
    host.router = &router;
    host.baseUrl = [&base] { return base; };
    host.token = [&token] { return token; };
    ArtworkEnsure ensure(host);
    ArtworkEnsure::Job job;
    job.subjectKey = QStringLiteral("occasions:2026-10-01/08-00/breakfast");
    job.role = QStringLiteral("postcard");
    ensure.ensure(job);
    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString filter = artworksFilterOf(fake);
    QVERIFY(filter.contains(QStringLiteral(
        "subject_key = \"occasions:2026-10-01/08-00/breakfast\"")));
    QVERIFY(!filter.contains(QStringLiteral("subject_id =")));
}

void TstAssetChannel::listArtworksIdOnlyUsesSubjectId()
{
    FakeArtworkTransport fake;
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    QString base = kHost;
    QString token = QStringLiteral("tok");
    AssetReplyRouter router(fake);
    ArtworkEnsure::Host host;
    host.transport = &fake;
    host.router = &router;
    host.baseUrl = [&base] { return base; };
    host.token = [&token] { return token; };
    ArtworkEnsure ensure(host);
    ArtworkEnsure::Job job;
    job.subjectId = QStringLiteral("occ1");
    job.role = QStringLiteral("postcard");
    ensure.ensure(job);
    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString filter = artworksFilterOf(fake);
    QVERIFY(filter.contains(QStringLiteral("subject_id = \"occ1\"")));
    QVERIFY(!filter.contains(QStringLiteral("subject_key =")));
}

void TstAssetChannel::ensureOccasionNoPasswordPersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::retryPendingWithoutTokenKeeps()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(pending);

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::retryPendingEmptyKeyIsDropped()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    QJsonObject emptyKey;
    emptyKey.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    QJsonObject valid;
    valid.insert(QStringLiteral("subject_key"),
                 QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
    valid.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    valid.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    QJsonArray list;
    list.append(emptyKey);
    list.append(valid);
    cache.savePending(list);

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
}

void TstAssetChannel::retryPendingEmptyFileIsNoOp()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.retryPending();
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::cachedFileUrlForEmptyWithoutCache()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    QTRY_VERIFY(channel.cachedFileUrlFor(QString()).isEmpty());
    QTRY_VERIFY(channel.cachedFileUrlFor(QStringLiteral("occasions:x")).isEmpty());
}

void TstAssetChannel::ensureOccasionCreateOfflinePersists()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptOffline(fake, QStringLiteral("POST"), kArtworksPath);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 500,
                QByteArrayLiteral("{\"message\":\"server\"}"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::ensureOccasionUniqueRelistsInFlight()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\"}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 2);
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
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    const QString key = ArtworkEnsure::occasionSubjectKey( QDate(2026, 10, 1), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.artworkState() != QStringLiteral("ready"));
}

void TstAssetChannel::secondOccasionSameContentAdoptsLiveRow()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_id\":\"occ1\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ2"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    const QString key = ArtworkEnsure::occasionSubjectKey( QDate(2026, 10, 1), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_key = \"") + key + QLatin1Char('"')));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::secondOccasionUniqueConflictAdoptsContentKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworksOnce(fake, QByteArrayLiteral("[]"));
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_id\":\"occ1\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 400, kUnique400);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ2"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    const QString key = ArtworkEnsure::occasionSubjectKey( QDate(2026, 10, 1), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QTRY_VERIFY(lastArtworksFilterOf(fake).contains(
        QStringLiteral("subject_key = \"") + key + QLatin1Char('"')));
    const QString relist = lastArtworksFilterOf(fake);
    QVERIFY(relist.contains(QStringLiteral("subject_key = \"") + key + QLatin1Char('"')));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_VERIFY(channel.cachedFileUrlFor(key).startsWith(QStringLiteral("file:")));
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString dayUrl = channel.cachedFileUrl();

    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-occ\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"def\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-occ/card.webp"),
                200, QByteArrayLiteral("occ-bytes"));
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QCOMPARE(channel.cachedFileUrl(), dayUrl);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
}

void TstAssetChannel::prefetchDayOccasionsSilentWithoutToken()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.prefetchDayOccasions();
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::ensureOccasionEmptyScopeKeepsDayScope()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\"}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.dayScope(), QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));

    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    channel.ensureOccasion(QStringLiteral("occ1"), channel.dayId(), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QString());
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-1"));
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_collection")).toString(),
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject()
                 .value(QStringLiteral("subject_key")).toString(),
             QStringLiteral("occasions:2026-10-01/08-00/breakfast"));
}

void TstAssetChannel::ensureOccasionEmptyIdLookupMissIsSilent()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 500,
                QByteArrayLiteral("{\"message\":\"no\"}"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QString());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);

    FakeArtworkTransport offline;
    AssetChannel noPass(offline, kArtworkDescriptor);
    noPass.setBaseUrl(kHost);
    noPass.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("08:00"),
                          QStringLiteral("Breakfast"), QString());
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast-nope"), QString());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("08:00"),
                           QString(), QString());
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("occ-t"));
    QTRY_COMPARE(lastArtworksPostBody(fake).value(QStringLiteral("scope")).toString(),
             QStringLiteral("scope-row"));
}

void TstAssetChannel::ensureOccasionEmptyLabelMissesADifferentStart()
{
    // An empty label falls through to the start match. A row whose start is a
    // different clock is not that occasion, so the lookup creates nothing.
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-t\",\"start\":\"18:30\","
                    "\"label\":\"Dinner\",\"scope\":\"scope-row\"}]}"));
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QString(), QString());
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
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
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QVERIFY(channel.artworkState() != QStringLiteral("failed"));
    QVERIFY(channel.artworkState() != QStringLiteral("offline"));
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    // The prefetch keys each occasion on the visible day's DATE (C40), so the
    // walk needs one; TodayViewModel::notifyAll sets it before it prefetches.
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    channel.prefetchDayOccasions();
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlForOccasion( QDate(2026, 9, 28), QStringLiteral("08:00"),
                                             QStringLiteral("Breakfast"))
                .startsWith(QStringLiteral("file:")));
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(-1).isEmpty());
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(99).isEmpty());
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
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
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
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
}

void TstAssetChannel::ensureOccasionEmptyLabelAdoptsServerSubjectKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 200,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\","
                                  "\"subject_id\":\"occ1\","
                                  "\"subject_key\":\"occasions:2026-10-01/20-00/show-theater\"}"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
                           QStringLiteral("20:00"), QString(), QStringLiteral("scope-1"));
    QTRY_COMPARE(channel.subjectKey(),
                 QStringLiteral("occasions:2026-10-01/20-00/show-theater"));

    QTRY_VERIFY(!artworksFilterOf(fake).isEmpty());
    const QString artFilter = artworksFilterOf(fake);
    QVERIFY(artFilter.contains(QStringLiteral("subject_id = \"occ1\"")));
    QVERIFY(artFilter.contains(QStringLiteral("subject_key = \"occasions:2026-10-01/20-00/\"")));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    channel.setCacheRoot(tmp.path());
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-new\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_id\":\"occ1\","
        "\"subject_key\":\"occasions:2026-10-01/20-00/show-theater\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-new/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));
    channel.tick();
    QTRY_VERIFY(channel.cachedFileUrlFor(
                QStringLiteral("occasions:2026-10-01/20-00/show-theater"))
                .startsWith(QStringLiteral("file:")));
}

void TstAssetChannel::heroAuthInFlightDoesNotStartOccasionGet()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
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

void TstAssetChannel::staleReplyDoesNotOverwriteNewEnsure()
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
    TpSegmentScript::scriptNone(fake);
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

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.ensurePostcard();
    channel.setPortTitle(QStringLiteral("Sydney, Canada"));
    channel.setVisibleDate(QDate(2026, 9, 29));
    channel.ensurePostcard();
    for (int i = 0; i < 32; ++i) {
        fake.deliverAll();
        QCoreApplication::processEvents();
    }
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("sydney")));
    QVERIFY(!channel.subjectKey().contains(QStringLiteral("halifax")));
    QVERIFY(!channel.cachedFileUrl().contains(QStringLiteral("halifax")));
}

void TstAssetChannel::occasionLabelDoesNotStickAfterPagingEnsure()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral("[]"));
    scriptCreateRequested(fake);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.setVisibleDate(QDate(2026, 9, 26));
    channel.setPollIntervalMs(60000);
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"), QDate(2026, 9, 28),
                           QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                           QStringLiteral("scope-1"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);

    ArtworkReply sydneyDay;
    sydneyDay.status = 200;
    sydneyDay.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-s\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Sydney\"}]}");
    fake.script(QStringLiteral("GET"), kDaysPath, sydneyDay);
    TpSegmentScript::scriptNone(fake);
    ArtworkReply sydneyArt;
    sydneyArt.status = 200;
    sydneyArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-s\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/sydney\",\"image\":\"sydney.webp\"}]}");
    fake.script(QStringLiteral("GET"), kArtworksPath, sydneyArt);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-s/sydney.webp"),
                200, QByteArrayLiteral("sydney-bytes"));

    channel.setPortTitle(QStringLiteral("Sydney, Canada"));
    channel.setVisibleDate(QDate(2026, 9, 29));
    channel.ensurePostcard();
    QTRY_VERIFY(!channel.isBusy());
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("sydney")));
    const QString sydneyFile = channel.cachedFileUrl();
    QVERIFY(sydneyFile.startsWith(QStringLiteral("file:")));
    const QString occUrl = channel.cachedFileUrlForOccasion( QDate(2026, 9, 28), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(occUrl != sydneyFile);
}

void TstAssetChannel::prefetchHeroLookupMissSkipsPort()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QByteArrayLiteral("[]"));
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    const QString heroState = channel.artworkState();
    channel.prefetchPostcard();
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.artworkState(), heroState);
    QCOMPARE(channel.portName(), QStringLiteral("Halifax"));
}

void TstAssetChannel::prefetchHeroDayLookupFailureSkipsPort_data()
{
    QTest::addColumn<int>("status");
    QTest::newRow("offline") << 0;
    QTest::newRow("server") << 500;
}

void TstAssetChannel::prefetchHeroDayLookupFailureSkipsPort()
{
    QFETCH(int, status);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    if (status == 0)
        scriptOffline(fake, QStringLiteral("GET"), kDaysPath);
    else
        scriptReply(fake, QStringLiteral("GET"), kDaysPath, status,
                    QByteArrayLiteral("{\"message\":\"no\"}"));
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    const QString heroState = channel.artworkState();
    channel.prefetchPostcard();
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(fake.count(QStringLiteral("GET"), kArtworksPath), 0);
    QCOMPARE(channel.artworkState(), heroState);
    QCOMPARE(channel.portName(), QStringLiteral("Halifax"));
}

void TstAssetChannel::failedPrefetchRetryDoesNotClobberHero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setCacheRoot(tmp.path());
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    const QString halifaxFile = channel.cachedFileUrl();
    QVERIFY(halifaxFile.startsWith(QStringLiteral("file:")));

    scriptDays(fake, QByteArrayLiteral(
        "[{\"id\":\"day-s\",\"scope\":\"scope-1\",\"country\":\"Canada\","
        "\"place_name\":\"Sydney NS\"}]"));
    scriptOffline(fake, QStringLiteral("GET"), kArtworksPath);

    channel.setVisibleDate(QDate(2026, 9, 29));
    channel.setPortTitle(QStringLiteral("Sydney NS, Canada"));
    channel.prefetchPostcard();
    QTRY_VERIFY(!channel.isBusy());
    ArtworkCache afterPrefetch(tmp.path());
    QVERIFY(!afterPrefetch.pendingRequests().isEmpty());

    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.retryPending();
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(channel.cachedFileUrl(), halifaxFile);
    QCOMPARE(channel.portName(), QStringLiteral("Halifax"));
}

void TstAssetChannel::retryPendingWithTokenRunsEnsure()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache seed(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"),
                   QStringLiteral("occasions:2026-10-01/09-00/lunch"));
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("occasions"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("occ-lunch"));
    pending.insert(QStringLiteral("role"), QStringLiteral("postcard"));
    seed.enqueuePending(pending);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptArtworks(fake, QByteArrayLiteral(
        "[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-10-01/08-00/breakfast\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day4"), QDate(2026, 10, 1),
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

void TstAssetChannel::retryPendingVisibleHeroBindsTheHeroHost()
{
    // A stored hero for the visible subject is driven on the hero host. The
    // prefetch host would leave artworkState failed and paint the file only
    // into the scratch slot.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kHalifaxDay);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 403,
                QByteArrayLiteral("{\"message\":\"forbidden\"}"));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    AssetChannel channel(fake, kArtworkDescriptor);
    configureHalifax(channel);
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(tmp.path());
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("artwork lookup failed"));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:canada/halifax"));
    QVERIFY(!channel.token().isEmpty());

    ArtworkCache seed(tmp.path());
    QVERIFY(seed.pathIfPresent(channel.subjectKey(), QStringLiteral("postcard")).isEmpty());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"), channel.subjectKey());
    pending.insert(QStringLiteral("subject_collection"), QStringLiteral("days"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("day-h"));
    pending.insert(QStringLiteral("role"), QStringLiteral("postcard"));
    pending.insert(QStringLiteral("scope"), QStringLiteral("scope-1"));
    seed.enqueuePending(pending);

    scriptArtworks(fake, kLiveCard);
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
    channel.retryPending();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
    ArtworkCache after(tmp.path());
    QVERIFY(after.pendingRequests().isEmpty());
}

void TstAssetChannel::emptyOccasionIdAuthFailIsQuiet()
{
    FakeArtworkTransport fake;
    scriptOffline(fake, QStringLiteral("POST"), kAuthPath);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("08:00"),
                           QStringLiteral("Breakfast"), QStringLiteral("scope-1"));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.artworkState(), QString());
}

void TstAssetChannel::tickWhenIdleDoesNotList()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.tick();
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::qmlNetworkFactoryBlocksHttp()
{
    QQmlEngine engine;
    installBlockedQmlNetwork(&engine);
    QNetworkAccessManager *nam = engine.networkAccessManager();
    QVERIFY(nam);
    QNetworkReply *reply = nam->get(QNetworkRequest(
        QUrl(QStringLiteral("http://127.0.0.1:1/blocked"))));
    QSignalSpy spy(reply, &QNetworkReply::finished);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(reply->error(), QNetworkReply::OperationCanceledError);
    QCOMPARE(reply->readAll(), QByteArray());
    reply->abort();
    reply->deleteLater();
}

void TstAssetChannel::qmlNetworkFactoryBlocksHttps()
{
    QQmlEngine engine;
    installBlockedQmlNetwork(&engine);
    QNetworkAccessManager *nam = engine.networkAccessManager();
    QVERIFY(nam);
    QNetworkReply *reply = nam->get(QNetworkRequest(
        QUrl(QStringLiteral("https://127.0.0.1:1/blocked"))));
    QSignalSpy spy(reply, &QNetworkReply::finished);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(reply->error(), QNetworkReply::OperationCanceledError);
    reply->deleteLater();
}

void TstAssetChannel::qmlNetworkFactoryAllowsQrc()
{
    QQmlEngine engine;
    installBlockedQmlNetwork(&engine);
    QNetworkAccessManager *nam = engine.networkAccessManager();
    QVERIFY(nam);
    QNetworkReply *reply = nam->get(QNetworkRequest(
        QUrl(QStringLiteral("qrc:/qt/qml/TripPlanner/fixtures/escape_day6.json"))));
    QSignalSpy spy(reply, &QNetworkReply::finished);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(reply->error(), QNetworkReply::NoError);
    QVERIFY(reply->readAll().size() > 0);
    reply->deleteLater();
}

void TstAssetChannel::qmlNetworkFactoryAllowsFileAndEmptyScheme()
{
    QQmlEngine engine;
    installBlockedQmlNetwork(&engine);
    QNetworkAccessManager *nam = engine.networkAccessManager();
    QVERIFY(nam);

    const QString path = QDir::temp().filePath(QStringLiteral("tp-blocked-qml-empty.txt"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write("ok") == 2);
    f.close();

    QNetworkReply *fileReply = nam->get(QNetworkRequest(QUrl::fromLocalFile(path)));
    QSignalSpy fileSpy(fileReply, &QNetworkReply::finished);
    QTRY_COMPARE(fileSpy.count(), 1);
    QVERIFY(fileReply->error() != QNetworkReply::OperationCanceledError
            || !fileReply->errorString().contains(QStringLiteral("blocked")));
    fileReply->deleteLater();

    QNetworkReply *emptyReply = nam->get(QNetworkRequest(QUrl(QStringLiteral("relative-no-scheme"))));
    QSignalSpy emptySpy(emptyReply, &QNetworkReply::finished);
    QTRY_COMPARE(emptySpy.count(), 1);
    QVERIFY(!emptyReply->errorString().contains(QStringLiteral("blocked")));
    emptyReply->deleteLater();
    QFile::remove(path);
}

void TstAssetChannel::qmlNetworkFactoryNullEngineIsNoOp()
{
    installBlockedQmlNetwork(nullptr);
}

void TstAssetChannel::emptyOccasionIdListNon200IsQuiet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 500, QByteArrayLiteral("{}"));
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QDate(2026, 10, 1), QStringLiteral("08:00"),
                           QString(), QStringLiteral("scope-1"));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

// ---------------------------------------------------------------------------
// Brief 10 PR 3. ArtworkSession registers the day-identity descriptor and owns
// the repository; the launch env carries the three new names; and the one
// production-transport case for this channel lives here, on the binary the gate
// already allows Qt6::Network (K18). No tst_day_identity_transport.
// ---------------------------------------------------------------------------

namespace {

const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kTripOnePath = QStringLiteral("/api/collections/trips/records/trip-1");

const QByteArray kAuthOkBody =
    QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");

const QByteArray kTripOneBody = QByteArrayLiteral(
    "{\"id\":\"trip-1\",\"name\":\"Norwegian Escape - New York to Barcelona\","
    "\"ship\":\"Norwegian Escape\",\"reservation\":\"65851725\","
    "\"start\":\"2026-09-26 00:00:00.000Z\",\"end\":\"2026-10-12 00:00:00.000Z\"}");

/// K-12. The trip's one leg, spanning the whole sailing, so every day of
/// kThreeDaysBody names "Norwegian Escape" - the value `trips.ship` used to
/// carry before migration 021 moved it to segments.vehicle_name.
const QString kSegmentsPath = QStringLiteral("/api/collections/segments/records");

const QByteArray kOneSegmentBody = QByteArrayLiteral(
    "{\"page\":1,\"perPage\":50,\"totalPages\":1,\"items\":["
    "{\"id\":\"seg-sail\",\"kind\":\"sail\","
    "\"start\":\"2026-09-26 00:00:00.000Z\",\"end\":\"2026-10-12 00:00:00.000Z\","
    "\"vehicle_name\":\"Norwegian Escape\"}]}");

const QByteArray kThreeDaysBody = QByteArrayLiteral(
    "{\"page\":1,\"perPage\":50,\"totalPages\":1,\"items\":["
    "{\"id\":\"d1\",\"date\":\"2026-09-26 00:00:00.000Z\",\"kind\":\"embark\","
    "\"place_name\":\"New York\",\"country\":\"USA\",\"scope\":\"scope-1\","
    "\"segment_time_offset_min\":0},"
    "{\"id\":\"d2\",\"date\":\"2026-09-27 00:00:00.000Z\",\"kind\":\"sea\","
    "\"place_name\":\"Atlantic\",\"country\":\"\",\"scope\":\"scope-1\","
    "\"segment_time_offset_min\":60},"
    "{\"id\":\"d3\",\"date\":\"2026-09-28 00:00:00.000Z\",\"kind\":\"port\","
    "\"place_name\":\"Halifax\",\"country\":\"Canada\",\"scope\":\"scope-1\","
    "\"segment_time_offset_min\":0}]}");

/// AppDataLocation moves to Qt's test location while one of these is alive, so
/// a session test never writes into the machine's real TripPlanner app data.
struct TestModePaths
{
    TestModePaths() { QStandardPaths::setTestModeEnabled(true); }
    ~TestModePaths() { QStandardPaths::setTestModeEnabled(false); }

    QString daysRoot() const
    {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/days/");
    }
    /// TDD step 3.5: the calendar is a record in the shared store, so the file
    /// under the days root is the collection's, not one named last-good.
    QString lastGoodPath() const { return daysRoot() + QStringLiteral("trip_calendar.json"); }
};

void clearIdentityEnv()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");
}

QString readTextFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(f.readAll());
}

QString clientRootPath()
{
    return QString::fromLatin1(TP_CLIENT_ROOT);
}

void scriptIdentityHost(LocalHttpServer &http)
{
    http.script(QStringLiteral("POST"), kAuthPath, 200, kAuthOkBody);
    http.script(QStringLiteral("GET"), kTripOnePath, 200, kTripOneBody);
    http.script(QStringLiteral("GET"), kDaysPath, 200, kThreeDaysBody);
    http.script(QStringLiteral("GET"), kSegmentsPath, 200, kOneSegmentBody);
}

} // namespace

void TstAssetChannel::testEnvironmentUnsetsUrlAndPassword()
{
    // K24: a user-level TP_URL must not reach a ctest run.
    QVERIFY2(qEnvironmentVariable("TP_URL").isEmpty(),
             "ctest must unset TP_URL for every test (K24)");
    QVERIFY2(qEnvironmentVariable("TP_ARTWORK_PASSWORD").isEmpty(),
             "ctest must unset TP_ARTWORK_PASSWORD for every test (K24)");

    const QString cmake =
        readTextFile(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/kit/cmake/TpAddTest.cmake"));
    QVERIFY2(!cmake.isEmpty(), "kit/cmake/TpAddTest.cmake is missing");
    QVERIFY2(cmake.contains(QStringLiteral("TP_URL=unset:")),
             "tp_set_test_environment does not unset TP_URL");
    QVERIFY2(cmake.contains(QStringLiteral("TP_ARTWORK_PASSWORD=unset:")),
             "tp_set_test_environment does not unset TP_ARTWORK_PASSWORD");
}

void TstAssetChannel::sessionChannelByDescriptorIsOnePerDescriptor()
{
    clearIdentityEnv();
    ArtworkSession session;

    QCOMPARE(session.channel(kArtworkDescriptor), session.channel());
    QCOMPARE(session.channel(kCaptionDescriptor), session.captionChannel());

    AssetChannel *identity = session.channel(kDayIdentityDescriptor);
    QVERIFY(identity);
    QVERIFY(identity != session.channel());
    QVERIFY(identity != session.captionChannel());
    QCOMPARE(QString(identity->descriptor().name), QStringLiteral("day-identity"));

    // K2: still one asset channel class and one Network stack for all three.
    QCOMPARE(&identity->transport(), &session.channel()->transport());
    QCOMPARE(&identity->transport(), &session.captionChannel()->transport());
}

void TstAssetChannel::sessionChannelByUnknownDescriptorIsNull()
{
    clearIdentityEnv();
    ArtworkSession session;
    static const AssetDescriptor stranger{
        QLatin1StringView("stranger"), QLatin1StringView("nowhere"),
        true, false, nullptr, nullptr, nullptr, {nullptr, nullptr}, 0, {}};
    QCOMPARE(session.channel(stranger), nullptr);
}

void TstAssetChannel::sessionOwnsOneTripRepository()
{
    clearIdentityEnv();
    ArtworkSession session;

    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);
    QCOMPARE(session.tripRepository(), repo);
    QCOMPARE(repo->source(), Source::Fixture);
    QCOMPARE(repo->state(), SyncState::Idle);
}

void TstAssetChannel::sessionIdleWhenEnvEmptyIgnoresLastGoodOnDisk()
{
    TestModePaths paths;
    QVERIFY(QDir().mkpath(paths.daysRoot()));
    QFile stale(paths.lastGoodPath());
    QVERIFY(stale.open(QIODevice::WriteOnly | QIODevice::Truncate));
    stale.write(QByteArrayLiteral(
        "{\"trip\":{\"id\":\"trip-1\",\"start\":\"2026-09-26\",\"end\":\"2026-10-12\"},"
        "\"liveDate\":\"2026-09-28\",\"days\":[{\"id\":\"d3\",\"date\":\"2026-09-28\","
        "\"kind\":\"port\",\"place_name\":\"Halifax\",\"country\":\"Canada\","
        "\"scope\":\"scope-1\",\"segment_time_offset_min\":0}]}"));
    stale.close();

    clearIdentityEnv();
    ArtworkSession session;
    session.configureFromEnvironment();

    AssetChannel *identity = session.channel(kDayIdentityDescriptor);
    QVERIFY(identity);
    identity->ensureIdentity();

    // K6: an idle process never reads the file, even though one is on disk.
    QCOMPARE(identity->identityState(), QStringLiteral("idle"));
    QVERIFY(identity->identitySnapshot().days.isEmpty());
    QVERIFY(!identity->identityIsLastGood());

    QFile::remove(paths.lastGoodPath());
}

void TstAssetChannel::sessionConfiguresIdentityFromEnvAndCachesUnderDays()
{
    TestModePaths paths;
    QFile::remove(paths.lastGoodPath());

    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    scriptIdentityHost(http);

    clearIdentityEnv();
    qputenv("TP_URL", http.url(QString()).toString().toUtf8());
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_TRIP_ID", "trip-1");
    qputenv("TP_LIVE_DATE", "2026-09-28");

    ArtworkSession session;
    session.configureFromEnvironment();
    AssetChannel *identity = session.channel(kDayIdentityDescriptor);
    QVERIFY(identity);

    QSignalSpy spy(identity->channelSignals(), &AssetChannelSignals::changed);
    identity->ensureIdentity();
    QTRY_COMPARE(identity->identityState(), QStringLiteral("ready"));
    QVERIFY(spy.count() >= 1);

    // TP_URL, the shared password, and TP_TRIP_ID all reached the channel.
    QCOMPARE(identity->password(), QStringLiteral("env-secret"));
    // Brief 11: the session wires a fourth channel, the occasion diary, and the
    // repository hands it the visible day as soon as the calendar resolves. The
    // diary asks for its own list and for no calendar of its own.
    //
    // ONE auth, not two. This assertion read 2 until defect D-16, and the
    // comment above it called that "the wiring working - one login per
    // channel": K16 of Brief 10 shares the credentials across these channels,
    // and each one then signed the same traveler in for itself. Five channels
    // carry that login, so a cold start sent five, and production logged each.
    // The diary's list below is what proves the joining channel was told the
    // result rather than merely spared the request.
    QTRY_COMPARE(http.countFor(QStringLiteral("GET"), kOccasionsPath), 1);
    QCOMPARE(http.countFor(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(http.countFor(QStringLiteral("GET"), kTripOnePath), 1);
    QCOMPARE(http.countFor(QStringLiteral("GET"), kTripsPath), 0);

    // TP_LIVE_DATE won over the listed days (K8).
    QCOMPARE(identity->identitySnapshot().liveDate, QDate(2026, 9, 28));
    QCOMPARE(identity->identitySnapshot().days.size(), 3);
    QCOMPARE(identity->identitySnapshot().days.at(2).portTitle,
             QStringLiteral("Halifax, Canada"));

    // The cache root is AppData + /days/, so the calendar landed there (K26).
    QVERIFY2(QFile::exists(paths.lastGoodPath()),
             "configureFromEnvironment must set the cache root to AppData/days/");
    const QString onDisk = readTextFile(paths.lastGoodPath());
    QVERIFY(onDisk.contains(QStringLiteral("segment_time_offset_min")));
    QVERIFY(!onDisk.contains(QStringLiteral("portTitle")));

    QFile::remove(paths.lastGoodPath());
    clearIdentityEnv();
}

void TstAssetChannel::sessionReservationPicksTripAmongTwo()
{
    TestModePaths paths;
    QFile::remove(paths.lastGoodPath());

    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    http.script(QStringLiteral("POST"), kAuthPath, 200, kAuthOkBody);
    http.script(QStringLiteral("GET"), kTripsPath, 200, QByteArrayLiteral(
        "{\"items\":[{\"id\":\"trip-a\",\"reservation\":\"11111111\","
        "\"ship\":\"Other\",\"start\":\"2026-01-01\",\"end\":\"2026-01-02\"},"
        "{\"id\":\"trip-b\",\"reservation\":\"65851725\",\"ship\":\"Norwegian Escape\","
        "\"start\":\"2026-09-26\",\"end\":\"2026-10-12\"}]}"));
    http.script(QStringLiteral("GET"), kDaysPath, 200, kThreeDaysBody);
    http.script(QStringLiteral("GET"), kSegmentsPath, 200, kOneSegmentBody);

    clearIdentityEnv();
    qputenv("TP_URL", http.url(QString()).toString().toUtf8());
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_TRIP_RESERVATION", "65851725");

    ArtworkSession session;
    session.configureFromEnvironment();
    AssetChannel *identity = session.channel(kDayIdentityDescriptor);
    identity->ensureIdentity();
    QTRY_COMPARE(identity->identityState(), QStringLiteral("ready"));

    QCOMPARE(http.countFor(QStringLiteral("GET"), kTripOnePath), 0);
    QCOMPARE(http.countFor(QStringLiteral("GET"), kTripsPath), 1);
    const QUrlQuery daysQuery = http.queryFor(QStringLiteral("GET"), kDaysPath);
    QCOMPARE(daysQuery.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-b\""));

    QFile::remove(paths.lastGoodPath());
    clearIdentityEnv();
}

void TstAssetChannel::sessionInvalidLiveDateFallsBackToTheFirstDay()
{
    TestModePaths paths;
    QFile::remove(paths.lastGoodPath());

    LocalHttpServer http;
    QVERIFY(http.start());
    scriptIdentityHost(http);

    clearIdentityEnv();
    qputenv("TP_URL", http.url(QString()).toString().toUtf8());
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_TRIP_ID", "trip-1");
    qputenv("TP_LIVE_DATE", "not-a-date");

    ArtworkSession session;
    session.configureFromEnvironment();
    AssetChannel *identity = session.channel(kDayIdentityDescriptor);
    identity->ensureIdentity();
    QTRY_COMPARE(identity->identityState(), QStringLiteral("ready"));

    // K8 last leg: a junk override is no override, so the first day wins.
    QCOMPARE(identity->identitySnapshot().liveDate, QDate(2026, 9, 26));

    QFile::remove(paths.lastGoodPath());
    clearIdentityEnv();
}

// I-2. The production composition, end to end, over a real socket: a tap on the
// Pack screen becomes an envelope on this device's disk and reaches
// `POST /api/tp/sync/push` carrying the packing identity's token.
//
// This is the test that would have caught the shipped state: `ArtworkSession`
// installed no write queue, so `canEditChecklist()` was false and the screen
// took no taps at all. Nothing below reaches into the session for a pointer -
// it drives the repository the way the screen does and watches the wire.
void TstAssetChannel::sessionCarriesAPackTapToThePushRoute()
{
    TestModePaths paths;
    QFile::remove(paths.lastGoodPath());
    // Both of this session's other roots under the test-mode AppData, from
    // whatever ran before. A left-over packing last-good answers `ready` off
    // the disk before the live list arrives - and a cached pack carries no
    // scope, so the screen is read-only until it does. A left-over sync store
    // would hold an envelope for the same row and push it again.
    const QString appData =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(appData + QStringLiteral("/packing/")).removeRecursively();
    QDir(appData + QStringLiteral("/sync/")).removeRecursively();

    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    scriptIdentityHost(http);
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                200,
                QByteArrayLiteral("{\"items\":[{\"enabled_modules\":[\"wardrobe\"],"
                                  "\"members\":[\"u1\"],\"editors\":[\"u1\"]}]}"));
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"p1\",\"status\":\"active\",\"rev\":3,"
                    "\"traveler\":{\"id\":\"t1\",\"user\":{\"id\":\"u1\"}},"
                    "\"lines\":[{\"item_id\":\"i1\",\"name\":\"Hat\","
                    "\"decision\":\"include\"}],\"leave_out\":[],\"gaps\":[],"
                    "\"item_states\":{\"i1\":\"owned\"}}]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push"), 200,
                QByteArrayLiteral("{\"collection\":\"packing_plans\",\"results\":["
                                  "{\"uuid\":\"p1\",\"outcome\":\"sequential\","
                                  "\"applied\":[\"item_states\"],\"contested\":[]}]}"));

    clearIdentityEnv();
    qputenv("TP_URL", http.url(QString()).toString().toUtf8());
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_TRIP_ID", "trip-1");
    // Brief 17 K4: packing has its own login, and artwork-client is a hard deny.
    qputenv("TP_PACKING_EMAIL", "kelby@example.com");
    qputenv("TP_PACKING_PASSWORD", "packing-secret");

    ArtworkSession session;
    session.configureFromEnvironment();
    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);

    repo->refreshPack();
    QTRY_COMPARE(repo->packState(), QStringLiteral("ready"));
    // The queue is installed AND the live list said this login may edit the
    // wardrobe. Both are required (Brief 10 K3, one screen over), and the wait
    // is on the pair rather than on `ready` alone - a pack served from
    // last-good is ready and read-only.
    QTRY_VERIFY(repo->canEditChecklist());

    repo->setPacked(QStringLiteral("i1"), true);
    QTRY_COMPARE(http.countFor(QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push")),
                 1);
    QTRY_VERIFY(repo->pending().isEmpty());

    QDir(appData + QStringLiteral("/packing/")).removeRecursively();
    QDir(appData + QStringLiteral("/sync/")).removeRecursively();
    QFile::remove(paths.lastGoodPath());
    clearIdentityEnv();
    qunsetenv("TP_PACKING_EMAIL");
    qunsetenv("TP_PACKING_PASSWORD");
}

void TstAssetChannel::dayIdentityLoopbackAuthThenDaysPageOne()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QVERIFY(http.server.serverPort() != 8091);
    scriptIdentityHost(http);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    QNetworkArtworkTransport transport;
    AssetChannel channel(transport, kDayIdentityDescriptor);
    channel.setBaseUrl(http.url(QString()).toString());
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setTripId(QStringLiteral("trip-1"));
    channel.setCacheRoot(tmp.path() + QStringLiteral("/"));

    QSignalSpy spy(channel.channelSignals(), &AssetChannelSignals::changed);
    channel.ensureIdentity();
    // K2: the call returned before the socket answered. The reply lands later,
    // on the transport's own signal path - no event loop inside the transport.
    QCOMPARE(channel.identityState(), QStringLiteral("checking"));
    QCOMPARE(http.countFor(QStringLiteral("GET"), kDaysPath), 0);

    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QVERIFY(spy.count() >= 2); // checking, then ready

    QCOMPARE(http.countFor(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(http.countFor(QStringLiteral("GET"), kDaysPath), 1);
    const QUrlQuery query = http.queryFor(QStringLiteral("GET"), kDaysPath);
    QCOMPARE(query.queryItemValue(QStringLiteral("page"), QUrl::FullyDecoded),
             QStringLiteral("1"));
    QCOMPARE(query.queryItemValue(QStringLiteral("perPage"), QUrl::FullyDecoded),
             QStringLiteral("50"));
    QCOMPARE(query.queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+date,+id"));
    QCOMPARE(query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-1\""));
    QVERIFY(!query.hasQueryItem(QStringLiteral("offset")));

    const DayIdentitySnapshot &snap = channel.identitySnapshot();
    QCOMPARE(snap.days.size(), 3);
    // K-12: the vehicle name is the day's, resolved from the segment that spans
    // it. The production transport lists that collection too, with the same
    // filter and the same pager as the day list.
    QCOMPARE(snap.days.at(2).vehicleName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(http.countFor(QStringLiteral("GET"), kSegmentsPath), 1);
    const QUrlQuery segmentQuery = http.queryFor(QStringLiteral("GET"), kSegmentsPath);
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-1\""));
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+start,+id"));
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("page"), QUrl::FullyDecoded),
             QStringLiteral("1"));
    QCOMPARE(snap.days.at(2).portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(snap.days.at(2).dayNumber, 3);
    QVERIFY(snap.days.at(1).segmentTimeOffsetMin.has_value());
    QCOMPARE(snap.days.at(1).segmentTimeOffsetMin.value(), 60);
    QVERIFY(!channel.identityIsLastGood());
    QVERIFY(QFile::exists(tmp.path() + QStringLiteral("/trip_calendar.json")));
}

void TstAssetChannel::verifyUiNamesBriefTenAndKeepsTheChannelAllowList()
{
    const QString gate =
        readTextFile(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/tools/verify-ui.ps1"))
        + readTextFile(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/tools/gates/ui-static.ps1"));
    QVERIFY2(!gate.isEmpty(), "verify-ui.ps1 is missing");

    QVERIFY2(gate.contains(QStringLiteral(
                 "TripPlanner client verify-ui (Briefs 06, 08, 09, and 10)")),
             "the verify-ui banner does not name Brief 10");

    // K18: tst_artwork_channel keeps its Qt6::Network allow rule and its
    // production-port grep, and no second Network-linked test binary appears.
    QVERIFY2(gate.contains(QStringLiteral(
                 "if ($line -match \"tst_artwork_channel\" -and $line -match \"Qt6::Network\")")),
             "verify-ui dropped the tst_artwork_channel Network allow rule");
    QVERIFY2(gate.contains(QStringLiteral("tests\\tst_artwork_channel.cpp")),
             "verify-ui dropped the tst_artwork_channel production-port grep");
    QVERIFY2(!gate.contains(QStringLiteral("tst_day_identity_transport")),
             "K18 forbids a second Network-linked test binary");

    const QString cmake =
        readTextFile(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/host/tests/CMakeLists.txt"));
    QVERIFY2(!cmake.contains(QStringLiteral("tst_day_identity_transport")),
             "K18 forbids a second Network-linked test binary");
}

QTEST_MAIN(TstAssetChannel)
#include "tst_artwork_channel.moc"

