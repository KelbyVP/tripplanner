#include "AssetChannel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kMemIdle = QStringLiteral("idle");
const QString kMemChecking = QStringLiteral("checking");
const QString kMemReady = QStringLiteral("ready");
const QString kMemEmpty = QStringLiteral("empty");
const QString kMemOffline = QStringLiteral("offline");
const QString kMemFailed = QStringLiteral("failed");
const int kMemPerPage = 50;

QJsonObject memObjectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

} // namespace

QString AssetChannel::memoryState() const
{
    return m_memState;
}

QString AssetChannel::memoryLastError() const
{
    return m_memError;
}

QVector<MemoryFetch> AssetChannel::memoryRows() const
{
    return m_memRows;
}

void AssetChannel::finishMemories(const QString &state, const QString &error)
{
    m_memInFlight = false;
    m_memState = state;
    m_memError = error;
    notifyChanged();
}

void AssetChannel::ensureMemories()
{
    if (!m_descriptor.memories.listUrl)
        return;
    if (m_baseUrl.isEmpty() || m_password.isEmpty() || !m_descriptor.memories.emailAllowed
        || !m_descriptor.memories.emailAllowed(m_email)) {
        m_memRows.clear();
        m_memItems.clear();
        finishMemories(kMemIdle, {});
        return;
    }
    if (m_memInFlight)
        return;
    m_memInFlight = true;
    m_memDownloadAt = 0;
    m_memState = kMemChecking;
    m_memRows.clear();
    m_memItems.clear();
    notifyChanged();
    authenticateThen(false, [this](bool ok) {
        if (!ok) {
            const QString state = m_authOutcome == kMemOffline ? kMemOffline : kMemFailed;
            finishMemories(state, QStringLiteral("login failed"));
            return;
        }
        listMemories(1);
    });
}

void AssetChannel::refreshMemories()
{
    ensureMemories();
}

void AssetChannel::listMemories(int page)
{
    m_memPage = page;
    m_router.get(m_descriptor.memories.listUrl(QUrl(m_baseUrl), page, kMemPerPage), m_token,
                 [this, page](const ArtworkReply &reply) {
                     if (reply.status == 0) {
                         finishMemories(kMemOffline, reply.error);
                         return;
                     }
                     if (reply.status != 200) {
                         finishMemories(kMemFailed, QStringLiteral("list failed"));
                         return;
                     }
                     const QJsonObject body = memObjectOf(reply);
                     const QJsonArray items = body.value(QStringLiteral("items")).toArray();
                     for (const QJsonValue &value : items) {
                         if (value.isObject())
                             m_memItems.append(value.toObject());
                     }
                     const int reported = body.value(QStringLiteral("totalPages")).toInt(1);
                     const int totalPages = reported < 1 ? 1 : reported;
                     if (page < totalPages) {
                         listMemories(page + 1);
                         return;
                     }
                     downloadMemoryFiles();
                 });
}

void AssetChannel::downloadMemoryFiles()
{
    if (m_memDownloadAt >= m_memItems.size()) {
        finishMemories(m_memRows.isEmpty() ? kMemEmpty : kMemReady, {});
        return;
    }
    const QJsonObject row = m_memItems.at(m_memDownloadAt);
    ++m_memDownloadAt;
    CaptureRecord rec = m_descriptor.memories.toRecord(row);
    if (rec.createdBy != m_userId || rec.remoteId.isEmpty()) {
        downloadMemoryFiles();
        return;
    }
    const QString file = m_descriptor.memories.mediaName(row);
    if (file.isEmpty()) {
        downloadMemoryFiles();
        return;
    }
    QUrl tokenUrl = m_descriptor.memories.tokenUrl(QUrl(m_baseUrl));
    QUrl fileUrl = m_descriptor.memories.fileUrl(QUrl(m_baseUrl), rec.remoteId, file);
    m_router.post(tokenUrl, m_token, QByteArrayLiteral("{}"),
                  [this, rec, fileUrl](const ArtworkReply &tokenReply) mutable {
                      QUrl req = fileUrl;
                      if (tokenReply.status == 200) {
                          const QString fileToken =
                              memObjectOf(tokenReply).value(QStringLiteral("token")).toString();
                          if (!fileToken.isEmpty()) {
                              QUrlQuery query(req.query());
                              query.addQueryItem(QStringLiteral("token"), fileToken);
                              req.setQuery(query);
                          }
                      }
                      m_router.get(req, m_token, [this, rec](const ArtworkReply &dl) {
                          if (dl.status == 200 && !dl.body.isEmpty()) {
                              MemoryFetch fetch;
                              fetch.record = rec;
                              fetch.bytes = dl.body;
                              m_memRows.append(fetch);
                          }
                          downloadMemoryFiles();
                      });
                  });
}
