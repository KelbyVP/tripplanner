#include "AssetChannel.h"
#include "MemoriesChannel.h"

#include "ReplyJson.h"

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

} // namespace

QString MemoriesChannel::memoryState() const
{
    return m_owner->m_memState;
}

QString MemoriesChannel::memoryLastError() const
{
    return m_owner->m_memError;
}

QVector<MemoryFetch> MemoriesChannel::memoryRows() const
{
    return m_owner->m_memRows;
}

void MemoriesChannel::finishMemories(const QString &state, const QString &error)
{
    m_owner->m_memInFlight = false;
    m_owner->m_memState = state;
    m_owner->m_memError = error;
    m_owner->notifyChanged();
}

void MemoriesChannel::ensureMemories()
{
    if (!m_owner->m_descriptor.memories.listUrl)
        return;
    const bool emailOk = m_owner->m_descriptor.memories.emailAllowed
        && m_owner->m_descriptor.memories.emailAllowed(m_owner->m_email);
    const bool hasPasswordIdentity = !m_owner->m_password.isEmpty() && emailOk;
    const bool hasBearerIdentity = m_owner->m_password.isEmpty()
        && (m_owner->m_seededBearer || !m_owner->m_token.isEmpty())
        && !m_owner->m_userId.isEmpty()
        && (m_owner->m_email.trimmed().isEmpty() || emailOk);
    if (m_owner->m_baseUrl.isEmpty() || (!hasPasswordIdentity && !hasBearerIdentity)) {
        m_owner->m_memRows.clear();
        m_owner->m_memItems.clear();
        finishMemories(kMemIdle, {});
        return;
    }
    if (m_owner->m_memInFlight)
        return;
    m_owner->m_memInFlight = true;
    m_owner->m_memDownloadAt = 0;
    m_owner->m_memState = kMemChecking;
    m_owner->m_memRows.clear();
    m_owner->m_memItems.clear();
    m_owner->notifyChanged();
    m_owner->authenticateThen(false, [this](bool ok) {
        if (!ok) {
            const QString state = m_owner->m_authOutcome == kMemOffline ? kMemOffline : kMemFailed;
            finishMemories(state, QStringLiteral("login failed"));
            return;
        }
        listMemories(1);
    });
}

void MemoriesChannel::refreshMemories()
{
    ensureMemories();
}

void MemoriesChannel::listMemories(int page)
{
    m_owner->m_memPage = page;
    m_owner->m_router.get(m_owner->m_descriptor.memories.listUrl(QUrl(m_owner->m_baseUrl), page, kMemPerPage), m_owner->m_token,
                 [this, page](const ArtworkReply &reply) {
                     if (reply.status == 0) {
                         finishMemories(kMemOffline, reply.error);
                         return;
                     }
                     if (reply.status != 200) {
                         finishMemories(kMemFailed, QStringLiteral("list failed"));
                         return;
                     }
                     const QJsonObject body = objectOf(reply);
                     const QJsonArray items = body.value(QStringLiteral("items")).toArray();
                     for (const QJsonValue &value : items) {
                         if (value.isObject())
                             m_owner->m_memItems.append(value.toObject());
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

void MemoriesChannel::downloadMemoryFiles()
{
    if (m_owner->m_memDownloadAt >= m_owner->m_memItems.size()) {
        finishMemories(m_owner->m_memRows.isEmpty() ? kMemEmpty : kMemReady, {});
        return;
    }
    const QJsonObject row = m_owner->m_memItems.at(m_owner->m_memDownloadAt);
    ++m_owner->m_memDownloadAt;
    CaptureRecord rec = m_owner->m_descriptor.memories.toRecord(row);
    if (rec.createdBy != m_owner->m_userId || rec.remoteId.isEmpty()) {
        downloadMemoryFiles();
        return;
    }
    const QString file = m_owner->m_descriptor.memories.mediaName(row);
    if (file.isEmpty()) {
        downloadMemoryFiles();
        return;
    }
    QUrl tokenUrl = m_owner->m_descriptor.memories.tokenUrl(QUrl(m_owner->m_baseUrl));
    QUrl fileUrl = m_owner->m_descriptor.memories.fileUrl(QUrl(m_owner->m_baseUrl), rec.remoteId, file);
    m_owner->m_router.post(tokenUrl, m_owner->m_token, QByteArrayLiteral("{}"),
                  [this, rec, fileUrl](const ArtworkReply &tokenReply) mutable {
                      QUrl req = fileUrl;
                      if (tokenReply.status == 200) {
                          const QString fileToken =
                              objectOf(tokenReply).value(QStringLiteral("token")).toString();
                          if (!fileToken.isEmpty()) {
                              QUrlQuery query(req.query());
                              query.addQueryItem(QStringLiteral("token"), fileToken);
                              req.setQuery(query);
                          }
                      }
                      m_owner->m_router.get(req, m_owner->m_token, [this, rec](const ArtworkReply &dl) {
                          if (dl.status == 200 && !dl.body.isEmpty()) {
                              MemoryFetch fetch;
                              fetch.record = rec;
                              fetch.bytes = dl.body;
                              m_owner->m_memRows.append(fetch);
                          }
                          downloadMemoryFiles();
                      });
                  });
}

void AssetChannel::ensureMemories() { m_memories.ensureMemories(); }
void AssetChannel::refreshMemories() { m_memories.refreshMemories(); }
QString AssetChannel::memoryState() const { return m_memories.memoryState(); }
QString AssetChannel::memoryLastError() const { return m_memories.memoryLastError(); }
QVector<MemoryFetch> AssetChannel::memoryRows() const { return m_memories.memoryRows(); }
