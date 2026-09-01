// Seam 1: FakeArtworkTransport. No socket. No QNetworkAccessManager.
#include "TpNoModalDialogs.h"

#include "IAssetTransport.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QSignalSpy>

#include "AssetChannel.h"
#include "AssetReplyRouter.h"
#include "FakeArtworkTransport.h"

#include <QFile>
#include <QRegularExpression>

class TstArtworkTransport : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void getReturnsImmediatelyAndDeliversBySignal();
    void postReturnsImmediatelyAndDeliversBySignal();
    void patchReturnsImmediatelyAndDeliversBySignal();
    void twoGetsDeliverTwoSignals();
    void missingScriptStillAsyncStatusZero();
    void manualDeliverDoesNotFireInsideGet();
    void destroyBeforeDeliverDoesNotCrash();
    void routerGetInvokesContinuationAfterSignal();
    void routerCancelDropsCallback();
    void routerUnknownIdIsIgnored();
    void scripted200JsonBodyParses();
    void scripted401DoesNotThrow();
    void scripted400PocketBaseErrorBodyAvailable();
    void missingScriptSetsErrorStatusZero();
    void zeroLengthFileBodyStaysEmptyAt200();
    void translationUnitOmitsNetworkManager();
    void channelHoldsTheTransport();
    void defaultReplyIsStatusZero();
};

void TstArtworkTransport::initTestCase()
{
    qRegisterMetaType<ArtworkReply>();
}

void TstArtworkTransport::getReturnsImmediatelyAndDeliversBySignal()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"ok\":true}");
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/ping"), scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    const QString id =
        fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString());
    QVERIFY(!id.isEmpty());
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), id);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QCOMPARE(reply.body, QByteArrayLiteral("{\"ok\":true}"));
}

void TstArtworkTransport::postReturnsImmediatelyAndDeliversBySignal()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"ok\":true}");
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/ping"), scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    const QString id = fake.post(
        QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString(),
        QByteArrayLiteral("{}"));
    QCOMPARE(id, QStringLiteral("r1"));
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), id);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
}

void TstArtworkTransport::patchReturnsImmediatelyAndDeliversBySignal()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"state\":\"packed\"}");
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/items/records/i1"),
                scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    const QString id = fake.patch(
        QUrl(QStringLiteral("http://artwork-channel.test/api/collections/items/records/i1")),
        QStringLiteral("tok"), QByteArrayLiteral("{\"state\":\"packed\"}"));
    QCOMPARE(id, QStringLiteral("r1"));
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(fake.calls().at(0).method, QStringLiteral("PATCH"));
    QCOMPARE(fake.calls().at(0).json, QByteArrayLiteral("{\"state\":\"packed\"}"));
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
}

void TstArtworkTransport::twoGetsDeliverTwoSignals()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/a"), scripted);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/b"), scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    const QString id1 =
        fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/a")), QString());
    const QString id2 =
        fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/b")), QString());
    QCOMPARE(id1, QStringLiteral("r1"));
    QCOMPARE(id2, QStringLiteral("r2"));
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 2);
}

void TstArtworkTransport::missingScriptStillAsyncStatusZero()
{
    FakeArtworkTransport fake;
    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    const QString id =
        fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/missing")), QString());
    QVERIFY(!id.isEmpty());
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 1);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 0);
    QVERIFY(!reply.error.isEmpty());
}

void TstArtworkTransport::manualDeliverDoesNotFireInsideGet()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    ArtworkReply scripted;
    scripted.status = 200;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/ping"), scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    const QString id =
        fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString());
    QCOMPARE(spy.count(), 0);
    fake.deliver(id);
    QCOMPARE(spy.count(), 1);
}

void TstArtworkTransport::destroyBeforeDeliverDoesNotCrash()
{
    {
        FakeArtworkTransport fake;
        fake.setAutoDeliver(true);
        ArtworkReply scripted;
        scripted.status = 200;
        fake.script(QStringLiteral("GET"), QStringLiteral("/api/ping"), scripted);
        fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString());
    }
    QCoreApplication::processEvents();
}

void TstArtworkTransport::routerGetInvokesContinuationAfterSignal()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"ok\":true}");
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/ping"), scripted);

    AssetReplyRouter router(fake);
    int seen = 0;
    ArtworkReply got;
    router.get(QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString(),
               [&](const ArtworkReply &reply) {
                   ++seen;
                   got = reply;
               });
    QCOMPARE(seen, 0);
    QTRY_COMPARE(seen, 1);
    QCOMPARE(got.status, 200);
}

void TstArtworkTransport::routerCancelDropsCallback()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/ping"), scripted);

    AssetReplyRouter router(fake);
    int seen = 0;
    const QString id = router.get(
        QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString(),
        [&](const ArtworkReply &) { ++seen; });
    router.cancel(id);
    QTRY_COMPARE(seen, 0);
    QCoreApplication::processEvents();
    QCOMPARE(seen, 0);
}

void TstArtworkTransport::routerUnknownIdIsIgnored()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/ping"), scripted);

    AssetReplyRouter first(fake);
    AssetReplyRouter second(fake);
    int firstSeen = 0;
    int secondSeen = 0;
    first.get(QUrl(QStringLiteral("http://artwork-channel.test/api/ping")), QString(),
              [&](const ArtworkReply &) { ++firstSeen; });
    QTRY_COMPARE(firstSeen, 1);
    QCOMPARE(secondSeen, 0);
}

void TstArtworkTransport::scripted200JsonBodyParses()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"items\":[{\"id\":\"a1\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    fake.get(QUrl(QStringLiteral(
                 "http://artwork-channel.test/api/collections/artworks/records")),
             QString());
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 1);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QVERIFY(reply.error.isEmpty());
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("items")).toArray().size(), 1);
    QCOMPARE(doc.object().value(QStringLiteral("items")).toArray().at(0)
                 .toObject().value(QStringLiteral("id")).toString(),
             QStringLiteral("a1"));
}

void TstArtworkTransport::scripted401DoesNotThrow()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 401;
    scripted.body = QByteArrayLiteral("{\"message\":\"invalid login\"}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    fake.post(QUrl(QStringLiteral(
                  "http://artwork-channel.test/api/collections/users/auth-with-password")),
              QString(),
              QByteArrayLiteral("{}"));
    QTRY_COMPARE(spy.count(), 1);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 401);
    QVERIFY(!reply.body.isEmpty());
}

void TstArtworkTransport::scripted400PocketBaseErrorBodyAvailable()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 400;
    scripted.body = QByteArrayLiteral(
        "{\"status\":400,\"message\":\"Failed to create record.\","
        "\"data\":{\"subject_key\":{\"code\":\"validation_not_unique\","
        "\"message\":\"Value must be unique.\"}}}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"),
                scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    fake.post(QUrl(QStringLiteral(
                  "http://artwork-channel.test/api/collections/artworks/records")),
              QStringLiteral("tok"),
              QByteArrayLiteral("{}"));
    QTRY_COMPARE(spy.count(), 1);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 400);
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("data")).toObject()
                 .value(QStringLiteral("subject_key")).toObject()
                 .value(QStringLiteral("code")).toString(),
             QStringLiteral("validation_not_unique"));
}

void TstArtworkTransport::missingScriptSetsErrorStatusZero()
{
    FakeArtworkTransport fake;
    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    fake.get(QUrl(QStringLiteral("http://artwork-channel.test/api/missing")),
             QString());
    QTRY_COMPARE(spy.count(), 1);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 0);
    QVERIFY(!reply.error.isEmpty());
    QVERIFY(reply.body.isEmpty());
}

void TstArtworkTransport::zeroLengthFileBodyStaysEmptyAt200()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArray();
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/id1/empty.webp"),
                scripted);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    fake.get(QUrl(QStringLiteral(
                 "http://artwork-channel.test/api/files/artworks/id1/empty.webp")),
             QStringLiteral("tok"));
    QTRY_COMPARE(spy.count(), 1);
    const auto reply = qvariant_cast<ArtworkReply>(spy.at(0).at(1));
    QCOMPARE(reply.status, 200);
    QVERIFY(reply.body.isEmpty());
}

void TstArtworkTransport::translationUnitOmitsNetworkManager()
{
    QFile f(QString::fromUtf8(__FILE__));
    QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString src = QString::fromUtf8(f.readAll());
    QVERIFY(!src.contains(QRegularExpression(QStringLiteral("#include\\s*[<\"]QNetwork"))));
}

void TstArtworkTransport::channelHoldsTheTransport()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    QCOMPARE(&channel.transport(), static_cast<IAssetTransport *>(&fake));
}

void TstArtworkTransport::defaultReplyIsStatusZero()
{
    const ArtworkReply reply;
    QCOMPARE(reply.status, 0);
    QVERIFY(reply.body.isEmpty());
    QVERIFY(reply.error.isEmpty());
}

QTEST_MAIN(TstArtworkTransport)
#include "tst_artwork_transport.moc"
