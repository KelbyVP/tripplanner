#pragma once

#include <QObject>

class AssetChannel;
class IAssetTransport;
class ITripRepository;

/// Owns the production channel and the day-identity repository.
/// Header stays off Qt Network. The composition root injects the transport.
class AssetSession : public QObject
{
    Q_OBJECT

public:
    explicit AssetSession(IAssetTransport &transport, QObject *parent = nullptr);
    ~AssetSession() override;

    void configureFromEnvironment();
    AssetChannel *channel();
    AssetChannel *captionChannel();
    /// Owned. Callers do not delete it.
    ITripRepository *tripRepository();

private:
    class Impl;
    Impl *m_impl;
};

using ArtworkSession = AssetSession;
