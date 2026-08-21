#include "ArtworkChannel.h"

#include "ArtworkCache.h"
#include "ArtworkPipelineLog.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kFailed = QStringLiteral("failed");
const QString kOffline = QStringLiteral("offline");
const QString kPostcard = QStringLiteral("postcard");

QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

void logStep(const QString &step, const QString &detail = QString())
{
    ArtworkPipelineLog::instance().write(step, detail);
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

ArtworkChannel::ArtworkChannel(IAssetTransport &transport)
    : m_transport(transport)
    , m_router(transport)
    , m_ensure({})
{
    bindHeroHost();
}

IAssetTransport &ArtworkChannel::transport() const
{
    return m_transport;
}

ArtworkChannelSignals *ArtworkChannel::channelSignals() const
{
    return &m_channelSignals;
}

void ArtworkChannel::notifyChanged()
{
    if (m_runningJob.kind == PendingJob::Kind::Occasion
        && !m_runningOccasionLabel.isEmpty() && !m_subjectKey.isEmpty()) {
        m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(m_runningOccasionLabel),
                                       m_subjectKey);
        if (!m_dayOccasionKeys.contains(m_subjectKey))
            m_dayOccasionKeys.append(m_subjectKey);
    }
    emit m_channelSignals.changed();
}

void ArtworkChannel::bindHeroHost()
{
    m_ensure.bindHost({
        &m_transport,
        &m_router,
        &m_baseUrl,
        &m_token,
        &m_userId,
        &m_cacheRoot,
        &m_pollIntervalMs,
        &m_pollTimeoutMs,
        &m_cachedByKey,
        &m_cachedFileUrl,
        &m_state,
        &m_lastError,
        &m_subjectKey,
        &m_subjectId,
        &m_subjectCollection,
        &m_role,
        &m_dayScope,
        [this] { notifyChanged(); },
        [this] { onEnsureFinished(); },
    });
}

void ArtworkChannel::bindPrefetchHost()
{
    m_ensure.bindHost({
        &m_transport,
        &m_router,
        &m_baseUrl,
        &m_token,
        &m_userId,
        &m_cacheRoot,
        &m_pollIntervalMs,
        &m_pollTimeoutMs,
        &m_cachedByKey,
        &m_scratchFileUrl,
        &m_scratchState,
        &m_scratchError,
        &m_scratchSubjectKey,
        &m_scratchSubjectId,
        &m_scratchCollection,
        &m_scratchRole,
        &m_scratchScope,
        [this] { notifyChanged(); },
        [this] { onEnsureFinished(); },
    });
}

void ArtworkChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
}

void ArtworkChannel::setEmail(const QString &email)
{
    m_email = email.trimmed();
}

void ArtworkChannel::setPassword(const QString &password)
{
    m_password = password;
}

void ArtworkChannel::setPortTitle(const QString &title)
{
    m_portTitle = title;
    parsePortTitle(title, &m_portName, &m_country);
}

void ArtworkChannel::setVisibleDate(const QDate &date)
{
    m_visibleDate = date;
}

void ArtworkChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
}

void ArtworkChannel::setPollIntervalMs(int ms)
{
    m_pollIntervalMs = ms;
}

int ArtworkChannel::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

void ArtworkChannel::setPollTimeoutMs(int ms)
{
    m_pollTimeoutMs = ms;
}

void ArtworkChannel::resetPipeline()
{
    m_running = false;
    m_router.cancelAll();
    m_queue.clear();
    m_ensure.endPoll();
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

void ArtworkChannel::pump()
{
    if (m_running || m_router.pendingCount() != 0 || isPolling())
        return;
    if (m_queue.isEmpty())
        return;
    m_running = true;
    startJob(m_queue.takeFirst());
}

void ArtworkChannel::finishChain()
{
    m_running = false;
    pump();
}

void ArtworkChannel::onEnsureFinished()
{
    if (m_runningJob.kind == PendingJob::Kind::Hero && !m_dayId.isEmpty()) {
        PendingJob occ;
        occ.kind = PendingJob::Kind::PrefetchOccasionList;
        occ.dayId = m_dayId;
        occ.scope = m_dayScope;
        m_queue.append(occ);
    }
    finishChain();
}

void ArtworkChannel::ensurePostcard()
{
    if (m_running && m_runningJob.kind == PendingJob::Kind::Hero
        && m_runningJob.date == m_visibleDate
        && m_runningJob.portTitle == m_portTitle) {
        return;
    }
    resetPipeline();
    PendingJob job;
    job.kind = PendingJob::Kind::Hero;
    job.date = m_visibleDate;
    job.portTitle = m_portTitle;
    m_queue.append(job);
    pump();
}

void ArtworkChannel::prefetchPostcard()
{
    PendingJob job;
    job.kind = PendingJob::Kind::PrefetchHero;
    job.date = m_visibleDate;
    job.portTitle = m_portTitle;
    m_queue.append(job);
    pump();
}

void ArtworkChannel::startJob(const PendingJob &job)
{
    m_runningJob = job;
    if (job.kind != PendingJob::Kind::Occasion)
        m_runningOccasionLabel.clear();
    switch (job.kind) {
    case PendingJob::Kind::Hero:
        startHero(job);
        break;
    case PendingJob::Kind::PrefetchHero:
        startPrefetchHero(job);
        break;
    case PendingJob::Kind::Occasion:
        startOccasion(job);
        break;
    case PendingJob::Kind::PrefetchOccasionList:
        startPrefetchOccasionList(job);
        break;
    case PendingJob::Kind::RetryPending:
        startRetryPending();
        break;
    }
}

void ArtworkChannel::authenticateThen(bool affectHero, std::function<void(bool)> done)
{
    if (!m_token.isEmpty()) {
        done(true);
        return;
    }

    QUrl authUrl(m_baseUrl);
    authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
    QJsonObject body;
    body.insert(QStringLiteral("identity"),
                m_email.isEmpty()
                    ? QStringLiteral("artwork-client@tripplanner.local")
                    : m_email);
    body.insert(QStringLiteral("password"), m_password);
    m_router.post(
        authUrl, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this, affectHero, done](const ArtworkReply &auth) {
            if (auth.status == 0) {
                if (affectHero) {
                    m_state = kOffline;
                    m_lastError = auth.error;
                    notifyChanged();
                }
                done(false);
                return;
            }
            if (auth.status == 401) {
                m_token.clear();
                m_userId.clear();
                if (affectHero) {
                    m_state = kFailed;
                    m_lastError = QStringLiteral("login failed");
                    notifyChanged();
                }
                done(false);
                return;
            }
            if (auth.status != 200) {
                m_token.clear();
                if (affectHero) {
                    m_state = kFailed;
                    m_lastError = QStringLiteral("login failed");
                    notifyChanged();
                }
                done(false);
                return;
            }
            const QJsonObject rec = objectOf(auth);
            m_token = rec.value(QStringLiteral("token")).toString();
            m_userId = rec.value(QStringLiteral("record")).toObject()
                           .value(QStringLiteral("id")).toString();
            if (m_token.isEmpty()) {
                if (affectHero) {
                    m_state = kFailed;
                    m_lastError = QStringLiteral("login failed");
                    notifyChanged();
                }
                done(false);
                return;
            }
            done(true);
        });
}

void ArtworkChannel::lookupDayThen(std::function<void(bool)> done)
{
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(m_country)
        + QStringLiteral(" && port_name = ")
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

void ArtworkChannel::lookupDayFromJob(
    const PendingJob &job,
    std::function<void(bool, QString, QString, QString, QString)> done)
{
    QString portName;
    QString country;
    parsePortTitle(job.portTitle, &portName, &country);
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(country)
        + QStringLiteral(" && port_name = ")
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

void ArtworkChannel::startHero(const PendingJob &job)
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

void ArtworkChannel::startPrefetchHero(const PendingJob &job)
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

void ArtworkChannel::startOccasion(const PendingJob &job)
{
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
        ej.subjectKey = ArtworkEnsure::occasionSubjectKey(resolvedDay, occStart, occLabel);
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

void ArtworkChannel::startPrefetchOccasionList(const PendingJob &job)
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
            PendingJob occ;
            occ.kind = PendingJob::Kind::Occasion;
            occ.occasionId = id;
            occ.dayId = job.dayId;
            occ.start = row.value(QStringLiteral("start")).toString();
            occ.label = row.value(QStringLiteral("label")).toString();
            occ.scope = row.value(QStringLiteral("scope")).toString();
            m_queue.append(occ);
        }
        finishChain();
    });
}

void ArtworkChannel::startRetryPending()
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

void ArtworkChannel::tick()
{
    if (!(isPolling() && m_running && m_router.pendingCount() == 0))
        return;
    m_ensure.tick();
}

QString ArtworkChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                       const QString &start, const QString &label,
                                       const QString &scope)
{
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_dayId : dayId;
    PendingJob job;
    job.kind = PendingJob::Kind::Occasion;
    job.occasionId = occasionId;
    job.dayId = resolvedDay;
    job.start = start;
    job.label = label;
    job.scope = scope;
    const QString key = ArtworkEnsure::occasionSubjectKey(resolvedDay, start, label);
    m_queue.append(job);
    pump();
    return key;
}

void ArtworkChannel::prefetchDayOccasions()
{
    if (m_baseUrl.isEmpty() || m_token.isEmpty() || m_dayId.isEmpty())
        return;
    PendingJob job;
    job.kind = PendingJob::Kind::PrefetchOccasionList;
    job.dayId = m_dayId;
    job.scope = m_dayScope;
    m_queue.append(job);
    pump();
}

void ArtworkChannel::retryPending()
{
    if (m_cacheRoot.isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty())
        return;
    PendingJob job;
    job.kind = PendingJob::Kind::RetryPending;
    m_queue.append(job);
    pump();
}

QString ArtworkChannel::artworkState() const
{
    return m_state;
}

bool ArtworkChannel::isPolling() const
{
    return m_ensure.isPolling();
}

bool ArtworkChannel::isBusy() const
{
    return m_running || !m_queue.isEmpty() || isPolling() || m_router.pendingCount() > 0;
}

QString ArtworkChannel::cachedFileUrl() const
{
    return m_cachedFileUrl;
}

QString ArtworkChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    const QString remembered = m_cachedByKey.value(subjectKey);
    if (!remembered.isEmpty())
        return remembered;
    if (m_cacheRoot.isEmpty() || subjectKey.isEmpty())
        return {};
    ArtworkCache cache(m_cacheRoot);
    return ArtworkCache::fileUrl(cache.pathIfPresent(subjectKey, kPostcard));
}

QString ArtworkChannel::cachedFileUrlForOccasion(const QString &dayId, const QString &start,
                                                 const QString &label) const
{
    const QString exact = ArtworkEnsure::occasionSubjectKey(dayId, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_dayOccasionKeyByLabel.value(ArtworkEnsure::slugPart(label));
    if (!byLabel.isEmpty())
        return cachedFileUrlFor(byLabel);
    return {};
}

QString ArtworkChannel::cachedFileUrlForDayOccasion(int index) const
{
    if (index < 0 || index >= m_dayOccasionKeys.size())
        return {};
    return cachedFileUrlFor(m_dayOccasionKeys.at(index));
}

QString ArtworkChannel::getUniqueID(const QString &occasionId)
{
    return ArtworkEnsure::getUniqueID(occasionId);
}

QString ArtworkChannel::occasionSubjectKey(const QString &uniqueId)
{
    return ArtworkEnsure::occasionSubjectKey(uniqueId);
}

QString ArtworkChannel::occasionSubjectKey(const QString &dayId, const QString &start,
                                          const QString &label)
{
    return ArtworkEnsure::occasionSubjectKey(dayId, start, label);
}

QString ArtworkChannel::lastError() const
{
    return m_lastError;
}

QString ArtworkChannel::password() const
{
    return m_password;
}

QString ArtworkChannel::token() const
{
    return m_token;
}

QString ArtworkChannel::country() const
{
    return m_country;
}

QString ArtworkChannel::portName() const
{
    return m_portName;
}

QString ArtworkChannel::dayId() const
{
    return m_dayId;
}

QString ArtworkChannel::dayScope() const
{
    return m_dayScope;
}

QString ArtworkChannel::subjectKey() const
{
    return m_subjectKey;
}

QString ArtworkChannel::role() const
{
    return m_role;
}

QString ArtworkChannel::subjectCollection() const
{
    return m_subjectCollection;
}

#include "moc_ArtworkChannel.cpp"
