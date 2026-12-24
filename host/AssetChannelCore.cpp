#include "AssetChannel.h"

#include "ArtworkCache.h"
#include "ArtworkCacheWriter.h"
#include "ArtworkEnsure.h"
#include "AssetAuthenticator.h"
#include "AssetChannelDetail.h"
#include "IPipelineLog.h"
#include "ReplyJson.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

using namespace tpchannel;

void AssetChannelCore::setPipelineLog(IPipelineLog *log)
{
    m_owner->m_log = log;
    m_owner->m_ensure.setLog(log);
}

void AssetChannelCore::logStep(const QString &step, const QString &detail) const
{
    if (m_owner->m_log)
        m_owner->m_log->write(step, detail);
}

IAssetTransport &AssetChannelCore::transport() const
{
    return m_owner->m_transport;
}

const AssetDescriptor &AssetChannelCore::descriptor() const
{
    return m_owner->m_descriptor;
}

AssetChannelSignals *AssetChannelCore::channelSignals() const
{
    return &m_owner->m_channelSignals;
}

AssetChannelSignals *AssetChannelCore::captionSignals() const
{
    return &m_owner->m_channelSignals;
}

void AssetChannelCore::notifyChanged()
{
    if (m_owner->m_runningJob.kind == AssetJob::Kind::Occasion
        && !m_owner->m_runningOccasionLabel.isEmpty() && !m_owner->m_subjectKey.isEmpty()) {
        m_owner->m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(m_owner->m_runningOccasionLabel),
                                       m_owner->m_subjectKey);
        if (!m_owner->m_dayOccasionKeys.contains(m_owner->m_subjectKey))
            m_owner->m_dayOccasionKeys.append(m_owner->m_subjectKey);
    }
    emit m_owner->m_channelSignals.changed();
}

void AssetChannelCore::setBaseUrl(const QString &url)
{
    m_owner->m_baseUrl = url.trimmed();
}

void AssetChannelCore::setEmail(const QString &email)
{
    m_owner->m_email = email.trimmed();
}

void AssetChannelCore::setPassword(const QString &password)
{
    m_owner->m_password = password;
}

bool AssetChannelCore::hasCredentials() const
{
    return !m_owner->m_password.isEmpty() || m_owner->m_seededBearer;
}

void AssetChannelCore::setLoginPool(AssetLoginPool *pool)
{
    m_owner->m_logins = pool ? pool : &m_owner->m_ownLogins;
}

AssetLoginPool *AssetChannelCore::loginPool() const
{
    return m_owner->m_logins;
}

QString AssetChannelCore::loginEmail() const
{
    return m_owner->m_email.isEmpty() ? QStringLiteral("artwork-client@tripplanner.local") : m_owner->m_email;
}

AssetLogin &AssetChannelCore::loginState()
{
    const QString secretKey = (!m_owner->m_seededBearer || !m_owner->m_password.isEmpty())
        ? m_owner->m_password
        : (QStringLiteral("invite-jwt:") + m_owner->m_userId);
    return m_owner->m_logins->loginFor(m_owner->m_baseUrl, loginEmail(), secretKey);
}

void AssetChannelCore::setClock(const IClock &clock)
{
    m_owner->m_nowOverride = clock.utcNow();
}

QDateTime AssetChannelCore::now() const
{
    return m_owner->m_nowOverride.isValid() ? m_owner->m_nowOverride : systemClock().utcNow();
}

void AssetChannelCore::setPortTitle(const QString &title)
{
    m_owner->m_portTitle = title;
    parsePortTitle(title, &m_owner->m_portName, &m_owner->m_country);
}

void AssetChannelCore::setVisibleDate(const QDate &date)
{
    m_owner->m_visibleDate = date;
}

void AssetChannelCore::setCacheRoot(const QString &path)
{
    m_owner->m_cacheRoot = path;
}

void AssetChannelCore::setPollIntervalMs(int ms)
{
    m_owner->m_pollIntervalMs = ms;
}

int AssetChannelCore::pollIntervalMs() const
{
    return m_owner->m_pollIntervalMs;
}

void AssetChannelCore::setPollTimeoutMs(int ms)
{
    m_owner->m_pollTimeoutMs = ms;
}

void AssetChannelCore::resetPipeline()
{
    m_owner->m_running = false;
    // The chain this replaces is over, including any login continuation it was
    // waiting on. The login itself is kept: other channels of this session are
    // waiting on the same one, and dropping it would strand them (D-16).
    ++m_owner->m_pipelineGeneration;
    m_owner->m_router.cancelAll();
    m_owner->m_queue.clear();
    m_owner->m_ensure.endPoll();
    m_owner->m_captions.endCaptionPoll();
    m_owner->m_runningOccasionLabel.clear();
    m_owner->m_lastError.clear();
    m_owner->m_cachedFileUrl.clear();
    m_owner->m_dayId.clear();
    m_owner->m_dayScope.clear();
    m_owner->m_subjectKey.clear();
    m_owner->m_subjectId.clear();
    m_owner->m_dayOccasionKeys.clear();
    m_owner->m_dayOccasionKeyByLabel.clear();
    m_owner->m_subjectCollection = QStringLiteral("days");
    m_owner->m_role = kPostcard;
    notifyChanged();
}

void AssetChannelCore::pump()
{
    if (m_owner->m_running || m_owner->m_router.pendingCount() != 0 || m_owner->m_captions.isPolling())
        return;
    if (m_owner->m_queue.isEmpty())
        return;
    m_owner->m_running = true;
    m_owner->m_artwork.startJob(m_owner->m_queue.takeFirst());
}

void AssetChannelCore::finishChain()
{
    m_owner->m_running = false;
    pump();
}

void AssetChannelCore::authenticateThen(bool affectHero, std::function<void(bool)> done)
{
    AssetAuthRequest request;
    request.router = &m_owner->m_router;
    request.login = &loginState();
    request.now = [this] { return now(); };
    request.baseUrl = m_owner->m_baseUrl;
    request.email = loginEmail();
    request.password = m_owner->m_password;
    request.bearerSession = m_owner->m_seededBearer && m_owner->m_password.isEmpty();
    request.generation = m_owner->m_pipelineGeneration;
    request.generationNow = [this] { return m_owner->m_pipelineGeneration; };
    request.alive = m_owner->m_alive;
    request.takeIdentity = [this](const QString &token, const QString &userId) {
        m_owner->m_token = token;
        m_owner->m_userId = userId;
    };
    request.clearLocalToken = [this] { m_owner->m_token.clear(); };
    request.paintFailure = [this, affectHero](const QString &outcome, const QString &error) {
        m_owner->m_authOutcome = outcome;
        if (affectHero) {
            m_owner->m_state = outcome;
            m_owner->m_lastError = error;
            notifyChanged();
        }
    };
    request.done = std::move(done);
    AssetAuthenticator::signIn(std::move(request));
}

void AssetChannelCore::lookupDayThen(std::function<void(bool)> done)
{
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(m_owner->m_country)
        + QStringLiteral(" && place_name = ")
        + ArtworkEnsure::quoteFilter(m_owner->m_portName);
    if (m_owner->m_visibleDate.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + ArtworkEnsure::quoteFilter(
                m_owner->m_visibleDate.toString(QStringLiteral("yyyy-MM-dd")));
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_owner->m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_owner->m_router.get(daysUrl, m_owner->m_token, [this, done](const ArtworkReply &days) {
        if (days.status == 0) {
            m_owner->m_state = kOffline;
            m_owner->m_lastError = days.error;
            notifyChanged();
            done(false);
            return;
        }
        if (days.status != 200) {
            m_owner->m_state = kFailed;
            m_owner->m_lastError = QStringLiteral("day lookup failed");
            notifyChanged();
            done(false);
            return;
        }
        const QJsonArray dayItems = itemsOf(days);
        if (dayItems.isEmpty()) {
            m_owner->m_state = kFailed;
            m_owner->m_lastError = QStringLiteral("no day");
            notifyChanged();
            done(false);
            return;
        }
        const QJsonObject day = dayItems.at(0).toObject();
        m_owner->m_dayId = day.value(QStringLiteral("id")).toString();
        m_owner->m_dayScope = day.value(QStringLiteral("scope")).toString();
        done(true);
    });
}

void AssetChannelCore::lookupDayFromJob(
    const AssetJob &job,
    std::function<void(bool, QString, QString, QString, QString)> done)
{
    QString portName;
    QString country;
    parsePortTitle(job.portTitle, &portName, &country);
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(country)
        + QStringLiteral(" && place_name = ")
        + ArtworkEnsure::quoteFilter(portName);
    if (job.date.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + ArtworkEnsure::quoteFilter(job.date.toString(QStringLiteral("yyyy-MM-dd")));
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_owner->m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_owner->m_router.get(daysUrl, m_owner->m_token,
                 [done, portName, country](const ArtworkReply &days) {
                     if (days.status == 0 || days.status != 200) {
                         done(false, QString(), QString(), QString(), QString());
                         return;
                     }
                     const QJsonArray dayItems = itemsOf(days);
                     if (dayItems.isEmpty()) {
                         done(false, QString(), QString(), QString(), QString());
                         return;
                     }
                     const QJsonObject day = dayItems.at(0).toObject();
                     done(true,
                          day.value(QStringLiteral("id")).toString(),
                          day.value(QStringLiteral("scope")).toString(),
                          country,
                          portName);
                 });
}

QString AssetChannelCore::lastError() const
{
    return m_owner->m_lastError;
}

QString AssetChannelCore::password() const
{
    return m_owner->m_password;
}

QString AssetChannelCore::token() const
{
    return m_owner->m_token;
}

void AssetChannel::setPipelineLog(IPipelineLog *log)
{
    m_core.setPipelineLog(log);
}
IAssetTransport & AssetChannel::transport() const
{
    return m_core.transport();
}
const AssetDescriptor & AssetChannel::descriptor() const
{
    return m_core.descriptor();
}
AssetChannelSignals * AssetChannel::channelSignals() const
{
    return m_core.channelSignals();
}
AssetChannelSignals * AssetChannel::captionSignals() const
{
    return m_core.captionSignals();
}
void AssetChannel::setBaseUrl(const QString &url)
{
    m_core.setBaseUrl(url);
}
void AssetChannel::setEmail(const QString &email)
{
    m_core.setEmail(email);
}
void AssetChannel::setPassword(const QString &password)
{
    m_core.setPassword(password);
}
bool AssetChannel::hasCredentials() const
{
    return m_core.hasCredentials();
}
void AssetChannel::setLoginPool(AssetLoginPool *pool)
{
    m_core.setLoginPool(pool);
}
AssetLoginPool * AssetChannel::loginPool() const
{
    return m_core.loginPool();
}
void AssetChannel::setClock(const IClock &clock)
{
    m_core.setClock(clock);
}
void AssetChannel::setPortTitle(const QString &title)
{
    m_core.setPortTitle(title);
}
void AssetChannel::setVisibleDate(const QDate &date)
{
    m_core.setVisibleDate(date);
}
void AssetChannel::setCacheRoot(const QString &path)
{
    m_core.setCacheRoot(path);
}
void AssetChannel::setPollIntervalMs(int ms)
{
    m_core.setPollIntervalMs(ms);
}
int AssetChannel::pollIntervalMs() const
{
    return m_core.pollIntervalMs();
}
void AssetChannel::setPollTimeoutMs(int ms)
{
    m_core.setPollTimeoutMs(ms);
}
QString AssetChannel::lastError() const
{
    return m_core.lastError();
}
QString AssetChannel::password() const
{
    return m_core.password();
}
QString AssetChannel::token() const
{
    return m_core.token();
}
void AssetChannel::logStep(const QString &step, const QString &detail) const
{
    m_core.logStep(step, detail);
}
void AssetChannel::notifyChanged()
{
    m_core.notifyChanged();
}
void AssetChannel::authenticateThen(bool affectHero, std::function<void(bool)> done)
{
    m_core.authenticateThen(affectHero, std::move(done));
}
