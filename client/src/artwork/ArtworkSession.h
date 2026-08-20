#pragma once

#include <QObject>

class AssetChannel;
class ITripRepository;
class TripRepositorySignals;

/// Owns the production transport, two AssetChannel instances, and DayTripRepository.
/// Header stays off Qt Network.
class ArtworkSession : public QObject
{
    Q_OBJECT

public:
    explicit ArtworkSession(QObject *parent = nullptr);
    ~ArtworkSession() override;

    void configureFromEnvironment();
    AssetChannel *channel();
    AssetChannel *captionChannel();
    ITripRepository *tripRepository();
    TripRepositorySignals *tripRepositorySignals();

private:
    class Impl;
    Impl *m_impl;
};
