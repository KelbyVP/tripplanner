#pragma once

#include "AssetDescriptor.h"
#include "ArtworkTransport.h"

#include <QByteArray>
#include <QDate>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

class AssetCache;
class QTimer;

/// One async engine. A descriptor is a value. No per-subject members.
/// One in-flight HTTP request at a time. One timer per polling job.
class AssetChannel : public QObject
{
    Q_OBJECT

public:
    explicit AssetChannel(IAssetTransport &transport, QObject *parent = nullptr);
    ~AssetChannel() override;

    IAssetTransport &transport() const;

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setPortTitle(const QString &title);
    void setVisibleDate(const QDate &date);
    void setCacheRoot(const QString &path);
    void setCaptionCacheRoot(const QString &path);
    void setTripId(const QString &id);
    void setReservation(const QString &reservation);
    void setLiveDateOverride(const QDate &date);
    void bindCache(QLatin1StringView name, AssetCache *cache);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);

    /// Starts a job and returns at once. The timer, not tick(), drives poll.
    void ensure(const AssetDescriptor &descriptor);
    void ensure(const AssetDescriptor &descriptor, const SubjectRef &subject);
    /// Forces a day-identity list. Drops a duplicate while that job is in flight.
    void refresh(const AssetDescriptor &descriptor);

    void ensurePostcard();
    void ensureHeroCaption();
    QString ensureOccasion(const QString &occasionId, const QString &dayId,
                           const QString &start, const QString &label,
                           const QString &scope);
    void prefetchDayOccasions();
    void retryPending();

    QString artworkState() const;
    QString captionState() const;
    QString identityState() const;
    QString identityText() const;
    QString identityError() const;
    bool isPolling() const;
    bool hasInFlightRequest() const;
    QString cachedFileUrl() const;
    QString cachedFileUrlFor(const QString &subjectKey) const;
    QString cachedFileUrlForOccasion(const QString &dayId, const QString &start,
                                     const QString &label) const;
    QString cachedFileUrlForDayOccasion(int index) const;
    QString cachedText() const;
    QString lastError() const;
    QString password() const;
    QString token() const;
    QString country() const;
    QString portName() const;
    QString dayId() const;
    QString dayScope() const;
    QString subjectKey() const;

    static QString getUniqueID(const QString &occasionId);
    static QString occasionSubjectKey(const QString &uniqueId);
    static QString occasionSubjectKey(const QString &dayId, const QString &start,
                                      const QString &label);

signals:
    void jobChanged();

private:
    enum class Phase {
        Idle,
        Auth,
        ResolveTrip,
        ListDays,
        ResolveDay,
        ResolveOccasion,
        List,
        FileToken,
        Download,
        Create,
        Relist,
        PollWait,
        PollList
    };

    struct Job {
        AssetDescriptor descriptor;
        SubjectRef subject;
        Phase phase = Phase::Idle;
        QString state;
        QString lastError;
        QString cachedFileUrl;
        QString cachedText;
        QString subjectKey;
        QString mapKey;
        bool keepPrimaryPoll = false;
        int pollElapsedMs = 0;
        QJsonObject liveRow;
        QJsonObject identityTrip;
        QJsonArray identityDays;
        int identityPage = 1;
        int identityTotalPages = 1;
        QTimer *timer = nullptr;
    };

    struct PendingHttp {
        QString jobKey;
        Phase phase = Phase::Idle;
        bool isPost = false;
        QUrl url;
        QString bearer;
        QByteArray json;
    };

    IAssetTransport &m_transport;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QDate m_visibleDate;
    QString m_cacheRoot;
    QString m_captionCacheRoot;
    QString m_tripId;
    QString m_reservation;
    QDate m_liveDateOverride;
    bool m_forceIdentity{false};
    int m_pollIntervalMs{5000};
    int m_pollTimeoutMs{900000};

    QString m_token;
    QString m_userId;
    QString m_country;
    QString m_portName;
    QString m_dayId;
    QString m_dayScope;
    QString m_primaryKey;
    QString m_captionKey;
    QString m_identityKey;
    QHash<QString, QString> m_cachedByKey;
    QHash<QString, QString> m_dayOccasionKeyByLabel;
    QStringList m_dayOccasionKeys;
    QHash<QString, AssetCache *> m_boundCaches;
    QHash<QString, AssetCache *> m_ownedCaches;
    QHash<QString, Job> m_jobs;
    QVector<PendingHttp> m_queue;
    bool m_awaitingReply{false};
    QString m_currentJobKey;
    Phase m_currentPhase = Phase::Idle;

    QString jobKeyFor(const AssetDescriptor &descriptor, const SubjectRef &subject) const;
    AssetCache *cacheFor(const AssetDescriptor &descriptor);
    void enqueueHttp(const QString &jobKey, Phase phase, bool isPost, const QUrl &url,
                     const QByteArray &json = QByteArray());
    void pump();
    void onTransportFinished(const ArtworkReply &reply);
    void startJob(Job &job);
    SubjectRef identitySubject(const AssetDescriptor &descriptor) const;
    void beginResolveTrip(Job &job);
    void handleResolveTrip(Job &job, const ArtworkReply &reply);
    void beginListDays(Job &job);
    void handleListDays(Job &job, const ArtworkReply &reply);
    void applyIdentity(Job &job);
    void handleAuth(Job &job, const ArtworkReply &reply);
    void handleResolveDay(Job &job, const ArtworkReply &reply);
    void handleResolveOccasion(Job &job, const ArtworkReply &reply);
    void handleList(Job &job, const ArtworkReply &reply, bool fromPoll);
    void handleFileToken(Job &job, const ArtworkReply &reply);
    void handleDownload(Job &job, const ArtworkReply &reply);
    void handleCreate(Job &job, const ArtworkReply &reply);
    void handleRelist(Job &job, const ArtworkReply &reply);
    void beginList(Job &job);
    void beginRelist(Job &job);
    void beginCreate(Job &job);
    void beginDownload(Job &job);
    void applyLive(Job &job, const AssetProjection &proj);
    void persistPending(const Job &job);
    void dropPending(const Job &job);
    void beginPoll(Job &job);
    void stopPoll(Job &job);
    void onPollTimeout(const QString &key);
    void failJob(Job &job, const QString &state, const QString &error);
    void emitChanged();
    QJsonObject objectOf(const ArtworkReply &reply) const;
    QJsonArray itemsOf(const ArtworkReply &reply) const;
    static bool uniqueConflict(const ArtworkReply &reply);
};
