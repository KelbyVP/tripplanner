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

} // namespace

void CaptionChannel::ensureHeroCaption()
{
    m_owner->m_core.resetPipeline();
    AssetJob job;
    job.kind = AssetJob::Kind::Primary;
    job.date = m_owner->m_visibleDate;
    m_owner->m_queue.append(job);
    m_owner->m_core.pump();
}

QString CaptionChannel::captionState() const
{
    return m_owner->m_state;
}

bool CaptionChannel::isPolling() const
{
    return m_owner->m_ensure.isPolling() || m_owner->m_polling;
}

QString CaptionChannel::cachedText() const
{
    return m_owner->m_cachedText;
}

void CaptionChannel::startCaption(const AssetJob &job)
{
    m_owner->m_visibleDate = job.date;
    if (!m_owner->m_visibleDate.isValid()) {
        m_owner->m_state = kIdle;
        m_owner->m_core.notifyChanged();
        m_owner->m_core.finishChain();
        return;
    }
    AssetJob keyJob = job;
    keyJob.date = m_owner->m_visibleDate;
    m_owner->m_subjectKey = m_owner->m_descriptor.subjectKey ? m_owner->m_descriptor.subjectKey(keyJob)
                                           : QStringLiteral("days:") + m_owner->m_visibleDate.toString(
                                                 QStringLiteral("yyyy-MM-dd"));
    if (m_owner->m_cachedText.isEmpty())
        loadCachedText();

    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty()) {
        m_owner->m_state = kIdle;
        m_owner->m_core.notifyChanged();
        m_owner->m_core.finishChain();
        return;
    }

    m_owner->m_state = kChecking;
    m_owner->m_core.notifyChanged();

    auto afterAuth = [this]() {
        const QString dateIso = m_owner->m_visibleDate.toString(QStringLiteral("yyyy-MM-dd"));
        QUrlQuery daysQuery;
        daysQuery.addQueryItem(QStringLiteral("filter"),
                               QStringLiteral("date ~ ") + ArtworkEnsure::quoteFilter(dateIso));
        daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
        QUrl daysUrl(m_owner->m_baseUrl);
        daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
        daysUrl.setQuery(daysQuery);
        m_owner->m_router.get(daysUrl, m_owner->m_token, [this](const ArtworkReply &days) {
            if (days.status == 0) {
                m_owner->m_state = kOffline;
                m_owner->m_lastError = days.error;
                m_owner->m_core.notifyChanged();
                m_owner->m_core.finishChain();
                return;
            }
            if (days.status != 200) {
                m_owner->m_state = kFailed;
                m_owner->m_lastError = QStringLiteral("day lookup failed");
                m_owner->m_core.notifyChanged();
                m_owner->m_core.finishChain();
                return;
            }
            const QJsonArray dayItems = itemsOf(days);
            if (dayItems.isEmpty()) {
                m_owner->m_state = kFailed;
                m_owner->m_lastError = QStringLiteral("no day");
                m_owner->m_core.notifyChanged();
                m_owner->m_core.finishChain();
                return;
            }
            const QJsonObject day = dayItems.at(0).toObject();
            m_owner->m_dayId = day.value(QStringLiteral("id")).toString();
            m_owner->m_dayScope = day.value(QStringLiteral("scope")).toString();

            listCaptions([this](const ArtworkReply &caps) {
                if (caps.status == 0) {
                    m_owner->m_state = kOffline;
                    m_owner->m_lastError = caps.error;
                    m_owner->m_core.notifyChanged();
                    m_owner->m_core.finishChain();
                    return;
                }
                if (caps.status != 200) {
                    m_owner->m_state = kFailed;
                    m_owner->m_lastError = QStringLiteral("caption lookup failed");
                    m_owner->m_core.notifyChanged();
                    m_owner->m_core.finishChain();
                    return;
                }
                const QJsonArray items = itemsOf(caps);
                const QJsonObject live = pickLiveCaption(items);
                if (!live.isEmpty()) {
                    applyLiveCaption(live);
                    m_owner->m_core.finishChain();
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
    // short-circuiting on `if (!m_owner->m_token.isEmpty())` and writing m_owner->m_token without
    // telling the session - so the day-fifteen expiry fix landed on the artwork
    // door and the caption door still resent a dead token forever. The copy is
    // why one of them could be fixed alone; authenticateThen is the one door now.
    m_owner->m_core.authenticateThen(true, [this, afterAuth](bool ok) {
        if (!ok) {
            m_owner->m_core.finishChain();
            return;
        }
        afterAuth();
    });
}

void CaptionChannel::loadCachedText()
{
    if (m_owner->m_subjectKey.isEmpty() || m_owner->m_cacheRoot.isEmpty() || !m_owner->m_descriptor.cache.load)
        return;
    const QString text = m_owner->m_descriptor.cache.load(m_owner->m_cacheRoot, m_owner->m_subjectKey);
    if (!text.isEmpty())
        m_owner->m_cachedText = text;
}

void CaptionChannel::persistCachedText()
{
    if (!m_owner->m_descriptor.cache.store)
        return;
    m_owner->m_descriptor.cache.store(m_owner->m_cacheRoot, m_owner->m_subjectKey, m_owner->m_cachedText);
}

void CaptionChannel::tickCaption()
{
    listCaptions([this](const ArtworkReply &caps) {
        if (caps.status == 0) {
            endCaptionPoll();
            m_owner->m_state = kOffline;
            m_owner->m_lastError = caps.error;
            m_owner->m_core.notifyChanged();
            m_owner->m_core.finishChain();
            return;
        }
        if (caps.status != 200) {
            endCaptionPoll();
            m_owner->m_state = kFailed;
            m_owner->m_lastError = QStringLiteral("caption lookup failed");
            m_owner->m_core.notifyChanged();
            m_owner->m_core.finishChain();
            return;
        }

        const QJsonArray items = itemsOf(caps);
        const QJsonObject live = pickLiveCaption(items);
        if (!live.isEmpty()) {
            applyLiveCaption(live);
            m_owner->m_core.finishChain();
            return;
        }
        QJsonObject inFlight;
        QJsonObject terminal;
        scanCaptionRows(items, nullptr, nullptr, &inFlight, &terminal);
        if (inFlight.isEmpty() && !terminal.isEmpty()) {
            endCaptionPoll();
            m_owner->m_state = kFailed;
            m_owner->m_lastError = QStringLiteral("caption failed");
            m_owner->m_core.notifyChanged();
            m_owner->m_core.finishChain();
            return;
        }

        m_owner->m_pollElapsedMs += m_owner->m_pollIntervalMs;
        if (m_owner->m_pollElapsedMs >= m_owner->m_pollTimeoutMs) {
            endCaptionPoll();
            m_owner->m_state = kFailed;
            m_owner->m_lastError = QStringLiteral("poll timeout");
            m_owner->m_core.notifyChanged();
            m_owner->m_core.finishChain();
        }
    });
}

void CaptionChannel::listCaptions(std::function<void(ArtworkReply)> done)
{
    AssetJob filterJob;
    filterJob.subjectKey = m_owner->m_subjectKey;
    filterJob.date = m_owner->m_visibleDate;
    const QString filter = m_owner->m_descriptor.filter
        ? m_owner->m_descriptor.filter(filterJob)
        : QStringLiteral("subject_key = ") + ArtworkEnsure::quoteFilter(m_owner->m_subjectKey);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"), filter);
    QUrl url(m_owner->m_baseUrl);
    url.setPath(collectionRecordsPath(m_owner->m_descriptor));
    url.setQuery(query);
    m_owner->m_router.get(url, m_owner->m_token, std::move(done));
}

void CaptionChannel::applyLiveCaption(const QJsonObject &live)
{
    endCaptionPoll();
    const QString text = m_owner->m_descriptor.project ? m_owner->m_descriptor.project(live)
                                              : captionRowText(live);
    if (text.isEmpty())
        return;
    m_owner->m_cachedText = text;
    persistCachedText();
    m_owner->m_state = kReady;
    m_owner->m_core.notifyChanged();
}

void CaptionChannel::beginCaptionPoll()
{
    m_owner->m_polling = true;
    m_owner->m_pollElapsedMs = 0;
    m_owner->m_state = kRequesting;
    m_owner->m_core.notifyChanged();
}

void CaptionChannel::endCaptionPoll()
{
    m_owner->m_polling = false;
    m_owner->m_pollElapsedMs = 0;
}

void CaptionChannel::createCaptionRequested()
{
    if (m_owner->m_descriptor.readOnly) {
        m_owner->m_state = kFailed;
        m_owner->m_lastError = QStringLiteral("create failed");
        m_owner->m_core.notifyChanged();
        m_owner->m_core.finishChain();
        return;
    }
    m_owner->m_state = kRequesting;
    m_owner->m_core.notifyChanged();
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_owner->m_dayScope);
    body.insert(QStringLiteral("created_by"), m_owner->m_userId);
    body.insert(QStringLiteral("subject_collection"), QStringLiteral("days"));
    body.insert(QStringLiteral("subject_id"), m_owner->m_dayId);
    body.insert(QStringLiteral("role"), QStringLiteral("hero"));
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(m_owner->m_baseUrl);
    createUrl.setPath(collectionRecordsPath(m_owner->m_descriptor));
    m_owner->m_router.post(
        createUrl, m_owner->m_token, QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this](const ArtworkReply &created) {
            if (created.status == 0) {
                m_owner->m_state = kOffline;
                m_owner->m_lastError = created.error;
                m_owner->m_core.notifyChanged();
                m_owner->m_core.finishChain();
                return;
            }
            if (ArtworkEnsure::uniqueConflict(created)) {
                listCaptions([this](const ArtworkReply &again) {
                    if (again.status == 0) {
                        m_owner->m_state = kOffline;
                        m_owner->m_lastError = again.error;
                        m_owner->m_core.notifyChanged();
                        m_owner->m_core.finishChain();
                        return;
                    }
                    if (again.status != 200) {
                        m_owner->m_state = kFailed;
                        m_owner->m_lastError = QStringLiteral("caption lookup failed");
                        m_owner->m_core.notifyChanged();
                        m_owner->m_core.finishChain();
                        return;
                    }
                    const QJsonObject live = pickLiveCaption(itemsOf(again));
                    if (!live.isEmpty()) {
                        applyLiveCaption(live);
                        m_owner->m_core.finishChain();
                        return;
                    }
                    QJsonObject inFlight;
                    scanCaptionRows(itemsOf(again), nullptr, nullptr, &inFlight, nullptr);
                    if (!inFlight.isEmpty()) {
                        beginCaptionPoll();
                        return;
                    }
                    m_owner->m_state = kFailed;
                    m_owner->m_lastError = QStringLiteral("create conflict");
                    m_owner->m_core.notifyChanged();
                    m_owner->m_core.finishChain();
                });
                return;
            }
            if (created.status != 200 && created.status != 201) {
                m_owner->m_state = kFailed;
                m_owner->m_lastError = QStringLiteral("create failed");
                m_owner->m_core.notifyChanged();
                m_owner->m_core.finishChain();
                return;
            }
            beginCaptionPoll();
        });
}

void AssetChannel::ensureHeroCaption()
{
    m_captions.ensureHeroCaption();
}
QString AssetChannel::captionState() const
{
    return m_captions.captionState();
}
bool AssetChannel::isPolling() const
{
    return m_captions.isPolling();
}
QString AssetChannel::cachedText() const
{
    return m_captions.cachedText();
}
