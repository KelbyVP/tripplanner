#include "SyncPushChannel.h"

#include "sync/WriteQueue.h"

#include <kvp/sync/queue.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {

/// The one route that merges (TDD 6.9): a model hook has no request body, and
/// a three-way merge needs the value the writer started from.
const QLatin1StringView kPushPath("/api/tp/sync/push");

} // namespace

SyncPushChannel::SyncPushChannel(IAssetTransport &transport,
                                 std::function<QString()> bearer)
    : m_router(transport)
    , m_bearer(std::move(bearer))
{
    m_router.setDeviceIdProvider([this]() {
        return m_queue ? m_queue->deviceId() : QString();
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

void SyncPushChannel::setSettledHook(std::function<void(QString)> hook)
{
    m_settled = std::move(hook);
}

QString SyncPushChannel::lastError() const
{
    // The attempt first: with no address or no token nothing was sent at all,
    // and that is the whole of what went wrong.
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
    const QString bearer = m_bearer ? m_bearer() : QString();
    if (bearer.isEmpty()) {
        // Not an error the writer made: the device has not signed in yet. The
        // envelopes stay, and the next flush after an auth sends them.
        m_flushError = QStringLiteral("not signed in yet; the writes are still here");
        return;
    }
    // This attempt has an address and a token, so whatever stopped the last one
    // is answered. What a collection's own answer said is not, and stays.
    m_flushError.clear();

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
        // Every non-200 is the same fact for the WRITE: it did not land. The
        // envelope stays queued and the next flush offers it again.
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
        // A 200 whose body says nothing is not "everything landed". Dropping
        // the envelope here would lose the write on a proxy's error page.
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
        // A collection the registry does not declare cannot have been sent from
        // here, so this is the store refusing - which is this device's disk, and
        // the caller's to see.
        trouble = settled.detail.isEmpty()
            ? QStringLiteral("this device could not record the server's answer")
            : settled.detail;
    }
    // This collection's own answer is the only thing that clears this
    // collection's reason. A sibling's clean answer says nothing about it.
    if (trouble.isEmpty())
        m_trouble.remove(collection);
    else
        m_trouble.insert(collection, trouble);

    // The server answered for this collection, so every row it named has moved
    // on - a new value, a new rev, or both. Whoever holds those rows re-reads
    // them; this class holds none.
    if (m_settled)
        m_settled(collection);
}
