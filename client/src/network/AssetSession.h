#pragma once

#include <QObject>

class AssetChannel;
class IAssetTransport;

/// Owns the production channel. Header stays off Qt Network.
/// The composition root constructs the transport and injects it.
class AssetSession : public QObject
{
    Q_OBJECT

public:
    explicit AssetSession(IAssetTransport &transport, QObject *parent = nullptr);
    ~AssetSession() override;

    void configureFromEnvironment();
    AssetChannel *channel();
    AssetChannel *captionChannel();

private:
    class Impl;
    Impl *m_impl;
};

using ArtworkSession = AssetSession;
