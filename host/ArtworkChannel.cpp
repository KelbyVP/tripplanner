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

namespace {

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

} // namespace

void ArtworkChannel::bindHeroHost()
{
    ArtworkEnsure::Host host;
    host.transport = &m_owner->m_transport;
    host.router = &m_owner->m_router;
    host.baseUrl = [this] { return m_owner->m_baseUrl; };
    host.token = [this] { return m_owner->m_token; };
    host.userId = [this] { return m_owner->m_userId; };
    host.cacheRoot = [this] { return m_owner->m_cacheRoot; };
    host.pollIntervalMs = [this] { return m_owner->m_pollIntervalMs; };
    host.pollTimeoutMs = [this] { return m_owner->m_pollTimeoutMs; };
    host.putCacheUrl = [this](const QString &key, const QString &url) {
        ArtworkCacheWriter::remember(m_owner->m_cachedByKey, key, url);
    };
    host.setCachedFileUrl = [this](const QString &url) { m_owner->m_cachedFileUrl = url; };
    host.setState = [this](const QString &state) { m_owner->m_state = state; };
    host.setLastError = [this](const QString &error) { m_owner->m_lastError = error; };
    host.setSubjectKey = [this](const QString &key) { m_owner->m_subjectKey = key; };
    host.setSubjectId = [this](const QString &id) { m_owner->m_subjectId = id; };
    host.setSubjectCollection = [this](const QString &collection) {
        m_owner->m_subjectCollection = collection;
    };
    host.setRole = [this](const QString &role) { m_owner->m_role = role; };
    host.setScope = [this](const QString &scope) { m_owner->m_dayScope = scope; };
    host.notify = [this] { m_owner->m_core.notifyChanged(); };
    host.onFinished = [this] { onEnsureFinished(); };
    host.log = m_owner->m_log;
    m_owner->m_ensure.bindHost(std::move(host));
}

void ArtworkChannel::bindPrefetchHost()
{
    ArtworkEnsure::Host host;
    host.transport = &m_owner->m_transport;
    host.router = &m_owner->m_router;
    host.baseUrl = [this] { return m_owner->m_baseUrl; };
    host.token = [this] { return m_owner->m_token; };
    host.userId = [this] { return m_owner->m_userId; };
    host.cacheRoot = [this] { return m_owner->m_cacheRoot; };
    host.pollIntervalMs = [this] { return m_owner->m_pollIntervalMs; };
    host.pollTimeoutMs = [this] { return m_owner->m_pollTimeoutMs; };
    host.putCacheUrl = [this](const QString &key, const QString &url) {
        ArtworkCacheWriter::remember(m_owner->m_cachedByKey, key, url);
    };
    host.setCachedFileUrl = [this](const QString &url) { m_owner->m_scratchFileUrl = url; };
    host.setState = [this](const QString &state) { m_owner->m_scratchState = state; };
    host.setLastError = [this](const QString &error) { m_owner->m_scratchError = error; };
    host.setSubjectKey = [this](const QString &key) { m_owner->m_scratchSubjectKey = key; };
    host.setSubjectId = [this](const QString &id) { m_owner->m_scratchSubjectId = id; };
    host.setSubjectCollection = [this](const QString &collection) {
        m_owner->m_scratchCollection = collection;
    };
    host.setRole = [this](const QString &role) { m_owner->m_scratchRole = role; };
    host.setScope = [this](const QString &scope) { m_owner->m_scratchScope = scope; };
    host.notify = [this] { m_owner->m_core.notifyChanged(); };
    host.onFinished = [this] { onEnsureFinished(); };
    host.log = m_owner->m_log;
    m_owner->m_ensure.bindHost(std::move(host));
}

void ArtworkChannel::onEnsureFinished()
{
    if (m_owner->m_descriptor.binaryPayload && m_owner->m_runningJob.kind == AssetJob::Kind::Primary
        && !m_owner->m_dayId.isEmpty()) {
        AssetJob occ;
        occ.kind = AssetJob::Kind::PrefetchOccasionList;
        occ.dayId = m_owner->m_dayId;
        // The date of the day this hero just resolved - m_owner->m_dayId was looked up
        // with `date ~ m_owner->m_runningJob.date`. Without it every occasion in the
        // walk is keyed on nothing and refused (C40).
        occ.date = m_owner->m_runningJob.date;
        occ.scope = m_owner->m_dayScope;
        m_owner->m_queue.append(occ);
    }
    m_owner->m_core.finishChain();
}

void ArtworkChannel::ensurePostcard()
{
    if (m_owner->m_running && m_owner->m_runningJob.kind == AssetJob::Kind::Primary
        && m_owner->m_runningJob.date == m_owner->m_visibleDate
        && m_owner->m_runningJob.portTitle == m_owner->m_portTitle) {
        return;
    }
    m_owner->m_core.resetPipeline();
    AssetJob job;
    job.kind = AssetJob::Kind::Primary;
    job.date = m_owner->m_visibleDate;
    job.portTitle = m_owner->m_portTitle;
    m_owner->m_queue.append(job);
    m_owner->m_core.pump();
}

void ArtworkChannel::prefetchPostcard()
{
    AssetJob job;
    job.kind = AssetJob::Kind::Prefetch;
    job.date = m_owner->m_visibleDate;
    job.portTitle = m_owner->m_portTitle;
    m_owner->m_queue.append(job);
    m_owner->m_core.pump();
}

void ArtworkChannel::startJob(const AssetJob &job)
{
    m_owner->m_runningJob = job;
    if (job.kind != AssetJob::Kind::Occasion)
        m_owner->m_runningOccasionLabel.clear();
    m_owner->m_jobs.start(job);
}

void ArtworkChannel::startHero(const AssetJob &job)
{
    bindHeroHost();
    m_owner->m_core.setPortTitle(job.portTitle);
    m_owner->m_visibleDate = job.date;

    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty()) {
        m_owner->m_state = kIdle;
        m_owner->m_core.notifyChanged();
        m_owner->m_core.finishChain();
        return;
    }
    if (m_owner->m_portName.trimmed().isEmpty()) {
        m_owner->m_state = kIdle;
        m_owner->m_core.notifyChanged();
        m_owner->m_core.finishChain();
        return;
    }

    m_owner->m_state = kChecking;
    m_owner->m_subjectKey = ArtworkEnsure::daySubjectKey(m_owner->m_country, m_owner->m_portName);
    m_owner->m_core.notifyChanged();
    qInfo().noquote() << QStringLiteral("artwork-ensure") << m_owner->m_subjectKey;
    m_owner->m_core.logStep(QStringLiteral("ensure start"), m_owner->m_subjectKey);

    m_owner->m_core.authenticateThen(true, [this](bool ok) {
        if (!ok) {
            m_owner->m_core.finishChain();
            return;
        }
        m_owner->m_core.lookupDayThen([this](bool dayOk) {
            if (!dayOk) {
                m_owner->m_core.finishChain();
                return;
            }
            ArtworkEnsure::Job ej;
            ej.collection = QStringLiteral("days");
            ej.subjectId = m_owner->m_dayId;
            ej.subjectKey = m_owner->m_subjectKey;
            ej.role = kPostcard;
            ej.scope = m_owner->m_dayScope;
            ej.primary = true;
            ej.allowPoll = true;
            m_owner->m_ensure.ensure(ej);
        });
    });
}

void ArtworkChannel::startPrefetchHero(const AssetJob &job)
{
    QString portName;
    QString country;
    parsePortTitle(job.portTitle, &portName, &country);
    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty() || portName.trimmed().isEmpty()) {
        m_owner->m_core.finishChain();
        return;
    }

    m_owner->m_core.authenticateThen(false, [this, job](bool ok) {
        if (!ok) {
            m_owner->m_core.finishChain();
            return;
        }
        m_owner->m_core.lookupDayFromJob(
            job,
            [this](bool dayOk, const QString &dayId, const QString &scope,
                   const QString &country, const QString &portName) {
                if (!dayOk) {
                    m_owner->m_core.finishChain();
                    return;
                }
                m_owner->m_scratchState.clear();
                m_owner->m_scratchError.clear();
                m_owner->m_scratchFileUrl.clear();
                m_owner->m_scratchSubjectKey = ArtworkEnsure::daySubjectKey(country, portName);
                m_owner->m_scratchSubjectId = dayId;
                m_owner->m_scratchCollection = QStringLiteral("days");
                m_owner->m_scratchRole = kPostcard;
                m_owner->m_scratchScope = scope;
                bindPrefetchHost();
                ArtworkEnsure::Job ej;
                ej.collection = QStringLiteral("days");
                ej.subjectId = dayId;
                ej.subjectKey = m_owner->m_scratchSubjectKey;
                ej.role = kPostcard;
                ej.scope = scope;
                ej.primary = false;
                ej.allowPoll = false;
                m_owner->m_ensure.ensure(ej);
            });
    });
}

void ArtworkChannel::startOccasion(const AssetJob &job)
{
    // C40: an occasion plate is keyed on the day's DATE, so a job that carries
    // no date can only ask for a key the server never writes. The server
    // refuses the same case rather than keying on an empty segment
    // (hasParentKeyValues, host/pb_hooks/pipeline/enqueue.js), so this leg
    // refuses too: no request, no row, no plate cached under a key nothing
    // will ever match.
    if (!job.date.isValid()) {
        m_owner->m_core.finishChain();
        return;
    }
    m_owner->m_runningOccasionLabel = job.label;
    bindHeroHost();
    const QString resolvedDay = job.dayId.trimmed().isEmpty() ? m_owner->m_dayId : job.dayId;
    auto runEnsure = [this, job, resolvedDay](QString occId, QString occStart,
                                              QString occLabel, QString scope) {
        if (!scope.trimmed().isEmpty())
            m_owner->m_dayScope = scope;
        ArtworkEnsure::Job ej;
        ej.collection = QStringLiteral("occasions");
        ej.subjectId = occId;
        ej.subjectKey = ArtworkEnsure::occasionSubjectKey(job.date, occStart, occLabel);
        ej.role = kPostcard;
        ej.scope = m_owner->m_dayScope;
        ej.primary = false;
        ej.allowPoll = true;
        const QString key = m_owner->m_ensure.ensure(ej);
        if (!key.isEmpty() && !occLabel.trimmed().isEmpty())
            m_owner->m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(occLabel), key);
    };

    QString occId = job.occasionId.trimmed();
    if (!occId.isEmpty()) {
        if (!m_owner->m_baseUrl.isEmpty() && !m_owner->m_password.isEmpty() && m_owner->m_token.isEmpty()) {
            m_owner->m_core.authenticateThen(false, [this, job, occId, runEnsure](bool) {
                runEnsure(occId, job.start, job.label, job.scope);
            });
            return;
        }
        runEnsure(occId, job.start, job.label, job.scope);
        return;
    }

    if (resolvedDay.trimmed().isEmpty() || m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty()) {
        m_owner->m_core.finishChain();
        return;
    }
    m_owner->m_core.authenticateThen(false, [this, job, resolvedDay, runEnsure](bool ok) {
        if (!ok) {
            runEnsure(QString(), job.start, job.label, job.scope);
            return;
        }
        QUrlQuery query;
        query.addQueryItem(
            QStringLiteral("filter"),
            QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(resolvedDay));
        query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
        QUrl url(m_owner->m_baseUrl);
        url.setPath(QStringLiteral("/api/collections/occasions/records"));
        url.setQuery(query);
        m_owner->m_router.get(url, m_owner->m_token, [this, job, runEnsure](const ArtworkReply &reply) {
            if (reply.status != 200) {
                m_owner->m_core.finishChain();
                return;
            }
            const QJsonObject row = matchOccasion(itemsOf(reply), job.start, job.label);
            const QString occId = row.value(QStringLiteral("id")).toString();
            if (occId.isEmpty()) {
                m_owner->m_core.finishChain();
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
                m_owner->m_dayScope = row.value(QStringLiteral("scope")).toString();
                scope = m_owner->m_dayScope;
            }
            runEnsure(occId, occStart, occLabel, scope);
        });
    });
}

void ArtworkChannel::startPrefetchOccasionList(const AssetJob &job)
{
    QUrlQuery query;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(job.dayId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    QUrl url(m_owner->m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    url.setQuery(query);
    m_owner->m_router.get(url, m_owner->m_token, [this, job](const ArtworkReply &reply) {
        if (reply.status != 200) {
            m_owner->m_core.finishChain();
            return;
        }
        const QJsonArray items = itemsOf(reply);
        m_owner->m_dayOccasionKeys.clear();
        m_owner->m_dayOccasionKeyByLabel.clear();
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
            m_owner->m_queue.append(occ);
        }
        m_owner->m_core.finishChain();
    });
}

void ArtworkChannel::startRetryPending()
{
    ArtworkCache cache(m_owner->m_cacheRoot);
    const QJsonArray pending = cache.pendingRequests();
    if (pending.isEmpty()) {
        m_owner->m_core.finishChain();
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
        if (m_owner->m_token.isEmpty() || started) {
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
            && key == m_owner->m_subjectKey;
        ej.primary = visibleHero;
        ej.allowPoll = visibleHero;
        if (visibleHero)
            bindHeroHost();
        else
            bindPrefetchHost();
        started = true;
        m_owner->m_ensure.ensure(ej);
    }
    cache.savePending(remaining);
    if (!started)
        m_owner->m_core.finishChain();
}

void ArtworkChannel::tick()
{
    if (!(m_owner->m_captions.isPolling() && m_owner->m_running && m_owner->m_router.pendingCount() == 0))
        return;
    if (m_owner->m_descriptor.binaryPayload)
        m_owner->m_ensure.tick();
    else
        m_owner->m_captions.tickCaption();
}

QString ArtworkChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                       const QDate &date, const QString &start,
                                       const QString &label, const QString &scope)
{
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_owner->m_dayId : dayId;
    AssetJob job;
    job.kind = AssetJob::Kind::Occasion;
    job.occasionId = occasionId;
    job.dayId = resolvedDay;
    job.date = date;
    job.start = start;
    job.label = label;
    job.scope = scope;
    const QString key = ArtworkEnsure::occasionSubjectKey(date, start, label);
    m_owner->m_queue.append(job);
    m_owner->m_core.pump();
    return key;
}

void ArtworkChannel::prefetchDayOccasions()
{
    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_token.isEmpty() || m_owner->m_dayId.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::PrefetchOccasionList;
    job.dayId = m_owner->m_dayId;
    // lookupDayThen resolved m_owner->m_dayId with `date ~ m_owner->m_visibleDate`, so this is
    // that day's own date - the one its occasion plates are keyed on.
    job.date = m_owner->m_visibleDate;
    job.scope = m_owner->m_dayScope;
    m_owner->m_queue.append(job);
    m_owner->m_core.pump();
}

void ArtworkChannel::retryPending()
{
    if (m_owner->m_cacheRoot.isEmpty() || m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::RetryPending;
    m_owner->m_queue.append(job);
    m_owner->m_core.pump();
}

QString ArtworkChannel::artworkState() const
{
    return m_owner->m_state;
}

bool ArtworkChannel::isBusy() const
{
    return m_owner->m_running || !m_owner->m_queue.isEmpty() || m_owner->m_captions.isPolling() || m_owner->m_router.pendingCount() > 0;
}

QString ArtworkChannel::cachedFileUrl() const
{
    return m_owner->m_cachedFileUrl;
}

QString ArtworkChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    const QString remembered = m_owner->m_cachedByKey.value(subjectKey);
    if (!remembered.isEmpty())
        return remembered;
    if (m_owner->m_cacheRoot.isEmpty() || subjectKey.isEmpty())
        return {};
    ArtworkCache cache(m_owner->m_cacheRoot);
    return ArtworkCache::fileUrl(cache.pathIfPresent(subjectKey, kPostcard));
}

QString ArtworkChannel::cachedFileUrlForOccasion(const QDate &date, const QString &start,
                                                 const QString &label) const
{
    const QString exact = ArtworkEnsure::occasionSubjectKey(date, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_owner->m_dayOccasionKeyByLabel.value(ArtworkEnsure::slugPart(label));
    if (!byLabel.isEmpty())
        return cachedFileUrlFor(byLabel);
    return {};
}

QString ArtworkChannel::cachedFileUrlForDayOccasion(int index) const
{
    if (index < 0 || index >= m_owner->m_dayOccasionKeys.size())
        return {};
    return cachedFileUrlFor(m_owner->m_dayOccasionKeys.at(index));
}

QString ArtworkChannel::country() const
{
    return m_owner->m_country;
}

QString ArtworkChannel::portName() const
{
    return m_owner->m_portName;
}

QString ArtworkChannel::dayId() const
{
    return m_owner->m_dayId;
}

QString ArtworkChannel::dayScope() const
{
    return m_owner->m_dayScope;
}

QString ArtworkChannel::subjectKey() const
{
    return m_owner->m_subjectKey;
}

QString ArtworkChannel::role() const
{
    return m_owner->m_role;
}

QString ArtworkChannel::subjectCollection() const
{
    return m_owner->m_subjectCollection;
}

void AssetChannel::ensurePostcard()
{
    m_artwork.ensurePostcard();
}
void AssetChannel::prefetchPostcard()
{
    m_artwork.prefetchPostcard();
}
void AssetChannel::tick()
{
    m_artwork.tick();
}
QString AssetChannel::ensureOccasion(const QString &occasionId, const QString &dayId, const QDate &date, const QString &start, const QString &label, const QString &scope)
{
    return m_artwork.ensureOccasion(occasionId, dayId, date, start, label, scope);
}
void AssetChannel::prefetchDayOccasions()
{
    m_artwork.prefetchDayOccasions();
}
void AssetChannel::retryPending()
{
    m_artwork.retryPending();
}
QString AssetChannel::artworkState() const
{
    return m_artwork.artworkState();
}
bool AssetChannel::isBusy() const
{
    return m_artwork.isBusy();
}
QString AssetChannel::cachedFileUrl() const
{
    return m_artwork.cachedFileUrl();
}
QString AssetChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    return m_artwork.cachedFileUrlFor(subjectKey);
}
QString AssetChannel::cachedFileUrlForOccasion(const QDate &date, const QString &start, const QString &label) const
{
    return m_artwork.cachedFileUrlForOccasion(date, start, label);
}
QString AssetChannel::cachedFileUrlForDayOccasion(int index) const
{
    return m_artwork.cachedFileUrlForDayOccasion(index);
}
QString AssetChannel::country() const
{
    return m_artwork.country();
}
QString AssetChannel::portName() const
{
    return m_artwork.portName();
}
QString AssetChannel::dayId() const
{
    return m_artwork.dayId();
}
QString AssetChannel::dayScope() const
{
    return m_artwork.dayScope();
}
QString AssetChannel::subjectKey() const
{
    return m_artwork.subjectKey();
}
QString AssetChannel::role() const
{
    return m_artwork.role();
}
QString AssetChannel::subjectCollection() const
{
    return m_artwork.subjectCollection();
}
