#include "TpNoModalDialogs.h"

#include "OnboardingViewModel.h"
#include "OnboardingService.h"
#include "ProductionEndpoints.h"

#include <QCoreApplication>
#include <QHash>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

namespace {

const QString kRegisterPath = QStringLiteral("/api/tp/register");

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

} // namespace

class TstOnboardingProduction : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void redeemCodePostsRegisterThroughTpUrl();
    void unknownCodeBodyShowsNamedCopy();
    void usedCodeBodyShowsNamedCopy();
    void createMatchesInstance();
    void defaultServerUrlFallsBackToShippedProductionEndpoint();

private:
    QTemporaryDir m_settingsDir;
};

void TstOnboardingProduction::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("OnboardingProductionTest"));
}

void TstOnboardingProduction::cleanup()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_INVITE_CODE");
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.remove(QStringLiteral("tp_home_scope_id"));
    settings.remove(QStringLiteral("tp_auth_token"));
    settings.remove(QStringLiteral("tp_server_url"));
    settings.remove(QStringLiteral("tp_backup_decision"));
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

    OnboardingViewModel *vm = OnboardingViewModel::instance();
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

void TstOnboardingProduction::unknownCodeBodyShowsNamedCopy()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), kRegisterPath, 400,
                QByteArrayLiteral("{\"message\":\"register: no invite carries that code\"}"));
    qputenv("TP_URL", http.baseUrl().toString().toUtf8());

    OnboardingViewModel *vm = OnboardingViewModel::instance();
    QVERIFY(vm);
    vm->redeemCode(QStringLiteral("nope-nope-nope-nope"));

    QTRY_COMPARE(http.count(QStringLiteral("POST"), kRegisterPath), 1);
    QTRY_COMPARE(vm->errorMessage(),
                 QStringLiteral("We do not know that code. Check each word."));
    QVERIFY(!vm->inFlight());
}

void TstOnboardingProduction::usedCodeBodyShowsNamedCopy()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), kRegisterPath, 400,
                QByteArrayLiteral(
                    "{\"message\":\"register: that code has already been redeemed\"}"));
    qputenv("TP_URL", http.baseUrl().toString().toUtf8());

    OnboardingViewModel *vm = OnboardingViewModel::instance();
    QVERIFY(vm);
    vm->redeemCode(QStringLiteral("used-used-used-used"));

    QTRY_COMPARE(http.count(QStringLiteral("POST"), kRegisterPath), 1);
    QTRY_COMPARE(vm->errorMessage(), QStringLiteral("That code was already used."));
    QVERIFY(!vm->inFlight());
}

void TstOnboardingProduction::createMatchesInstance()
{
    QCOMPARE(OnboardingViewModel::create(nullptr, nullptr), OnboardingViewModel::instance());
}

void TstOnboardingProduction::defaultServerUrlFallsBackToShippedProductionEndpoint()
{
    qunsetenv("TP_URL");
    QSettings settings;
    settings.remove(QStringLiteral("tp_server_url"));
    settings.sync();

    OnboardingService *svc = OnboardingService::instance();
    QVERIFY(svc != nullptr);
    QCOMPARE(svc->effectiveServerUrl(), QString::fromLatin1(kDefaultServerUrl));

    OnboardingViewModel *vm = OnboardingViewModel::instance();
    QVERIFY(vm != nullptr);
    QCOMPARE(vm->serverUrl(), QString::fromLatin1(kDefaultServerUrl));
}

QTEST_MAIN(TstOnboardingProduction)
#include "tst_onboarding_production.moc"
