#pragma once

#include <QObject>

class AssetChannel;

/// Owns the production transport and two AssetChannel instances. Header stays off Qt Network.
class ArtworkSession : public QObject
{
    Q_OBJECT

public:
    explicit ArtworkSession(QObject *parent = nullptr);
    ~ArtworkSession() override;

    void configureFromEnvironment();
    AssetChannel *channel();
    AssetChannel *captionChannel();

private:
    class Impl;
    Impl *m_impl;
};
