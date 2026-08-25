#include "ArtworkSession.h"

#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"
#include "CheckinDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "DayIdentityProject.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "LeaveByViewModel.h"
#include "OccasionDescriptor.h"
#include "QNetworkArtworkTransport.h"
#include "TodayViewModel.h"

#include <QLatin1StringView>
#include <QPointer>
#include <QStandardPaths>
#include <QString>

class ArtworkSession::Impl
{
public:
    QNetworkArtworkTransport transport;
    AssetChannel channel{transport, kArtworkDescriptor};
    AssetChannel captions{transport, kCaptionDescriptor};
    AssetChannel identity{transport, kDayIdentityDescriptor};
    AssetChannel occasions{transport, kOccasionDescriptor};
    // Brief 14 K15. A fifth descriptor on the same class and the same transport.
    AssetChannel group{transport, kCheckinDescriptor};
    DayTripRepository repository{FixtureRepository::instance(), &identity, &occasions,
                                 &group};
};

namespace {

/// Every channel this session runs, with the app-data subdirectory its store
/// uses. A new asset type is one more row; it is never a fourth copy of the
/// login and cache-root block below.
struct WiredChannel {
    AssetChannel *channel;
    QLatin1StringView cacheSubdir;
};

/// Brief 14 K26, the cross-attach. Today owns the one session; Leave-by is a
/// second reader of the same repository. QML gives no creation order, so each
/// half remembers itself here and picks the other up whenever it arrives. Both
/// are QPointers, so a destroyed ViewModel or session leaves a null rather than
/// a dangling read - the reason a raw pointer is not enough.
QPointer<ArtworkSession> g_session;
QPointer<LeaveByViewModel> g_leaveBy;

/// Points the remembered Leave-by at `session`'s repository, or back at the
/// process fixture when no session is alive. Leave-by never builds a session,
/// so this is the only place its repository changes hands.
void pointLeaveByAt(ArtworkSession *session)
{
    if (!g_leaveBy)
        return;
    g_leaveBy->setTripRepository(session ? session->tripRepository()
                                         : FixtureRepository::instance());
}

} // namespace

ArtworkSession::ArtworkSession(QObject *parent)
    : QObject(parent)
    , m_impl(new Impl)
{
}

ArtworkSession::~ArtworkSession()
{
    // Brief 14 K26. The repository lives in m_impl, so any Leave-by reading it
    // has to be moved off before the delete below. A QObject::destroyed
    // connection cannot do this: that signal fires from ~QObject, after this
    // body has run, and hands Leave-by a freed repository. The owner is the one
    // that knows, so the owner does it.
    if (g_session == this) {
        g_session = nullptr;
        pointLeaveByAt(nullptr);
    }
    delete m_impl;
}

void ArtworkSession::configureFromEnvironment()
{
    const QString url = qEnvironmentVariable("TP_URL").trimmed();
    const QString envEmail = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    const QString email = envEmail.isEmpty()
        ? QStringLiteral("artwork-client@tripplanner.local")
        : envEmail;
    const QString password = qEnvironmentVariable("TP_ARTWORK_PASSWORD");
    const QString appData =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    // K16: the same smallest editor login for every channel. Each one still
    // auths itself; only the credentials are shared.
    const WiredChannel wired[] = {
        {&m_impl->channel, QLatin1StringView("/artwork/")},
        {&m_impl->captions, QLatin1StringView("/captions/")},
        {&m_impl->identity, QLatin1StringView("/days/")},
        // Brief 11 K16: a new root, and a file that shares only its name with
        // the caption store. Different shape, different owner.
        {&m_impl->occasions, QLatin1StringView("/occasions/")},
        // Brief 14 K23: group/<userId>.json, and the one pending create beside
        // it. No TP_GROUP_EMAIL - the same login rides every channel, and the
        // K16 actor gate is what decides whether this one may share.
        {&m_impl->group, QLatin1StringView("/group/")},
    };
    for (const WiredChannel &row : wired) {
        row.channel->setBaseUrl(url);
        row.channel->setEmail(email);
        row.channel->setPassword(password);
        row.channel->setCacheRoot(appData + row.cacheSubdir);
    }

    // K17: the trip pick and the voyage date are env only. No production URL,
    // trip id, or reservation is compiled in, and K8 forbids the device clock.
    m_impl->identity.setTripId(qEnvironmentVariable("TP_TRIP_ID").trimmed());
    m_impl->identity.setReservation(
        qEnvironmentVariable("TP_TRIP_RESERVATION").trimmed());
    m_impl->identity.setLiveDateOverride(DayIdentityProject::parsePbDate(
        qEnvironmentVariable("TP_LIVE_DATE").trimmed()));

    ArtworkPipelineLog::instance().setPath(ArtworkPipelineLog::defaultPath());
}

AssetChannel *ArtworkSession::channel()
{
    return &m_impl->channel;
}

AssetChannel *ArtworkSession::captionChannel()
{
    return &m_impl->captions;
}

AssetChannel *ArtworkSession::channel(const AssetDescriptor &descriptor)
{
    AssetChannel *const all[] = {&m_impl->channel, &m_impl->captions, &m_impl->identity,
                                 &m_impl->occasions, &m_impl->group};
    for (AssetChannel *candidate : all) {
        if (candidate->descriptor().name == descriptor.name)
            return candidate;
    }
    return nullptr;
}

ITripRepository *ArtworkSession::tripRepository()
{
    return &m_impl->repository;
}

void ArtworkSession::attachTo(TodayViewModel *viewModel)
{
    if (!viewModel)
        return;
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
    g_leaveBy = viewModel;
    if (g_session)
        viewModel->setTripRepository(g_session->tripRepository());
}
