#pragma once

#include <QByteArray>
#include <QString>

QString drivePkceChallenge(const QString &codeVerifier);
QString driveRedirectUri(const QString &clientId);
QString driveLoopbackRedirectUri(quint16 port);

struct DriveRedirectDecision
{
    bool ok{false};
    QString code;
    QString refusal;
};

DriveRedirectDecision driveParseRedirect(const QString &url,
                                         const QString &expectedState);

QByteArray driveTokenRequestBody(const QString &code,
                                 const QString &codeVerifier,
                                 const QString &clientId,
                                 const QString &redirectUri,
                                 const QString &clientSecret = QString());

QByteArray driveRefreshRequestBody(const QString &refreshToken,
                                   const QString &clientId,
                                   const QString &clientSecret = QString());

QByteArray driveUploadBoundary();

QByteArray driveUploadBody(const QString &fileName, const QString &folderId,
                           const QString &mime, const QByteArray &bytes);

struct DriveParsedToken
{
    bool ok{false};
    QString refusal;
    QString accessToken;
    QString refreshToken;
    int expiresIn{0};
    QString scope;
};
/// Parses a Google OAuth token response (`https://www.googleapis.com/auth/drive.file`
/// or `drive.file` only).
DriveParsedToken driveParseTokenResponse(const QByteArray &json, bool refresh);
