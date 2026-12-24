#include "ArtworkSession.h"
#include "AssetChannel.h"
#include "DriveConsentSignIn.h"
#include "DriveUploadTransport.h"
#include "FixtureRepository.h"
#include "FrameViewModel.h"
#include "LeaveByViewModel.h"
#include "MemoriesDescriptor.h"
#include "PackViewModel.h"
#include "PlanViewModel.h"
#include "PortsViewModel.h"
#include "money/MoneyViewModel.h"
#include "TodayViewModel.h"
#include "capture/CaptureController.h"
#include "capture/CaptureIndex.h"
#include "backup/DriveBackupController.h"
#include "memories/MemoriesViewModel.h"
#include "store/FileKeyValueStore.h"
#include "prepare/PrepareViewModel.h"
#include "screening/ScreeningViewModel.h"
#include "SkinController.h"
#include "StartupClock.h"
#include "ui/ISessionAware.h"

#include <QDir>
#include <QGuiApplication>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

#include <functional>
#include <type_traits>
#include <utility>

static_assert(!std::is_base_of_v<ISessionAware, ScreeningViewModel>,
              "Screening reads the capture index, not the session");

namespace {

struct SessionGraph {
    QPointer<ArtworkSession> session;
    std::function<void()> afterFirstFrame;
    QPointer<LeaveByViewModel> leaveBy;
    QPointer<PortsViewModel> ports;
    QPointer<PackViewModel> pack;
    QPointer<PrepareViewModel> prepare;
    QPointer<PlanViewModel> plan;
    QPointer<MoneyViewModel> money;
    QPointer<MemoriesViewModel> memories;
    QPointer<FrameViewModel> frame;
    QMetaObject::Connection frameScopeConn;
    QMetaObject::Connection sessionScopeConn;
    QMetaObject::Connection memoriesConn;
    QMetaObject::Connection memoriesRecentConn;
    QMetaObject::Connection memoriesFaceConn;
    // The Drive composition root's objects are heap-allocated on first use.
    // A wire and a sign-in that live nowhere the app names are dropped by the
    // linker, so these members are referenced every session.
    FileKeyValueStore *driveFileSecrets{nullptr};
    kvp::auth::KeyValueSecretStore *driveSecrets{nullptr};
    DriveUploadTransport *driveTransport{nullptr};
    DriveConsentSignIn *driveSignIn{nullptr};
    DriveBackupController *driveBackup{nullptr};
    bool drivePassAfterIndex = false;
};

SessionGraph &graph()
{
    static SessionGraph installed;
    return installed;
}


void pointLeaveByAt(ArtworkSession *session)
{
    if (!graph().leaveBy)
        return;
    graph().leaveBy->setTripRepository(session ? session->tripRepository()
                                         : FixtureRepository::instance());
}

void pointFrameAt(ArtworkSession *session)
{
    if (!graph().frame)
        return;
    if (graph().frameScopeConn)
        QObject::disconnect(graph().frameScopeConn);
    if (graph().sessionScopeConn)
        QObject::disconnect(graph().sessionScopeConn);
    // The frame names the trip the screens are painting, and on this build that
    // is the design fixture. Leave-by resolves the same way and for the same
    // reason; Ports does not, because its empty plate is the K8 answer.
    graph().frame->setTripRepository(session ? session->tripRepository()
                                       : FixtureRepository::instance());
    if (session) {
        QPointer<ArtworkSession> guard(session);
        FrameViewModel::setSyncFlushHook([guard]() {
            if (guard)
                guard->flushSyncNow();
        });
    } else {
        FrameViewModel::setSyncFlushHook({});
    }
    if (!session) {
        graph().frame->setAvailableScopes(QVariantList());
        return;
    }
    graph().frame->setAvailableScopes(session->availableWriteScopes());
    graph().sessionScopeConn = QObject::connect(
        session, &ArtworkSession::availableScopesChanged, graph().frame, []() {
            if (!graph().frame || !graph().session)
                return;
            graph().frame->setAvailableScopes(graph().session->availableWriteScopes());
        });
    graph().frameScopeConn = QObject::connect(
        graph().frame, &FrameViewModel::writeScopeSelected, session,
        [](const QString &scopeId) {
            if (graph().session)
                graph().session->setActiveWriteScope(scopeId);
        });
}

// The Drive backup composition root. The references live HERE, in a .cpp the
// app target compiles, because a wire and a sign-in that live nowhere the app
// names let the linker drop them - and the baked-in Android client id went
// with them in 0.6.29, leaving a Connect control that could never start a
// sign-in. One key/value store serves both sides: the wire writes a token
// record under its scope's token_ref and the plan resolves that same reference
// at send time. No fake is planted here; the fake lives in the client tests.
void pointDriveAt(MemoriesViewModel *viewModel, CaptureIndex *index)
{
    if (!viewModel || !index)
        return;
    const bool first = !graph().driveBackup;
    if (first) {
        const QString root = index->mediaRoot();
        graph().driveFileSecrets = new FileKeyValueStore(QDir(root).filePath("secrets.json"));
        graph().driveSecrets = new kvp::auth::KeyValueSecretStore(*graph().driveFileSecrets);
        graph().driveTransport = new DriveUploadTransport(*graph().driveSecrets);
        graph().driveSignIn = new DriveConsentSignIn(graph().driveTransport);
        graph().driveBackup = new DriveBackupController(index, root, *graph().driveSecrets);
        graph().driveBackup->setTransport(graph().driveTransport);
        // A revoked grant clears the target and the token through the plan -
        // the wire never reaches into it.
        graph().driveTransport->setOnGrantRevoked(
            [backup = graph().driveBackup](const QString &scopeId) {
                backup->noteGrantRevoked(scopeId);
            });
    }
    viewModel->setDriveBackup(graph().driveBackup);
    viewModel->setDriveSignIn(graph().driveSignIn);
    if (first)
        StartupClock::instance().mark(QStringLiteral("drive_wired"));
    if (!first)
        return;
    // The device's own captures stamp their scope with the device id; an empty
    // scope matches only the sole non-declined target. On first attach, point
    // the offer at the device scope and, when a target was restored, run one
    // pass so the pending rows start up. A second attach does neither.
    viewModel->setScope(platformServices()->deviceId());
    // The pass reads every pending capture. Queue it until the first frame
    // has been swapped so that read is not inside engine.load.
    if (!graph().driveBackup->hasTarget(QString()))
        return;
    // A pass lists every capture. That walk is already running off the UI
    // thread; listing again here races it. The memories wire runs the pass
    // once the walk has finished.
    if (CaptureController::productionIndexLoading()) {
        graph().drivePassAfterIndex = true;
        return;
    }
    QTimer::singleShot(0, viewModel, []() {
        QQuickWindow *window = nullptr;
        const QList<QWindow *> windows = QGuiApplication::allWindows();
        for (QWindow *w : windows) {
            window = qobject_cast<QQuickWindow *>(w);
            if (window)
                break;
        }
        auto run = []() {
            if (graph().driveBackup && graph().driveBackup->hasTarget(QString()))
                graph().driveBackup->startPass(QString());
        };
        if (!window) {
            run();
            return;
        }
        QObject::connect(
            window, &QQuickWindow::frameSwapped, window, run,
            static_cast<Qt::ConnectionType>(Qt::QueuedConnection | Qt::SingleShotConnection));
    });
}

void pointPortsAt(ArtworkSession *session)
{
    if (!graph().ports)
        return;
    // K8: fixture rows are Today's miss path, not this tab's. No session
    // means the empty plate, never FixtureRepository.
    graph().ports->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointPackAt(ArtworkSession *session)
{
    if (!graph().pack)
        return;
    graph().pack->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointPrepareAt(ArtworkSession *session)
{
    if (!graph().prepare)
        return;
    // Brief 22. Readiness reads the same repository Pack reads: the trip the
    // screens paint, and no fixture on the miss path.
    graph().prepare->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointPlanAt(ArtworkSession *session)
{
    if (!graph().plan)
        return;
    graph().plan->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointMoneyAt(ArtworkSession *session)
{
    if (!graph().money)
        return;
    graph().money->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointMemoriesAt(ArtworkSession *session)
{
    if (!graph().memories)
        return;
    // Brief 27 K4. The voyage retrospective reads the trip the screens paint,
    // so it resolves like the frame and Leave-by: the session's repository
    // while a session lives, the design fixture when none does.
    graph().memories->setTripRepository(session ? session->tripRepository()
                                          : FixtureRepository::instance());
    if (!session) {
        if (graph().memoriesConn)
            QObject::disconnect(graph().memoriesConn);
        if (graph().memoriesRecentConn)
            QObject::disconnect(graph().memoriesRecentConn);
        if (graph().memoriesFaceConn)
            QObject::disconnect(graph().memoriesFaceConn);
        graph().memories->setIndex(nullptr);
        graph().memories->setFaceIndex(nullptr);
        graph().memories->setCapture(nullptr);
        return;
    }
    QPointer<ArtworkSession> held(session);
    auto wire = [held]() {
        if (!graph().memories || !held)
            return;
        auto *cap = CaptureController::instance();
        cap->ensureProduction();
        // Sign-in only needs the captures directory, which exists before the
        // ledger walk. Waiting for the walk left Connect dead for that whole
        // read.
        if (cap->index())
            pointDriveAt(graph().memories, cap->index());
        if (graph().memories) {
            graph().memories->setFaceIndex(static_cast<FaceIndex *>(cap->faceIndex()));
            if (graph().memoriesFaceConn)
                QObject::disconnect(graph().memoriesFaceConn);
            graph().memoriesFaceConn = QObject::connect(
                cap, &CaptureController::faceIndexChanged, graph().memories, [cap]() {
                    if (!graph().memories)
                        return;
                    auto *fi = static_cast<FaceIndex *>(cap->faceIndex());
                    graph().memories->setFaceIndex(fi);
                    if (fi && cap->index())
                        cap->indexIdle();
                });
        }
        auto finish = [held]() {
            if (!graph().memories || !held)
                return;
            auto *ready = CaptureController::instance();
            if (!ready->index())
                return;
            StartupClock::instance().mark(QStringLiteral("memories_wired"));
            pointDriveAt(graph().memories, ready->index());
            graph().memories->setIndex(ready->index());
            graph().memories->setLocation(ready->locationSource());
            graph().memories->setFaceIndex(static_cast<FaceIndex *>(ready->faceIndex()));
            graph().memories->setCapture(ready);
            // A capture commit must land in the memories list with no tab switch and
            // no restart. The memories document is not in the first frame; this
            // direct connection does not depend on which page is alive.
            if (graph().memoriesRecentConn)
                QObject::disconnect(graph().memoriesRecentConn);
            graph().memoriesRecentConn = QObject::connect(
                ready, &CaptureController::recentChanged, graph().memories, []() {
                    if (!graph().memories)
                        return;
                    graph().memories->refresh();
                    // A new capture while a target exists backs up: run the pass for
                    // the device scope. No target, no pass.
                    if (graph().driveBackup && graph().driveBackup->hasTarget(QString()))
                        graph().driveBackup->startPass(QString());
                });
            if (graph().drivePassAfterIndex) {
                graph().drivePassAfterIndex = false;
                if (graph().driveBackup && graph().driveBackup->hasTarget(QString()))
                    graph().driveBackup->startPass(QString());
            }
            AssetChannel *ch = held->channel(kMemoriesDescriptor);
            if (!ch)
                return;
            if (graph().memoriesConn)
                QObject::disconnect(graph().memoriesConn);
            graph().memoriesConn = QObject::connect(ch->channelSignals(), &AssetChannelSignals::changed,
                                              graph().memories, [ch]() {
                                                  if (!graph().memories || !graph().memories->index())
                                                      return;
                                                  for (const MemoryFetch &row : ch->memoryRows())
                                                      graph().memories->index()->ingestRemote(row.record,
                                                                                       row.bytes);
                                                  graph().memories->refresh();
                                              });
            ch->ensureMemories();
        };
        if (cap->index() && !CaptureController::productionIndexLoading())
            finish();
        else
            QObject::connect(cap, &CaptureController::productionIndexReady, cap, finish,
                             Qt::SingleShotConnection);
    };
    QQuickWindow *window = nullptr;
    const QList<QWindow *> windows = QGuiApplication::allWindows();
    for (QWindow *w : windows) {
        window = qobject_cast<QQuickWindow *>(w);
        if (window)
            break;
    }
    // A window's first frameSwapped fires before the scene is presented when
    // the connection is made during engine.load. Hold the index rebuild until
    // the caller has marked that frame.
    if (!window) {
        wire();
        return;
    }
    graph().afterFirstFrame = std::move(wire);
}

void onSessionWillDestroy(ArtworkSession *session)
{
    if (graph().session == session) {
        graph().session = nullptr;
        pointLeaveByAt(nullptr);
        pointFrameAt(nullptr);
        pointPortsAt(nullptr);
        pointPackAt(nullptr);
        pointPrepareAt(nullptr);
        pointPlanAt(nullptr);
        pointMoneyAt(nullptr);
        pointMemoriesAt(nullptr);
    }
}

} // namespace

void ArtworkSession::releaseAfterFirstFrame()
{
    SkinController::instance()->releaseStartupPaint();
    if (!graph().afterFirstFrame)
        return;
    std::function<void()> fn = std::move(graph().afterFirstFrame);
    graph().afterFirstFrame = nullptr;
    fn();
}

void ArtworkSession::attachTo(TodayViewModel *viewModel)
{
    if (!viewModel)
        return;
    StartupClock::instance().mark(QStringLiteral("today_attach"));
    setWillDestroyHook(&onSessionWillDestroy);
    auto *session = new ArtworkSession(viewModel);
    session->configureFromEnvironment();
    viewModel->setArtworkChannel(session->channel());
    viewModel->setCaptionChannel(session->captionChannel());
    viewModel->setPipelineLog(session->pipelineLog());
    // Brief 10 PR 4. The repository owns the K5 source order, so Today asks it
    // for the visible day and never asks which source answered. With TP_URL or
    // the password unset the channel stays idle and this serves the fixture,
    // so look-lock does not move (K6, K7, K24).
    viewModel->setTripRepository(session->tripRepository());

    // Brief 14 K26. The session stays Today's child; only a note of it is
    // process-wide, so today->findChild<ArtworkSession *>() keeps its answer.
    // A Leave-by made before this point is re-pointed now. Ports too (Brief 16).
    graph().session = session;
    pointLeaveByAt(session);
    pointPortsAt(session);
    pointPackAt(session);
    pointPrepareAt(session);
    pointPlanAt(session);
    pointMoneyAt(session);
    pointMemoriesAt(session);
    pointFrameAt(session);
}

void ArtworkSession::attachTo(LeaveByViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().leaveBy = viewModel;
    if (graph().session)
        viewModel->setTripRepository(graph().session->tripRepository());
}

void ArtworkSession::attachTo(PortsViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().ports = viewModel;
    pointPortsAt(graph().session);
}

void ArtworkSession::attachTo(PackViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().pack = viewModel;
    pointPackAt(graph().session);
}

void ArtworkSession::attachTo(PrepareViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().prepare = viewModel;
    pointPrepareAt(graph().session);
}

void ArtworkSession::attachTo(PlanViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().plan = viewModel;
    pointPlanAt(graph().session);
}

void ArtworkSession::attachTo(MoneyViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().money = viewModel;
    pointMoneyAt(graph().session);
}

void ArtworkSession::attachTo(MemoriesViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().memories = viewModel;
    pointMemoriesAt(graph().session);
}

void ArtworkSession::attachTo(FrameViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    graph().frame = viewModel;
    pointFrameAt(graph().session);
}

void ArtworkSession::attachInstalled(QObject *object)
{
    if (auto *today = qobject_cast<TodayViewModel *>(object))
        attachTo(today);
    else if (auto *leaveBy = qobject_cast<LeaveByViewModel *>(object))
        attachTo(leaveBy);
    else if (auto *ports = qobject_cast<PortsViewModel *>(object))
        attachTo(ports);
    else if (auto *pack = qobject_cast<PackViewModel *>(object))
        attachTo(pack);
    else if (auto *prepare = qobject_cast<PrepareViewModel *>(object))
        attachTo(prepare);
    else if (auto *plan = qobject_cast<PlanViewModel *>(object))
        attachTo(plan);
    else if (auto *money = qobject_cast<MoneyViewModel *>(object))
        attachTo(money);
    else if (auto *memories = qobject_cast<MemoriesViewModel *>(object))
        attachTo(memories);
    else if (auto *frame = qobject_cast<FrameViewModel *>(object))
        attachTo(frame);
    else if (auto *screening = qobject_cast<ScreeningViewModel *>(object))
        attachTo(screening);
}

void ArtworkSession::attachTo(ScreeningViewModel *viewModel)
{
    if (!viewModel)
        return;
    // Brief 19 K10 and K11. Screening reads this device's capture index. It
    // opens no channel and no repository. Approve still has to write the share
    // onto that ledger, or the click lives only in memory and clear() drops it.
    ScreeningViewModel::setSharePersistHook(
        [](ICaptureCatalog *catalog, const QString &id, const QString &targetScope, bool shared) {
            auto *index = dynamic_cast<CaptureIndex *>(catalog);
            if (!index)
                return false;
            return shared ? index->promoteShared(id, targetScope)
                          : index->revokeShared(id);
        });
    auto *cap = CaptureController::instance();
    cap->ensureProduction();
    viewModel->setIndex(cap->index());
}
