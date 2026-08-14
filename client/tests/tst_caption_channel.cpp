// CaptionChannel last-good text. Fake transport. No Network module.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "CaptionChannel.h"
#include "fake/FakeArtworkTransport.h"

class TstCaptionChannel : public QObject
{
    Q_OBJECT

private slots:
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

void configure(CaptionChannel &channel, const QString &cacheRoot)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(cacheRoot);
}

} // namespace

void TstCaptionChannel::liveApprovedTextIsCached()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("ready"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:2026-09-28"));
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
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\",\"text\":\"\"}]"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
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
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.setPollIntervalMs(1);
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("requesting"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
    channel.tick();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("ready"));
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
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    channel.ensureHeroCaption();
    channel.ensureHeroCaption();
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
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
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensureHeroCaption();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));
}

void TstCaptionChannel::emptyPasswordStaysIdle()
{
    FakeArtworkTransport fake;
    CaptionChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstCaptionChannel::loginAndLookupFailures()
{
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    CaptionChannel channel(fake);
    configure(channel, dir.path());

    CaptionChannel invalid(fake);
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
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"nope\"}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("login failed"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"record\":{\"id\":\"u1\"}}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));

    scriptAuthOk(fake);
    fake.script(QStringLiteral("GET"), kDaysPath, down);
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("day lookup failed"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.lastError(), QStringLiteral("no day"));

    scriptDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    CaptionChannel noEmail(fake);
    configure(noEmail, dir.path());
    noEmail.setEmail(QString());
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    noEmail.ensureHeroCaption();
    QCOMPARE(noEmail.captionState(), QStringLiteral("ready"));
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
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.setPollIntervalMs(5);
    channel.setPollTimeoutMs(5);
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("requesting"));
    channel.tick();
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));
    QCOMPARE(channel.lastError(), QStringLiteral("poll timeout"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"failed\",\"role\":\"hero\"}]"));
    channel.setPollTimeoutMs(1000);
    channel.ensureHeroCaption();
    channel.tick();
    QCOMPARE(channel.lastError(), QStringLiteral("caption failed"));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    channel.ensureHeroCaption();
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.tick();
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    channel.ensureHeroCaption();
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.tick();
    QCOMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    channel.tick();
    QCOMPARE(channel.captionState(), QStringLiteral("failed"));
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
    CaptionChannel channel(fake);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QCOMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(channel.captionState(), QStringLiteral("ready"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\"}]"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("requesting"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptCaptions(fake, QByteArrayLiteral("[]"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.lastError(), QStringLiteral("create conflict"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    ArtworkReply createDown;
    createDown.status = 0;
    createDown.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kCaptionsPath, createDown);
    channel.ensureHeroCaption();
    QCOMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QCOMPARE(channel.lastError(), QStringLiteral("create failed"));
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
    CaptionChannel first(fake);
    configure(first, dir.path());
    first.setPollIntervalMs(7);
    first.setPollTimeoutMs(40);
    QCOMPARE(first.pollIntervalMs(), 7);
    first.ensureHeroCaption();
    QCOMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));
    QCOMPARE(first.token(), QStringLiteral("tok-1"));
    QCOMPARE(first.dayId(), QStringLiteral("day-h"));
    QVERIFY(&first.transport() == &fake);

    CaptionChannel second(fake);
    configure(second, dir.path());
    second.setPassword(QString());
    second.ensureHeroCaption();
    QCOMPARE(second.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"review\",\"role\":\"hero\"},"
        "{\"id\":\"c3\",\"status\":\"rejected\",\"role\":\"hero\"}]"));
    first.ensureHeroCaption();
    QCOMPARE(first.captionState(), QStringLiteral("requesting"));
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
    CaptionChannel first(fake);
    configure(first, dir.path());
    first.ensureHeroCaption();
    QCOMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"The harbour went quiet.\"}]"));
    first.ensureHeroCaption();
    QCOMPARE(first.cachedText(), QStringLiteral("The harbour went quiet."));
    QFile cache(QDir(dir.path()).filePath(QStringLiteral("last-good.json")));
    QVERIFY(cache.open(QIODevice::ReadOnly));
    const QJsonObject obj = QJsonDocument::fromJson(cache.readAll()).object();
    cache.close();
    QCOMPARE(obj.value(QStringLiteral("days:2026-09-28")).toString(),
             QStringLiteral("The harbour went quiet."));

    CaptionChannel noCache(fake);
    noCache.setBaseUrl(kHost);
    noCache.setPassword(QStringLiteral("secret"));
    noCache.setVisibleDate(QDate(2026, 9, 28));
    noCache.ensureHeroCaption();
    QCOMPARE(noCache.cachedText(), QStringLiteral("The harbour went quiet."));
    QCOMPARE(noCache.captionState(), QStringLiteral("ready"));

    QTemporaryDir blocked;
    QVERIFY(QDir(blocked.path()).mkdir(QStringLiteral("last-good.json")));
    CaptionChannel unwritable(fake);
    configure(unwritable, blocked.path());
    unwritable.ensureHeroCaption();
    QCOMPARE(unwritable.cachedText(), QStringLiteral("The harbour went quiet."));
    QCOMPARE(unwritable.captionState(), QStringLiteral("ready"));

    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"generating\",\"role\":\"hero\"}]"));
    CaptionChannel polling(fake);
    configure(polling, dir.path());
    polling.setPollIntervalMs(5);
    polling.setPollTimeoutMs(1000);
    polling.ensureHeroCaption();
    QCOMPARE(polling.captionState(), QStringLiteral("requesting"));
    polling.tick();
    QCOMPARE(polling.captionState(), QStringLiteral("requesting"));
    QCOMPARE(polling.lastError(), QString());
}

QTEST_MAIN(TstCaptionChannel)
#include "tst_caption_channel.moc"
