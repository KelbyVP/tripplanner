#pragma once

#include "capture/DriveBackupController.h"

#include <kvp/auth/secretstore.h>

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QString>

class QNetworkReply;

/// The capture backup's production wire. It lives in host/, inside the same
/// network exception the artwork channel already has: Qt Network compiles
/// only in TripPlannerNetwork, while the plan that decides stays in client/.
///
/// The capture file's bytes go from the phone straight into the traveler's
/// own Drive folder. Nothing is routed through memories.media - that channel
/// serves the shared trip's media over its own login, and per-traveler
/// backup is a different product to a different destination. Google Photos
/// is not a destination; the token sent here must carry the drive.file scope
/// and nothing wider.
///
/// The raw OAuth token is resolved from the platform secret store by the
/// target's token_ref at send time, so no raw token is ever carried on a
/// backup_targets row, in this object, or over the wire twice.
class DriveUploadTransport : public DriveTransport
{
public:
    /// The store is not owned and must outlive this.
    explicit DriveUploadTransport(const kvp::auth::ISecretStore &secrets,
                                  int timeoutMs = 30000);
    ~DriveUploadTransport() override;

    bool putFile(const DriveBackupTarget &target,
                 const CaptureRecord &row,
                 const QByteArray &bytes) override;

    /// The account's reported free space, or -1 when it cannot be learned.
    /// Unknown space decides nothing: the report informs, it does not block.
    qint64 freeBytes(const DriveBackupTarget &target) override;

    /// The OAuth client id this build would consent with, read from the
    /// environment name TP_GOOGLE_DRIVE_CLIENT_ID. No client id exists in
    /// this repo and none is invented here: absent stays absent.
    static QString oauthClientId();

    /// The consent URL for the drive.file scope, or empty when no client id
    /// is configured - that outcome is recorded as CLIENT_ID_ABSENT in
    /// lastState().
    QString consentUrl();

    /// How the last attempt ended: uploaded | CLIENT_ID_ABSENT | no_token |
    /// an HTTP status or a transport error string.
    QString lastState() const;

private:
    QString resolveToken(const DriveBackupTarget &target) const;
    QByteArray exchange(const QByteArray &verb, const QUrl &url,
                        const QString &bearer, const QByteArray &contentType,
                        const QByteArray &body, int *status);

    const kvp::auth::ISecretStore &m_secrets;
    QNetworkAccessManager m_nam;
    int m_timeoutMs;
    mutable QString m_lastState;
};
