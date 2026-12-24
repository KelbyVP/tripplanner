#include "SyncPushChannel.h"

#include "AssetAuthenticator.h"
#include "OnboardingService.h"
#include "sync/WriteQueue.h"

#include <kvp/sync/queue.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {

const QLatin1StringView kPushPath("/api/tp/sync/push");

} // namespace

SyncPushChannel::SyncPushChannel(IAssetTransport &transport,
                                 std::function<QString()> bearer)
    : m_router(transport)
    , m_bearer(std::move(bearer))
{
    m_router.setDeviceIdProvider([this]() {
        if (m_queue && !m_queue->deviceId().trimmed().isEmpty())
            return m_queue->deviceId();
        return OnboardingService::storedDeviceId();
    });
    m_router.setUnauthorizedRefreshHandler(
        [this](const QString &failedBearer,
               std::function<void(const QString &freshBearer)> done) {
            AssetAuthenticator::refreshBearer(
                m_router, m_baseUrl, failedBearer,
                [this, done = std::move(done)](const QString &newToken, const QString &,
                                               int status, const QString &) {
                    if (status == 200 && !newToken.isEmpty())
                        m_refreshedBearer = newToken;
                    if (done)
                        done(status == 200 ? newToken : QString());
                });
        });
}

void SyncPushChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url;
}

void SyncPushChannel::setDeviceId(const QString &deviceId)
{
    m_router.setDeviceId(deviceId);
}

void SyncPushChannel::setQueue(WriteQueue *queue)
{
    m_queue = queue;
}

void SyncPushChannel::setSettledHook(SettledHook hook)
{
    m_settledHooks.clear();
    if (hook)
        m_settledHooks.append(std::move(hook));
}

void SyncPushChannel::addSettledHook(SettledHook hook)
{
    if (hook)
        m_settledHooks.append(std::move(hook));
}

QString SyncPushChannel::lastError() const
{
    if (!m_flushError.isEmpty())
        return m_flushError;
    for (auto it = m_trouble.cbegin(); it != m_trouble.cend(); ++it) {
        if (!it.value().isEmpty())
            return it.value();
    }
    return QString();
}

void SyncPushChannel::flush()
{
    if (!m_queue)
        return;
    if (m_baseUrl.trimmed().isEmpty()) {
        m_flushError = QStringLiteral("no server address; the writes are still here");
        return;
    }
    QString bearer = !m_refreshedBearer.isEmpty()
        ? m_refreshedBearer
        : (m_bearer ? m_bearer() : QString());
    if (bearer.isEmpty()) {
        m_flushError = QStringLiteral("not signed in yet; the writes are still here");
        return;
    }
    m_flushError.clear();

    if (AssetAuthenticator::bearerNeedsRefresh(bearer)) {
        if (m_refreshingBearer)
            return;
        m_refreshingBearer = true;
        AssetAuthenticator::refreshBearer(
            m_router, m_baseUrl, bearer,
            [this](const QString &newToken, const QString &, int status, const QString &error) {
                m_refreshingBearer = false;
                if (status != 200 || newToken.isEmpty()) {
                    m_flushError = error.isEmpty()
                        ? QStringLiteral("token refresh failed; the writes are still here")
                        : error;
                    return;
                }
                m_refreshedBearer = newToken;
                sendCollections(newToken);
            });
        return;
    }

    sendCollections(bearer);
}

void SyncPushChannel::sendCollections(const QString &bearer)
{
    if (!m_queue)
        return;
    for (const QString &collection : m_queue->collections()) {
        if (m_inFlight.contains(collection))
            continue;
        const QVector<QJsonObject> rows = m_queue->outbound(collection);
        if (rows.isEmpty())
            continue;

        QJsonArray wire;
        for (const QJsonObject &row : rows)
            wire.append(row);
        QJsonObject body;
        body.insert(QStringLiteral("collection"), collection);
        body.insert(QStringLiteral("rows"), wire);

        QUrl url(m_baseUrl);
        url.setPath(QString(kPushPath));
        m_inFlight.insert(collection);
        m_router.post(url, bearer, QJsonDocument(body).toJson(QJsonDocument::Compact),
                      [this, collection](ArtworkReply reply) {
                          finish(collection, reply);
                      });
    }
}

void SyncPushChannel::finish(const QString &collection, const ArtworkReply &reply)
{
    m_inFlight.remove(collection);
    if (!m_queue)
        return;

    if (reply.status != 200) {
        m_trouble.insert(collection,
                         reply.error.isEmpty()
                             ? QStringLiteral("the server answered %1; the writes are still here")
                                   .arg(reply.status)
                             : reply.error);
        return;
    }

    const QJsonObject answer = QJsonDocument::fromJson(reply.body).object();
    const QVector<kvp::sync::PushResult> results =
        kvp::sync::ParsePushResponse(answer);
    if (results.isEmpty()) {
        m_trouble.insert(
            collection,
            QStringLiteral("the server's answer named no row; the writes are still here"));
        return;
    }

    QString trouble;
    for (const kvp::sync::PushResult &result : results) {
        const SettleResult settled = m_queue->settle(collection, result);
        if (settled.outcome == SettleOutcome::Settled)
            continue;
        trouble = settled.detail.isEmpty()
            ? QStringLiteral("this device could not record the server's answer")
            : settled.detail;
    }
    if (trouble.isEmpty())
        m_trouble.remove(collection);
    else
        m_trouble.insert(collection, trouble);

    const QVector<SettledHook> hooks = m_settledHooks;
    for (const SettledHook &hook : hooks) {
        if (hook)
            hook(collection);
    }
}
