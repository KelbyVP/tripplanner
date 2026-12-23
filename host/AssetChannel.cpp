#include "AssetChannel.h"
#include "AssetChannelDetail.h"

#include "ArtworkCache.h"
#include "ArtworkCacheWriter.h"
#include "AssetAuthenticator.h"
#include "AssetLoginPool.h"
#include "ChannelIdentityPolicy.h"
#include "IPipelineLog.h"
#include "OnboardingService.h"
#include "ReplyJson.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>
#include <memory>

using namespace tpchannel;

namespace {

QString extractJwtUserId(const QString &token)
{
    const QStringList parts = token.split(QLatin1Char('.'));
    if (parts.size() != 3)
        return {};
    const QByteArray payload = QByteArray::fromBase64(
        parts.at(1).toLatin1(),
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    if (payload.isEmpty())
        return {};
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return {};
    const QJsonObject obj = doc.object();
    QString id = obj.value(QStringLiteral("id")).toString().trimmed();
    if (id.isEmpty())
        id = obj.value(QStringLiteral("user_id")).toString().trimmed();
    if (id.isEmpty())
        id = obj.value(QStringLiteral("sub")).toString().trimmed();
    return id;
}

} // namespace

AssetChannel::AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor)
    : m_transport(transport)
    , m_router(transport)
    , m_descriptor(descriptor)
    , m_packState(QStringLiteral("idle"))
    , m_ensure({})
{
    m_router.setDeviceIdProvider([] { return OnboardingService::storedDeviceId(); });
    m_router.setUnauthorizedRefreshHandler(
        [this](const QString &failedBearer,
               std::function<void(const QString &freshBearer)> done) {
            if (!m_seededBearer || !m_password.isEmpty()) {
                if (done)
                    done(QString());
                return;
            }
            AssetLogin &login = m_core.loginState();
            login.session.clear();
            if (login.refreshableBearer.trimmed().isEmpty())
                login.refreshableBearer = failedBearer.trimmed();
            m_core.authenticateThen(false, [this, done = std::move(done)](bool ok) {
                if (done)
                    done(ok ? m_token : QString());
            });
        });

    if (m_descriptor.refreshMs > 0)
        m_pollIntervalMs = m_descriptor.refreshMs;
    m_jobs.bind(AssetJob::Kind::Primary, [this](const AssetJob &job) {
        if (m_descriptor.binaryPayload)
            m_artwork.startHero(job);
        else
            m_captions.startCaption(job);
    });
    m_jobs.bind(AssetJob::Kind::Prefetch, [this](const AssetJob &job) { m_artwork.startPrefetchHero(job); });
    m_jobs.bind(AssetJob::Kind::Occasion, [this](const AssetJob &job) { m_artwork.startOccasion(job); });
    m_jobs.bind(AssetJob::Kind::PrefetchOccasionList,
                [this](const AssetJob &job) { m_artwork.startPrefetchOccasionList(job); });
    m_jobs.bind(AssetJob::Kind::RetryPending, [this](const AssetJob &) { m_artwork.startRetryPending(); });
    m_artwork.bindHeroHost();
}

void AssetChannel::setBearerToken(const QString &token, const QString &userId)
{
    const QString trimmed = token.trimmed();
    if (trimmed.isEmpty()) {
        if (m_seededBearer) {
            AssetLogin &login = m_core.loginState();
            login.session.clear();
            login.refreshableBearer.clear();
            login.bearerUserId.clear();
            m_token.clear();
            m_userId.clear();
            if (m_seededSyntheticEmail) {
                m_email.clear();
                m_seededSyntheticEmail = false;
            }
            if (m_seededSyntheticPassword) {
                m_password.clear();
                m_seededSyntheticPassword = false;
            }
            m_seededBearer = false;
        }
        return;
    }

    if (m_seededBearer)
        m_core.loginState().session.clear();

    QString resolvedUser = userId.trimmed();
    if (resolvedUser.isEmpty())
        resolvedUser = extractJwtUserId(trimmed);

    if (ChannelIdentityPolicy::isServiceIdentity(m_email) || m_seededSyntheticEmail) {
        const QString localPart = !resolvedUser.isEmpty()
            ? resolvedUser
            : QStringLiteral("onboarded");
        m_email = localPart + QStringLiteral("@onboarded.tp");
        m_seededSyntheticEmail = true;
    }
    if (m_seededSyntheticPassword) {
        m_password.clear();
        m_seededSyntheticPassword = false;
    }

    m_userId = resolvedUser;
    m_seededBearer = true;

    const QDateTime at = m_core.now();
    AssetLogin &login = m_core.loginState();
    login.refreshableBearer = trimmed;
    login.bearerUserId = resolvedUser;

    const kvp::Result<void> taken = login.session.adopt(
        trimmed,
        kvp::auth::AuthIdentity{resolvedUser, m_core.loginEmail()},
        kvp::auth::AuthMethod::InviteRedemption,
        at);
    if (!taken.ok()) {
        // If the stored JWT is already inside the refresh margin or expired,
        // keep m_seededBearer + login.refreshableBearer armed so the first
        // authenticateThen refreshes via POST /api/collections/users/auth-refresh.
        login.session.clear();
        m_token.clear();
        return;
    }

    login.outcome.clear();
    login.error.clear();
    m_token = login.session.token(at);
}

void AssetChannel::applyPulledPackingPlans(const QJsonArray &rows)
{
    if (rows.isEmpty() || m_packPlans.isEmpty())
        return;

    QHash<QString, QJsonObject> byId;
    for (const QJsonValue &val : rows) {
        const QJsonObject wire = val.toObject();
        const QString id = wire.value(QStringLiteral("uuid")).toString().trimmed();
        if (!id.isEmpty())
            byId.insert(id, wire);
    }
    if (byId.isEmpty())
        return;

    bool updated = false;
    QJsonArray nextPlans;
    for (const QJsonValue &val : m_packPlans) {
        QJsonObject plan = val.toObject();
        const QString id = plan.value(QStringLiteral("id")).toString();
        if (byId.contains(id)) {
            const QJsonObject wire = byId.value(id);
            const QJsonValue revVal = wire.value(QStringLiteral("rev"));
            const QJsonObject values = wire.value(QStringLiteral("values")).toObject();
            if (revVal.isDouble() && revVal.toInt() >= plan.value(QStringLiteral("rev")).toInt()) {
                plan.insert(QStringLiteral("rev"), revVal.toInt());
                if (values.value(QStringLiteral("item_states")).isObject()) {
                    plan.insert(QStringLiteral("item_states"),
                                values.value(QStringLiteral("item_states")));
                }
                if (values.value(QStringLiteral("contested_fields")).isArray()) {
                    plan.insert(QStringLiteral("contested_fields"),
                                values.value(QStringLiteral("contested_fields")));
                }
                updated = true;
            }
        }
        nextPlans.append(plan);
    }
    if (!updated)
        return;

    m_packPlans = nextPlans;
    if (!m_cacheRoot.isEmpty() && !m_email.isEmpty())
        m_packChannel.persistPackLastGood();
}

#include "moc_AssetChannel.cpp"
