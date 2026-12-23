#pragma once

#include "DriveOAuth.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QString>

#include <functional>

class QNetworkReply;

/// The Drive HTTP engine. Production Drive traffic lives under host, inside the
/// same network exception the artwork channel already has: Qt Network compiles
/// only in TripPlannerNetwork, while the plan that decides stays in client/.
///
/// The engine is asynchronous, the same shape as
/// QNetworkArtworkTransport::onReplyFinished: a call returns before the reply
/// has arrived, the reply's finished slot does the parsing, and the caller's
/// completion runs from that slot - never from a nested event loop. So the
/// consent flow hands the consent page back to the OS, returns, and the token
/// lands in a later event-loop turn.
class DriveHttp
{
public:
    explicit DriveHttp(int timeoutMs = 30000);
    ~DriveHttp();

    /// Exchanges an authorization code for an access token. The 200 body is
    /// parsed as a token response with refresh=false - a missing or wider
    /// scope is refused - and `completion` gets that parsed record, refused
    /// (ok false) when the exchange did not earn a token.
    void exchangeCode(const QString &code, const QString &verifier,
                      const QString &clientId, const QString &redirectUri,
                      const std::function<void(const DriveParsedToken &)> &completion,
                      const QString &clientSecret = QString());

    /// Finds or makes the traveler's own folder. `completion` gets the folder
    /// id, or empty when the API refused.
    void ensureFolder(const QString &accessToken,
                      const std::function<void(const QString &folderId)> &completion);

    /// The account the token was minted for. `completion` gets the display
    /// name, falling back to the email address, or empty when Drive does not say.
    void accountLabel(const QString &accessToken,
                      const std::function<void(const QString &accountId)> &completion);

    /// Queries Drive storageQuota (limit - usage), completing with -1 when
    /// unlimited or unavailable.
    void storageQuota(const QString &accessToken,
                      const std::function<void(qint64 freeBytes)> &completion);

    /// Refreshes a token. `completion` gets the parsed token record (refresh
    /// response: a missing scope is legal), or a refused record. When Google
    /// answers invalid_grant, the transport reads it and fires onGrantRevoked.
    void refresh(const QString &refreshToken, const QString &clientId,
                 const std::function<void(const DriveParsedToken &)> &completion,
                 const QString &clientSecret = QString());

    /// Uploads one capture's bytes to the target folder. `multipart` is the
    /// full multipart/form-data body with the file bytes. `done` fires true
    /// when Drive accepts the upload, false on a refused status. Asynchronous
    /// like the rest.
    void uploadFile(const QString &accessToken, const QString &folderId,
                    const QString &scopeId, const QByteArray &multipart,
                    const std::function<void(bool)> &done);

    void uploadFileWithStatus(
        const QString &accessToken, const QString &folderId,
        const QString &scopeId, const QByteArray &multipart,
        const std::function<void(bool ok, int status, bool invalidGrant)> &done);

    QString uploadEndpoint() const { return m_uploadEndpoint; }

    /// Test-only: point the token, files, and about endpoints at a scripted
    /// local server so a test can prove the async ordering without the real
    /// Google endpoints. Production never calls it.
    void setScriptEndpoints(const QString &tokenUrl, const QString &filesUrl,
                            const QString &aboutUrl);

    /// Called when an upload answers invalid_grant, so the transport can fire
    /// its onGrantRevoked for the scope that failed. Host tests leave it empty.
    std::function<void(const QString &scopeId)> m_onGrantRevoked;

private:
    void onReplyFinished(const QString &id, QNetworkReply *reply);

    QNetworkAccessManager m_nam;
    QHash<QString, std::function<void(QNetworkReply *)>> m_handlers;
    int m_timeoutMs;
    QString m_tokenEndpoint;
    QString m_filesEndpoint;
    QString m_uploadEndpoint;
    QString m_aboutEndpoint;
    int m_nextId{0};
    bool m_dying{false};
};
