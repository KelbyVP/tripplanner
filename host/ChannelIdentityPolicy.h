#pragma once

#include <QLatin1StringView>
#include <QString>

class AssetChannel;

/// Which login a channel may use. The shared artwork login rides the
/// calendar channels. Packing and memories refuse that same service
/// identity and stay idle until they have their own.
class ChannelIdentityPolicy
{
public:
    static bool isServiceIdentity(const QString &email);
    static void applyShared(AssetChannel *channel, const QString &url, const QString &email,
                            const QString &password, const QString &cacheRoot);
    static void applySeparate(AssetChannel *channel, const QString &url, const QString &email,
                              const QString &password, const QString &cacheRoot);
};
