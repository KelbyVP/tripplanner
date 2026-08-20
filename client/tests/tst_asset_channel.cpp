// Shared AssetChannel engine. Fake transport. No Network module.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "ArtworkCache.h"
#include "AssetChannel.h"
#include "fake/FakeArtworkTransport.h"

class TstAssetChannel : public QObject
{
    Q_OBJECT

private slots:
    void liveRowReady_data();
    void liveRowReady();
    void emptyPasswordStaysIdle_data();
    void emptyPasswordStaysIdle();
    void emptyUrlStaysIdle_data();
    void emptyUrlStaysIdle();
    void createThenPoll_data();
    void createThenPoll();
    void uniqueConflictRelists_data();
    void uniqueConflictRelists();
    void statusZeroIsOffline_data();
    void statusZeroIsOffline();
    void non200ListIsFailed_data();
    void non200ListIsFailed();
    void sameSnapshotSecondEnsureDoesNotDoublePost_data();
    void sameSnapshotSecondEnsureDoesNotDoublePost();
    void captionDescriptorDoesNotDownloadFiles();
    void artworkDescriptorDoesNotWriteCaptionText();
    void ensureOccasionOnCaptionIsNoOp();
    void captionCreateStatusZeroDoesNotWritePending();
    void captionRetryPendingIsNoOp();
    void setCacheRootDoesNotMutateStaticDescriptor();
    void captionArtworkOnlyVerbsAreNoOps();
    void readOnlyDescriptorDoesNotCreate();
    void emptyLookupFilterIsNoDay();
    void prefetchCreateDoesNotPoll();
    void descriptorFnsCoverKeyAndLookupEdges();
    void ensureOccasionEmptyLabelMatchesStart();
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kArtworksPath = QStringLiteral("/api/collections/artworks/records");
const QString kCaptionsPath = QStringLiteral("/api/collections/captions/records");
const QString kFileTokenPath = QStringLiteral("/api/files/token");
const QString kFilePath = QStringLiteral("/api/files/artworks/art-1/card.webp");
const QString kArtHost = QStringLiteral("http://artwork-channel.test");
const QString kCapHost = QStringLiteral("http://caption-channel.test");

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

void addKindRows()
{
    QTest::addColumn<QString>("kind");
    QTest::newRow("artwork") << QStringLiteral("artwork");
    QTest::newRow("caption") << QStringLiteral("caption");
}

bool isArtwork(const QString &kind)
{
    return kind == QLatin1String("artwork");
}

void configureChannel(AssetChannel &channel, const QString &kind, const QString &root)
{
    channel.setBaseUrl(isArtwork(kind) ? kArtHost : kCapHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(root);
    channel.setPollIntervalMs(1);
}

void ensureKind(AssetChannel &channel, const QString &kind)
{
    if (isArtwork(kind)) {
        channel.ensure(AssetJobs::postcardHero(QDate(2026, 9, 28),
                                               QStringLiteral("Halifax, Canada")));
    } else {
        channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    }
}

QString collectionPath(const QString &kind)
{
    return isArtwork(kind) ? kArtworksPath : kCaptionsPath;
}

void scriptDays(FakeArtworkTransport &fake, const QString &kind)
{
    if (isArtwork(kind)) {
        scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                        "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}"));
    } else {
        scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                    QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
    }
}

void scriptArtworkFile(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kFileTokenPath, 200,
                QByteArrayLiteral("{\"token\":\"file-tok\"}"));
    scriptReply(fake, QStringLiteral("GET"), kFilePath, 200, QByteArrayLiteral("webp-bytes"));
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

} // namespace

void TstAssetChannel::liveRowReady_data()
{
    addKindRows();
}

void TstAssetChannel::liveRowReady()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kind);
    if (isArtwork(kind)) {
        scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
                        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
                        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}"));
        scriptArtworkFile(fake);
    } else {
        scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"status\":\"approved\",\"text\":\"We sat on the rail.\"}]}"));
    }
    QTemporaryDir tmp;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    configureChannel(channel, kind, tmp.path());
    ensureKind(channel, kind);
    QVERIFY(channel.state() != QStringLiteral("ready"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    if (isArtwork(kind))
        QVERIFY(!channel.cachedFileUrl().isEmpty());
    else
        QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
}

void TstAssetChannel::emptyPasswordStaysIdle_data()
{
    addKindRows();
}

void TstAssetChannel::emptyPasswordStaysIdle()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    channel.setBaseUrl(isArtwork(kind) ? kArtHost : kCapHost);
    ensureKind(channel, kind);
    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::emptyUrlStaysIdle_data()
{
    addKindRows();
}

void TstAssetChannel::emptyUrlStaysIdle()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    ensureKind(channel, kind);
    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::createThenPoll_data()
{
    addKindRows();
}

void TstAssetChannel::createThenPoll()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kind);
    const QString path = collectionPath(kind);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), path, empty);
    scriptReply(fake, QStringLiteral("POST"), path, 201,
                QByteArrayLiteral("{\"id\":\"new-1\",\"status\":\"requested\"}"));
    if (isArtwork(kind)) {
        scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
                        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
                        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}"));
        scriptArtworkFile(fake);
    } else {
        scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"c-new\",\"status\":\"approved\",\"role\":\"hero\","
                        "\"text\":\"We sat on the rail.\"}]}"));
    }
    QTemporaryDir tmp;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    configureChannel(channel, kind, tmp.path());
    ensureKind(channel, kind);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), path), 1);
    channel.tick();
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstAssetChannel::uniqueConflictRelists_data()
{
    addKindRows();
}

void TstAssetChannel::uniqueConflictRelists()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kind);
    const QString path = collectionPath(kind);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), path, empty);
    scriptReply(fake, QStringLiteral("POST"), path, 400,
                QByteArrayLiteral("{\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\"}}}"));
    if (isArtwork(kind)) {
        scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
                        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
                        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}"));
        scriptArtworkFile(fake);
    } else {
        scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                    QByteArrayLiteral(
                        "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                        "\"text\":\"We sat on the rail.\"}]}"));
    }
    QTemporaryDir tmp;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    configureChannel(channel, kind, tmp.path());
    ensureKind(channel, kind);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstAssetChannel::statusZeroIsOffline_data()
{
    addKindRows();
}

void TstAssetChannel::statusZeroIsOffline()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kAuthPath, down);
    QTemporaryDir tmp;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    configureChannel(channel, kind, tmp.path());
    ensureKind(channel, kind);
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QVERIFY(!channel.lastError().isEmpty());
}

void TstAssetChannel::non200ListIsFailed_data()
{
    addKindRows();
}

void TstAssetChannel::non200ListIsFailed()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kind);
    scriptReply(fake, QStringLiteral("GET"), collectionPath(kind), 500, QByteArrayLiteral("{}"));
    QTemporaryDir tmp;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    configureChannel(channel, kind, tmp.path());
    ensureKind(channel, kind);
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
}

void TstAssetChannel::sameSnapshotSecondEnsureDoesNotDoublePost_data()
{
    addKindRows();
}

void TstAssetChannel::sameSnapshotSecondEnsureDoesNotDoublePost()
{
    QFETCH(QString, kind);
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, kind);
    const QString path = collectionPath(kind);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), path, empty);
    scriptReply(fake, QStringLiteral("POST"), path, 201,
                QByteArrayLiteral("{\"id\":\"new-1\",\"status\":\"requested\"}"));
    scriptReply(fake, QStringLiteral("GET"), path, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"new-1\",\"status\":\"requested\"}]}"));
    QTemporaryDir tmp;
    AssetChannel channel(fake, isArtwork(kind) ? artworkDescriptor() : captionDescriptor());
    configureChannel(channel, kind, tmp.path());
    ensureKind(channel, kind);
    ensureKind(channel, kind);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), path), 1);
}

void TstAssetChannel::captionDescriptorDoesNotDownloadFiles()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QStringLiteral("caption"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"status\":\"approved\",\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir tmp;
    AssetChannel channel(fake, captionDescriptor());
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    ensureKind(channel, QStringLiteral("caption"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kFilePath), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), kFileTokenPath), 0);
}

void TstAssetChannel::artworkDescriptorDoesNotWriteCaptionText()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QStringLiteral("artwork"));
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
                    "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
                    "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}"));
    scriptArtworkFile(fake);
    QTemporaryDir tmp;
    AssetChannel channel(fake, artworkDescriptor());
    configureChannel(channel, QStringLiteral("artwork"), tmp.path());
    ensureKind(channel, QStringLiteral("artwork"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(channel.cachedText().isEmpty());
}

void TstAssetChannel::ensureOccasionOnCaptionIsNoOp()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QTemporaryDir tmp;
    AssetChannel channel(fake, captionDescriptor());
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    const int before = fake.calls().size();
    QCOMPARE(channel.ensureOccasion(QStringLiteral("occ1"), QStringLiteral("day-h"),
                                    QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                                    QStringLiteral("scope-1")),
             QString());
    QCOMPARE(fake.calls().size(), before);
}

void TstAssetChannel::captionCreateStatusZeroDoesNotWritePending()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QStringLiteral("caption"));
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kCaptionsPath, down);
    QTemporaryDir tmp;
    AssetChannel channel(fake, captionDescriptor());
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    ensureKind(channel, QStringLiteral("caption"));
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("pending.json"))));
}

void TstAssetChannel::captionRetryPendingIsNoOp()
{
    FakeArtworkTransport fake;
    QTemporaryDir tmp;
    ArtworkCache cache(tmp.path());
    QJsonObject pending;
    pending.insert(QStringLiteral("subject_key"), QStringLiteral("days:2026-09-28"));
    pending.insert(QStringLiteral("subject_id"), QStringLiteral("day-h"));
    pending.insert(QStringLiteral("role"), QStringLiteral("hero"));
    cache.enqueuePending(pending);
    AssetChannel channel(fake, captionDescriptor());
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    channel.retryPending();
    QCOMPARE(fake.calls().size(), 0);
}

void TstAssetChannel::setCacheRootDoesNotMutateStaticDescriptor()
{
    QCOMPARE(artworkDescriptor().cache.root, QString());
    QCOMPARE(captionDescriptor().cache.root, QString());
    FakeArtworkTransport fake;
    AssetChannel art(fake, artworkDescriptor());
    AssetChannel cap(fake, captionDescriptor());
    art.setCacheRoot(QStringLiteral("art-root"));
    cap.setCacheRoot(QStringLiteral("cap-root"));
    art.setPollIntervalMs(7);
    cap.setPollIntervalMs(9);
    QCOMPARE(artworkDescriptor().cache.root, QString());
    QCOMPARE(captionDescriptor().cache.root, QString());
    QCOMPARE(artworkDescriptor().refreshMs, 5000);
    QCOMPARE(captionDescriptor().refreshMs, 5000);
    QCOMPARE(art.descriptor().cache.root, QStringLiteral("art-root"));
    QCOMPARE(cap.descriptor().cache.root, QStringLiteral("cap-root"));
}

void TstAssetChannel::captionArtworkOnlyVerbsAreNoOps()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QTemporaryDir tmp;
    AssetChannel channel(fake, captionDescriptor());
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    const int before = fake.calls().size();
    channel.prefetchDayOccasions();
    AssetJob occ = AssetJobs::occasion(QStringLiteral("occ1"), QStringLiteral("day-h"),
                                       QStringLiteral("08:00"), QStringLiteral("Breakfast"),
                                       QStringLiteral("scope-1"));
    channel.ensure(occ);
    AssetJob list;
    list.kind = AssetJob::Kind::PrefetchOccasionList;
    channel.ensure(list);
    AssetJob retry;
    retry.kind = AssetJob::Kind::RetryPending;
    channel.ensure(retry);
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(fake.calls().size(), before);
}

void TstAssetChannel::readOnlyDescriptorDoesNotCreate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QStringLiteral("caption"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    AssetDescriptor d = captionDescriptor();
    d.readOnly = true;
    QTemporaryDir tmp;
    AssetChannel channel(fake, d);
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    ensureKind(channel, QStringLiteral("caption"));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 0);
}

void TstAssetChannel::emptyLookupFilterIsNoDay()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetDescriptor d = captionDescriptor();
    d.lookup = [](const AssetJob &) { return QString(); };
    QTemporaryDir tmp;
    AssetChannel channel(fake, d);
    configureChannel(channel, QStringLiteral("caption"), tmp.path());
    ensureKind(channel, QStringLiteral("caption"));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("no day"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstAssetChannel::prefetchCreateDoesNotPoll()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake, QStringLiteral("artwork"));
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kArtworksPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));
    QTemporaryDir tmp;
    AssetChannel channel(fake, artworkDescriptor());
    configureChannel(channel, QStringLiteral("artwork"), tmp.path());
    channel.prefetch(AssetJobs::postcardPrefetch(QDate(2026, 9, 28),
                                                 QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QTRY_VERIFY(!channel.isBusy());
    QVERIFY(!channel.isPolling());
    QCOMPARE(channel.state(), QString());
}

void TstAssetChannel::descriptorFnsCoverKeyAndLookupEdges()
{
    AssetJob invalid;
    QVERIFY(captionDescriptor().lookup(invalid).isEmpty());
    invalid.subjectKey = QStringLiteral("days:preset");
    QCOMPARE(captionDescriptor().subjectKey(invalid), QStringLiteral("days:preset"));
    AssetJob keyed;
    keyed.subjectKey = QStringLiteral("days:canada/halifax");
    QCOMPARE(artworkDescriptor().subjectKey(keyed), QStringLiteral("days:canada/halifax"));
    AssetJob occ = AssetJobs::occasion(QStringLiteral("occ1"), QString(), QString(), QString(),
                                       QString());
    QVERIFY(artworkDescriptor().subjectKey(occ).isEmpty());
    occ.dayId = QStringLiteral("day4");
    occ.start = QStringLiteral("08:00");
    occ.label = QStringLiteral("Breakfast");
    QCOMPARE(artworkDescriptor().subjectKey(occ),
             AssetKeys::occasionSubjectKey(QStringLiteral("day4"), QStringLiteral("08:00"),
                                           QStringLiteral("Breakfast")));
}

void TstAssetChannel::ensureOccasionEmptyLabelMatchesStart()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-s\",\"start\":\"08:00\",\"label\":\"Other\"},"
                    "{\"id\":\"\"},"
                    "{\"id\":\"occ-hit\",\"start\":\"09:00\",\"label\":\"Breakfast\","
                    "\"scope\":\"scope-row\"}]}"));
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}"));
    QTemporaryDir tmp;
    AssetChannel channel(fake, artworkDescriptor());
    configureChannel(channel, QStringLiteral("artwork"), tmp.path());
    channel.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("09:00"),
                           QString(), QString());
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kArtworksPath), 1);
    QCOMPARE(lastArtworksPostBody(fake).value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("occ-hit"));

    FakeArtworkTransport missFake;
    scriptAuthOk(missFake);
    scriptReply(missFake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"occ-x\",\"start\":\"08:00\",\"label\":\"Other\"}]}"));
    AssetChannel miss(missFake, artworkDescriptor());
    configureChannel(miss, QStringLiteral("artwork"), tmp.path());
    miss.ensureOccasion(QString(), QStringLiteral("day4"), QStringLiteral("11:00"),
                        QString(), QString());
    QTRY_VERIFY(!miss.isBusy());
    QCOMPARE(missFake.count(QStringLiteral("POST"), kArtworksPath), 0);

    FakeArtworkTransport noKeyFake;
    QTemporaryDir noKeyDir;
    AssetChannel noKey(noKeyFake, artworkDescriptor());
    noKey.setBaseUrl(kArtHost);
    noKey.setCacheRoot(noKeyDir.path());
    noKey.ensureOccasion(QStringLiteral("occ1"), QString(), QString(), QString(),
                         QStringLiteral("scope-1"));
    ArtworkCache cache(noKeyDir.path());
    QCOMPARE(cache.pendingRequests().size(), 0);
}

QTEST_MAIN(TstAssetChannel)
#include "tst_asset_channel.moc"
