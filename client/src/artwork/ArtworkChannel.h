#pragma once

#include "ArtworkEnsure.h"
#include "AssetReplyRouter.h"
#include "IAssetTransport.h"

#include <QDate>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <functional>

class ArtworkChannelSignals : public QObject
{
    Q_OBJECT
public:
    explicit ArtworkChannelSignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void changed();
};

/// Editor login, day lookup, then ArtworkEnsure for the postcard loop.
class ArtworkChannel
{
public:
    explicit ArtworkChannel(IAssetTransport &transport);
    IAssetTransport &transport() const;
    ArtworkChannelSignals *channelSignals() const;

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setPortTitle(const QString &title);
    void setVisibleDate(const QDate &date);
    void setCacheRoot(const QString &path);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);

    void ensurePostcard();
    void prefetchPostcard();
    /// Queue a unique postcard for one occasion. Offline POSTs are persisted.
    QString ensureOccasion(const QString &occasionId, const QString &dayId,
                           const QString &start, const QString &label,
                           const QString &scope);
    /// List the day's occasions on the server and ensure each one.
    void prefetchDayOccasions();
    /// Retry creates that were saved while the app or Dad2023 was unreachable.
    void retryPending();
    /// One poll step. Tests call this. A later stage can drive it from a timer.
    void tick();

    QString artworkState() const;
    bool isPolling() const;
    bool isBusy() const;
    QString cachedFileUrl() const;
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
    static QString getUniqueID(const QString &occasionId);
    static QString occasionSubjectKey(const QString &uniqueId);
    static QString occasionSubjectKey(const QString &dayId, const QString &start,
                                      const QString &label);

private:
    struct PendingJob {
        enum class Kind { Hero, PrefetchHero, Occasion, RetryPending, PrefetchOccasionList };
        Kind kind{Kind::Hero};
        QDate date;
        QString portTitle;
        QString occasionId;
        QString dayId;
        QString start;
        QString label;
        QString scope;
    };

    IAssetTransport &m_transport;
    AssetReplyRouter m_router;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_portTitle;
    QDate m_visibleDate;
    QString m_cacheRoot;
    int m_pollIntervalMs{5000};
    int m_pollTimeoutMs{900000};

    QString m_state;
    QString m_cachedFileUrl;
    QString m_lastError;
    QString m_token;
    QString m_country;
    QString m_placeName;
    QString m_dayId;
    QString m_dayScope;
    QString m_subjectKey;
    QString m_userId;
    QString m_subjectCollection;
    QString m_subjectId;
    QString m_role{QStringLiteral("postcard")};
    QHash<QString, QString> m_cachedByKey;
    QStringList m_dayOccasionKeys;
    QHash<QString, QString> m_dayOccasionKeyByLabel;
    ArtworkEnsure m_ensure;
    bool m_running{false};
    QVector<PendingJob> m_queue;
    PendingJob m_runningJob;
    QString m_runningOccasionLabel;
    mutable ArtworkChannelSignals m_channelSignals;

    QString m_scratchState;
    QString m_scratchError;
    QString m_scratchFileUrl;
    QString m_scratchSubjectKey;
    QString m_scratchSubjectId;
    QString m_scratchCollection;
    QString m_scratchRole;
    QString m_scratchScope;

    void notifyChanged();
    void resetPipeline();
    void pump();
    void finishChain();
    void startJob(const PendingJob &job);
    void startHero(const PendingJob &job);
    void startPrefetchHero(const PendingJob &job);
    void startOccasion(const PendingJob &job);
    void startPrefetchOccasionList(const PendingJob &job);
    void startRetryPending();
    void bindHeroHost();
    void bindPrefetchHost();
    void authenticateThen(bool affectHero, std::function<void(bool)> done);
    void lookupDayThen(std::function<void(bool)> done);
    void lookupDayFromJob(const PendingJob &job,
                          std::function<void(bool, QString, QString, QString, QString)> done);
    void onEnsureFinished();
};
