#pragma once

#include "ArtworkEnsure.h"
#include "AssetDescriptor.h"
#include "AssetReplyRouter.h"
#include "IAssetTransport.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <functional>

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
    AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor);
    IAssetTransport &transport() const;
    const AssetDescriptor &descriptor() const;
    AssetChannelSignals *channelSignals() const;
    AssetChannelSignals *captionSignals() const;

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setPortTitle(const QString &title);
    void setVisibleDate(const QDate &date);
    void setCacheRoot(const QString &path);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);

    // Brief 10 day identity. Inert unless the descriptor carries calendar ops.
    void setTripId(const QString &id);
    void setReservation(const QString &reservation);
    void setLiveDateOverride(const QDate &date);
    /// K25: first configured read. Ready with rows in hand makes no request.
    void ensureIdentity();
    /// Forces a list. A second call while one is in flight is dropped.
    void refresh();
    QString identityState() const;
    QString identityLastError() const;
    const DayIdentitySnapshot &identitySnapshot() const;
    /// True while the painted calendar came off the last-good file (K5).
    bool identityIsLastGood() const;

    // Brief 11 occasion diary. Inert unless the descriptor carries diary ops.
    /// The day the diary paints. A new day drops the rows of the old one, so
    /// yesterday's excursion can never appear under today's date (K5).
    /// `allAboard` is that day's `days.all_aboard`, the K10 discriminator; a
    /// change to it alone is a new day for this purpose, because it moves the
    /// red row.
    void setOccasionDay(const QDate &date, const QString &dayId, const QString &allAboard);
    /// K13: publish last-good, then start one list. Returns before the reply.
    /// One list per visible day; the K24 refresh timer owns the re-list.
    void ensureOccasions();
    /// K23: list one day that is NOT the visible one into the store. It never
    /// touches the painted rows, the state or the source, so a walk of the
    /// whole calendar cannot repaint - or blank - the day in front of the
    /// traveler. The repository owns the walk; this is one step of it.
    void prefetchOccasions(const QDate &date, const QString &dayId);
    /// K24: force a re-list of the visible day. The repository's timer is the
    /// only caller. A call while one list is in flight is dropped.
    void refreshOccasions();
    QVector<Occasion> occasionRows() const;
    /// idle | checking | ready | empty | offline | failed (K4).
    QString occasionState() const;
    /// none | lastGood | live | empty. The repository adds `fixture`.
    QString occasionSource() const;
    QString occasionLastError() const;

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
    void ensureHeroCaption();
    /// One poll step. ViewModel timers and tests call this.
    void tick();

    QString artworkState() const;
    QString captionState() const;
    bool isPolling() const;
    bool isBusy() const;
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
    QString role() const;
    QString subjectCollection() const;

private:
    IAssetTransport &m_transport;
    AssetReplyRouter m_router;
    AssetDescriptor m_descriptor;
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
    QString m_cachedText;
    QString m_lastError;
    QString m_token;
    QString m_country;
    QString m_portName;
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
    QString m_tripId;
    QString m_reservation;
    QDate m_liveDateOverride;
    QString m_identityState;
    QString m_identityError;
    QString m_authOutcome;
    DayIdentitySnapshot m_identity;
    QJsonObject m_identityTrip;
    QJsonArray m_identityItems;
    bool m_identityFromCache{false};
    bool m_identityInFlight{false};
    QDate m_occasionDate;
    QString m_occasionDayId;
    QString m_occasionAllAboard; // days.all_aboard, raw, for the K10 rule
    QVector<Occasion> m_occasionRows;
    QString m_occasionState;
    QString m_occasionSource;
    QString m_occasionError;
    /// Where the painted rows came from, for the observability line only. The
    /// chip reads m_occasionSource; these two answer different questions, and a
    /// flip onto a freshly prefetched day is `live` to the chip and `cache` here.
    QString m_occasionLogSource;
    /// K23 / K24: the dates this process has listed off the wire, and when. A
    /// day the prefetch just listed is not re-listed on the flip; the refresh
    /// timer is what retires an entry.
    QHash<QString, QDateTime> m_occasionListedAt;
    QSet<QString> m_occasionPrefetching;
    bool m_occasionInFlight{false};
    bool m_occasionAttempted{false};
    ArtworkEnsure m_ensure;
    bool m_running{false};
    QVector<AssetJob> m_queue;
    AssetJob m_runningJob;
    QString m_runningOccasionLabel;
    mutable AssetChannelSignals m_channelSignals;

    QString m_scratchState;
    QString m_scratchError;
    QString m_scratchFileUrl;
    QString m_scratchSubjectKey;
    QString m_scratchSubjectId;
    QString m_scratchCollection;
    QString m_scratchRole;
    QString m_scratchScope;
    bool m_polling{false};
    int m_pollElapsedMs{0};

    void notifyChanged();
    void startIdentity();
    void loadIdentityLastGood();
    void resolveIdentityTrip();
    void listIdentityDays(int page);
    void applyIdentity();
    void finishIdentity(const QString &state, const QString &error);
    QString occasionDateKey() const;
    void loadOccasionLastGood();
    /// True when this process listed that date less than one refresh interval
    /// ago, so the store already holds the server's current answer for it.
    bool occasionListIsFresh(const QString &dateKey) const;
    /// K24's interval, read off the descriptor rather than typed twice.
    int occasionRefreshMs() const;
    void listOccasions(const QString &dateKey, const QString &dayId);
    bool occasionRequestIsStale(const QString &dateKey, const QString &dayId);
    /// One place writes the store and stamps the date as freshly listed, so the
    /// visible list and the prefetch walk cannot record it differently.
    void storeOccasionList(const QString &dateKey, const QString &dayId,
                           const QJsonArray &items);
    void logOccasions(const QString &state) const;
    void finishOccasions(const QString &state, const QString &error);
    void resetPipeline();
    void pump();
    void finishChain();
    void startJob(const AssetJob &job);
    void startHero(const AssetJob &job);
    void startPrefetchHero(const AssetJob &job);
    void startOccasion(const AssetJob &job);
    void startPrefetchOccasionList(const AssetJob &job);
    void startRetryPending();
    void startCaption(const AssetJob &job);
    void bindHeroHost();
    void bindPrefetchHost();
    void authenticateThen(bool affectHero, std::function<void(bool)> done);
    void lookupDayThen(std::function<void(bool)> done);
    void lookupDayFromJob(const AssetJob &job,
                          std::function<void(bool, QString, QString, QString, QString)> done);
    void onEnsureFinished();
    void listCaptions(std::function<void(ArtworkReply)> done);
    void applyLiveCaption(const QJsonObject &live);
    void beginCaptionPoll();
    void endCaptionPoll();
    void createCaptionRequested();
    void loadCachedText();
    void persistCachedText();
    void tickCaption();
};
