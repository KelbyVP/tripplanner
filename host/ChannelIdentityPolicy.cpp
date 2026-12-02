#include "ChannelIdentityPolicy.h"

#include "AssetChannel.h"

bool ChannelIdentityPolicy::isServiceIdentity(const QString &email)
{
    return email.isEmpty()
        || email.compare(QLatin1String("artwork-client@tripplanner.local"),
                         Qt::CaseInsensitive)
            == 0;
}

void ChannelIdentityPolicy::applyShared(AssetChannel *channel, const QString &url,
                                        const QString &email, const QString &password,
                                        const QString &cacheRoot)
{
    if (!channel)
        return;
    channel->setBaseUrl(url);
    channel->setEmail(email);
    channel->setPassword(password);
    channel->setCacheRoot(cacheRoot);
}

void ChannelIdentityPolicy::applySeparate(AssetChannel *channel, const QString &url,
                                          const QString &email, const QString &password,
                                          const QString &cacheRoot)
{
    if (!channel)
        return;
    channel->setBaseUrl(url);
    channel->setCacheRoot(cacheRoot);
    if (isServiceIdentity(email))
        return;
    channel->setEmail(email);
    channel->setPassword(password);
}
