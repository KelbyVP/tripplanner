// AssetChannel + kCaptionDescriptor last-good text. Fake transport. No Network module.
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <kvp/core/atomicfile.h>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "fake/FakeArtworkTransport.h"

class TstCaptionChannel : public QObject
{
    Q_OBJECT

private slots:
    void captionDescriptorSelectsChannel();
    void descriptorRows_data();
    void descriptorRows();
    void readOnlyCaptionSkipsCreate();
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
    void aBlockedCommitLeavesThePreviousCaptionIntact();
    void anEmptyProjectionDoesNotPaintOrStore();
    void aDescriptorWithNoStorePaintsTheLiveTextAndWritesNothing();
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
    TpSegmentScript::scriptNone(fake);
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
    channel.setVisibleDate(QDate(2026, 9, 28));
    channel.setCacheRoot(cacheRoot);
}

} // namespace

void TstCaptionChannel::captionDescriptorSelectsChannel()
{
    QCOMPARE(QString(kCaptionDescriptor.name), QStringLiteral("caption"));
    QCOMPARE(QString(kCaptionDescriptor.collection), QStringLiteral("captions"));
    QVERIFY(!kCaptionDescriptor.readOnly);
    QVERIFY(!kCaptionDescriptor.binaryPayload);
    QVERIFY(kCaptionDescriptor.filter != nullptr);
    QVERIFY(kCaptionDescriptor.subjectKey != nullptr);
    QVERIFY(kCaptionDescriptor.project != nullptr);
    QVERIFY(kCaptionDescriptor.cache.load != nullptr);
    QVERIFY(kCaptionDescriptor.cache.store != nullptr);
    QCOMPARE(kCaptionDescriptor.refreshMs, 5000);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, kCaptionDescriptor);
    QCOMPARE(QString(channel.descriptor().name), QStringLiteral("caption"));
    QCOMPARE(QString(channel.descriptor().collection), QStringLiteral("captions"));
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("ready"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:2026-09-28"));
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(fake.count(QStringLiteral("GET"), kCaptionsPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
}

void TstCaptionChannel::descriptorRows_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("collection");
    QTest::addColumn<bool>("binary");
    QTest::newRow("caption") << QStringLiteral("caption") << QStringLiteral("captions")
                             << false;
    QTest::newRow("artwork") << QStringLiteral("artwork") << QStringLiteral("artworks")
                             << true;
}

void TstCaptionChannel::descriptorRows()
{
    QFETCH(QString, name);
    QFETCH(QString, collection);
    QFETCH(bool, binary);
    const AssetDescriptor &descriptor = binary ? kArtworkDescriptor : kCaptionDescriptor;
    QCOMPARE(QString(descriptor.name), name);
    QCOMPARE(QString(descriptor.collection), collection);
    QCOMPARE(descriptor.binaryPayload, binary);
    QVERIFY(descriptor.filter != nullptr);
    QVERIFY(descriptor.subjectKey != nullptr);
    QVERIFY(descriptor.project != nullptr);
    AssetJob job;
    job.date = QDate(2026, 9, 28);
    job.country = QStringLiteral("Canada");
    job.portName = QStringLiteral("Halifax");
    job.subjectKey = descriptor.subjectKey(job);
    QVERIFY(job.subjectKey.startsWith(QLatin1String("days:")));
    const QString filter = descriptor.filter(job);
    QVERIFY(filter.contains(QStringLiteral("subject_key")));
    QVERIFY(filter.contains(QStringLiteral("role")));
    QJsonObject row;
    if (binary) {
        AssetJob occ = job;
        occ.dayId = QStringLiteral("day-h");
        occ.start = QStringLiteral("08:00");
        occ.label = QStringLiteral("Breakfast");
        QVERIFY(descriptor.subjectKey(occ).startsWith(QLatin1String("occasions:")));
        occ.occasionId = QStringLiteral("occ1");
        QVERIFY(descriptor.subjectKey(occ).startsWith(QLatin1String("occasions:")));
        row.insert(QStringLiteral("image"), QStringLiteral("file.webp"));
        QCOMPARE(descriptor.project(row), QStringLiteral("file.webp"));
        QJsonObject named;
        named.insert(QStringLiteral("name"), QStringLiteral("named.webp"));
        row.insert(QStringLiteral("image"), named);
        QCOMPARE(descriptor.project(row), QStringLiteral("named.webp"));
        QJsonArray arr;
        arr.append(QStringLiteral("arr.webp"));
        row.insert(QStringLiteral("image"), arr);
        QCOMPARE(descriptor.project(row), QStringLiteral("arr.webp"));
        row.insert(QStringLiteral("image"), QJsonArray());
        QCOMPARE(descriptor.project(row), QString());
        row.insert(QStringLiteral("image"), 1);
        QCOMPARE(descriptor.project(row), QString());
        QVERIFY(descriptor.cache.load == nullptr);
        QVERIFY(descriptor.cache.store == nullptr);
    } else {
        row.insert(QStringLiteral("text"), QStringLiteral("We sat on the rail."));
        QCOMPARE(descriptor.project(row), QStringLiteral("We sat on the rail."));
        QVERIFY(descriptor.cache.load != nullptr);
        QVERIFY(descriptor.cache.store != nullptr);
        QCOMPARE(descriptor.cache.load(QString(), QStringLiteral("days:2026-09-28")), QString());
        QCOMPARE(descriptor.cache.load(QStringLiteral("."), QString()), QString());
        descriptor.cache.store(QString(), QStringLiteral("days:2026-09-28"),
                               QStringLiteral("x"));
        descriptor.cache.store(QStringLiteral("."), QString(), QStringLiteral("x"));
        descriptor.cache.store(QStringLiteral("."), QStringLiteral("days:2026-09-28"),
                               QString());
    }
    FakeArtworkTransport fake;
    AssetChannel channel(fake, descriptor);
    QCOMPARE(QString(channel.descriptor().collection), collection);
    QCOMPARE(channel.descriptor().binaryPayload, binary);
}

void TstCaptionChannel::readOnlyCaptionSkipsCreate()
{
    AssetDescriptor descriptor = kCaptionDescriptor;
    descriptor.readOnly = true;
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.script(QStringLiteral("GET"), kCaptionsPath, empty);
    QTemporaryDir dir;
    AssetChannel channel(fake, descriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 0);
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("ready"));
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\",\"text\":\"\"}]"));
    channel.ensureHeroCaption();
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.setPollIntervalMs(1);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("requesting"));
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 1);
    channel.tick();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("ready"));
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    channel.ensureHeroCaption();
    channel.ensureHeroCaption();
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("offline"));
}

void TstCaptionChannel::emptyPasswordStaysIdle()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kCaptionDescriptor);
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());

    AssetChannel invalid(fake, kCaptionDescriptor);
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
    QTRY_COMPARE(channel.captionState(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"nope\"}"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("login failed"));

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"record\":{\"id\":\"u1\"}}"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));

    scriptAuthOk(fake);
    fake.script(QStringLiteral("GET"), kDaysPath, down);
    TpSegmentScript::scriptNone(fake);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("offline"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("day lookup failed"));

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    TpSegmentScript::scriptNone(fake);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("no day"));

    scriptDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    AssetChannel noEmail(fake, kCaptionDescriptor);
    configure(noEmail, dir.path());
    noEmail.setEmail(QString());
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    noEmail.ensureHeroCaption();
    QTRY_COMPARE(noEmail.captionState(), QStringLiteral("ready"));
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.setPollIntervalMs(5);
    channel.setPollTimeoutMs(5);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("requesting"));
    channel.tick();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));
    QTRY_COMPARE(channel.lastError(), QStringLiteral("poll timeout"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"failed\",\"role\":\"hero\"}]"));
    channel.setPollTimeoutMs(1000);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("requesting"));
    channel.tick();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption failed"));

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("requesting"));
    fake.script(QStringLiteral("GET"), kCaptionsPath, down);
    channel.tick();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("requesting"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.tick();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    channel.tick();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("failed"));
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
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("ready"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"requested\",\"role\":\"hero\"}]"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("requesting"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, down);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("caption lookup failed"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 400,
                QByteArrayLiteral("validation_not_unique"));
    scriptCaptions(fake, QByteArrayLiteral("[]"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.lastError(), QStringLiteral("create conflict"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    ArtworkReply createDown;
    createDown.status = 0;
    createDown.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kCaptionsPath, createDown);
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.captionState(), QStringLiteral("offline"));

    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 500, QByteArrayLiteral("{}"));
    channel.ensureHeroCaption();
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
    AssetChannel first(fake, kCaptionDescriptor);
    configure(first, dir.path());
    first.setPollIntervalMs(7);
    first.setPollTimeoutMs(40);
    QCOMPARE(first.pollIntervalMs(), 7);
    first.ensureHeroCaption();
    QTRY_COMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(first.token(), QStringLiteral("tok-1"));
    QTRY_COMPARE(first.dayId(), QStringLiteral("day-h"));
    QVERIFY(&first.transport() == &fake);

    AssetChannel second(fake, kCaptionDescriptor);
    configure(second, dir.path());
    second.setPassword(QString());
    second.ensureHeroCaption();
    QTRY_COMPARE(second.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"review\",\"role\":\"hero\"},"
        "{\"id\":\"c3\",\"status\":\"rejected\",\"role\":\"hero\"}]"));
    first.ensureHeroCaption();
    QTRY_COMPARE(first.captionState(), QStringLiteral("requesting"));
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
    AssetChannel first(fake, kCaptionDescriptor);
    configure(first, dir.path());
    first.ensureHeroCaption();
    QTRY_COMPARE(first.cachedText(), QStringLiteral("We sat on the rail."));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"The harbour went quiet.\"}]"));
    first.ensureHeroCaption();
    QTRY_COMPARE(first.cachedText(), QStringLiteral("The harbour went quiet."));
    // TDD step 3.5: one record per subject key in the shared store, where this
    // used to be a key on the root of a file only this cache understood.
    QFile cache(QDir(dir.path()).filePath(QStringLiteral("caption_last_good.json")));
    QVERIFY(cache.open(QIODevice::ReadOnly));
    const QJsonArray records = QJsonDocument::fromJson(cache.readAll())
                                   .object()
                                   .value(QStringLiteral("records"))
                                   .toArray();
    cache.close();
    QCOMPARE(records.size(), 1);
    const QJsonObject obj = records.at(0).toObject();
    QCOMPARE(obj.value(QStringLiteral("key")).toString(),
             QStringLiteral("days:2026-09-28"));
    QCOMPARE(obj.value(QStringLiteral("text")).toString(),
             QStringLiteral("The harbour went quiet."));

    AssetChannel noCache(fake, kCaptionDescriptor);
    noCache.setBaseUrl(kHost);
    noCache.setPassword(QStringLiteral("secret"));
    noCache.setVisibleDate(QDate(2026, 9, 28));
    noCache.ensureHeroCaption();
    QTRY_COMPARE(noCache.cachedText(), QStringLiteral("The harbour went quiet."));
    QTRY_COMPARE(noCache.captionState(), QStringLiteral("ready"));

    QTemporaryDir blocked;
    QVERIFY(QDir(blocked.path()).mkdir(QStringLiteral("caption_last_good.json")));
    AssetChannel unwritable(fake, kCaptionDescriptor);
    configure(unwritable, blocked.path());
    unwritable.ensureHeroCaption();
    QTRY_COMPARE(unwritable.cachedText(), QStringLiteral("The harbour went quiet."));
    QTRY_COMPARE(unwritable.captionState(), QStringLiteral("ready"));

    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"), kCaptionsPath, empty);
    scriptReply(fake, QStringLiteral("POST"), kCaptionsPath, 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c-new\",\"status\":\"generating\",\"role\":\"hero\"}]"));
    AssetChannel polling(fake, kCaptionDescriptor);
    configure(polling, dir.path());
    polling.setPollIntervalMs(5);
    polling.setPollTimeoutMs(1000);
    polling.ensureHeroCaption();
    QTRY_COMPARE(polling.captionState(), QStringLiteral("requesting"));
    polling.tick();
    QTRY_COMPARE(polling.captionState(), QStringLiteral("requesting"));
    QCOMPARE(polling.lastError(), QString());
}

/// Brief 13 F2, and the reason TDD step 3.5 exists: this cache used to open its
/// file with QIODevice::Truncate and write into it, so a process killed
/// mid-write left a truncated file and every remembered caption went with it -
/// the one thing a last-good store must never do. The write is the shared
/// store's now, tmp-then-rename, so a commit that cannot land leaves the
/// previous answer exactly where it was.
void TstCaptionChannel::aBlockedCommitLeavesThePreviousCaptionIntact()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, kCaptionDescriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));

    // A directory standing on the scratch name: the commit cannot start.
    const QString file = QDir(dir.path()).filePath(QStringLiteral("caption_last_good.json"));
    QVERIFY(QDir().mkpath(kvp::AtomicScratchPath(file)));

    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c2\",\"status\":\"approved\",\"role\":\"hero\","
        "\"text\":\"The harbour went quiet.\"}]"));
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("The harbour went quiet."));

    // The screen has the new caption; the FILE still has the old one, whole.
    AssetChannel reopened(fake, kCaptionDescriptor);
    reopened.setBaseUrl(kHost);
    reopened.setPassword(QString());
    reopened.setVisibleDate(QDate(2026, 9, 28));
    reopened.setCacheRoot(dir.path());
    reopened.ensureHeroCaption();
    QTRY_COMPARE(reopened.cachedText(), QStringLiteral("We sat on the rail."));
}

QString projectNoText(const QJsonObject &)
{
    return {};
}

void TstCaptionChannel::anEmptyProjectionDoesNotPaintOrStore()
{
    // pickLiveCaption accepts the row because its text is non-empty. The
    // descriptor's projector is what the channel paints, and an empty
    // projection is not a caption: no ready state, no stored text, no create.
    AssetDescriptor descriptor = kCaptionDescriptor;
    descriptor.project = projectNoText;
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, descriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_VERIFY(!channel.isBusy());
    QCOMPARE(channel.cachedText(), QString());
    QCOMPARE(channel.captionState(), QStringLiteral("checking"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCaptionsPath), 0);
    QVERIFY(!QFile::exists(QDir(dir.path()).filePath(QStringLiteral("caption_last_good.json"))));
}

void TstCaptionChannel::aDescriptorWithNoStorePaintsTheLiveTextAndWritesNothing()
{
    AssetDescriptor descriptor = kCaptionDescriptor;
    descriptor.cache.store = nullptr;
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptDays(fake);
    scriptCaptions(fake, QByteArrayLiteral(
        "[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
        "\"subject_key\":\"days:2026-09-28\",\"text\":\"We sat on the rail.\"}]"));
    QTemporaryDir dir;
    AssetChannel channel(fake, descriptor);
    configure(channel, dir.path());
    channel.ensureHeroCaption();
    QTRY_COMPARE(channel.cachedText(), QStringLiteral("We sat on the rail."));
    QTRY_COMPARE(channel.captionState(), QStringLiteral("ready"));
    QVERIFY(!QFile::exists(QDir(dir.path()).filePath(QStringLiteral("caption_last_good.json"))));
}

QTEST_MAIN(TstCaptionChannel)
#include "tst_caption_channel.moc"
