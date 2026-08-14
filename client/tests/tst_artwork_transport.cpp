// Seam 1: FakeArtworkTransport. No socket. No QNetworkAccessManager.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

#include "ArtworkChannel.h"
#include "FakeArtworkTransport.h"

#include <QFile>
#include <QRegularExpression>

class TstArtworkTransport : public QObject
{
    Q_OBJECT

private slots:
    void scripted200JsonBodyParses();
    void scripted401DoesNotThrow();
    void scripted400PocketBaseErrorBodyAvailable();
    void missingScriptSetsErrorStatusZero();
    void zeroLengthFileBodyStaysEmptyAt200();
    void translationUnitOmitsNetworkManager();
    void channelHoldsTheTransport();
};

void TstArtworkTransport::scripted200JsonBodyParses()
{
    FakeArtworkTransport fake;
    ArtworkReply scripted;
    scripted.status = 200;
    scripted.body = QByteArrayLiteral("{\"items\":[{\"id\":\"a1\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"),
                scripted);

    ArtworkReply reply;
    reply = fake.get(QUrl(QStringLiteral(
                        "http://artwork-channel.test/api/collections/artworks/records")),
                    QString());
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

    ArtworkReply reply;
    reply = fake.post(QUrl(QStringLiteral(
                         "http://artwork-channel.test/api/collections/users/auth-with-password")),
                     QString(),
                     QByteArrayLiteral("{}"));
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

    ArtworkReply reply;
    reply = fake.post(QUrl(QStringLiteral(
                         "http://artwork-channel.test/api/collections/artworks/records")),
                     QStringLiteral("tok"),
                     QByteArrayLiteral("{}"));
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
    ArtworkReply reply;
    reply = fake.get(QUrl(QStringLiteral(
                        "http://artwork-channel.test/api/missing")),
                    QString());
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

    ArtworkReply reply;
    reply = fake.get(QUrl(QStringLiteral(
                        "http://artwork-channel.test/api/files/artworks/id1/empty.webp")),
                    QStringLiteral("tok"));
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
    ArtworkChannel channel(fake);
    QCOMPARE(&channel.transport(), static_cast<ArtworkTransport *>(&fake));
}

QTEST_MAIN(TstArtworkTransport)
#include "tst_artwork_transport.moc"
