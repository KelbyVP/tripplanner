#include "ArtworkSession.h"
#include "AssetChannel.h"
#include "DriveConsentSignIn.h"
#include "DriveUploadTransport.h"
#include "FixtureRepository.h"
#include "FrameViewModel.h"
#include "LeaveByViewModel.h"
#include "MemoriesDescriptor.h"
#include "PackViewModel.h"
#include "PortsViewModel.h"
#include "TodayViewModel.h"
#include "capture/CaptureController.h"
#include "backup/DriveBackupController.h"
#include "memories/MemoriesViewModel.h"
#include "store/FileKeyValueStore.h"
#include "prepare/PrepareViewModel.h"
#include "screening/ScreeningViewModel.h"
#include "SkinController.h"
#include "StartupClock.h"

#include <QDir>
#include <QGuiApplication>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

#include <functional>
#include <utility>

namespace {

QPointer<ArtworkSession> g_session;
std::function<void()> g_afterFirstFrame;
QPointer<LeaveByViewModel> g_leaveBy;
QPointer<PortsViewModel> g_ports;
QPointer<PackViewModel> g_pack;
QPointer<PrepareViewModel> g_prepare;
QPointer<MemoriesViewModel> g_memories;
QPointer<FrameViewModel> g_frame;
QMetaObject::Connection g_memoriesConn;
QMetaObject::Connection g_memoriesRecentConn;

// The Drive composition root's objects are heap-allocated on first use and
// remembered in anonymous-namespace pointers, null until that call: a wire and a
// sign-in that live nowhere the app names are dropped by the linker again, so
// these live here, referenced every session.
FileKeyValueStore *g_driveFileSecrets{nullptr};
kvp::auth::KeyValueSecretStore *g_driveSecrets{nullptr};
DriveUploadTransport *g_driveTransport{nullptr};
DriveConsentSignIn *g_driveSignIn{nullptr};
DriveBackupController *g_driveBackup{nullptr};
bool g_drivePassAfterIndex = false;

void pointLeaveByAt(ArtworkSession *session)
{
    if (!g_leaveBy)
        return;
    g_leaveBy->setTripRepository(session ? session->tripRepository()
                                         : FixtureRepository::instance());
}

void pointFrameAt(ArtworkSession *session)
{
    if (!g_frame)
        return;
    // The frame names the trip the screens are painting, and on this build that
    // is the design fixture. Leave-by resolves the same way and for the same
    // reason; Ports does not, because its empty plate is the K8 answer.
    g_frame->setTripRepository(session ? session->tripRepository()
                                       : FixtureRepository::instance());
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
    const bool first = !g_driveBackup;
    if (first) {
        const QString root = index->mediaRoot();
        g_driveFileSecrets = new FileKeyValueStore(QDir(root).filePath("secrets.json"));
        g_driveSecrets = new kvp::auth::KeyValueSecretStore(*g_driveFileSecrets);
        g_driveTransport = new DriveUploadTransport(*g_driveSecrets);
        g_driveSignIn = new DriveConsentSignIn(g_driveTransport);
        g_driveBackup = new DriveBackupController(index, root, *g_driveSecrets);
        g_driveBackup->setTransport(g_driveTransport);
        // A revoked grant clears the target and the token through the plan -
        // the wire never reaches into it.
        g_driveTransport->setOnGrantRevoked(
            [backup = g_driveBackup](const QString &scopeId) {
                backup->noteGrantRevoked(scopeId);
            });
    }
    viewModel->setDriveBackup(g_driveBackup);
    viewModel->setDriveSignIn(g_driveSignIn);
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
    if (!g_driveBackup->hasTarget(QString()))
        return;
    // A pass lists every capture. That walk is already running off the UI
    // thread; listing again here races it. The memories wire runs the pass
    // once the walk has finished.
    if (CaptureController::productionIndexLoading()) {
        g_drivePassAfterIndex = true;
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
            if (g_driveBackup && g_driveBackup->hasTarget(QString()))
                g_driveBackup->startPass(QString());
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
    if (!g_ports)
        return;
    // K8: fixture rows are Today's miss path, not this tab's. No session
    // means the empty plate, never FixtureRepository.
    g_ports->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointPackAt(ArtworkSession *session)
{
    if (!g_pack)
        return;
    g_pack->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointPrepareAt(ArtworkSession *session)
{
    if (!g_prepare)
        return;
    // Brief 22. Readiness reads the same repository Pack reads: the trip the
    // screens paint, and no fixture on the miss path.
    g_prepare->setTripRepository(session ? session->tripRepository() : nullptr);
}

void pointMemoriesAt(ArtworkSession *session)
{
    if (!g_memories)
        return;
    // Brief 27 K4. The voyage retrospective reads the trip the screens paint,
    // so it resolves like the frame and Leave-by: the session's repository
    // while a session lives, the design fixture when none does.
    g_memories->setTripRepository(session ? session->tripRepository()
                                          : FixtureRepository::instance());
    if (!session) {
        if (g_memoriesConn)
            QObject::disconnect(g_memoriesConn);
        if (g_memoriesRecentConn)
            QObject::disconnect(g_memoriesRecentConn);
        g_memories->setIndex(nullptr);
        g_memories->setCapture(nullptr);
        return;
    }
    QPointer<ArtworkSession> held(session);
    auto wire = [held]() {
        if (!g_memories || !held)
            return;
        auto *cap = CaptureController::instance();
        cap->ensureProduction();
        // Sign-in only needs the captures directory, which exists before the
        // ledger walk. Waiting for the walk left Connect dead for that whole
        // read.
        if (cap->index())
            pointDriveAt(g_memories, cap->index());
        auto finish = [held]() {
            if (!g_memories || !held)
                return;
            auto *ready = CaptureController::instance();
            if (!ready->index())
                return;
            StartupClock::instance().mark(QStringLiteral("memories_wired"));
            pointDriveAt(g_memories, ready->index());
            g_memories->setIndex(ready->index());
            g_memories->setLocation(ready->locationSource());
            g_memories->setFaceIndex(static_cast<FaceIndex *>(ready->faceIndex()));
            g_memories->setCapture(ready);
            // A capture commit must land in the memories list with no tab switch and
            // no restart. The memories document is not in the first frame; this
            // direct connection does not depend on which page is alive.
            if (g_memoriesRecentConn)
                QObject::disconnect(g_memoriesRecentConn);
            g_memoriesRecentConn = QObject::connect(
                ready, &CaptureController::recentChanged, g_memories, []() {
                    if (!g_memories)
                        return;
                    g_memories->refresh();
                    // A new capture while a target exists backs up: run the pass for
                    // the device scope. No target, no pass.
                    if (g_driveBackup && g_driveBackup->hasTarget(QString()))
                        g_driveBackup->startPass(QString());
                });
            if (g_drivePassAfterIndex) {
                g_drivePassAfterIndex = false;
                if (g_driveBackup && g_driveBackup->hasTarget(QString()))
                    g_driveBackup->startPass(QString());
            }
            AssetChannel *ch = held->channel(kMemoriesDescriptor);
            if (!ch)
                return;
            if (g_memoriesConn)
                QObject::disconnect(g_memoriesConn);
            g_memoriesConn = QObject::connect(ch->channelSignals(), &AssetChannelSignals::changed,
                                              g_memories, [ch]() {
                                                  if (!g_memories || !g_memories->index())
                                                      return;
                                                  for (const MemoryFetch &row : ch->memoryRows())
                                                      g_memories->index()->ingestRemote(row.record,
                                                                                       row.bytes);
                                                  g_memories->refresh();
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
    g_afterFirstFrame = std::move(wire);
}

void onSessionWillDestroy(ArtworkSession *session)
{
    if (g_session == session) {
        g_session = nullptr;
        pointLeaveByAt(nullptr);
        pointFrameAt(nullptr);
        pointPortsAt(nullptr);
        pointPackAt(nullptr);
        pointPrepareAt(nullptr);
        pointMemoriesAt(nullptr);
    }
}

} // namespace

void ArtworkSession::releaseAfterFirstFrame()
{
    SkinController::instance()->releaseStartupPaint();
    if (!g_afterFirstFrame)
        return;
    std::function<void()> fn = std::move(g_afterFirstFrame);
    g_afterFirstFrame = nullptr;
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
    g_session = session;
    pointLeaveByAt(session);
    pointPortsAt(session);
    pointPackAt(session);
    pointPrepareAt(session);
    pointMemoriesAt(session);
    pointFrameAt(session);
}

void ArtworkSession::attachTo(LeaveByViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    g_leaveBy = viewModel;
    if (g_session)
        viewModel->setTripRepository(g_session->tripRepository());
}

void ArtworkSession::attachTo(PortsViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    g_ports = viewModel;
    pointPortsAt(g_session);
}

void ArtworkSession::attachTo(PackViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    g_pack = viewModel;
    pointPackAt(g_session);
}

void ArtworkSession::attachTo(PrepareViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    g_prepare = viewModel;
    pointPrepareAt(g_session);
}

void ArtworkSession::attachTo(MemoriesViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    g_memories = viewModel;
    pointMemoriesAt(g_session);
}

void ArtworkSession::attachTo(FrameViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    g_frame = viewModel;
    pointFrameAt(g_session);
}

void ArtworkSession::attachTo(ScreeningViewModel *viewModel)
{
    if (!viewModel)
        return;
    // Brief 19 K10 and K11. Screening is a device-local read of the device's
    // own capture index: no channel, no repository, nothing that arrives over
    // the wire and nothing that goes back. There is therefore no session state
    // to re-point when a session is destroyed, and this holds no pointer.
    auto *cap = CaptureController::instance();
    cap->ensureProduction();
    viewModel->setIndex(cap->index());
}
