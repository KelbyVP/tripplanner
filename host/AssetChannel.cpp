#include "AssetChannel.h"
#include "AssetChannelDetail.h"

#include "ArtworkCacheWriter.h"
#include "AssetAuthenticator.h"
#include "IPipelineLog.h"
#include "ReplyJson.h"

#include "AssetLoginPool.h"

#include <memory>

#include "ArtworkCache.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>


using namespace tpchannel;

namespace {


QString captionRowText(const QJsonObject &row)
{
    return row.value(QStringLiteral("text")).toString().trimmed();
}

bool captionInFlight(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("requested")
        || status == QStringLiteral("generating")
        || status == QStringLiteral("review");
}

bool captionTerminal(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("failed")
        || status == QStringLiteral("rejected")
        || status == QStringLiteral("superseded");
}

void scanCaptionRows(const QJsonArray &items, QJsonObject *approved, QJsonObject *published,
                     QJsonObject *inFlight, QJsonObject *terminal)
{
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        const QString status = row.value(QStringLiteral("status")).toString();
        if (approved && approved->isEmpty() && status == QStringLiteral("approved")
            && !captionRowText(row).isEmpty()) {
            *approved = row;
        }
        if (published && published->isEmpty() && status == QStringLiteral("published")
            && !captionRowText(row).isEmpty()) {
            *published = row;
        }
        if (inFlight && inFlight->isEmpty() && captionInFlight(row))
            *inFlight = row;
        if (terminal && terminal->isEmpty() && captionTerminal(row))
            *terminal = row;
    }
}

QJsonObject pickLiveCaption(const QJsonArray &items)
{
    QJsonObject approved;
    QJsonObject published;
    scanCaptionRows(items, &approved, &published, nullptr, nullptr);
    if (!approved.isEmpty())
        return approved;
    return published;
}

QString collectionRecordsPath(const AssetDescriptor &descriptor)
{
    return QStringLiteral("/api/collections/") + QString(descriptor.collection)
        + QStringLiteral("/records");
}


QJsonObject matchOccasion(const QJsonArray &items, const QString &start, const QString &label)
{
    if (!label.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString rowLabel = row.value(QStringLiteral("label")).toString();
            if (rowLabel.compare(label, Qt::CaseInsensitive) == 0
                || ArtworkEnsure::slugPart(rowLabel) == ArtworkEnsure::slugPart(label)) {
                return row;
            }
        }
        return {};
    }
    if (!start.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            if (row.value(QStringLiteral("start")).toString() == start)
                return row;
        }
    }
    return {};
}

void parsePortTitle(const QString &title, QString *portName, QString *country)
{
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        *portName = title.trimmed();
        country->clear();
    } else {
        *portName = title.left(comma).trimmed();
        *country = title.mid(comma + 1).trimmed();
    }
}

} // namespace

AssetChannel::AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor)
    : m_transport(transport)
    , m_router(transport)
    , m_descriptor(descriptor)
    , m_packState(QStringLiteral("idle"))
    , m_ensure({})
{
    if (m_descriptor.refreshMs > 0)
        m_pollIntervalMs = m_descriptor.refreshMs;
    m_jobs.bind(AssetJob::Kind::Primary, [this](const AssetJob &job) {
        if (m_descriptor.binaryPayload)
            startHero(job);
        else
            startCaption(job);
    });
    m_jobs.bind(AssetJob::Kind::Prefetch, [this](const AssetJob &job) { startPrefetchHero(job); });
    m_jobs.bind(AssetJob::Kind::Occasion, [this](const AssetJob &job) { startOccasion(job); });
    m_jobs.bind(AssetJob::Kind::PrefetchOccasionList,
                [this](const AssetJob &job) { startPrefetchOccasionList(job); });
    m_jobs.bind(AssetJob::Kind::RetryPending, [this](const AssetJob &) { startRetryPending(); });
    bindHeroHost();
}

void AssetChannel::setPipelineLog(IPipelineLog *log)
{
    m_log = log;
    m_ensure.setLog(log);
}

void AssetChannel::logStep(const QString &step, const QString &detail) const
{
    if (m_log)
        m_log->write(step, detail);
}

IAssetTransport &AssetChannel::transport() const
{
    return m_transport;
}

const AssetDescriptor &AssetChannel::descriptor() const
{
    return m_descriptor;
}

AssetChannelSignals *AssetChannel::channelSignals() const
{
    return &m_channelSignals;
}

AssetChannelSignals *AssetChannel::captionSignals() const
{
    return &m_channelSignals;
}

void AssetChannel::notifyChanged()
{
    if (m_runningJob.kind == AssetJob::Kind::Occasion
        && !m_runningOccasionLabel.isEmpty() && !m_subjectKey.isEmpty()) {
        m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(m_runningOccasionLabel),
                                       m_subjectKey);
        if (!m_dayOccasionKeys.contains(m_subjectKey))
            m_dayOccasionKeys.append(m_subjectKey);
    }
    emit m_channelSignals.changed();
}

void AssetChannel::bindHeroHost()
{
    ArtworkEnsure::Host host;
    host.transport = &m_transport;
    host.router = &m_router;
    host.baseUrl = [this] { return m_baseUrl; };
    host.token = [this] { return m_token; };
    host.userId = [this] { return m_userId; };
    host.cacheRoot = [this] { return m_cacheRoot; };
    host.pollIntervalMs = [this] { return m_pollIntervalMs; };
    host.pollTimeoutMs = [this] { return m_pollTimeoutMs; };
    host.putCacheUrl = [this](const QString &key, const QString &url) {
        ArtworkCacheWriter::remember(m_cachedByKey, key, url);
    };
    host.setCachedFileUrl = [this](const QString &url) { m_cachedFileUrl = url; };
    host.setState = [this](const QString &state) { m_state = state; };
    host.setLastError = [this](const QString &error) { m_lastError = error; };
    host.setSubjectKey = [this](const QString &key) { m_subjectKey = key; };
    host.setSubjectId = [this](const QString &id) { m_subjectId = id; };
    host.setSubjectCollection = [this](const QString &collection) {
        m_subjectCollection = collection;
    };
    host.setRole = [this](const QString &role) { m_role = role; };
    host.setScope = [this](const QString &scope) { m_dayScope = scope; };
    host.notify = [this] { notifyChanged(); };
    host.onFinished = [this] { onEnsureFinished(); };
    host.log = m_log;
    m_ensure.bindHost(std::move(host));
}

void AssetChannel::bindPrefetchHost()
{
    ArtworkEnsure::Host host;
    host.transport = &m_transport;
    host.router = &m_router;
    host.baseUrl = [this] { return m_baseUrl; };
    host.token = [this] { return m_token; };
    host.userId = [this] { return m_userId; };
    host.cacheRoot = [this] { return m_cacheRoot; };
    host.pollIntervalMs = [this] { return m_pollIntervalMs; };
    host.pollTimeoutMs = [this] { return m_pollTimeoutMs; };
    host.putCacheUrl = [this](const QString &key, const QString &url) {
        ArtworkCacheWriter::remember(m_cachedByKey, key, url);
    };
    host.setCachedFileUrl = [this](const QString &url) { m_scratchFileUrl = url; };
    host.setState = [this](const QString &state) { m_scratchState = state; };
    host.setLastError = [this](const QString &error) { m_scratchError = error; };
    host.setSubjectKey = [this](const QString &key) { m_scratchSubjectKey = key; };
    host.setSubjectId = [this](const QString &id) { m_scratchSubjectId = id; };
    host.setSubjectCollection = [this](const QString &collection) {
        m_scratchCollection = collection;
    };
    host.setRole = [this](const QString &role) { m_scratchRole = role; };
    host.setScope = [this](const QString &scope) { m_scratchScope = scope; };
    host.notify = [this] { notifyChanged(); };
    host.onFinished = [this] { onEnsureFinished(); };
    host.log = m_log;
    m_ensure.bindHost(std::move(host));
}

void AssetChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
}

void AssetChannel::setEmail(const QString &email)
{
    m_email = email.trimmed();
}

void AssetChannel::setPassword(const QString &password)
{
    m_password = password;
}

void AssetChannel::setLoginPool(AssetLoginPool *pool)
{
    m_logins = pool ? pool : &m_ownLogins;
}

AssetLoginPool *AssetChannel::loginPool() const
{
    return m_logins;
}

QString AssetChannel::loginEmail() const
{
    return m_email.isEmpty() ? QStringLiteral("artwork-client@tripplanner.local") : m_email;
}

AssetLogin &AssetChannel::loginState()
{
    return m_logins->loginFor(m_baseUrl, loginEmail(), m_password);
}

void AssetChannel::setClock(const IClock &clock)
{
    m_nowOverride = clock.utcNow();
}

QDateTime AssetChannel::now() const
{
    return m_nowOverride.isValid() ? m_nowOverride : systemClock().utcNow();
}

void AssetChannel::setPortTitle(const QString &title)
{
    m_portTitle = title;
    parsePortTitle(title, &m_portName, &m_country);
}

void AssetChannel::setVisibleDate(const QDate &date)
{
    m_visibleDate = date;
}

void AssetChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
}


void AssetChannel::setPollIntervalMs(int ms)
{
    m_pollIntervalMs = ms;
}

int AssetChannel::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

void AssetChannel::setPollTimeoutMs(int ms)
{
    m_pollTimeoutMs = ms;
}

void AssetChannel::resetPipeline()
{
    m_running = false;
    // The chain this replaces is over, including any login continuation it was
    // waiting on. The login itself is kept: other channels of this session are
    // waiting on the same one, and dropping it would strand them (D-16).
    ++m_pipelineGeneration;
    m_router.cancelAll();
    m_queue.clear();
    m_ensure.endPoll();
    endCaptionPoll();
    m_runningOccasionLabel.clear();
    m_lastError.clear();
    m_cachedFileUrl.clear();
    m_dayId.clear();
    m_dayScope.clear();
    m_subjectKey.clear();
    m_subjectId.clear();
    m_dayOccasionKeys.clear();
    m_dayOccasionKeyByLabel.clear();
    m_subjectCollection = QStringLiteral("days");
    m_role = kPostcard;
    notifyChanged();
}

void AssetChannel::pump()
{
    if (m_running || m_router.pendingCount() != 0 || isPolling())
        return;
    if (m_queue.isEmpty())
        return;
    m_running = true;
    startJob(m_queue.takeFirst());
}

void AssetChannel::finishChain()
{
    m_running = false;
    pump();
}

void AssetChannel::onEnsureFinished()
{
    if (m_descriptor.binaryPayload && m_runningJob.kind == AssetJob::Kind::Primary
        && !m_dayId.isEmpty()) {
        AssetJob occ;
        occ.kind = AssetJob::Kind::PrefetchOccasionList;
        occ.dayId = m_dayId;
        // The date of the day this hero just resolved - m_dayId was looked up
        // with `date ~ m_runningJob.date`. Without it every occasion in the
        // walk is keyed on nothing and refused (C40).
        occ.date = m_runningJob.date;
        occ.scope = m_dayScope;
        m_queue.append(occ);
    }
    finishChain();
}

void AssetChannel::ensurePostcard()
{
    if (m_running && m_runningJob.kind == AssetJob::Kind::Primary
        && m_runningJob.date == m_visibleDate
        && m_runningJob.portTitle == m_portTitle) {
        return;
    }
    resetPipeline();
    AssetJob job;
    job.kind = AssetJob::Kind::Primary;
    job.date = m_visibleDate;
    job.portTitle = m_portTitle;
    m_queue.append(job);
    pump();
}

void AssetChannel::prefetchPostcard()
{
    AssetJob job;
    job.kind = AssetJob::Kind::Prefetch;
    job.date = m_visibleDate;
    job.portTitle = m_portTitle;
    m_queue.append(job);
    pump();
}

void AssetChannel::startJob(const AssetJob &job)
{
    m_runningJob = job;
    if (job.kind != AssetJob::Kind::Occasion)
        m_runningOccasionLabel.clear();
    m_jobs.start(job);
}

void AssetChannel::authenticateThen(bool affectHero, std::function<void(bool)> done)
{
    AssetAuthRequest request;
    request.router = &m_router;
    request.login = &loginState();
    request.now = [this] { return now(); };
    request.baseUrl = m_baseUrl;
    request.email = loginEmail();
    request.password = m_password;
    request.generation = m_pipelineGeneration;
    request.generationNow = [this] { return m_pipelineGeneration; };
    request.alive = m_alive;
    request.takeIdentity = [this](const QString &token, const QString &userId) {
        m_token = token;
        m_userId = userId;
    };
    request.clearLocalToken = [this] { m_token.clear(); };
    request.paintFailure = [this, affectHero](const QString &outcome, const QString &error) {
        m_authOutcome = outcome;
        if (affectHero) {
            m_state = outcome;
            m_lastError = error;
            notifyChanged();
        }
    };
    request.done = std::move(done);
    AssetAuthenticator::signIn(std::move(request));
}

void AssetChannel::lookupDayThen(std::function<void(bool)> done)
{
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(m_country)
        + QStringLiteral(" && place_name = ")
        + ArtworkEnsure::quoteFilter(m_portName);
    if (m_visibleDate.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + ArtworkEnsure::quoteFilter(
                m_visibleDate.toString(QStringLiteral("yyyy-MM-dd")));
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_router.get(daysUrl, m_token, [this, done](const ArtworkReply &days) {
        if (days.status == 0) {
            m_state = kOffline;
            m_lastError = days.error;
            notifyChanged();
            done(false);
            return;
        }
        if (days.status != 200) {
            m_state = kFailed;
            m_lastError = QStringLiteral("day lookup failed");
            notifyChanged();
            done(false);
            return;
        }
        const QJsonArray dayItems = itemsOf(days);
        if (dayItems.isEmpty()) {
            m_state = kFailed;
            m_lastError = QStringLiteral("no day");
            notifyChanged();
            done(false);
            return;
        }
        const QJsonObject day = dayItems.at(0).toObject();
        m_dayId = day.value(QStringLiteral("id")).toString();
        m_dayScope = day.value(QStringLiteral("scope")).toString();
        done(true);
    });
}

void AssetChannel::lookupDayFromJob(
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
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_router.get(daysUrl, m_token,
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

void AssetChannel::startHero(const AssetJob &job)
{
    bindHeroHost();
    setPortTitle(job.portTitle);
    m_visibleDate = job.date;

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }
    if (m_portName.trimmed().isEmpty()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }

    m_state = kChecking;
    m_subjectKey = ArtworkEnsure::daySubjectKey(m_country, m_portName);
    notifyChanged();
    qInfo().noquote() << QStringLiteral("artwork-ensure") << m_subjectKey;
    logStep(QStringLiteral("ensure start"), m_subjectKey);

    authenticateThen(true, [this](bool ok) {
        if (!ok) {
            finishChain();
            return;
        }
        lookupDayThen([this](bool dayOk) {
            if (!dayOk) {
                finishChain();
                return;
            }
            ArtworkEnsure::Job ej;
            ej.collection = QStringLiteral("days");
            ej.subjectId = m_dayId;
            ej.subjectKey = m_subjectKey;
            ej.role = kPostcard;
            ej.scope = m_dayScope;
            ej.primary = true;
            ej.allowPoll = true;
            m_ensure.ensure(ej);
        });
    });
}

void AssetChannel::startPrefetchHero(const AssetJob &job)
{
    QString portName;
    QString country;
    parsePortTitle(job.portTitle, &portName, &country);
    if (m_baseUrl.isEmpty() || m_password.isEmpty() || portName.trimmed().isEmpty()) {
        finishChain();
        return;
    }

    authenticateThen(false, [this, job](bool ok) {
        if (!ok) {
            finishChain();
            return;
        }
        lookupDayFromJob(
            job,
            [this](bool dayOk, const QString &dayId, const QString &scope,
                   const QString &country, const QString &portName) {
                if (!dayOk) {
                    finishChain();
                    return;
                }
                m_scratchState.clear();
                m_scratchError.clear();
                m_scratchFileUrl.clear();
                m_scratchSubjectKey = ArtworkEnsure::daySubjectKey(country, portName);
                m_scratchSubjectId = dayId;
                m_scratchCollection = QStringLiteral("days");
                m_scratchRole = kPostcard;
                m_scratchScope = scope;
                bindPrefetchHost();
                ArtworkEnsure::Job ej;
                ej.collection = QStringLiteral("days");
                ej.subjectId = dayId;
                ej.subjectKey = m_scratchSubjectKey;
                ej.role = kPostcard;
                ej.scope = scope;
                ej.primary = false;
                ej.allowPoll = false;
                m_ensure.ensure(ej);
            });
    });
}

void AssetChannel::startOccasion(const AssetJob &job)
{
    // C40: an occasion plate is keyed on the day's DATE, so a job that carries
    // no date can only ask for a key the server never writes. The server
    // refuses the same case rather than keying on an empty segment
    // (hasParentKeyValues, host/pb_hooks/pipeline/enqueue.js), so this leg
    // refuses too: no request, no row, no plate cached under a key nothing
    // will ever match.
    if (!job.date.isValid()) {
        finishChain();
        return;
    }
    m_runningOccasionLabel = job.label;
    bindHeroHost();
    const QString resolvedDay = job.dayId.trimmed().isEmpty() ? m_dayId : job.dayId;
    auto runEnsure = [this, job, resolvedDay](QString occId, QString occStart,
                                              QString occLabel, QString scope) {
        if (!scope.trimmed().isEmpty())
            m_dayScope = scope;
        ArtworkEnsure::Job ej;
        ej.collection = QStringLiteral("occasions");
        ej.subjectId = occId;
        ej.subjectKey = ArtworkEnsure::occasionSubjectKey(job.date, occStart, occLabel);
        ej.role = kPostcard;
        ej.scope = m_dayScope;
        ej.primary = false;
        ej.allowPoll = true;
        const QString key = m_ensure.ensure(ej);
        if (!key.isEmpty() && !occLabel.trimmed().isEmpty())
            m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(occLabel), key);
    };

    QString occId = job.occasionId.trimmed();
    if (!occId.isEmpty()) {
        if (!m_baseUrl.isEmpty() && !m_password.isEmpty() && m_token.isEmpty()) {
            authenticateThen(false, [this, job, occId, runEnsure](bool) {
                runEnsure(occId, job.start, job.label, job.scope);
            });
            return;
        }
        runEnsure(occId, job.start, job.label, job.scope);
        return;
    }

    if (resolvedDay.trimmed().isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty()) {
        finishChain();
        return;
    }
    authenticateThen(false, [this, job, resolvedDay, runEnsure](bool ok) {
        if (!ok) {
            runEnsure(QString(), job.start, job.label, job.scope);
            return;
        }
        QUrlQuery query;
        query.addQueryItem(
            QStringLiteral("filter"),
            QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(resolvedDay));
        query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
        QUrl url(m_baseUrl);
        url.setPath(QStringLiteral("/api/collections/occasions/records"));
        url.setQuery(query);
        m_router.get(url, m_token, [this, job, runEnsure](const ArtworkReply &reply) {
            if (reply.status != 200) {
                finishChain();
                return;
            }
            const QJsonObject row = matchOccasion(itemsOf(reply), job.start, job.label);
            const QString occId = row.value(QStringLiteral("id")).toString();
            if (occId.isEmpty()) {
                finishChain();
                return;
            }
            QString occStart = job.start;
            QString occLabel = job.label;
            const QString liveStart = row.value(QStringLiteral("start")).toString();
            const QString liveLabel = row.value(QStringLiteral("label")).toString();
            if (!liveStart.isEmpty())
                occStart = liveStart;
            if (!liveLabel.isEmpty())
                occLabel = liveLabel;
            QString scope = job.scope;
            if (!row.value(QStringLiteral("scope")).toString().isEmpty()
                && scope.trimmed().isEmpty()) {
                m_dayScope = row.value(QStringLiteral("scope")).toString();
                scope = m_dayScope;
            }
            runEnsure(occId, occStart, occLabel, scope);
        });
    });
}

void AssetChannel::startPrefetchOccasionList(const AssetJob &job)
{
    QUrlQuery query;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(job.dayId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    url.setQuery(query);
    m_router.get(url, m_token, [this, job](const ArtworkReply &reply) {
        if (reply.status != 200) {
            finishChain();
            return;
        }
        const QJsonArray items = itemsOf(reply);
        m_dayOccasionKeys.clear();
        m_dayOccasionKeyByLabel.clear();
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString id = row.value(QStringLiteral("id")).toString();
            if (id.isEmpty())
                continue;
            AssetJob occ;
            occ.kind = AssetJob::Kind::Occasion;
            occ.occasionId = id;
            occ.dayId = job.dayId;
            occ.date = job.date;
            occ.start = row.value(QStringLiteral("start")).toString();
            occ.label = row.value(QStringLiteral("label")).toString();
            occ.scope = row.value(QStringLiteral("scope")).toString();
            m_queue.append(occ);
        }
        finishChain();
    });
}

void AssetChannel::startRetryPending()
{
    ArtworkCache cache(m_cacheRoot);
    const QJsonArray pending = cache.pendingRequests();
    if (pending.isEmpty()) {
        finishChain();
        return;
    }
    QJsonArray remaining;
    bool started = false;
    for (const QJsonValue &value : pending) {
        const QJsonObject request = value.toObject();
        const QString key = request.value(QStringLiteral("subject_key")).toString();
        if (key.isEmpty())
            continue;
        if (!cache.pathIfPresent(key, kPostcard).isEmpty())
            continue;
        if (m_token.isEmpty() || started) {
            remaining.append(request);
            continue;
        }
        ArtworkEnsure::Job ej;
        ej.collection = request.value(QStringLiteral("subject_collection")).toString();
        ej.subjectId = request.value(QStringLiteral("subject_id")).toString();
        ej.role = request.value(QStringLiteral("role")).toString();
        ej.subjectKey = key;
        ej.scope = request.value(QStringLiteral("scope")).toString();
        const bool visibleHero =
            (ej.collection.isEmpty() || ej.collection == QStringLiteral("days"))
            && key == m_subjectKey;
        ej.primary = visibleHero;
        ej.allowPoll = visibleHero;
        if (visibleHero)
            bindHeroHost();
        else
            bindPrefetchHost();
        started = true;
        m_ensure.ensure(ej);
    }
    cache.savePending(remaining);
    if (!started)
        finishChain();
}

void AssetChannel::tick()
{
    if (!(isPolling() && m_running && m_router.pendingCount() == 0))
        return;
    if (m_descriptor.binaryPayload)
        m_ensure.tick();
    else
        tickCaption();
}

void AssetChannel::ensureHeroCaption()
{
    resetPipeline();
    AssetJob job;
    job.kind = AssetJob::Kind::Primary;
    job.date = m_visibleDate;
    m_queue.append(job);
    pump();
}

QString AssetChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                       const QDate &date, const QString &start,
                                       const QString &label, const QString &scope)
{
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_dayId : dayId;
    AssetJob job;
    job.kind = AssetJob::Kind::Occasion;
    job.occasionId = occasionId;
    job.dayId = resolvedDay;
    job.date = date;
    job.start = start;
    job.label = label;
    job.scope = scope;
    const QString key = ArtworkEnsure::occasionSubjectKey(date, start, label);
    m_queue.append(job);
    pump();
    return key;
}

void AssetChannel::prefetchDayOccasions()
{
    if (m_baseUrl.isEmpty() || m_token.isEmpty() || m_dayId.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::PrefetchOccasionList;
    job.dayId = m_dayId;
    // lookupDayThen resolved m_dayId with `date ~ m_visibleDate`, so this is
    // that day's own date - the one its occasion plates are keyed on.
    job.date = m_visibleDate;
    job.scope = m_dayScope;
    m_queue.append(job);
    pump();
}

void AssetChannel::retryPending()
{
    if (m_cacheRoot.isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::RetryPending;
    m_queue.append(job);
    pump();
}

QString AssetChannel::artworkState() const
{
    return m_state;
}

QString AssetChannel::captionState() const
{
    return m_state;
}

bool AssetChannel::isPolling() const
{
    return m_ensure.isPolling() || m_polling;
}

bool AssetChannel::isBusy() const
{
    return m_running || !m_queue.isEmpty() || isPolling() || m_router.pendingCount() > 0;
}

QString AssetChannel::cachedFileUrl() const
{
    return m_cachedFileUrl;
}

QString AssetChannel::cachedText() const
{
    return m_cachedText;
}

QString AssetChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    const QString remembered = m_cachedByKey.value(subjectKey);
    if (!remembered.isEmpty())
        return remembered;
    if (m_cacheRoot.isEmpty() || subjectKey.isEmpty())
        return {};
    ArtworkCache cache(m_cacheRoot);
    return ArtworkCache::fileUrl(cache.pathIfPresent(subjectKey, kPostcard));
}

QString AssetChannel::cachedFileUrlForOccasion(const QDate &date, const QString &start,
                                                 const QString &label) const
{
    const QString exact = ArtworkEnsure::occasionSubjectKey(date, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_dayOccasionKeyByLabel.value(ArtworkEnsure::slugPart(label));
    if (!byLabel.isEmpty())
        return cachedFileUrlFor(byLabel);
    return {};
}

QString AssetChannel::cachedFileUrlForDayOccasion(int index) const
{
    if (index < 0 || index >= m_dayOccasionKeys.size())
        return {};
    return cachedFileUrlFor(m_dayOccasionKeys.at(index));
}

QString AssetChannel::lastError() const
{
    return m_lastError;
}

QString AssetChannel::password() const
{
    return m_password;
}

QString AssetChannel::token() const
{
    return m_token;
}

QString AssetChannel::country() const
{
    return m_country;
}

QString AssetChannel::portName() const
{
    return m_portName;
}

QString AssetChannel::dayId() const
{
    return m_dayId;
}

QString AssetChannel::dayScope() const
{
    return m_dayScope;
}

QString AssetChannel::subjectKey() const
{
    return m_subjectKey;
}

QString AssetChannel::role() const
{
    return m_role;
}

QString AssetChannel::subjectCollection() const
{
    return m_subjectCollection;
}

void AssetChannel::startCaption(const AssetJob &job)
{
    m_visibleDate = job.date;
    if (!m_visibleDate.isValid()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }
    AssetJob keyJob = job;
    keyJob.date = m_visibleDate;
    m_subjectKey = m_descriptor.subjectKey ? m_descriptor.subjectKey(keyJob)
                                           : QStringLiteral("days:") + m_visibleDate.toString(
                                                 QStringLiteral("yyyy-MM-dd"));
    if (m_cachedText.isEmpty())
        loadCachedText();

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }

    m_state = kChecking;
    notifyChanged();

    auto afterAuth = [this]() {
        const QString dateIso = m_visibleDate.toString(QStringLiteral("yyyy-MM-dd"));
        QUrlQuery daysQuery;
        daysQuery.addQueryItem(QStringLiteral("filter"),
                               QStringLiteral("date ~ ") + ArtworkEnsure::quoteFilter(dateIso));
        daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
        QUrl daysUrl(m_baseUrl);
        daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
        daysUrl.setQuery(daysQuery);
        m_router.get(daysUrl, m_token, [this](const ArtworkReply &days) {
            if (days.status == 0) {
                m_state = kOffline;
                m_lastError = days.error;
                notifyChanged();
                finishChain();
                return;
            }
            if (days.status != 200) {
                m_state = kFailed;
                m_lastError = QStringLiteral("day lookup failed");
                notifyChanged();
                finishChain();
                return;
            }
            const QJsonArray dayItems = itemsOf(days);
            if (dayItems.isEmpty()) {
                m_state = kFailed;
                m_lastError = QStringLiteral("no day");
                notifyChanged();
                finishChain();
                return;
            }
            const QJsonObject day = dayItems.at(0).toObject();
            m_dayId = day.value(QStringLiteral("id")).toString();
            m_dayScope = day.value(QStringLiteral("scope")).toString();

            listCaptions([this](const ArtworkReply &caps) {
                if (caps.status == 0) {
                    m_state = kOffline;
                    m_lastError = caps.error;
                    notifyChanged();
                    finishChain();
                    return;
                }
                if (caps.status != 200) {
                    m_state = kFailed;
                    m_lastError = QStringLiteral("caption lookup failed");
                    notifyChanged();
                    finishChain();
                    return;
                }
                const QJsonArray items = itemsOf(caps);
                const QJsonObject live = pickLiveCaption(items);
                if (!live.isEmpty()) {
                    applyLiveCaption(live);
                    finishChain();
                    return;
                }
                QJsonObject inFlight;
                scanCaptionRows(items, nullptr, nullptr, &inFlight, nullptr);
                if (!inFlight.isEmpty()) {
                    beginCaptionPoll();
                    return;
                }
                createCaptionRequested();
            });
        });
    };

    // One handshake, not two. This function held its own copy of the login,
    // short-circuiting on `if (!m_token.isEmpty())` and writing m_token without
    // telling the session - so the day-fifteen expiry fix landed on the artwork
    // door and the caption door still resent a dead token forever. The copy is
    // why one of them could be fixed alone; authenticateThen is the one door now.
    authenticateThen(true, [this, afterAuth](bool ok) {
        if (!ok) {
            finishChain();
            return;
        }
        afterAuth();
    });
}

void AssetChannel::loadCachedText()
{
    if (m_subjectKey.isEmpty() || m_cacheRoot.isEmpty() || !m_descriptor.cache.load)
        return;
    const QString text = m_descriptor.cache.load(m_cacheRoot, m_subjectKey);
    if (!text.isEmpty())
        m_cachedText = text;
}

void AssetChannel::persistCachedText()
{
    if (!m_descriptor.cache.store)
        return;
    m_descriptor.cache.store(m_cacheRoot, m_subjectKey, m_cachedText);
}

void AssetChannel::tickCaption()
{
    listCaptions([this](const ArtworkReply &caps) {
        if (caps.status == 0) {
            endCaptionPoll();
            m_state = kOffline;
            m_lastError = caps.error;
            notifyChanged();
            finishChain();
            return;
        }
        if (caps.status != 200) {
            endCaptionPoll();
            m_state = kFailed;
            m_lastError = QStringLiteral("caption lookup failed");
            notifyChanged();
            finishChain();
            return;
        }

        const QJsonArray items = itemsOf(caps);
        const QJsonObject live = pickLiveCaption(items);
        if (!live.isEmpty()) {
            applyLiveCaption(live);
            finishChain();
            return;
        }
        QJsonObject inFlight;
        QJsonObject terminal;
        scanCaptionRows(items, nullptr, nullptr, &inFlight, &terminal);
        if (inFlight.isEmpty() && !terminal.isEmpty()) {
            endCaptionPoll();
            m_state = kFailed;
            m_lastError = QStringLiteral("caption failed");
            notifyChanged();
            finishChain();
            return;
        }

        m_pollElapsedMs += m_pollIntervalMs;
        if (m_pollElapsedMs >= m_pollTimeoutMs) {
            endCaptionPoll();
            m_state = kFailed;
            m_lastError = QStringLiteral("poll timeout");
            notifyChanged();
            finishChain();
        }
    });
}

void AssetChannel::listCaptions(std::function<void(ArtworkReply)> done)
{
    AssetJob filterJob;
    filterJob.subjectKey = m_subjectKey;
    filterJob.date = m_visibleDate;
    const QString filter = m_descriptor.filter
        ? m_descriptor.filter(filterJob)
        : QStringLiteral("subject_key = ") + ArtworkEnsure::quoteFilter(m_subjectKey);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"), filter);
    QUrl url(m_baseUrl);
    url.setPath(collectionRecordsPath(m_descriptor));
    url.setQuery(query);
    m_router.get(url, m_token, std::move(done));
}

void AssetChannel::applyLiveCaption(const QJsonObject &live)
{
    endCaptionPoll();
    const QString text = m_descriptor.project ? m_descriptor.project(live)
                                              : captionRowText(live);
    if (text.isEmpty())
        return;
    m_cachedText = text;
    persistCachedText();
    m_state = kReady;
    notifyChanged();
}

void AssetChannel::beginCaptionPoll()
{
    m_polling = true;
    m_pollElapsedMs = 0;
    m_state = kRequesting;
    notifyChanged();
}

void AssetChannel::endCaptionPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}

void AssetChannel::createCaptionRequested()
{
    if (m_descriptor.readOnly) {
        m_state = kFailed;
        m_lastError = QStringLiteral("create failed");
        notifyChanged();
        finishChain();
        return;
    }
    m_state = kRequesting;
    notifyChanged();
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_dayScope);
    body.insert(QStringLiteral("created_by"), m_userId);
    body.insert(QStringLiteral("subject_collection"), QStringLiteral("days"));
    body.insert(QStringLiteral("subject_id"), m_dayId);
    body.insert(QStringLiteral("role"), QStringLiteral("hero"));
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(m_baseUrl);
    createUrl.setPath(collectionRecordsPath(m_descriptor));
    m_router.post(
        createUrl, m_token, QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this](const ArtworkReply &created) {
            if (created.status == 0) {
                m_state = kOffline;
                m_lastError = created.error;
                notifyChanged();
                finishChain();
                return;
            }
            if (ArtworkEnsure::uniqueConflict(created)) {
                listCaptions([this](const ArtworkReply &again) {
                    if (again.status == 0) {
                        m_state = kOffline;
                        m_lastError = again.error;
                        notifyChanged();
                        finishChain();
                        return;
                    }
                    if (again.status != 200) {
                        m_state = kFailed;
                        m_lastError = QStringLiteral("caption lookup failed");
                        notifyChanged();
                        finishChain();
                        return;
                    }
                    const QJsonObject live = pickLiveCaption(itemsOf(again));
                    if (!live.isEmpty()) {
                        applyLiveCaption(live);
                        finishChain();
                        return;
                    }
                    QJsonObject inFlight;
                    scanCaptionRows(itemsOf(again), nullptr, nullptr, &inFlight, nullptr);
                    if (!inFlight.isEmpty()) {
                        beginCaptionPoll();
                        return;
                    }
                    m_state = kFailed;
                    m_lastError = QStringLiteral("create conflict");
                    notifyChanged();
                    finishChain();
                });
                return;
            }
            if (created.status != 200 && created.status != 201) {
                m_state = kFailed;
                m_lastError = QStringLiteral("create failed");
                notifyChanged();
                finishChain();
                return;
            }
            beginCaptionPoll();
        });
}

#include "moc_AssetChannel.cpp"
