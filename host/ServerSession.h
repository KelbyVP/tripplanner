#pragma once

#include <QObject>
#include <QVariantList>

class AssetChannel;
class IPipelineLog;
class ITripRepository;
class LeaveByViewModel;
class MoneyViewModel;
class PackViewModel;
class PlanViewModel;
class PortsViewModel;
class FrameViewModel;
class MemoriesViewModel;
class PrepareViewModel;
class ScreeningViewModel;
class TodayViewModel;
struct AssetDescriptor;

/// Owns the production transport and every channel that runs on it. Header
/// stays off Qt Network.
///
/// Brief 10 K2: day identity is a third descriptor on the same AssetChannel
/// class and the same transport, not a second Network stack. channel() takes a
/// descriptor so a fourth asset type is a row in one table here, never a fourth
/// named getter.
class ServerSession : public QObject
{
    Q_OBJECT

public:
    explicit ServerSession(QObject *parent = nullptr);
    ~ServerSession() override;

    void configureFromEnvironment();
    IPipelineLog *pipelineLog();
    AssetChannel *channel();
    AssetChannel *captionChannel();
    /// The channel bound to one descriptor, or null when none is.
    AssetChannel *channel(const AssetDescriptor &descriptor);
    /// Brief 10 K5 source order over the fixture, the cache, and the channel.
    /// PR 3 owns it; PR 4 binds it to TodayViewModel.
    ITripRepository *tripRepository();
    QVariantList availableWriteScopes() const;
    void setActiveWriteScope(const QString &scopeId);
    /// Ctrl+S on a clean screen: flush whatever the write queue holds now.
    void flushSyncNow();

signals:
    void availableScopesChanged();

public:

    /// Today owns the one session. Brief 14 K26: the two ViewModels find each
    /// other here, in either creation order, rather than through a process
    /// singleton - a qApp-parented session would break Today's ownership.
    /// Bodies live in app/SessionAttach.cpp so this translation unit never
    /// includes a ViewModel header.
    static void attachTo(TodayViewModel *viewModel);
    static void attachTo(LeaveByViewModel *viewModel);
    static void attachTo(PortsViewModel *viewModel);
    static void attachTo(PackViewModel *viewModel);
    static void attachTo(PrepareViewModel *viewModel);
    static void attachTo(PlanViewModel *viewModel);
    static void attachTo(MoneyViewModel *viewModel);
    static void attachTo(MemoriesViewModel *viewModel);
    static void attachTo(FrameViewModel *viewModel);
    /// Brief 19 PR 5. Screening reads this device's capture index and
    /// nothing else - no channel, no repository, no session state - so this
    /// overload keeps no pointer and needs no willDestroy hook.
    static void attachTo(ScreeningViewModel *viewModel);
    /// One entry for the create-time install hook. Dispatches on the
    /// concrete screen. Screening is included here and is not ISessionAware.
    static void attachInstalled(QObject *object);
    static void setWillDestroyHook(void (*hook)(ServerSession *));
    /// Runs the Memories index wire that was held off the first frame.
    static void releaseAfterFirstFrame();

private:
    class Impl;
    Impl *m_impl;
};

using ArtworkSession = ServerSession;
