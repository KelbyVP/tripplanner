#include "TodayViewModel.h"
#include "ArtworkSession.h"
#include "FixtureRepository.h"

TodayViewModel *TodayViewModel::create(QQmlEngine *, QJSEngine *)
{
    auto *viewModel = new TodayViewModel(nullptr);
    auto *session = new ArtworkSession(viewModel);
    session->configureFromEnvironment();
    viewModel->setArtworkChannel(session->channel());
    viewModel->setCaptionChannel(session->captionChannel());
    auto *repo = FixtureRepository::instance();
    viewModel->setRepository(repo, repo->repoSignals());
    return viewModel;
}
