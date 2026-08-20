#pragma once

#ifndef TP_ASSET_CHANNEL_H_INCLUDED
#define TP_ASSET_CHANNEL_H_INCLUDED
#endif

#include "AssetReplyRouter.h"
#include "IAssetTransport.h"

#include <QDate>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>

struct SubjectRef {
    QString collection;  // "days" | "occasions"
    QString subjectId;
    QString subjectKey;
    QString role;
};

struct AssetRow {
    QString id;
    QString status;
    QString subjectKey;
    QString payload;      // image filename, or caption text
    QString imageSha256;  // artwork only
    int width = 0;
    int height = 0;
    bool hasPayload = false;
};

struct AssetJob {
    enum class Kind { Ensure, Prefetch, Occasion, RetryPending, PrefetchOccasionList };
    Kind kind{Kind::Ensure};
    bool primary = false;
    bool allowPoll = true;
    QDate date;
    QString portTitle;
    QString occasionId;
    QString dayId;
    QString start;
    QString label;
    QString scope;
    QString subjectId;
    QString subjectKey;
    QString role;
    QString collection; // subject collection: "days" | "occasions"
};

using FilterFn = std::function<QString(const SubjectRef &)>;
using KeyFn = std::function<QString(const AssetJob &)>;
using ProjectFn = std::function<QVector<AssetRow>(const QJsonArray &)>;
using LookupFn = std::function<QString(const AssetJob &)>; // days list filter; empty = skip lookup

struct CacheRef {
    QString root;
};

struct AssetDescriptor {
    QLatin1StringView name;         // "artwork" | "caption"
    QLatin1StringView collection;   // "artworks" | "captions"
    bool readOnly = false;
    FilterFn filter;
    KeyFn subjectKey;
    ProjectFn project;
    LookupFn lookup;                // inferred: day-row filter; not in the TDD struct
    CacheRef cache;                 // copied into the instance; setCacheRoot mutates the copy only
    int refreshMs = 5000;           // default; setPollIntervalMs mutates the instance only
    bool binaryPayload = false;
    bool emptyPayloadIsInFlight = false; // artwork true; caption false
    bool listsOccasionChildren = false;  // artwork true
    QLatin1StringView defaultRole;       // "postcard" | "hero"
};

class AssetChannelSignals : public QObject
{
    Q_OBJECT
public:
    explicit AssetChannelSignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void changed();
};

class AssetChannel
{
public:
    explicit AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor);
    AssetChannel(const AssetChannel &) = delete;
    AssetChannel &operator=(const AssetChannel &) = delete;
    IAssetTransport &transport() const;
    AssetChannelSignals *channelSignals() const;
    const AssetDescriptor &descriptor() const;

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setCacheRoot(const QString &path);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);

    /// Single enqueue entry. resetPipeline only if job.primary && kind==Ensure
    /// and the snapshot (date + portTitle + descriptor.name) differs.
    void ensure(const AssetJob &job);
    /// Forces primary=false, allowPoll=false, kind=Prefetch, then ensure(job).
    void prefetch(const AssetJob &job);

    QString ensureOccasion(const QString &occasionId, const QString &dayId,
                           const QString &start, const QString &label,
                           const QString &scope);
    void prefetchDayOccasions();
    void retryPending();
    void tick();

    QString state() const;
    QString cachedFileUrl() const;
    QString cachedText() const;
    QString cachedFileUrlFor(const QString &subjectKey) const;
    QString cachedFileUrlForOccasion(const QString &dayId, const QString &start,
                                     const QString &label) const;
    QString cachedFileUrlForDayOccasion(int index) const;
    QString lastError() const;
    QString password() const;
    QString token() const;
    QString country() const;
    QString placeName() const;
    QString dayId() const;
    QString dayScope() const;
    QString subjectKey() const;
    QString role() const;
    QString subjectCollection() const;
    bool isBusy() const;
    bool isPolling() const;

private:
    IAssetTransport &m_transport;
    AssetReplyRouter m_router;
    AssetDescriptor m_descriptor;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_cacheRoot;
    int m_pollIntervalMs{5000};
    int m_pollTimeoutMs{900000};

    QString m_state;
    QString m_cachedFileUrl;
    QString m_cachedText;
    QString m_lastError;
    QString m_token;
    QString m_userId;
    QString m_primaryCountry;
    QString m_primaryPlaceName;
    QString m_primaryDayId;
    QString m_primaryDayScope;
    QString m_primarySubjectKey;
    QString m_primaryRole;
    QString m_primaryCollection;
    QDate m_primaryDate;
    QString m_primaryPortTitle;
    QHash<QString, QString> m_cachedByKey;
    QStringList m_dayOccasionKeys;
    QHash<QString, QString> m_dayOccasionKeyByLabel;
    bool m_running{false};
    bool m_polling{false};
    int m_pollElapsedMs{0};
    QVector<AssetJob> m_queue;
    AssetJob m_runningJob;
    QString m_runningOccasionLabel;
    mutable AssetChannelSignals m_channelSignals;

    void notifyChanged();
    void resetPipeline();
    void pump();
    void finishChain();
    void onJobFinished();
    bool sameSnapshot(const AssetJob &job) const;
    bool snapshotInFlight() const;
    void startJob(AssetJob job);
    void startEnsure(AssetJob job);
    void startPrefetch(AssetJob job);
    void startOccasion(AssetJob job);
    void startPrefetchOccasionList(const AssetJob &job);
    void startRetryPending();
    void authenticateThen(bool affectPrimary, std::function<void(bool)> done);
    void lookupDays(const AssetJob &job, bool affectPrimary,
                    std::function<void(bool, AssetJob)> done);
    void runListCreate(AssetJob job);
    void listRecords(const AssetJob &job, std::function<void(ArtworkReply)> done);
    void onListResult(const ArtworkReply &reply, AssetJob job, bool fromPoll);
    void applyLiveRow(const AssetRow &live, AssetJob job);
    void applyBinary(const AssetRow &live, AssetJob job);
    void applyText(const AssetRow &live, AssetJob job);
    void beginPoll(const AssetJob &job);
    void endPoll();
    void createRequested(AssetJob job);
    void persistPending(const AssetJob &job);
    void adoptSubjectKey(AssetJob *job, const QString &key);
    void setPrimaryState(const AssetJob &job, const QString &state);
    void setPrimaryError(const AssetJob &job, const QString &error);
    void writeCacheUrl(const QString &key, const QString &fileUrl);
    void loadCachedText(const QString &subjectKey);
    void persistCachedText(const QString &subjectKey);
    QString defaultRole() const;
    QString collectionPath() const;
    QString nameWord() const;
    static bool uniqueConflict(const ArtworkReply &reply);
};

const AssetDescriptor &artworkDescriptor();
const AssetDescriptor &captionDescriptor();

#include "AssetDescriptors.h"
