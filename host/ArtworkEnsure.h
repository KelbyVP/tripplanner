#pragma once

#include "IAssetTransport.h"
#include "IPipelineLog.h"

#include <QDate>
#include <QString>
#include <functional>

class AssetReplyRouter;

/// Shared list / download / create / poll loop for one postcard subject.
/// Days (hero) and occasions both call ensure(); only a primary job
/// may change artworkState and cachedFileUrl.
class ArtworkEnsure
{
public:
    /// Callbacks, not pointers into the channel's members. The channel
    /// registers them; this machine never writes through a raw back-pointer.
    struct Host {
        IAssetTransport *transport = nullptr;
        AssetReplyRouter *router = nullptr;
        std::function<QString()> baseUrl;
        std::function<QString()> token;
        std::function<QString()> userId;
        std::function<QString()> cacheRoot;
        std::function<int()> pollIntervalMs;
        std::function<int()> pollTimeoutMs;
        std::function<void(const QString &key, const QString &fileUrl)> putCacheUrl;
        std::function<void(const QString &)> setCachedFileUrl;
        std::function<void(const QString &)> setState;
        std::function<void(const QString &)> setLastError;
        std::function<void(const QString &)> setSubjectKey;
        std::function<void(const QString &)> setSubjectId;
        std::function<void(const QString &)> setSubjectCollection;
        std::function<void(const QString &)> setRole;
        std::function<void(const QString &)> setScope;
        std::function<void()> notify;
        std::function<void()> onFinished;
        IPipelineLog *log = nullptr;
    };

    struct Job {
        QString collection;
        QString subjectId;
        QString subjectKey;
        QString role;
        QString scope;
        bool primary = false;
        bool allowPoll = true;
    };

    explicit ArtworkEnsure(Host host);
    void bindHost(Host host);
    void setLog(IPipelineLog *log);

    /// Returns the subject key used for this job (after any server adopt),
    /// even if a primary day poll is restored afterwards.
    QString ensure(const Job &job);
    void tick();
    bool isPolling() const;
    void endPoll();
    const Job &job() const { return m_job; }

    static QString slugPart(const QString &value);
    static QString quoteFilter(const QString &value);
    static QString daySubjectKey(const QString &country, const QString &portName);
    /// Record-id slug. Production occasion keys use the content overload.
    static QString getUniqueID(const QString &occasionId);
    static QString occasionSubjectKey(const QString &uniqueId);
    /// The content key, and the one production uses. It names the day's
    /// CALENDAR DATE, never its record id, because that is what the server
    /// stamps: ARTWORK_OF.occasions.subjectKey is ["date", "start", "label"]
    /// (host/pb_hooks/catalog.js). A QDate rather than a QString so a day id
    /// can no longer be handed to it by mistake - which is exactly how the two
    /// halves drifted a token apart and never matched. An invalid date yields
    /// an empty key, and an empty key asks for nothing (gap C40, client half).
    static QString occasionSubjectKey(const QDate &date, const QString &start,
                                      const QString &label);
    static QString startFromTime(const QString &time);
    static bool uniqueConflict(const ArtworkReply &reply);

private:
    Host m_host;
    Job m_job;
    bool m_polling{false};
    int m_pollElapsedMs{0};

    void logStep(const QString &step, const QString &detail = QString());
    QString textOf(const std::function<QString()> &read) const;
    void bindJob(const Job &job);
    void listArtworks(std::function<void(ArtworkReply)> done);
    void onListResult(const ArtworkReply &arts, bool fromPoll);
    void applyLiveRow(const QJsonObject &live);
    void beginPoll();
    void createRequested();
    void persistPending();
    void adoptSubjectKey(const QString &key);
    void setPrimaryState(const QString &state);
    void setPrimaryError(const QString &error);
    void writeCacheUrl(const QString &key, const QString &fileUrl);
    void finishChain();
};
