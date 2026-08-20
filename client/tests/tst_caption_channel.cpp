// Caption last-good text on AssetChannel. Fake transport. No Network module.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "fake/FakeArtworkTransport.h"

class TstCaptionChannel : public QObject
{
    Q_OBJECT

private slots:
    void heroCaptionRunsAgainstAssetChannelPlusDescriptor();
    void liveApprovedTextIsCached();
    void pendingDoesNotClearLastGood();
    void oneCreateThenPollNewText();
    void threeEnsuresPostOnceWhenInFlight();
    void transportDownKeepsCachedText();
    void emptyPasswordStaysIdle();
    void loginAndLookupFailures();
    void pollTimeoutAndTerminal();
    void uniqueConflictAndCreateFailures();
    void cacheRoundTripAndGetters();
    void persistMergePollContinueAndWriteFail();
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kCaptionsPath = QStringLiteral("/api/collections/captions/records");
const QString kHost = QStringLiteral("http://caption-channel.test");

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

void scriptDays(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
}

void scriptCaptions(FakeArtworkTransport &fake, const QByteArray &itemsJson)
{
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArray("{\"items\":") + itemsJson + '}');
}

void configure(AssetChannel &channel, const QString &cacheRoot)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(cacheRoot);
}

} // namespace

void TstCaptionChannel::heroCaptionRunsAgainstAssetChannelPlusDescriptor()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"status\":\"approved\",\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir tmp;
    AssetChannel channel(fake, captionDescriptor());
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QVERIFY(channel.state() != QStringLiteral("ready"));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QCOMPARE(QString::fromLatin1(channel.descriptor().name.latin1()),
             QStringLiteral("caption"));
}

void TstCaptionChannel::liveApprovedTextIsCached()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:2026-09-28"));
    QTRY_VERIFY(!channel.isBusy());
}

void TstCaptionChannel::pendingDoesNotClearLastGood()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\",\"text\":\"\"}]"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
}

void TstCaptionChannel::oneCreateThenPollNewText()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.setPollIntervalMs(1);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
    channel.tick();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
}

void TstCaptionChannel::threeEnsuresPostOnceWhenInFlight()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"requested\",\"role\":\"hero\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
}

void TstCaptionChannel::transportDownKeepsCachedText()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"published\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));
}

void TstCaptionChannel::emptyPasswordStaysIdle()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, captionDescriptor());
    channel.setBaseUrl(kHost);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstCaptionChannel::loginAndLookupFailures()
{
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());

    AssetChannel invalid(fake, captionDescriptor());
    invalid.setBaseUrl(kHost);
    invalid.setPassword(QStringLiteral("secret"));
    invalid.ensure(AssetJobs::captionHero(QDate()));
    QCOMPARE(invalid.state(), QStringLiteral("idle"));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kAuthPath, down);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"nope\"}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"record\":{\"id\":\"u1\"}}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));

    scriptAuthOk(fake);
    fake.script(QStringLiteral("GET"), kDaysPath, down);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500, QByteArrayLiteral("{}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("day lookup failed"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("no day"));

    scriptDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    AssetChannel noEmail(fake, captionDescriptor());
    configure(noEmail, dir.path());
    noEmail.setEmail(QString());
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    noEmail.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(noEmail.state(), QStringLiteral("ready"));
}

void TstCaptionChannel::pollTimeoutAndTerminal()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"generating\",\"role\":\"hero\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.setPollIntervalMs(5);
    channel.setPollTimeoutMs(5);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    channel.tick();
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("poll timeout"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"failed\",\"role\":\"hero\"}]"));
    channel.setPollTimeoutMs(1000);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    channel.tick();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption failed"));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.tick();
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.tick();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    channel.tick();
    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
}

void TstCaptionChannel::uniqueConflictAndCreateFailures()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("{\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\"}}}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, captionDescriptor());
    configure(channel, dir.path());
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\"}]"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 29)));
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 9, 30)));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptCaptions(fake, QByteArrayLiteral("[]"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 10, 1)));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create conflict"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    ArtworkReply createDown;
    createDown.status = 0;
    createDown.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kCaptionsPath, createDown);
    channel.ensure(AssetJobs::captionHero(QDate(2026, 10, 2)));
    QTRY_COMPARE(channel.state(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensure(AssetJobs::captionHero(QDate(2026, 10, 3)));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create failed"));
}

void TstCaptionChannel::cacheRoundTripAndGetters()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel first(fake, captionDescriptor());
    configure(first, dir.path());
    first.setPollIntervalMs(7);
    first.setPollTimeoutMs(40);
    QCOMPARE(first.pollIntervalMs(), 7);
    first.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(first.token(), QStringLiteral("tok-1"));
    QTRY_COMPARE(first.dayId(), QStringLiteral("day-h"));
    QVERIFY(&first.transport() == &fake);

    AssetChannel second(fake, captionDescriptor());
    configure(second, dir.path());
    second.setPassword(QString());
    second.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(second.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"review\",\"role\":\"hero\"},"
        "{\"id\":\"c3\",\"status\":\"rejected\",\"role\":\"hero\"}]"));
    first.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(first.state(), QStringLiteral("requesting"));
}

void TstCaptionChannel::persistMergePollContinueAndWriteFail()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel first(fake, captionDescriptor());
    configure(first, dir.path());
    first.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"The harbour went quiet.\"}]"));
    first.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(first.cachedText(), QStringLiteral("The harbour went quiet."));
    QFile cache(QDir(dir.path()).filePath(QStringLiteral("last-good.json")));
    QVERIFY(cache.open(QIODevice::ReadOnly));
    const QJsonObject obj = QJsonDocument::fromJson(cache.readAll()).object();
    cache.close();
    QCOMPARE(obj.value(QStringLiteral("days:2026-09-28")).toString(),
             QStringLiteral("The harbour went quiet."));

    AssetChannel noCache(fake, captionDescriptor());
    noCache.setBaseUrl(kHost);
    noCache.setPassword(QStringLiteral("secret"));
    noCache.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(noCache.cachedText(), QStringLiteral("The harbour went quiet."));
    QTRY_COMPARE(noCache.state(), QStringLiteral("ready"));

    QTemporaryDir blocked;
    QVERIFY(QDir(blocked.path()).mkdir(QStringLiteral("last-good.json")));
    AssetChannel unwritable(fake, captionDescriptor());
    configure(unwritable, blocked.path());
    unwritable.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(unwritable.cachedText(), QStringLiteral("The harbour went quiet."));
    QTRY_COMPARE(unwritable.state(), QStringLiteral("ready"));

    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"generating\",\"role\":\"hero\"}]"));
    AssetChannel polling(fake, captionDescriptor());
    configure(polling, dir.path());
    polling.setPollIntervalMs(5);
    polling.setPollTimeoutMs(1000);
    polling.ensure(AssetJobs::captionHero(QDate(2026, 9, 28)));
    QTRY_COMPARE(polling.state(), QStringLiteral("requesting"));
    polling.tick();
    QTRY_COMPARE(polling.state(), QStringLiteral("requesting"));
    QCOMPARE(polling.lastError(), QString());
}

QTEST_MAIN(TstCaptionChannel)
#include "tst_caption_channel.moc"
