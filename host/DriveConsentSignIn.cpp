#include "DriveConsentSignIn.h"

#include "AndroidDriveAuthorizer.h"
#include "DesktopDriveConsent.h"
#include "DriveOAuth.h"
#include "DriveUploadTransport.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

constexpr int kDriveAuthRequest = 41;

int driveAuthRequestCode()
{
    return kDriveAuthRequest;
}

bool driveAuthRequestMatches(int received)
{
    return received == kDriveAuthRequest
        || (received & 0xFFFF) == kDriveAuthRequest;
}

int driveGrantPollDelayMs(int attempt)
{
    switch (attempt) {
    case 0:
        return 0;
    case 1:
        return 400;
    case 2:
        return 1000;
    case 3:
        return 2000;
    case 4:
        return 4000;
    case 5:
        return 8000;
    default:
        return -1;
    }
}

namespace {

DriveConsentSignIn *g_pendingSignIn = nullptr;

QByteArray loopbackHtmlResponse(bool ok)
{
    const QByteArray message = ok
        ? QByteArrayLiteral("Google Drive connected. You may close this tab.")
        : QByteArrayLiteral("Google Drive sign-in did not complete. You may close this tab.");
    const QByteArray body =
        QByteArrayLiteral("<!doctype html><html><head><meta charset=\"utf-8\">"
                          "<title>Google Drive</title></head><body><p>")
        + message + QByteArrayLiteral("</p></body></html>");
    return QByteArrayLiteral("HTTP/1.1 200 OK\r\n"
                             "Content-Type: text/html; charset=utf-8\r\n"
                             "Cache-Control: no-store\r\n"
                             "Content-Length: ")
        + QByteArray::number(body.size())
        + QByteArrayLiteral("\r\nConnection: close\r\n\r\n")
        + body;
}

} // namespace

DriveConsentSignIn *driveConsentPending()
{
    return g_pendingSignIn;
}

void setDriveConsentPending(DriveConsentSignIn *signIn)
{
    g_pendingSignIn = signIn;
}

DriveConsentSignIn::DriveConsentSignIn(DriveUploadTransport *transport,
                                       DriveConsentConfig config)
    : m_transport(transport)
    , m_config(std::move(config))
{
#ifdef Q_OS_ANDROID
    installAndroidDriveAuthorizer(m_transport);
#endif
}

DriveConsentSignIn::~DriveConsentSignIn()
{
    stopWindowsLoopbackListener();
    if (g_pendingSignIn == this)
        g_pendingSignIn = nullptr;
}

QString DriveConsentSignIn::startWindowsLoopbackListener()
{
    stopWindowsLoopbackListener();
#ifdef Q_OS_WIN
    auto server = std::make_unique<QTcpServer>();
    if (!server->listen(QHostAddress::LocalHost, 0))
        return {};
    m_loopbackPort = server->serverPort();
    QTcpServer *rawServer = server.get();
    QObject::connect(rawServer, &QTcpServer::newConnection, rawServer, [this, rawServer]() {
        while (QTcpSocket *sock = rawServer->nextPendingConnection()) {
            QObject::connect(sock, &QTcpSocket::readyRead, sock, [this, sock]() {
                if (sock->property("tpHandled").toBool())
                    return;
                const QByteArray buf = sock->property("tpBuf").toByteArray() + sock->readAll();
                sock->setProperty("tpBuf", buf);
                const int lineEnd = buf.indexOf("\r\n");
                if (lineEnd < 0)
                    return;
                const QByteArray firstLine = buf.left(lineEnd);
                const int sp1 = firstLine.indexOf(' ');
                const int sp2 = firstLine.indexOf(' ', sp1 + 1);
                if (sp1 < 0 || sp2 <= sp1)
                    return;
                const QByteArray rawTarget = firstLine.mid(sp1 + 1, sp2 - sp1 - 1);
                if (rawTarget.startsWith("/favicon.ico")) {
                    sock->setProperty("tpHandled", true);
                    sock->write("HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");
                    sock->disconnectFromHost();
                    return;
                }
                sock->setProperty("tpHandled", true);
                const quint16 port = m_loopbackPort;
                QUrl fullUrl(driveLoopbackRedirectUri(port));
                const int qIdx = rawTarget.indexOf('?');
                if (qIdx >= 0) {
                    fullUrl.setPath(QString::fromUtf8(rawTarget.left(qIdx)));
                    fullUrl.setQuery(QString::fromUtf8(rawTarget.mid(qIdx + 1)), QUrl::StrictMode);
                } else {
                    fullUrl.setPath(QString::fromUtf8(rawTarget));
                }
                const DriveRedirectDecision preview =
                    driveParseRedirect(fullUrl.toString(), m_transport->pendingState());
                sock->write(loopbackHtmlResponse(preview.ok));
                sock->flush();
                sock->disconnectFromHost();
                acceptRedirect(fullUrl.toString());
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        }
    });
    m_loopbackServer = std::move(server);
    return driveLoopbackRedirectUri(m_loopbackPort);
#else
    return {};
#endif
}

void DriveConsentSignIn::stopWindowsLoopbackListener()
{
    if (m_loopbackServer) {
        QTcpServer *old = m_loopbackServer.release();
        old->close();
        if (QCoreApplication::instance())
            old->deleteLater();
        else
            delete old;
    }
    m_loopbackPort = 0;
}

void DriveConsentSignIn::startSignIn(
    const QString &scopeId,
    const std::function<void(const QString &accountId,
                             const QString &folderId,
                             bool ok)> &completion)
{
    m_completion = completion;
    m_exchanging = false;
    stopWindowsLoopbackListener();

    if (m_config.openPage) {
        QString loopbackOverride;
#ifdef Q_OS_WIN
        if (m_config.useLoopbackServer)
            loopbackOverride = startWindowsLoopbackListener();
#endif
        m_pending = m_config.openPage(m_transport->consentUrl(scopeId, loopbackOverride));
        if (!m_pending) {
            stopWindowsLoopbackListener();
            const auto refused = m_completion;
            m_completion = {};
            if (refused)
                refused(QString(), QString(), false);
            return;
        }
        g_pendingSignIn = this;
        return;
    }
#ifdef Q_OS_ANDROID
    m_transport->consentUrl(scopeId);
    m_pending = true;
    g_pendingSignIn = this;
    requestAndroidDriveAccess([this](const QString &token) {
        m_pending = false;
        if (g_pendingSignIn == this)
            g_pendingSignIn = nullptr;
        const auto done = m_completion;
        m_completion = {};
        if (token.isEmpty()) {
            if (done)
                done(QString(), QString(), false);
            return;
        }
        m_transport->storeGrantedAccess(token, 3600);
        if (done)
            done(QString(), QString(), true);
        m_transport->ensureOwnFolder(token,
            [done, token, transport = m_transport](const QString &folderId) {
                transport->accountLabel(token,
                    [done, folderId](const QString &accountId) {
                        if (done && !folderId.isEmpty())
                            done(accountId, folderId, true);
                    });
            });
    });
    return;
#endif

    QString redirectOverride;
#ifdef Q_OS_WIN
    redirectOverride = startWindowsLoopbackListener();
#endif
    m_pending = openConsentPage(m_transport->consentUrl(scopeId, redirectOverride));
    if (!m_pending) {
        stopWindowsLoopbackListener();
        const auto refused = m_completion;
        m_completion = {};
        if (refused)
            refused(QString(), QString(), false);
        return;
    }
    g_pendingSignIn = this;
}

bool DriveConsentSignIn::openConsentPage(const QString &url)
{
#ifdef Q_OS_ANDROID
    return openAndroidConsentPage(url);
#else
    return DesktopDriveConsent::openPage(url);
#endif
}

bool DriveConsentSignIn::acceptRedirect(const QString &url)
{
    if (m_exchanging)
        return true;
    if (!m_pending)
        return false;

    const QUrl ourCustomRedirect(
        driveRedirectUri(DriveUploadTransport::oauthClientId()));
    const QUrl parsed(url);
    if (!parsed.isValid())
        return false;

    const bool matchesCustomScheme =
        parsed.scheme().compare(ourCustomRedirect.scheme(), Qt::CaseInsensitive) == 0;
    const bool matchesLoopback = m_loopbackPort > 0
        && parsed.scheme().compare(QStringLiteral("http"), Qt::CaseInsensitive) == 0
        && parsed.host() == QStringLiteral("127.0.0.1")
        && parsed.port() == static_cast<int>(m_loopbackPort);

    if (!matchesCustomScheme && !matchesLoopback)
        return false;

    const QString exchangeRedirectUri = matchesLoopback
        ? driveLoopbackRedirectUri(m_loopbackPort)
        : driveRedirectUri(DriveUploadTransport::oauthClientId());

    m_exchanging = true;
    m_pending = false;
    stopWindowsLoopbackListener();
    if (g_pendingSignIn == this)
        g_pendingSignIn = nullptr;
    const auto completion = m_completion;
    m_completion = {};

    const DriveRedirectDecision decision =
        driveParseRedirect(url, m_transport->pendingState());
    if (!decision.ok) {
        if (completion)
            completion(QString(), QString(), false);
        return true;
    }

    m_transport->exchangeCode(decision.code,
        [this, completion](const QString &token) {
            if (token.isEmpty()) {
                if (completion)
                    completion(QString(), QString(), false);
                return;
            }
            m_transport->ensureOwnFolder(token,
                [this, completion, token](const QString &folderId) {
                    m_transport->accountLabel(token,
                        [completion, folderId](const QString &accountId) {
                            if (completion)
                                completion(accountId, folderId, true);
                        });
                });
        },
        exchangeRedirectUri);
    return true;
}

bool DriveConsentSignIn::acceptLaunchUrl(const QString &url)
{
    return acceptRedirect(url);
}
