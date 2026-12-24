#pragma once

#include "TokenProtection.h"

#include <QJsonObject>
#include <QString>

// The consent contract the upload transport used to mint inline: a PKCE
// verifier, the opaque state Google must echo, and the token record stored
// under a scope's token_ref.
namespace DriveTokenVault {

QString mintPkceVerifier();
QString mintOAuthConsentToken();
QString encodeTokenRecord(const QString &access, const QString &refresh,
                          int expiresIn, const QString &scope);
QString encodeTokenRecord(const QString &access, const QString &refresh,
                          int expiresIn, const QString &scope,
                          const TokenCodec &codec, QString *error = nullptr);

/// Parses a stored token record and opens its refresh_token through `codec`.
/// A corrupt wrapped refresh token fails closed with false. A legacy unwrapped
/// refresh token is decoded and flagged via `needsMigration` so the caller can
/// write the wrapped form back once.
bool decodeTokenRecord(const QString &encoded, const TokenCodec &codec,
                       QJsonObject *recordOut, bool *needsMigration = nullptr,
                       QString *error = nullptr);

}
