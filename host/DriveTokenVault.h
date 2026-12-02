#pragma once

#include <QString>

// The consent contract the upload transport used to mint inline: a PKCE
// verifier, the opaque state Google must echo, and the token record stored
// under a scope's token_ref.
namespace DriveTokenVault {

QString mintPkceVerifier();
QString mintOAuthConsentToken();
QString encodeTokenRecord(const QString &access, const QString &refresh,
                          int expiresIn, const QString &scope);

}
