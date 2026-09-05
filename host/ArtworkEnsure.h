#pragma once

#include "IAssetTransport.h"

#include <QDate>
#include <QHash>
#include <QJsonObject>
#include <QString>
#include <functional>

class AssetReplyRouter;

/// Shared list / download / create / poll loop for one postcard subject.
/// Days (hero) and occasions both call ensure(); only a primary job
/// may change artworkState and cachedFileUrl.
class ArtworkEnsure
{
public:
    struct Host {
        IAssetTransport *transport = nullptr;
        AssetReplyRouter *router = nullptr;
        QString *baseUrl = nullptr;
        QString *token = nullptr;
        QString *userId = nullptr;
        QString *cacheRoot = nullptr;
        int *pollIntervalMs = nullptr;
        int *pollTimeoutMs = nullptr;
        QHash<QString, QString> *cachedByKey = nullptr;
        QString *cachedFileUrl = nullptr;
        QString *state = nullptr;
        QString *lastError = nullptr;
        QString *subjectKey = nullptr;
        QString *subjectId = nullptr;
        QString *subjectCollection = nullptr;
        QString *role = nullptr;
        QString *scope = nullptr;
        std::function<void()> notify;
        std::function<void()> onFinished;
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
