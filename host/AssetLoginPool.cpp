#include "AssetLoginPool.h"

namespace {

/// The identity a login belongs to. All three parts, because two of them are
/// not enough: the same traveler against two hosts is two sessions, and the
/// same address with another password is another account.
///
/// The separator is a newline, which none of the three can contain: an email
/// with an embedded separator could otherwise read as another identity's key.
QString identityKey(const QString &baseUrl, const QString &email, const QString &password)
{
    return baseUrl + QLatin1Char('\n') + email + QLatin1Char('\n') + password;
}

} // namespace

AssetLogin &AssetLoginPool::loginFor(const QString &baseUrl, const QString &email,
                                     const QString &password)
{
    const QString key = identityKey(baseUrl, email, password);
    std::unique_ptr<AssetLogin> &entry = m_byIdentity[key];
    if (!entry)
        entry = std::make_unique<AssetLogin>();
    return *entry;
}

int AssetLoginPool::identities() const
{
    return int(m_byIdentity.size());
}
