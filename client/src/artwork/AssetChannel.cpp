#include "AssetChannel.h"

#include "ArtworkCache.h"
#include "ArtworkPipelineLog.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");

QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

void parsePortTitle(const QString &title, QString *placeName, QString *country)
{
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        *placeName = title.trimmed();
        country->clear();
    } else {
        *placeName = title.left(comma).trimmed();
        *country = title.mid(comma + 1).trimmed();
    }
}

QJsonObject matchOccasion(const QJsonArray &items, const QString &start, const QString &label)
{
    if (!label.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString rowLabel = row.value(QStringLiteral("label")).toString();
            if (rowLabel.compare(label, Qt::CaseInsensitive) == 0
                || AssetKeys::slugPart(rowLabel) == AssetKeys::slugPart(label)) {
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

void logStep(const QString &step, const QString &detail = QString())
{
    ArtworkPipelineLog::instance().write(step, detail);
}

QString lastGoodPath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("last-good.json"));
}

bool isLiveRow(const AssetRow &row)
{
    return (row.status == QLatin1String("approved") || row.status == QLatin1String("published"))
        && row.hasPayload;
}

bool isInFlightRow(const AssetRow &row, bool emptyPayloadIsInFlight)
{
    if (row.status == QLatin1String("requested")
        || row.status == QLatin1String("generating")
        || row.status == QLatin1String("review")) {
        return true;
    }
    if ((row.status == QLatin1String("approved") || row.status == QLatin1String("published"))
        && !row.hasPayload && emptyPayloadIsInFlight) {
        return true;
    }
    return false;
}

bool isTerminalRow(const AssetRow &row)
{
    return row.status == QLatin1String("failed")
        || row.status == QLatin1String("rejected")
        || row.status == QLatin1String("superseded");
}

bool rowPresent(const AssetRow &row)
{
    return !row.id.isEmpty() || !row.status.isEmpty() || row.hasPayload;
}

void classifyRows(const QVector<AssetRow> &rows, bool binary, bool emptyPayloadIsInFlight,
                  bool wantTerminal, AssetRow *live, AssetRow *inFlight, AssetRow *terminal)
{
    AssetRow approved;
    AssetRow published;
    for (const AssetRow &row : rows) {
        if (row.status == QLatin1String("approved") && row.hasPayload && !rowPresent(approved))
            approved = row;
        if (row.status == QLatin1String("published") && row.hasPayload && !rowPresent(published))
            published = row;
        if (live && !rowPresent(*live) && binary && isLiveRow(row))
            *live = row;
        if (inFlight && !rowPresent(*inFlight) && isInFlightRow(row, emptyPayloadIsInFlight))
            *inFlight = row;
        if (wantTerminal && terminal && !rowPresent(*terminal) && isTerminalRow(row))
            *terminal = row;
    }
    if (live && !binary)
        *live = rowPresent(approved) ? approved : published;
}

} // namespace

AssetChannel::AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor)
    : m_transport(transport)
    , m_router(transport)
    , m_descriptor(descriptor)
{
    m_cacheRoot = descriptor.cache.root;
    if (descriptor.refreshMs > 0)
        m_pollIntervalMs = descriptor.refreshMs;
}

IAssetTransport &AssetChannel::transport() const
{
    return m_transport;
}

AssetChannelSignals *AssetChannel::channelSignals() const
{
    return &m_channelSignals;
}

const AssetDescriptor &AssetChannel::descriptor() const
{
    return m_descriptor;
}

void AssetChannel::notifyChanged()
{
    if (m_runningJob.kind == AssetJob::Kind::Occasion
        && !m_runningOccasionLabel.isEmpty() && !m_runningJob.subjectKey.isEmpty()) {
        m_dayOccasionKeyByLabel.insert(AssetKeys::slugPart(m_runningOccasionLabel),
                                       m_runningJob.subjectKey);
        if (!m_dayOccasionKeys.contains(m_runningJob.subjectKey))
            m_dayOccasionKeys.append(m_runningJob.subjectKey);
    }
    emit m_channelSignals.changed();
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

void AssetChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
    m_descriptor.cache.root = path;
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

bool AssetChannel::sameSnapshot(const AssetJob &job) const
{
    return m_primaryDate == job.date && m_primaryPortTitle == job.portTitle;
}

bool AssetChannel::snapshotInFlight() const
{
    return m_running || !m_queue.isEmpty() || isPolling() || m_router.pendingCount() > 0;
}

void AssetChannel::resetPipeline()
{
    m_running = false;
    m_router.cancelAll();
    m_queue.clear();
    endPoll();
    m_runningOccasionLabel.clear();
    m_lastError.clear();
    m_cachedFileUrl.clear();
    m_primaryDayId.clear();
    m_primaryDayScope.clear();
    m_primarySubjectKey.clear();
    m_dayOccasionKeys.clear();
    m_dayOccasionKeyByLabel.clear();
    m_primaryCollection = QStringLiteral("days");
    m_primaryRole = defaultRole();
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

void AssetChannel::onJobFinished()
{
    if (m_runningJob.kind == AssetJob::Kind::Ensure && m_runningJob.primary
        && m_descriptor.listsOccasionChildren && !m_primaryDayId.isEmpty()) {
        AssetJob occ;
        occ.kind = AssetJob::Kind::PrefetchOccasionList;
        occ.primary = false;
        occ.dayId = m_primaryDayId;
        occ.scope = m_primaryDayScope;
        m_queue.append(occ);
    }
    finishChain();
}

void AssetChannel::ensure(const AssetJob &job)
{
    if (job.primary && job.kind == AssetJob::Kind::Ensure) {
        if (sameSnapshot(job) && snapshotInFlight())
            return;
        resetPipeline();
        m_primaryDate = job.date;
        m_primaryPortTitle = job.portTitle;
    }
    m_queue.append(job);
    pump();
}

void AssetChannel::prefetch(const AssetJob &job)
{
    AssetJob copy = job;
    copy.kind = AssetJob::Kind::Prefetch;
    copy.primary = false;
    copy.allowPoll = false;
    ensure(copy);
}

QString AssetChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                     const QString &start, const QString &label,
                                     const QString &scope)
{
    if (!m_descriptor.listsOccasionChildren)
        return {};
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_primaryDayId : dayId;
    AssetJob job = AssetJobs::occasion(occasionId, resolvedDay, start, label, scope);
    const QString key = AssetKeys::occasionSubjectKey(resolvedDay, start, label);
    ensure(job);
    return key;
}

void AssetChannel::prefetchDayOccasions()
{
    if (!m_descriptor.listsOccasionChildren)
        return;
    if (m_baseUrl.isEmpty() || m_token.isEmpty() || m_primaryDayId.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::PrefetchOccasionList;
    job.primary = false;
    job.dayId = m_primaryDayId;
    job.scope = m_primaryDayScope;
    ensure(job);
}

void AssetChannel::retryPending()
{
    if (!m_descriptor.binaryPayload)
        return;
    if (m_cacheRoot.isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::RetryPending;
    job.primary = false;
    ensure(job);
}

void AssetChannel::tick()
{
    if (!(isPolling() && m_running && m_router.pendingCount() == 0))
        return;
    logStep(QStringLiteral("poll tick"), m_runningJob.subjectKey);
    listRecords(m_runningJob,
                [this](const ArtworkReply &reply) { onListResult(reply, m_runningJob, true); });
}

void AssetChannel::startJob(AssetJob job)
{
    m_runningJob = job;
    if (job.kind != AssetJob::Kind::Occasion)
        m_runningOccasionLabel.clear();
    switch (job.kind) {
    case AssetJob::Kind::Ensure:
        startEnsure(job);
        break;
    case AssetJob::Kind::Prefetch:
        startPrefetch(job);
        break;
    case AssetJob::Kind::Occasion:
        startOccasion(job);
        break;
    case AssetJob::Kind::PrefetchOccasionList:
        startPrefetchOccasionList(job);
        break;
    case AssetJob::Kind::RetryPending:
        startRetryPending();
        break;
    }
}

void AssetChannel::startEnsure(AssetJob job)
{
    if (m_descriptor.binaryPayload) {
        parsePortTitle(job.portTitle, &m_primaryPlaceName, &m_primaryCountry);
        if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
            m_state = kIdle;
            notifyChanged();
            finishChain();
            return;
        }
        if (m_primaryPlaceName.trimmed().isEmpty()) {
            m_state = kIdle;
            notifyChanged();
            finishChain();
            return;
        }
        job.role = job.role.isEmpty() ? defaultRole() : job.role;
        job.collection = job.collection.isEmpty() ? QStringLiteral("days") : job.collection;
        job.subjectKey = m_descriptor.subjectKey(job);
        m_primarySubjectKey = job.subjectKey;
        m_primaryRole = job.role;
        m_primaryCollection = job.collection;
        m_state = kChecking;
        notifyChanged();
        qInfo().noquote() << QStringLiteral("artwork-ensure") << job.subjectKey;
        logStep(QStringLiteral("ensure start"), job.subjectKey);
    } else {
        if (!job.date.isValid()) {
            m_state = kIdle;
            notifyChanged();
            finishChain();
            return;
        }
        job.role = job.role.isEmpty() ? defaultRole() : job.role;
        job.collection = job.collection.isEmpty() ? QStringLiteral("days") : job.collection;
        job.subjectKey = m_descriptor.subjectKey(job);
        m_primarySubjectKey = job.subjectKey;
        m_primaryRole = job.role;
        m_primaryCollection = job.collection;
        if (m_cachedText.isEmpty())
            loadCachedText(job.subjectKey);
        if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
            m_state = kIdle;
            notifyChanged();
            finishChain();
            return;
        }
        m_state = kChecking;
        notifyChanged();
    }

    m_runningJob = job;
    authenticateThen(true, [this, job](bool ok) mutable {
        if (!ok) {
            finishChain();
            return;
        }
        lookupDays(job, true, [this](bool dayOk, AssetJob filled) {
            if (!dayOk) {
                finishChain();
                return;
            }
            filled.primary = true;
            filled.allowPoll = true;
            m_runningJob = filled;
            runListCreate(filled);
        });
    });
}

void AssetChannel::startPrefetch(AssetJob job)
{
    QString placeName;
    QString country;
    parsePortTitle(job.portTitle, &placeName, &country);
    if (m_baseUrl.isEmpty() || m_password.isEmpty() || placeName.trimmed().isEmpty()) {
        finishChain();
        return;
    }
    job.role = job.role.isEmpty() ? defaultRole() : job.role;
    job.collection = job.collection.isEmpty() ? QStringLiteral("days") : job.collection;
    job.primary = false;
    job.allowPoll = false;
    authenticateThen(false, [this, job](bool ok) mutable {
        if (!ok) {
            finishChain();
            return;
        }
        lookupDays(job, false, [this](bool dayOk, AssetJob filled) {
            if (!dayOk) {
                finishChain();
                return;
            }
            filled.primary = false;
            filled.allowPoll = false;
            filled.subjectKey = m_descriptor.subjectKey(filled);
            m_runningJob = filled;
            runListCreate(filled);
        });
    });
}

void AssetChannel::startOccasion(AssetJob job)
{
    if (!m_descriptor.listsOccasionChildren) {
        finishChain();
        return;
    }
    m_runningOccasionLabel = job.label;
    const QString resolvedDay = job.dayId.trimmed().isEmpty() ? m_primaryDayId : job.dayId;
    job.dayId = resolvedDay;
    job.collection = QStringLiteral("occasions");
    job.role = job.role.isEmpty() ? defaultRole() : job.role;
    job.primary = false;
    job.allowPoll = true;

    auto runEnsure = [this](AssetJob filled) {
        filled.collection = QStringLiteral("occasions");
        filled.role = filled.role.isEmpty() ? defaultRole() : filled.role;
        filled.primary = false;
        filled.allowPoll = true;
        if (filled.dayId.isEmpty() && filled.start.isEmpty() && filled.label.isEmpty())
            filled.subjectKey.clear();
        else
            filled.subjectKey = AssetKeys::occasionSubjectKey(filled.dayId, filled.start,
                                                              filled.label);
        if (filled.scope.trimmed().isEmpty())
            filled.scope = m_primaryDayScope;
        m_runningJob = filled;
        if (!filled.subjectKey.isEmpty() && !filled.label.trimmed().isEmpty())
            m_dayOccasionKeyByLabel.insert(AssetKeys::slugPart(filled.label), filled.subjectKey);
        runListCreate(filled);
    };

    QString occId = job.occasionId.trimmed();
    if (!occId.isEmpty()) {
        job.subjectId = occId;
        if (!m_baseUrl.isEmpty() && !m_password.isEmpty() && m_token.isEmpty()) {
            authenticateThen(false, [this, job, runEnsure](bool) {
                runEnsure(job);
            });
            return;
        }
        runEnsure(job);
        return;
    }

    if (resolvedDay.trimmed().isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty()) {
        finishChain();
        return;
    }
    authenticateThen(false, [this, job, runEnsure](bool ok) {
        if (!ok) {
            runEnsure(job);
            return;
        }
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("filter"),
                           QStringLiteral("day = ") + AssetKeys::quoteFilter(job.dayId));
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
            const QString foundId = row.value(QStringLiteral("id")).toString();
            if (foundId.isEmpty()) {
                finishChain();
                return;
            }
            AssetJob filled = job;
            filled.occasionId = foundId;
            filled.subjectId = foundId;
            const QString liveStart = row.value(QStringLiteral("start")).toString();
            const QString liveLabel = row.value(QStringLiteral("label")).toString();
            if (!liveStart.isEmpty())
                filled.start = liveStart;
            if (!liveLabel.isEmpty())
                filled.label = liveLabel;
            const QString liveScope = row.value(QStringLiteral("scope")).toString();
            if (!liveScope.isEmpty() && filled.scope.trimmed().isEmpty())
                filled.scope = liveScope;
            runEnsure(filled);
        });
    });
}

void AssetChannel::startPrefetchOccasionList(const AssetJob &job)
{
    if (!m_descriptor.listsOccasionChildren) {
        finishChain();
        return;
    }
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("day = ") + AssetKeys::quoteFilter(job.dayId));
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
            AssetJob occ = AssetJobs::occasion(
                id, job.dayId, row.value(QStringLiteral("start")).toString(),
                row.value(QStringLiteral("label")).toString(),
                row.value(QStringLiteral("scope")).toString());
            m_queue.append(occ);
        }
        finishChain();
    });
}

void AssetChannel::startRetryPending()
{
    if (!m_descriptor.binaryPayload) {
        finishChain();
        return;
    }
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
        if (!cache.pathIfPresent(key, defaultRole()).isEmpty())
            continue;
        if (m_token.isEmpty() || started) {
            remaining.append(request);
            continue;
        }
        AssetJob ej;
        ej.kind = AssetJob::Kind::RetryPending;
        ej.collection = request.value(QStringLiteral("subject_collection")).toString();
        ej.subjectId = request.value(QStringLiteral("subject_id")).toString();
        ej.role = request.value(QStringLiteral("role")).toString();
        ej.subjectKey = key;
        ej.scope = request.value(QStringLiteral("scope")).toString();
        ej.primary = ej.collection.isEmpty() || ej.collection == QStringLiteral("days");
        ej.allowPoll = true;
        started = true;
        m_runningJob = ej;
        runListCreate(ej);
    }
    cache.savePending(remaining);
    if (!started)
        finishChain();
}

void AssetChannel::authenticateThen(bool affectPrimary, std::function<void(bool)> done)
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
        [this, affectPrimary, done](const ArtworkReply &auth) {
            if (auth.status == 0) {
                if (affectPrimary) {
                    m_state = kOffline;
                    m_lastError = auth.error;
                    notifyChanged();
                }
                done(false);
                return;
            }
            if (auth.status != 200) {
                m_token.clear();
                m_userId.clear();
                if (affectPrimary) {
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
                if (affectPrimary) {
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

void AssetChannel::lookupDays(const AssetJob &job, bool affectPrimary,
                              std::function<void(bool, AssetJob)> done)
{
    const QString filter = m_descriptor.lookup ? m_descriptor.lookup(job) : QString();
    if (filter.isEmpty()) {
        if (affectPrimary) {
            m_state = kFailed;
            m_lastError = QStringLiteral("no day");
            notifyChanged();
        }
        done(false, job);
        return;
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_router.get(daysUrl, m_token, [this, job, affectPrimary, done](const ArtworkReply &days) {
        if (days.status == 0) {
            if (affectPrimary) {
                m_state = kOffline;
                m_lastError = days.error;
                notifyChanged();
            }
            done(false, job);
            return;
        }
        if (days.status != 200) {
            if (affectPrimary) {
                m_state = kFailed;
                m_lastError = QStringLiteral("day lookup failed");
                notifyChanged();
            }
            done(false, job);
            return;
        }
        const QJsonArray dayItems = itemsOf(days);
        if (dayItems.isEmpty()) {
            if (affectPrimary) {
                m_state = kFailed;
                m_lastError = QStringLiteral("no day");
                notifyChanged();
            }
            done(false, job);
            return;
        }
        const QJsonObject day = dayItems.at(0).toObject();
        AssetJob filled = job;
        filled.subjectId = day.value(QStringLiteral("id")).toString();
        filled.dayId = filled.subjectId;
        filled.scope = day.value(QStringLiteral("scope")).toString();
        if (job.collection.isEmpty())
            filled.collection = QStringLiteral("days");
        if (affectPrimary) {
            m_primaryDayId = filled.dayId;
            m_primaryDayScope = filled.scope;
        }
        done(true, filled);
    });
}

void AssetChannel::runListCreate(AssetJob job)
{
    if (job.role.isEmpty())
        job.role = defaultRole();
    if (job.subjectKey.isEmpty() && m_descriptor.subjectKey)
        job.subjectKey = m_descriptor.subjectKey(job);
    m_runningJob = job;

    if (m_baseUrl.isEmpty() || m_token.isEmpty()) {
        persistPending(job);
        onJobFinished();
        return;
    }
    listRecords(job, [this, job](const ArtworkReply &reply) { onListResult(reply, job, false); });
}

void AssetChannel::listRecords(const AssetJob &job, std::function<void(ArtworkReply)> done)
{
    SubjectRef ref;
    ref.collection = job.collection;
    ref.subjectId = job.subjectId;
    ref.subjectKey = job.subjectKey;
    ref.role = job.role.isEmpty() ? defaultRole() : job.role;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"), m_descriptor.filter(ref));
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/") + collectionPath()
                + QStringLiteral("/records"));
    url.setQuery(query);
    m_router.get(url, m_token, std::move(done));
}

void AssetChannel::onListResult(const ArtworkReply &reply, AssetJob job, bool fromPoll)
{
    const QVector<AssetRow> rows = m_descriptor.project(itemsOf(reply));
    if (m_descriptor.binaryPayload) {
        AssetRow liveLog;
        AssetRow inFlightLog;
        classifyRows(rows, true, m_descriptor.emptyPayloadIsInFlight, false, &liveLog,
                     &inFlightLog, nullptr);
        logStep(QStringLiteral("list GET"),
                QStringLiteral("status=%1 items=%2 live=%3 inflight=%4")
                    .arg(reply.status)
                    .arg(rows.size())
                    .arg(rowPresent(liveLog) ? 1 : 0)
                    .arg(rowPresent(inFlightLog) ? 1 : 0));
    }

    if (reply.status == 0) {
        persistPending(job);
        if (fromPoll)
            endPoll();
        if (job.primary) {
            setPrimaryState(job, kOffline);
            setPrimaryError(job, reply.error);
        }
        if (m_descriptor.binaryPayload)
            logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        onJobFinished();
        return;
    }
    if (reply.status != 200) {
        persistPending(job);
        if (fromPoll)
            endPoll();
        if (job.primary) {
            setPrimaryState(job, kFailed);
            setPrimaryError(job, nameWord() + QStringLiteral(" lookup failed"));
        }
        if (m_descriptor.binaryPayload)
            logStep(QStringLiteral("fail"), nameWord() + QStringLiteral(" lookup failed"));
        onJobFinished();
        return;
    }

    AssetRow live;
    AssetRow inFlight;
    AssetRow terminal;
    classifyRows(rows, m_descriptor.binaryPayload, m_descriptor.emptyPayloadIsInFlight, fromPoll,
                 &live, &inFlight, &terminal);
    if (rowPresent(live)) {
        if (m_descriptor.binaryPayload)
            logStep(QStringLiteral("skip-live"), job.subjectKey);
        applyLiveRow(live, job);
        return;
    }
    if (fromPoll) {
        if (!rowPresent(inFlight) && rowPresent(terminal)) {
            endPoll();
            if (job.primary) {
                setPrimaryState(job, kFailed);
                setPrimaryError(job, nameWord() + QStringLiteral(" failed"));
            }
            if (m_descriptor.binaryPayload)
                logStep(QStringLiteral("fail"), nameWord() + QStringLiteral(" failed"));
            onJobFinished();
            return;
        }
        m_pollElapsedMs += m_pollIntervalMs;
        if (m_pollElapsedMs >= m_pollTimeoutMs) {
            endPoll();
            if (job.primary) {
                setPrimaryState(job, kFailed);
                setPrimaryError(job, QStringLiteral("poll timeout"));
            }
            if (m_descriptor.binaryPayload)
                logStep(QStringLiteral("fail"), QStringLiteral("poll timeout"));
            onJobFinished();
        }
        return;
    }
    if (rowPresent(inFlight)) {
        if (job.allowPoll)
            beginPoll(job);
        else
            onJobFinished();
        return;
    }
    if (m_descriptor.readOnly) {
        if (job.primary) {
            setPrimaryState(job, kFailed);
            setPrimaryError(job, nameWord() + QStringLiteral(" lookup failed"));
        }
        onJobFinished();
        return;
    }
    createRequested(job);
}

void AssetChannel::applyLiveRow(const AssetRow &live, AssetJob job)
{
    if (m_descriptor.binaryPayload)
        adoptSubjectKey(&job, live.subjectKey);
    if (job.primary)
        endPoll();
    if (m_descriptor.binaryPayload)
        applyBinary(live, job);
    else
        applyText(live, job);
}

void AssetChannel::applyBinary(const AssetRow &live, AssetJob job)
{
    const QString role = job.role.isEmpty() ? defaultRole() : job.role;
    if (!m_cacheRoot.isEmpty()) {
        ArtworkCache cache(m_cacheRoot);
        const QString fresh = cache.pathIfFresh(job.subjectKey, role, live.imageSha256);
        if (!fresh.isEmpty()) {
            const QString fileUrl = ArtworkCache::fileUrl(fresh);
            writeCacheUrl(job.subjectKey, fileUrl);
            if (job.primary) {
                m_cachedFileUrl = fileUrl;
                setPrimaryState(job, kReady);
                logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(fresh));
                logStep(QStringLiteral("ready"), job.subjectKey + QLatin1Char(' ') + fileUrl);
                qInfo().noquote() << QStringLiteral("artwork-ready") << job.subjectKey << fileUrl;
            }
            onJobFinished();
            return;
        }
    }

    const QString file = live.payload;
    const QString id = live.id;
    QUrl fileUrlReq(m_baseUrl);
    fileUrlReq.setPath(QStringLiteral("/api/files/") + collectionPath() + QLatin1Char('/')
                       + id + QLatin1Char('/') + file);
    QUrl tokenUrl(m_baseUrl);
    tokenUrl.setPath(QStringLiteral("/api/files/token"));
    m_router.post(
        tokenUrl, m_token, QByteArrayLiteral("{}"),
        [this, live, job, fileUrlReq](const ArtworkReply &tokenReply) mutable {
            QUrl req = fileUrlReq;
            if (tokenReply.status == 200
                && !objectOf(tokenReply).value(QStringLiteral("token")).toString().isEmpty()) {
                const QString fileToken =
                    objectOf(tokenReply).value(QStringLiteral("token")).toString();
                QUrlQuery query(req.query());
                query.addQueryItem(QStringLiteral("token"), fileToken);
                req.setQuery(query);
                logStep(QStringLiteral("token"), QStringLiteral("ok"));
            } else {
                logStep(QStringLiteral("token"), QStringLiteral("fail"));
            }
            m_router.get(req, m_token, [this, live, job](const ArtworkReply &dl) {
                logStep(QStringLiteral("download"),
                        QStringLiteral("status=%1 bytes=%2")
                            .arg(dl.status)
                            .arg(dl.body.size()));
                if (dl.status == 0) {
                    if (job.primary) {
                        setPrimaryState(job, kOffline);
                        setPrimaryError(job, dl.error);
                    }
                    persistPending(job);
                    logStep(QStringLiteral("fail"), QStringLiteral("offline"));
                    onJobFinished();
                    return;
                }
                if (dl.status != 200 || dl.body.isEmpty()) {
                    if (job.primary) {
                        setPrimaryState(job, kFailed);
                        setPrimaryError(job, QStringLiteral("download failed"));
                    }
                    logStep(QStringLiteral("fail"), QStringLiteral("download failed"));
                    onJobFinished();
                    return;
                }
                QString fileUrl;
                const QString role = job.role.isEmpty() ? defaultRole() : job.role;
                if (!m_cacheRoot.isEmpty()) {
                    ArtworkCache cache(m_cacheRoot);
                    const QString path = cache.write(
                        job.subjectKey, role, dl.body, live.imageSha256, live.id, live.width,
                        live.height);
                    fileUrl = ArtworkCache::fileUrl(path);
                    if (!path.isEmpty())
                        logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(path));
                }
                writeCacheUrl(job.subjectKey, fileUrl);
                if (job.primary) {
                    m_cachedFileUrl = fileUrl;
                    setPrimaryState(job, kReady);
                }
                logStep(QStringLiteral("ready"), job.subjectKey + QLatin1Char(' ') + fileUrl);
                qInfo().noquote() << QStringLiteral("artwork-ready") << job.subjectKey << fileUrl;
                onJobFinished();
            });
        });
}

void AssetChannel::applyText(const AssetRow &live, AssetJob job)
{
    const QString text = live.payload;
    if (text.isEmpty()) {
        onJobFinished();
        return;
    }
    if (job.primary)
        m_cachedText = text;
    persistCachedText(job.subjectKey);
    if (job.primary)
        setPrimaryState(job, kReady);
    onJobFinished();
}

void AssetChannel::beginPoll(const AssetJob &job)
{
    m_polling = true;
    m_pollElapsedMs = 0;
    m_runningJob = job;
    if (job.primary)
        setPrimaryState(job, kRequesting);
}

void AssetChannel::endPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}

void AssetChannel::createRequested(AssetJob job)
{
    if (job.primary)
        setPrimaryState(job, kRequesting);
    QJsonObject body;
    body.insert(QStringLiteral("scope"), job.scope);
    body.insert(QStringLiteral("created_by"), m_userId);
    body.insert(QStringLiteral("subject_collection"),
                job.collection.isEmpty() ? QStringLiteral("days") : job.collection);
    body.insert(QStringLiteral("subject_id"), job.subjectId);
    body.insert(QStringLiteral("role"), job.role.isEmpty() ? defaultRole() : job.role);
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(m_baseUrl);
    createUrl.setPath(QStringLiteral("/api/collections/") + collectionPath()
                      + QStringLiteral("/records"));
    m_router.post(
        createUrl, m_token, QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this, job](const ArtworkReply &created) {
            if (m_descriptor.binaryPayload) {
                logStep(QStringLiteral("POST requested"),
                        job.subjectKey + QLatin1Char(' ') + QString::number(created.status));
            }
            if (created.status == 0) {
                persistPending(job);
                if (job.primary) {
                    setPrimaryState(job, kOffline);
                    setPrimaryError(job, created.error);
                }
                onJobFinished();
                return;
            }
            if (uniqueConflict(created)) {
                listRecords(job, [this, job](const ArtworkReply &again) {
                    if (again.status == 0) {
                        persistPending(job);
                        if (job.primary) {
                            setPrimaryState(job, kOffline);
                            setPrimaryError(job, again.error);
                        }
                        onJobFinished();
                        return;
                    }
                    if (again.status != 200) {
                        if (job.primary) {
                            setPrimaryState(job, kFailed);
                            setPrimaryError(job, nameWord() + QStringLiteral(" lookup failed"));
                        }
                        onJobFinished();
                        return;
                    }
                    AssetRow live;
                    AssetRow inFlight;
                    classifyRows(m_descriptor.project(itemsOf(again)), m_descriptor.binaryPayload,
                                 m_descriptor.emptyPayloadIsInFlight, false, &live, &inFlight,
                                 nullptr);
                    if (rowPresent(live)) {
                        applyLiveRow(live, job);
                        return;
                    }
                    if (rowPresent(inFlight)) {
                        if (job.allowPoll)
                            beginPoll(job);
                        else
                            onJobFinished();
                        return;
                    }
                    if (job.primary) {
                        setPrimaryState(job, kFailed);
                        setPrimaryError(job, QStringLiteral("create conflict"));
                    }
                    onJobFinished();
                });
                return;
            }
            if (created.status != 200 && created.status != 201) {
                persistPending(job);
                if (job.primary) {
                    setPrimaryState(job, kFailed);
                    setPrimaryError(job, QStringLiteral("create failed"));
                }
                onJobFinished();
                return;
            }
            if (m_descriptor.binaryPayload)
                adoptSubjectKey(&m_runningJob,
                                objectOf(created).value(QStringLiteral("subject_key")).toString());
            if (job.allowPoll)
                beginPoll(m_runningJob);
            else
                onJobFinished();
        });
}

void AssetChannel::persistPending(const AssetJob &job)
{
    if (!m_descriptor.binaryPayload)
        return;
    if (m_cacheRoot.isEmpty())
        return;
    if (job.subjectKey.isEmpty() || job.subjectId.isEmpty())
        return;
    QJsonObject request;
    request.insert(QStringLiteral("subject_collection"),
                   job.collection.isEmpty() ? QStringLiteral("days") : job.collection);
    request.insert(QStringLiteral("subject_id"), job.subjectId);
    request.insert(QStringLiteral("role"), job.role.isEmpty() ? defaultRole() : job.role);
    request.insert(QStringLiteral("scope"), job.scope);
    request.insert(QStringLiteral("subject_key"), job.subjectKey);
    ArtworkCache cache(m_cacheRoot);
    cache.enqueuePending(request);
}

void AssetChannel::adoptSubjectKey(AssetJob *job, const QString &key)
{
    if (key.trimmed().isEmpty())
        return;
    job->subjectKey = key;
    m_runningJob.subjectKey = key;
    if (job->primary)
        m_primarySubjectKey = key;
}

void AssetChannel::setPrimaryState(const AssetJob &job, const QString &state)
{
    if (job.primary)
        m_state = state;
    if (job.primary)
        notifyChanged();
}

void AssetChannel::setPrimaryError(const AssetJob &job, const QString &error)
{
    if (job.primary)
        m_lastError = error;
    if (job.primary)
        notifyChanged();
}

void AssetChannel::writeCacheUrl(const QString &key, const QString &fileUrl)
{
    m_cachedByKey.insert(key, fileUrl);
    notifyChanged();
}

void AssetChannel::loadCachedText(const QString &subjectKey)
{
    if (subjectKey.isEmpty() || m_cacheRoot.isEmpty())
        return;
    QFile f(lastGoodPath(m_cacheRoot));
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    const QString text = obj.value(subjectKey).toString().trimmed();
    if (!text.isEmpty())
        m_cachedText = text;
}

void AssetChannel::persistCachedText(const QString &subjectKey)
{
    if (subjectKey.isEmpty() || m_cacheRoot.isEmpty() || m_cachedText.isEmpty())
        return;
    QDir().mkpath(m_cacheRoot);
    QJsonObject obj;
    QFile f(lastGoodPath(m_cacheRoot));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject())
            obj = doc.object();
        f.close();
    }
    obj.insert(subjectKey, m_cachedText);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QString AssetChannel::defaultRole() const
{
    return QString::fromLatin1(m_descriptor.defaultRole.latin1());
}

QString AssetChannel::collectionPath() const
{
    return QString::fromLatin1(m_descriptor.collection.latin1());
}

QString AssetChannel::nameWord() const
{
    return QString::fromLatin1(m_descriptor.name.latin1());
}

bool AssetChannel::uniqueConflict(const ArtworkReply &reply)
{
    if (reply.status != 400)
        return false;
    return reply.body.contains("validation_not_unique");
}

QString AssetChannel::state() const
{
    return m_state;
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
    return ArtworkCache::fileUrl(cache.pathIfPresent(subjectKey, defaultRole()));
}

QString AssetChannel::cachedFileUrlForOccasion(const QString &dayId, const QString &start,
                                               const QString &label) const
{
    const QString exact = AssetKeys::occasionSubjectKey(dayId, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_dayOccasionKeyByLabel.value(AssetKeys::slugPart(label));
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
    return m_primaryCountry;
}

QString AssetChannel::placeName() const
{
    return m_primaryPlaceName;
}

QString AssetChannel::dayId() const
{
    return m_primaryDayId;
}

QString AssetChannel::dayScope() const
{
    return m_primaryDayScope;
}

QString AssetChannel::subjectKey() const
{
    return m_primarySubjectKey;
}

QString AssetChannel::role() const
{
    return m_primaryRole;
}

QString AssetChannel::subjectCollection() const
{
    return m_primaryCollection;
}

bool AssetChannel::isBusy() const
{
    return m_running || !m_queue.isEmpty() || isPolling() || m_router.pendingCount() > 0;
}

bool AssetChannel::isPolling() const
{
    return m_polling;
}

#include "moc_AssetChannel.cpp"
