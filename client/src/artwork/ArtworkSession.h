#pragma once

#include <QObject>

class AssetChannel;
class ITripRepository;
class TodayViewModel;
struct AssetDescriptor;

/// Owns the production transport and every channel that runs on it. Header
/// stays off Qt Network.
///
/// Brief 10 K2: day identity is a third descriptor on the same AssetChannel
/// class and the same transport, not a second Network stack. channel() takes a
/// descriptor so a fourth asset type is a row in one table here, never a fourth
/// named getter.
class ArtworkSession : public QObject
{
    Q_OBJECT

public:
    explicit ArtworkSession(QObject *parent = nullptr);
    ~ArtworkSession() override;

    void configureFromEnvironment();
    AssetChannel *channel();
    AssetChannel *captionChannel();
    /// The channel bound to one descriptor, or null when none is.
    AssetChannel *channel(const AssetDescriptor &descriptor);
    /// Brief 10 K5 source order over the fixture, the cache, and the channel.
    /// PR 3 owns it; PR 4 binds it to TodayViewModel.
    ITripRepository *tripRepository();

    static void attachTo(TodayViewModel *viewModel);

private:
    class Impl;
    Impl *m_impl;
};
