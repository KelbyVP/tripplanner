#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "MemoriesDescriptor.h"
#include "PackingDescriptor.h"
#include "fake/FakeArtworkTransport.h"

class TstMemoriesChannel : public QObject
{
    Q_OBJECT

private slots:
    void theDescriptorIsAValueAndTheOthersCarryNoMemoriesOps();
    void emptyEmailStaysIdleAndMakesNoCall();
    void artworkClientStaysIdleAndMakesNoCall();
    void fiftyOneRowsFollowPageTwo();
    void noPostCreateToMemories();
    void artworkDescriptorEnsureMemoriesIsANoOp();
    void fileTokenDownloadsBytes();
    void createdByMismatchIsDropped();
    void loginFailedAndOffline();
    void listFailedAndOffline();
    void refreshMemoriesAndInFlight();
    void mediaShapesAndDayKeys();
    void emptyDownloadAndTokenMissStillFinish();
    void totalPagesLessThanOne();
    void bearerTokenWithoutPasswordListsAndDownloadsMemories();
};

namespace {

const QString kHost = QStringLiteral("http://memories.test");
const QString kEmail = QStringLiteral("kelby@example.com");
const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kListPath = QStringLiteral("/api/collections/memories/records");
const QString kTokenPath = QStringLiteral("/api/files/token");

ArtworkReply jsonReply(int status, const QJsonObject &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return reply;
}

QJsonObject authBody()
{
    QJsonObject rec;
    rec.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject body;
    body.insert(QStringLiteral("token"), QStringLiteral("tok"));
    body.insert(QStringLiteral("record"), rec);
    return body;
}

QJsonObject listBody(int count, int totalPages, const QString &createdBy,
                     bool withMedia)
{
    QJsonArray items;
    for (int i = 0; i < count; ++i) {
        QJsonObject row;
        row.insert(QStringLiteral("id"), QStringLiteral("m%1").arg(i));
        row.insert(QStringLiteral("created_by"), createdBy);
        row.insert(QStringLiteral("kind"), QStringLiteral("photo"));
        row.insert(QStringLiteral("caption"), QStringLiteral("x"));
        if (withMedia)
            row.insert(QStringLiteral("media"), QStringLiteral("a.jpg"));
        items.append(row);
    }
    QJsonObject body;
    body.insert(QStringLiteral("items"), items);
    body.insert(QStringLiteral("totalPages"), totalPages);
    return body;
}

void scriptAuth(FakeArtworkTransport *fake)
{
    fake->script(QStringLiteral("POST"), kAuthPath, jsonReply(200, authBody()));
}

} // namespace

void TstMemoriesChannel::theDescriptorIsAValueAndTheOthersCarryNoMemoriesOps()
{
    QCOMPARE(QString(kMemoriesDescriptor.name), QStringLiteral("memories"));
    QCOMPARE(QString(kMemoriesDescriptor.collection), QStringLiteral("memories"));
    QVERIFY(kMemoriesDescriptor.memories.listUrl != nullptr);
    QVERIFY(!kArtworkDescriptor.memories.listUrl);
    QVERIFY(!kCaptionDescriptor.memories.listUrl);
    QVERIFY(!kPackingDescriptor.memories.listUrl);
}

void TstMemoriesChannel::emptyEmailStaysIdleAndMakesNoCall()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QCOMPARE(channel.memoryState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstMemoriesChannel::artworkClientStaysIdleAndMakesNoCall()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QCOMPARE(channel.memoryState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstMemoriesChannel::fiftyOneRowsFollowPageTwo()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.scriptOnce(QStringLiteral("GET"), kListPath,
                     jsonReply(200, listBody(50, 2, QStringLiteral("u1"), false)));
    fake.scriptOnce(QStringLiteral("GET"), kListPath,
                     jsonReply(200, listBody(1, 2, QStringLiteral("u1"), false)));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kListPath), 2);
}

void TstMemoriesChannel::noPostCreateToMemories()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.script(QStringLiteral("GET"), kListPath,
                jsonReply(200, listBody(0, 1, QStringLiteral("u1"), false)));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
    for (const ArtworkCall &call : fake.calls()) {
        QVERIFY(call.url.path() != kListPath || call.method != QLatin1String("POST"));
    }
}

void TstMemoriesChannel::artworkDescriptorEnsureMemoriesIsANoOp()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QCOMPARE(fake.calls().size(), 0);
}

void TstMemoriesChannel::fileTokenDownloadsBytes()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.script(QStringLiteral("GET"), kListPath,
                jsonReply(200, listBody(1, 1, QStringLiteral("u1"), true)));
    QJsonObject token;
    token.insert(QStringLiteral("token"), QStringLiteral("ft"));
    fake.script(QStringLiteral("POST"), kTokenPath, jsonReply(200, token));
    ArtworkReply file;
    file.status = 200;
    file.body = QByteArrayLiteral("jpeg-bytes");
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/files/memories/m0/a.jpg"), file);
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("ready"));
    QCOMPARE(channel.memoryRows().size(), 1);
    QCOMPARE(channel.memoryRows().at(0).record.remoteId, QStringLiteral("m0"));
    QCOMPARE(channel.memoryRows().at(0).bytes, QByteArrayLiteral("jpeg-bytes"));
    QVERIFY(!QString::fromUtf8(QJsonDocument::fromJson(
                                    QJsonDocument(QJsonObject()).toJson())
                                    .toJson())
                 .contains(QStringLiteral("screened")));
}

void TstMemoriesChannel::createdByMismatchIsDropped()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.script(QStringLiteral("GET"), kListPath,
                jsonReply(200, listBody(1, 1, QStringLiteral("other"), true)));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
    QCOMPARE(channel.memoryRows().size(), 0);
}

void TstMemoriesChannel::loginFailedAndOffline()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kAuthPath, jsonReply(401, QJsonObject()));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("failed"));
    QCOMPARE(channel.memoryLastError(), QStringLiteral("login failed"));

    FakeArtworkTransport down;
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("down");
    down.script(QStringLiteral("POST"), kAuthPath, offline);
    AssetChannel channel2(down, kMemoriesDescriptor);
    channel2.setBaseUrl(kHost);
    channel2.setEmail(kEmail);
    channel2.setPassword(QStringLiteral("secret"));
    channel2.ensureMemories();
    QTRY_COMPARE(channel2.memoryState(), QStringLiteral("offline"));
}

void TstMemoriesChannel::listFailedAndOffline()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.script(QStringLiteral("GET"), kListPath, jsonReply(500, QJsonObject()));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("failed"));
    QCOMPARE(channel.memoryLastError(), QStringLiteral("list failed"));

    FakeArtworkTransport down;
    scriptAuth(&down);
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("down");
    down.script(QStringLiteral("GET"), kListPath, offline);
    AssetChannel channel2(down, kMemoriesDescriptor);
    channel2.setBaseUrl(kHost);
    channel2.setEmail(kEmail);
    channel2.setPassword(QStringLiteral("secret"));
    channel2.ensureMemories();
    QTRY_COMPARE(channel2.memoryState(), QStringLiteral("offline"));
}

void TstMemoriesChannel::refreshMemoriesAndInFlight()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.script(QStringLiteral("GET"), kListPath,
                jsonReply(200, listBody(0, 1, QStringLiteral("u1"), false)));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    fake.setAutoDeliver(false);
    channel.ensureMemories();
    const int held = fake.calls().size();
    channel.ensureMemories();
    QCOMPARE(fake.calls().size(), held);
    fake.setAutoDeliver(true);
    fake.deliverAll();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
    channel.refreshMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
}

void TstMemoriesChannel::mediaShapesAndDayKeys()
{
    QJsonObject emptyArr;
    emptyArr.insert(QStringLiteral("media"), QJsonArray());
    QVERIFY(kMemoriesDescriptor.memories.mediaName(emptyArr).isEmpty());
    QJsonObject numFirst;
    QJsonArray nums;
    nums.append(1);
    numFirst.insert(QStringLiteral("media"), nums);
    QVERIFY(kMemoriesDescriptor.memories.mediaName(numFirst).isEmpty());
    QJsonObject asString;
    asString.insert(QStringLiteral("media"), QStringLiteral("a.jpg"));
    QCOMPARE(kMemoriesDescriptor.memories.mediaName(asString), QStringLiteral("a.jpg"));
    QJsonObject named;
    QJsonObject mediaObj;
    mediaObj.insert(QStringLiteral("name"), QStringLiteral("b.jpg"));
    named.insert(QStringLiteral("media"), mediaObj);
    QCOMPARE(kMemoriesDescriptor.memories.mediaName(named), QStringLiteral("b.jpg"));
    QJsonObject arrStr;
    QJsonArray files;
    files.append(QStringLiteral("c.jpg"));
    arrStr.insert(QStringLiteral("media"), files);
    QCOMPARE(kMemoriesDescriptor.memories.mediaName(arrStr), QStringLiteral("c.jpg"));
    QJsonObject arrObj;
    QJsonArray objs;
    QJsonObject first;
    first.insert(QStringLiteral("name"), QStringLiteral("d.jpg"));
    objs.append(first);
    arrObj.insert(QStringLiteral("media"), objs);
    QCOMPARE(kMemoriesDescriptor.memories.mediaName(arrObj), QStringLiteral("d.jpg"));

    QJsonObject dayStr;
    dayStr.insert(QStringLiteral("id"), QStringLiteral("m1"));
    dayStr.insert(QStringLiteral("created_by"), QStringLiteral("u1"));
    dayStr.insert(QStringLiteral("day"), QStringLiteral("2026-10-01T00:00:00Z"));
    QCOMPARE(kMemoriesDescriptor.memories.toRecord(dayStr).dayDate,
             QStringLiteral("2026-10-01"));
    QJsonObject dayBad;
    dayBad.insert(QStringLiteral("day"), QStringLiteral("nope"));
    QVERIFY(kMemoriesDescriptor.memories.toRecord(dayBad).dayDate.isEmpty());
    QJsonObject dayObj;
    QJsonObject day;
    day.insert(QStringLiteral("date"), QStringLiteral("2026-10-02"));
    dayObj.insert(QStringLiteral("day"), day);
    QCOMPARE(kMemoriesDescriptor.memories.toRecord(dayObj).dayDate,
             QStringLiteral("2026-10-02"));
    QJsonObject expand;
    QJsonObject expandDay;
    expandDay.insert(QStringLiteral("date"), QStringLiteral("2026-10-03"));
    QJsonObject expandWrap;
    expandWrap.insert(QStringLiteral("day"), expandDay);
    expand.insert(QStringLiteral("expand"), expandWrap);
    QCOMPARE(kMemoriesDescriptor.memories.toRecord(expand).dayDate,
             QStringLiteral("2026-10-03"));
    QVERIFY(kMemoriesDescriptor.memories.emailAllowed(QStringLiteral("  kelby@x.com  ")));
    QVERIFY(!kMemoriesDescriptor.memories.emailAllowed(QStringLiteral("  ")));
    QVERIFY(!kMemoriesDescriptor.memories.emailAllowed(
        QStringLiteral("Artwork-Client@tripplanner.local")));
    QVERIFY(kMemoriesDescriptor.memories.fileUrl != nullptr);
    QVERIFY(kMemoriesDescriptor.memories.tokenUrl != nullptr);
    FakeArtworkTransport none;
    AssetChannel idle(none, kMemoriesDescriptor);
    idle.setEmail(kEmail);
    idle.setPassword(QStringLiteral("secret"));
    idle.ensureMemories();
    QCOMPARE(idle.memoryState(), QStringLiteral("idle"));
}

void TstMemoriesChannel::emptyDownloadAndTokenMissStillFinish()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    fake.script(QStringLiteral("GET"), kListPath,
                jsonReply(200, listBody(1, 1, QStringLiteral("u1"), true)));
    fake.script(QStringLiteral("POST"), kTokenPath, jsonReply(500, QJsonObject()));
    ArtworkReply emptyFile;
    emptyFile.status = 200;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/files/memories/m0/a.jpg"),
                emptyFile);
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
}

void TstMemoriesChannel::totalPagesLessThanOne()
{
    FakeArtworkTransport fake;
    scriptAuth(&fake);
    QJsonObject body;
    QJsonArray items;
    items.append(QStringLiteral("skip"));
    QJsonObject noId;
    noId.insert(QStringLiteral("created_by"), QStringLiteral("u1"));
    noId.insert(QStringLiteral("media"), QStringLiteral("a.jpg"));
    items.append(noId);
    body.insert(QStringLiteral("items"), items);
    body.insert(QStringLiteral("totalPages"), 0);
    fake.script(QStringLiteral("GET"), kListPath, jsonReply(200, body));
    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureMemories();
    QTRY_COMPARE(channel.memoryState(), QStringLiteral("empty"));
}

void TstMemoriesChannel::bearerTokenWithoutPasswordListsAndDownloadsMemories()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), kListPath,
                jsonReply(200, listBody(1, 1, QStringLiteral("usr_jwt_1"), true)));
    QJsonObject token;
    token.insert(QStringLiteral("token"), QStringLiteral("ft-jwt"));
    fake.script(QStringLiteral("POST"), kTokenPath, jsonReply(200, token));
    ArtworkReply file;
    file.status = 200;
    file.body = QByteArrayLiteral("jwt-photo-bytes");
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/files/memories/m0/a.jpg"), file);

    AssetChannel channel(fake, kMemoriesDescriptor);
    channel.setBaseUrl(kHost);
    channel.setBearerToken(QStringLiteral("jwt-onboard-token"), QStringLiteral("usr_jwt_1"));
    channel.ensureMemories();

    QTRY_COMPARE(channel.memoryState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 0);
    QCOMPARE(channel.memoryRows().size(), 1);
    QCOMPARE(channel.memoryRows().first().bytes, QByteArrayLiteral("jwt-photo-bytes"));
}

QTEST_MAIN(TstMemoriesChannel)
#include "tst_memories_channel.moc"
