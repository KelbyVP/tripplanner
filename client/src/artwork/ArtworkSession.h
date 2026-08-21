#pragma once

#include <QObject>

class AssetChannel;
class TodayViewModel;

/// Owns the production transport and channel. Header stays off Qt Network.
class ArtworkSession : public QObject
{
    Q_OBJECT

public:
    explicit ArtworkSession(QObject *parent = nullptr);
    ~ArtworkSession() override;

    void configureFromEnvironment();
    AssetChannel *channel();
    AssetChannel *captionChannel();

    static void attachTo(TodayViewModel *viewModel);

private:
    class Impl;
    Impl *m_impl;
};
