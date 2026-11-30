#include "TpNoModalDialogs.h"

#include "OnboardingProduction.h"
#include "OnboardingViewModel.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrl>

namespace {

const QString kRegisterPath = QStringLiteral("/api/tp/devices/register");

struct SeenRequest
{
    QString method;
    QString path;
    QByteArray body;
};

struct LocalHttpServer
{
    QTcpServer server;
    QHash<QString, QPair<int, QByteArray>> scripts;
    QHash<QTcpSocket *, QByteArray> bufs;
    QList<SeenRequest> seen;

    bool start()
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [this, sock]() { onRead(sock); });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    void script(const QString &method, const QString &path, int status, const QByteArray &body)
    {
        scripts.insert(method + QLatin1Char(' ') + path, qMakePair(status, body));
    }

    QUrl baseUrl() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()));
    }

    int count(const QString &method, const QString &path) const
    {
        int n = 0;
        for (const SeenRequest &row : seen) {
            if (row.method == method && row.path == path)
                ++n;
        }
        return n;
    }

    QByteArray bodyFor(const QString &method, const QString &path) const
    {
        for (const SeenRequest &row : seen) {
            if (row.method == method && row.path == path)
                return row.body;
        }
        return {};
    }

    void onRead(QTcpSocket *sock)
    {
        bufs[sock] += sock->readAll();
        const QByteArray &raw = bufs[sock];
        const int sep = raw.indexOf("\r\n\r\n");
        if (sep < 0)
            return;
        int contentLen = 0;
        const QList<QByteArray> lines = raw.left(sep).split('\n');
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
        SeenRequest row;
        row.method = QString::fromLatin1(raw.left(sp1));
        QByteArray target = raw.mid(sp1 + 1, sp2 - sp1 - 1);
        const int qpos = target.indexOf('?');
        if (qpos >= 0)
            target = target.left(qpos);
        row.path = QString::fromLatin1(target);
        row.body = raw.mid(sep + 4, contentLen);
        seen.append(row);

        const QString key = row.method + QLatin1Char(' ') + row.path;
        const QPair<int, QByteArray> sent = scripts.value(key, qMakePair(404, QByteArray()));
        QByteArray resp;
        resp += "HTTP/1.1 ";
        resp += QByteArray::number(sent.first);
        resp += " OK\r\nContent-Type: application/json\r\nContent-Length: ";
        resp += QByteArray::number(sent.second.size());
        resp += "\r\nConnection: close\r\n\r\n";
        resp += sent.second;
        sock->write(resp);
        sock->disconnectFromHost();
        bufs.remove(sock);
    }
};

QString readText(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

} // namespace

class TstOnboardingProduction : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void redeemCodePostsRegisterThroughTpUrl();
    void productionSourceNamesTheNetworkTransport();
    void channelSourceHasNoSettingsOrEnvironment();
    void viewModelSourceHasNoNullTransport();
    void createMatchesInstance();
};

void TstOnboardingProduction::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));
}

void TstOnboardingProduction::cleanup()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_INVITE_CODE");
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.sync();
}

void TstOnboardingProduction::redeemCodePostsRegisterThroughTpUrl()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), kRegisterPath,
                200, QByteArrayLiteral("{\"device\":\"device-prod\",\"user\":\"user-prod\"}"));

    qputenv("TP_URL", http.baseUrl().toString().toUtf8());
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.sync();

    OnboardingViewModel *vm = makeProductionOnboarding();
    QVERIFY(vm);
    vm->redeemCode(QStringLiteral(" river  nacho gulp plywood "));

    QTRY_COMPARE(http.count(QStringLiteral("POST"), kRegisterPath), 1);
    const QJsonObject body = QJsonDocument::fromJson(
                                 http.bodyFor(QStringLiteral("POST"), kRegisterPath))
                                 .object();
    QCOMPARE(body.value(QStringLiteral("code")).toString(),
             QStringLiteral("river-nacho-gulp-plywood"));
    const QString platform = body.value(QStringLiteral("platform")).toString();
    QVERIFY(platform == QStringLiteral("android")
            || platform == QStringLiteral("desktop")
            || platform == QStringLiteral("other"));

    QTRY_VERIFY(vm->isOnboarded());
    QVERIFY(vm->errorMessage().isEmpty());
    QVERIFY(!vm->inFlight());
    QSettings stored;
    QCOMPARE(stored.value(QStringLiteral("tp_device_id")).toString(),
             QStringLiteral("device-prod"));
    QCOMPARE(stored.value(QStringLiteral("tp_user_id")).toString(),
             QStringLiteral("user-prod"));
}

void TstOnboardingProduction::createMatchesInstance()
{
    QCOMPARE(OnboardingViewModel::create(nullptr, nullptr), OnboardingViewModel::instance());
}

void TstOnboardingProduction::productionSourceNamesTheNetworkTransport()
{
    const QString src = readText(QStringLiteral("host/OnboardingProduction.cpp"));
    QVERIFY2(src.contains(QStringLiteral("QNetworkArtworkTransport")),
             "production onboarding must construct QNetworkArtworkTransport");
    QVERIFY2(src.contains(QStringLiteral("TP_URL")),
             "production onboarding must read TP_URL");
    const QString mainSrc = readText(QStringLiteral("app/main.cpp"));
    QVERIFY2(mainSrc.contains(QStringLiteral("makeProductionOnboarding")),
             "app/main.cpp must wire the production onboarding stack");
}

void TstOnboardingProduction::channelSourceHasNoSettingsOrEnvironment()
{
    const QString src = readText(QStringLiteral("host/DeviceRegisterChannel.cpp"));
    QVERIFY(!src.isEmpty());
    QVERIFY2(!src.contains(QStringLiteral("QSettings")),
             "DeviceRegisterChannel must not touch QSettings");
    QVERIFY2(!src.contains(QStringLiteral("TP_INVITE_CODE")),
             "DeviceRegisterChannel must not read TP_INVITE_CODE");
    QVERIFY2(!src.contains(QStringLiteral("qgetenv")),
             "DeviceRegisterChannel must not read the environment");
}

void TstOnboardingProduction::viewModelSourceHasNoNullTransport()
{
    const QString src = readText(QStringLiteral("host/OnboardingViewModel.cpp"));
    QVERIFY(!src.isEmpty());
    QVERIFY2(!src.contains(QStringLiteral("NullAssetTransport")),
             "the file-local null transport must be deleted");
    QVERIFY2(!src.contains(QStringLiteral("setInterval(10)")),
             "the 10 ms poll timer must be gone");
}

QTEST_MAIN(TstOnboardingProduction)
#include "tst_onboarding_production.moc"
