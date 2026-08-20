#include "TodayViewModel.h"
#include "ArtworkSession.h"
#include "ITripRepository.h"

TodayViewModel *TodayViewModel::create(QQmlEngine *, QJSEngine *)
{
    auto *viewModel = new TodayViewModel(nullptr);
    auto *session = new ArtworkSession(viewModel);
    session->configureFromEnvironment();
    viewModel->setArtworkChannel(session->channel());
    viewModel->setCaptionChannel(session->captionChannel());
    ITripRepository *repo = session->tripRepository();
    viewModel->setRepository(repo, session->tripRepositorySignals());
    repo->refresh();
    return viewModel;
}
