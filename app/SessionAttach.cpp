#include "ArtworkSession.h"
#include "FixtureRepository.h"
#include "LeaveByViewModel.h"
#include "TodayViewModel.h"

#include <QPointer>

namespace {

QPointer<ArtworkSession> g_session;
QPointer<LeaveByViewModel> g_leaveBy;

void pointLeaveByAt(ArtworkSession *session)
{
    if (!g_leaveBy)
        return;
    g_leaveBy->setTripRepository(session ? session->tripRepository()
                                         : FixtureRepository::instance());
}

void onSessionWillDestroy(ArtworkSession *session)
{
    if (g_session == session) {
        g_session = nullptr;
        pointLeaveByAt(nullptr);
    }
}

} // namespace

void ArtworkSession::attachTo(TodayViewModel *viewModel)
{
    if (!viewModel)
        return;
    setWillDestroyHook(&onSessionWillDestroy);
    auto *session = new ArtworkSession(viewModel);
    session->configureFromEnvironment();
    viewModel->setArtworkChannel(session->channel());
    viewModel->setCaptionChannel(session->captionChannel());
    // Brief 10 PR 4. The repository owns the K5 source order, so Today asks it
    // for the visible day and never asks which source answered. With TP_URL or
    // the password unset the channel stays idle and this serves the fixture,
    // so look-lock does not move (K6, K7, K24).
    viewModel->setTripRepository(session->tripRepository());

    // Brief 14 K26. The session stays Today's child; only a note of it is
    // process-wide, so today->findChild<ArtworkSession *>() keeps its answer.
    // A Leave-by made before this point is re-pointed now.
    g_session = session;
    pointLeaveByAt(session);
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
