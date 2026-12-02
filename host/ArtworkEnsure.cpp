#include "ArtworkEnsure.h"

#include "ReplyJson.h"

#include "ArtworkCache.h"
#include "ArtworkCacheWriter.h"
#include "AssetReplyRouter.h"
#include "SubjectKeys.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");
const QString kPostcard = QStringLiteral("postcard");

QString imageName(const QJsonObject &row)
{
    const QJsonValue img = row.value(QStringLiteral("image"));
    if (img.isString())
        return img.toString();
    if (img.isArray() && !img.toArray().isEmpty())
        return img.toArray().at(0).toString();
    if (img.isObject())
        return img.toObject().value(QStringLiteral("name")).toString();
    return {};
}

bool isLive(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    if (status != QStringLiteral("approved") && status != QStringLiteral("published"))
        return false;
    return !imageName(row).isEmpty();
}

bool isInFlight(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    if (status == QStringLiteral("requested")
        || status == QStringLiteral("generating")
        || status == QStringLiteral("review")) {
        return true;
    }
    if ((status == QStringLiteral("approved") || status == QStringLiteral("published"))
        && imageName(row).isEmpty()) {
        return true;
    }
    return false;
}

bool isTerminal(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("failed")
        || status == QStringLiteral("rejected")
        || status == QStringLiteral("superseded");
}

void scanRows(const QJsonArray &items, QJsonObject *live, QJsonObject *inFlight,
              QJsonObject *terminal)
{
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        if (live && live->isEmpty() && isLive(row))
            *live = row;
        if (inFlight && inFlight->isEmpty() && isInFlight(row))
            *inFlight = row;
        if (terminal && terminal->isEmpty() && isTerminal(row))
            *terminal = row;
    }
}

void logListResult(IPipelineLog *log, const ArtworkReply &reply)
{
    const QJsonArray items = itemsOf(reply);
    QJsonObject live;
    QJsonObject inFlight;
    scanRows(items, &live, &inFlight, nullptr);
    if (!log)
        return;
    log->write(QStringLiteral("list GET"),
               QStringLiteral("status=%1 items=%2 live=%3 inflight=%4")
                   .arg(reply.status)
                   .arg(items.size())
                   .arg(live.isEmpty() ? 0 : 1)
                   .arg(inFlight.isEmpty() ? 0 : 1));
}

} // namespace

QString ArtworkEnsure::slugPart(const QString &value)
{
    return SubjectKeys::slugPart(value);
}

QString ArtworkEnsure::quoteFilter(const QString &value)
{
    return SubjectKeys::quoteFilter(value);
}

QString ArtworkEnsure::daySubjectKey(const QString &country, const QString &portName)
{
    return SubjectKeys::daySubjectKey(country, portName);
}

QString ArtworkEnsure::getUniqueID(const QString &occasionId)
{
    return SubjectKeys::getUniqueID(occasionId);
}

QString ArtworkEnsure::occasionSubjectKey(const QString &uniqueId)
{
    return SubjectKeys::occasionSubjectKey(uniqueId);
}

QString ArtworkEnsure::occasionSubjectKey(const QDate &date, const QString &start,
                                          const QString &label)
{
    return SubjectKeys::occasionSubjectKey(date, start, label);
}

QString ArtworkEnsure::startFromTime(const QString &time)
{
    return SubjectKeys::startFromTime(time);
}

void ArtworkEnsure::logStep(const QString &step, const QString &detail)
{
    if (m_host.log)
        m_host.log->write(step, detail);
}

QString ArtworkEnsure::textOf(const std::function<QString()> &read) const
{
    return read ? read() : QString();
}

void ArtworkEnsure::setLog(IPipelineLog *log)
{
    m_host.log = log;
}

ArtworkEnsure::ArtworkEnsure(Host host)
    : m_host(std::move(host))
{
}

void ArtworkEnsure::bindHost(Host host)
{
    m_host = std::move(host);
}

void ArtworkEnsure::bindJob(const Job &job)
{
    m_job = job;
    if (m_job.role.isEmpty())
        m_job.role = kPostcard;
    if (m_host.setSubjectKey)
        m_host.setSubjectKey(m_job.subjectKey);
    if (m_host.setSubjectId)
        m_host.setSubjectId(m_job.subjectId);
    if (m_host.setSubjectCollection)
        m_host.setSubjectCollection(m_job.collection);
    if (m_host.setRole)
        m_host.setRole(m_job.role);
    if (m_host.setScope && !m_job.scope.isEmpty())
        m_host.setScope(m_job.scope);
}

void ArtworkEnsure::adoptSubjectKey(const QString &key)
{
    if (key.trimmed().isEmpty())
        return;
    m_job.subjectKey = key;
    if (m_host.setSubjectKey)
        m_host.setSubjectKey(key);
}

void ArtworkEnsure::setPrimaryState(const QString &state)
{
    if (m_host.setState)
        m_host.setState(state);
    if (m_job.primary && m_host.notify)
        m_host.notify();
}

void ArtworkEnsure::setPrimaryError(const QString &error)
{
    if (m_host.setLastError)
        m_host.setLastError(error);
    if (m_job.primary && m_host.notify)
        m_host.notify();
}

void ArtworkEnsure::writeCacheUrl(const QString &key, const QString &fileUrl)
{
    if (m_host.putCacheUrl)
        m_host.putCacheUrl(key, fileUrl);
    if (m_host.notify)
        m_host.notify();
}

void ArtworkEnsure::finishChain()
{
    if (m_host.onFinished)
        m_host.onFinished();
}

QString ArtworkEnsure::ensure(const Job &job)
{
    bindJob(job);
    if (m_job.primary)
        endPoll();

    if (textOf(m_host.baseUrl).isEmpty() || !m_host.router
        || textOf(m_host.token).isEmpty()) {
        persistPending();
        finishChain();
        return m_job.subjectKey;
    }

    listArtworks([this](const ArtworkReply &arts) { onListResult(arts, false); });
    return m_job.subjectKey;
}

void ArtworkEnsure::tick()
{
    if (!m_polling)
        return;

    logStep(QStringLiteral("poll tick"), m_job.subjectKey);
    listArtworks([this](const ArtworkReply &arts) { onListResult(arts, true); });
}

void ArtworkEnsure::onListResult(const ArtworkReply &arts, bool fromPoll)
{
    logListResult(m_host.log, arts);
    if (arts.status == 0) {
        persistPending();
        if (fromPoll)
            endPoll();
        if (m_job.primary) {
            setPrimaryState(kOffline);
            setPrimaryError(arts.error);
        }
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        finishChain();
        return;
    }
    if (arts.status != 200) {
        persistPending();
        if (fromPoll)
            endPoll();
        if (m_job.primary) {
            setPrimaryState(kFailed);
            setPrimaryError(QStringLiteral("artwork lookup failed"));
        }
        logStep(QStringLiteral("fail"), QStringLiteral("artwork lookup failed"));
        finishChain();
        return;
    }

    QJsonObject live;
    QJsonObject inFlight;
    QJsonObject terminal;
    scanRows(itemsOf(arts), &live, &inFlight, fromPoll ? &terminal : nullptr);
    if (!live.isEmpty()) {
        logStep(QStringLiteral("skip-live"), m_job.subjectKey);
        applyLiveRow(live);
        return;
    }
    if (fromPoll) {
        if (inFlight.isEmpty() && !terminal.isEmpty()) {
            endPoll();
            if (m_job.primary) {
                setPrimaryState(kFailed);
                setPrimaryError(QStringLiteral("artwork failed"));
            }
            logStep(QStringLiteral("fail"), QStringLiteral("artwork failed"));
            finishChain();
            return;
        }
        const int interval = m_host.pollIntervalMs ? m_host.pollIntervalMs() : 5000;
        const int timeout = m_host.pollTimeoutMs ? m_host.pollTimeoutMs() : 900000;
        m_pollElapsedMs += interval;
        if (m_pollElapsedMs >= timeout) {
            endPoll();
            if (m_job.primary) {
                setPrimaryState(kFailed);
                setPrimaryError(QStringLiteral("poll timeout"));
            }
            logStep(QStringLiteral("fail"), QStringLiteral("poll timeout"));
            finishChain();
        }
        return;
    }
    if (!inFlight.isEmpty()) {
        if (m_job.allowPoll)
            beginPoll();
        else
            finishChain();
        return;
    }
    createRequested();
}

void ArtworkEnsure::listArtworks(std::function<void(ArtworkReply)> done)
{
    QUrlQuery artQuery;
    const QString role = m_job.role.isEmpty() ? kPostcard : m_job.role;
    const QString key = m_job.subjectKey.trimmed();
    const QString id = m_job.subjectId.trimmed();
    QString filter;
    if (!key.isEmpty() && !id.isEmpty()) {
        filter = QStringLiteral("(subject_key = ") + quoteFilter(key)
            + QStringLiteral(" || subject_id = ") + quoteFilter(id)
            + QStringLiteral(") && role = ") + quoteFilter(role);
    } else if (!key.isEmpty()) {
        filter = QStringLiteral("subject_key = ") + quoteFilter(key)
            + QStringLiteral(" && role = ") + quoteFilter(role);
    } else {
        filter = QStringLiteral("subject_id = ") + quoteFilter(id)
            + QStringLiteral(" && role = ") + quoteFilter(role);
    }
    artQuery.addQueryItem(QStringLiteral("filter"), filter);
    QUrl artUrl(textOf(m_host.baseUrl));
    artUrl.setPath(QStringLiteral("/api/collections/artworks/records"));
    artUrl.setQuery(artQuery);
    const QString token = textOf(m_host.token);
    m_host.router->get(artUrl, token, std::move(done));
}

void ArtworkEnsure::applyLiveRow(const QJsonObject &live)
{
    adoptSubjectKey(live.value(QStringLiteral("subject_key")).toString());
    if (m_job.primary)
        endPoll();

    const QString role = m_job.role.isEmpty() ? kPostcard : m_job.role;
    const QString cacheRoot = textOf(m_host.cacheRoot);
    if (!cacheRoot.isEmpty()) {
        ArtworkCache cache(cacheRoot);
        const QString sha = live.value(QStringLiteral("image_sha256")).toString();
        const QString fresh = cache.pathIfFresh(m_job.subjectKey, role, sha);
        if (!fresh.isEmpty()) {
            const QString fileUrl = ArtworkCache::fileUrl(fresh);
            writeCacheUrl(m_job.subjectKey, fileUrl);
            if (m_job.primary) {
                if (m_host.setCachedFileUrl)
                    m_host.setCachedFileUrl(fileUrl);
                setPrimaryState(kReady);
                logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(fresh));
                logStep(QStringLiteral("ready"), m_job.subjectKey + QLatin1Char(' ') + fileUrl);
                qInfo().noquote() << QStringLiteral("artwork-ready") << m_job.subjectKey
                                  << fileUrl;
            }
            finishChain();
            return;
        }
    }

    const QString file = imageName(live);
    const QString id = live.value(QStringLiteral("id")).toString();
    QUrl fileUrlReq(textOf(m_host.baseUrl));
    fileUrlReq.setPath(QStringLiteral("/api/files/artworks/") + id + QLatin1Char('/')
                       + file);
    QUrl tokenUrl(textOf(m_host.baseUrl));
    tokenUrl.setPath(QStringLiteral("/api/files/token"));
    const QString token = textOf(m_host.token);
    m_host.router->post(
        tokenUrl, token, QByteArrayLiteral("{}"),
        [this, live, fileUrlReq, token](const ArtworkReply &tokenReply) mutable {
            if (tokenReply.status == 200
                && !objectOf(tokenReply).value(QStringLiteral("token")).toString().isEmpty()) {
                const QString fileToken =
                    objectOf(tokenReply).value(QStringLiteral("token")).toString();
                QUrlQuery query(fileUrlReq.query());
                query.addQueryItem(QStringLiteral("token"), fileToken);
                fileUrlReq.setQuery(query);
                logStep(QStringLiteral("token"), QStringLiteral("ok"));
            } else {
                logStep(QStringLiteral("token"), QStringLiteral("fail"));
            }
            m_host.router->get(fileUrlReq, token, [this, live](const ArtworkReply &dl) {
                logStep(QStringLiteral("download"),
                        QStringLiteral("status=%1 bytes=%2")
                            .arg(dl.status)
                            .arg(dl.body.size()));
                if (dl.status == 0) {
                    if (m_job.primary) {
                        setPrimaryState(kOffline);
                        setPrimaryError(dl.error);
                    }
                    persistPending();
                    logStep(QStringLiteral("fail"), QStringLiteral("offline"));
                    finishChain();
                    return;
                }
                if (dl.status != 200 || dl.body.isEmpty()) {
                    if (m_job.primary) {
                        setPrimaryState(kFailed);
                        setPrimaryError(QStringLiteral("download failed"));
                    }
                    logStep(QStringLiteral("fail"), QStringLiteral("download failed"));
                    finishChain();
                    return;
                }
                QString fileUrl;
                const QString role = m_job.role.isEmpty() ? kPostcard : m_job.role;
                const QString downloadRoot = textOf(m_host.cacheRoot);
                if (!downloadRoot.isEmpty()) {
                    ArtworkCache cache(downloadRoot);
                    const QString path = cache.write(
                        m_job.subjectKey, role, dl.body,
                        live.value(QStringLiteral("image_sha256")).toString(),
                        live.value(QStringLiteral("id")).toString(),
                        live.value(QStringLiteral("width")).toInt(),
                        live.value(QStringLiteral("height")).toInt());
                    fileUrl = ArtworkCache::fileUrl(path);
                    if (!path.isEmpty())
                        logStep(QStringLiteral("cache write"),
                                QDir::toNativeSeparators(path));
                }
                writeCacheUrl(m_job.subjectKey, fileUrl);
                if (m_job.primary) {
                    if (m_host.setCachedFileUrl)
                        m_host.setCachedFileUrl(fileUrl);
                    setPrimaryState(kReady);
                }
                logStep(QStringLiteral("ready"),
                        m_job.subjectKey + QLatin1Char(' ') + fileUrl);
                qInfo().noquote() << QStringLiteral("artwork-ready") << m_job.subjectKey
                                  << fileUrl;
                finishChain();
            });
        });
}

void ArtworkEnsure::beginPoll()
{
    m_polling = true;
    m_pollElapsedMs = 0;
    if (m_job.primary)
        setPrimaryState(kRequesting);
}

void ArtworkEnsure::createRequested()
{
    if (m_job.primary)
        setPrimaryState(kRequesting);
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_job.scope);
    body.insert(QStringLiteral("created_by"), textOf(m_host.userId));
    body.insert(QStringLiteral("subject_collection"),
                m_job.collection.isEmpty() ? QStringLiteral("days") : m_job.collection);
    body.insert(QStringLiteral("subject_id"), m_job.subjectId);
    body.insert(QStringLiteral("role"), m_job.role.isEmpty() ? kPostcard : m_job.role);
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(textOf(m_host.baseUrl));
    createUrl.setPath(QStringLiteral("/api/collections/artworks/records"));
    const QString token = textOf(m_host.token);
    m_host.router->post(
        createUrl, token, QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this](const ArtworkReply &created) {
            logStep(QStringLiteral("POST requested"),
                    m_job.subjectKey + QLatin1Char(' ') + QString::number(created.status));

            if (created.status == 0) {
                persistPending();
                if (m_job.primary) {
                    setPrimaryState(kOffline);
                    setPrimaryError(created.error);
                }
                finishChain();
                return;
            }
            if (uniqueConflict(created)) {
                listArtworks([this](const ArtworkReply &again) {
                    if (again.status == 0) {
                        persistPending();
                        if (m_job.primary) {
                            setPrimaryState(kOffline);
                            setPrimaryError(again.error);
                        }
                        finishChain();
                        return;
                    }
                    if (again.status != 200) {
                        if (m_job.primary) {
                            setPrimaryState(kFailed);
                            setPrimaryError(QStringLiteral("artwork lookup failed"));
                        }
                        finishChain();
                        return;
                    }
                    QJsonObject live;
                    QJsonObject inFlight;
                    scanRows(itemsOf(again), &live, &inFlight, nullptr);
                    if (!live.isEmpty()) {
                        applyLiveRow(live);
                        return;
                    }
                    if (!inFlight.isEmpty()) {
                        if (m_job.allowPoll)
                            beginPoll();
                        else
                            finishChain();
                        return;
                    }
                    if (m_job.primary) {
                        setPrimaryState(kFailed);
                        setPrimaryError(QStringLiteral("create conflict"));
                    }
                    finishChain();
                });
                return;
            }
            if (created.status != 200 && created.status != 201) {
                persistPending();
                if (m_job.primary) {
                    setPrimaryState(kFailed);
                    setPrimaryError(QStringLiteral("create failed"));
                }
                finishChain();
                return;
            }
            adoptSubjectKey(objectOf(created).value(QStringLiteral("subject_key")).toString());
            if (m_job.allowPoll)
                beginPoll();
            else
                finishChain();
        });
}

void ArtworkEnsure::persistPending()
{
    const QString role = m_job.role.isEmpty() ? kPostcard : m_job.role;
    ArtworkCacheWriter::enqueuePending(textOf(m_host.cacheRoot), m_job.collection,
                                       m_job.subjectId, role, m_job.scope, m_job.subjectKey);
}

bool ArtworkEnsure::uniqueConflict(const ArtworkReply &reply)
{
    if (reply.status != 400)
        return false;
    return reply.body.contains("validation_not_unique");
}

bool ArtworkEnsure::isPolling() const
{
    return m_polling;
}

void ArtworkEnsure::endPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}
