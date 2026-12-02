#pragma once

#include "IClock.h"
#include "ArtworkEnsure.h"
#include "ArtworkJobQueue.h"
#include "AssetDescriptor.h"
#include "AssetLoginPool.h"
#include "AssetReplyRouter.h"
#include "GroupFeed.h"
#include "IAssetTransport.h"

#include <kvp/auth/session.h>

#include <QByteArray>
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
#include <memory>

struct MemoryFetch {
    CaptureRecord record;
    QByteArray bytes;
};

class IPipelineLog;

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
    /// Puts this channel's login in a pool the other channels of a session
    /// share, so one identity signs in once (defect D-16). Passing nullptr
    /// returns the channel to the private login it starts with.
    void setLoginPool(AssetLoginPool *pool);
    /// The pool this channel's login lives in - its own until a session
    /// puts it on a shared one.
    AssetLoginPool *loginPool() const;
    /// Non-owning. Writes from this channel and from its ensure machine.
    void setPipelineLog(IPipelineLog *log);
    /// Copies `clock.utcNow()`. The default is `systemClock()`.
    void setClock(const IClock &clock);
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

    // Brief 14 opt-in check-ins. Inert unless the descriptor carries group ops.
    /// K25's first leg. The Brief 10 snapshot already holds all three; when it
    /// does, no day is looked up at all.
    void setGroupIds(const QString &tripId, const QString &dayId, const QString &scope);
    /// K25's fallback key. Only read when the three ids above are not all set.
    void setGroupDate(const QDate &date);
    /// K16, K23, K25 in one step: gate the actor, resolve the ids, send whatever
    /// tap is pending, and list the feed. Returns before any reply.
    void ensureGroup();
    /// The 15 s tick. A denied actor and an unconfigured build both no-op, so a
    /// timer that keeps running reaches no host.
    void refreshGroup();
    GroupFeed groupFeed() const;
    /// unknown | allowed | denied (K16). The repository stops ticking on denied.
    QString groupActorState() const;
    /// Whether this build is POINTED at a server: group ops wired, and a host
    /// and password configured. K11 rung 2 turns on exactly this - a wired but
    /// unpointed channel is still a design fixture, so the repository reports
    /// "no feed" rather than "a channel that has not answered", and the
    /// authored look-lock rows survive.
    bool groupIsConfigured() const;
    /// groupIsConfigured() AND an actor the gate has not turned down. The
    /// repository asks before it starts its clock, because a timer that runs
    /// for the life of a look-lock process is a timer somebody later gives work.
    bool groupCanRun() const;
    /// K6, K25. Records one pending create and returns the immediate outcome:
    /// off | denied | no-day | queued. It never posts - the tick does, so three
    /// taps with no signal become one append carrying the newest verb.
    QString shareCheckin(const QString &status, bool hasSlack, int slackMinutes);
    /// "" | off | denied | no-day | queued | refused | sent (K25).
    QString shareOutcome() const;

    // Brief 17 packing. Inert unless the descriptor carries pack ops.
    /// Paint last-good then start auth, scopes and plans. Returns before any
    /// reply. There is no items call: D-1 moved item state onto the plan row.
    void ensurePack();
    bool packInFlight() const { return m_packInFlight; }
    QString packState() const;
    QString packLastError() const;
    QJsonArray packPlans() const;
    QJsonObject packItemStates() const;
    QString packTravelerId() const;
    void setPackTravelerId(const QString &travelerId);
    bool packCanEdit() const;
    bool packCanRead() const;
    /// The plan on screen: the traveler's, or the first one when that traveler
    /// has none. It is the WIRE row, so a writer reads its `id`, its `rev` and
    /// the value it is changing FROM off one object.
    QJsonObject selectedPackPlan() const;
    /// The item ids this plan includes. A tap on anything else is refused.
    QStringList packIncludeIds() const;
    /// D-1. Brief 17 K9's rules over the states ON SCREEN, answering with the
    /// whole new `packing_plans.item_states` map - or nothing at all when the
    /// tap is refused: not an editor, an item this plan does not include, an
    /// empty id, a `worn` or `to_buy` item, or a state it already holds.
    ///
    /// A decision, never a write. What reaches the server is the shared offline
    /// queue's business (`DayTripRepository::setPacked`), because a second
    /// writer-side queue beside that one is the shape this replaced.
    QJsonObject packTapStates(const QJsonObject &states, const QString &itemId,
                              bool packed) const;

    // Brief 18 memories. Inert unless the descriptor carries memories ops.
    /// Auth then GET list (paged) and file-token GET. Idle without traveler email.
    void ensureMemories();
    void refreshMemories();
    QString memoryState() const;
    QString memoryLastError() const;
    QVector<MemoryFetch> memoryRows() const;

    void ensurePostcard();
    void prefetchPostcard();
    /// Queue a unique postcard for one occasion. Offline POSTs are persisted.
    ///
    /// `dayId` names the day to LOOK the occasion up in; `date` is that same
    /// day's calendar date, and it is what the subject key is built from,
    /// because the server keys an occasion plate on the date and not on the id
    /// (gap C40). Both arrive from the caller rather than off the channel's
    /// visible day, so the id and the date it is paired with cannot drift.
    /// An invalid date asks for nothing.
    QString ensureOccasion(const QString &occasionId, const QString &dayId,
                           const QDate &date, const QString &start,
                           const QString &label, const QString &scope);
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
    QString cachedFileUrlForOccasion(const QDate &date, const QString &start,
                                     const QString &label) const;
    QString cachedFileUrlForDayOccasion(int index) const;
    QString cachedText() const;
    QString lastError() const;
    QString baseUrl() const { return m_baseUrl; }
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
    /// The one clock this class reads. `setClock` redirects it.
    QDateTime now() const;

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
    /// The bearer the request path reads. It MIRRORS m_session and is never the
    /// authority: `ArtworkEnsure::bindHost` takes a QString*, and the decision
    /// "is this still worth sending" belongs to the session, which knows the
    /// token's expiry. Cleared the moment the session stops answering yes.
    QString m_token;
    /// Where this channel's login lives. Defect D-16: seven channels each held
    /// their own session, so the five that share one traveler's credentials
    /// signed that traveler in five times on a cold start. A channel that
    /// nobody wired to a session-wide pool keeps m_ownLogins, which behaves
    /// exactly as the private session it replaces.
    ///
    /// TDD 01 Phase 5 step 5.2 stands unchanged inside the entry: password,
    /// because that is what this channel does - an env-configured service
    /// identity, not a person; app-spec 3.5 has no password anywhere a
    /// traveller can see, and naming the method means an invite-redeemed token
    /// becomes one more entry there rather than a silent widening.
    AssetLoginPool m_ownLogins;
    AssetLoginPool *m_logins{&m_ownLogins};
    IPipelineLog *m_log{nullptr};
    ArtworkJobQueue m_jobs;
    /// Which pipeline a waiting login continuation belongs to. `resetPipeline`
    /// bumps it, so a chain replaced while its login was in the air paints
    /// nothing when that login lands - the same "the pair travels with the
    /// callbacks" rule the occasion legs follow. Only the chain callers reset a
    /// pipeline, so an identity or diary continuation is never stale.
    int m_pipelineGeneration{0};
    /// Alive-marker for a continuation parked on a SHARED login.
    ///
    /// A waiter's callback used to sit in this channel's own router, which the
    /// destructor clears. On a pooled login it does not: the request belongs to
    /// whichever channel led, so a channel destroyed while it waits is still on
    /// the list that settle walks. The continuation holds a weak reference to
    /// this and does nothing once it expires - which happens when this member
    /// dies with the channel, so there is no destructor to remember to write.
    std::shared_ptr<int> m_alive{std::make_shared<int>(0)};
    QDateTime m_nowOverride;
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
    QJsonArray m_identitySegments; // K-12, the trip's legs for this refresh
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
    // Brief 14. The group half's whole state: the resolved ids, the actor
    // verdict, the listed feed, and the outcome of the last tap.
    QString m_groupTripId;
    QString m_groupDayId;
    QString m_groupScope;
    QDate m_groupDate;
    QString m_groupActor;
    bool m_groupListed{false};
    bool m_groupListedKnown{false};
    QJsonArray m_groupItems;
    bool m_groupInFlight{false};
    bool m_groupAttempted{false};
    bool m_groupLoaded{false};
    QString m_groupShareOutcome;
    QString m_packState{QStringLiteral("idle")};
    QString m_packError;
    QJsonArray m_packPlans;
    QString m_packTravelerId;
    bool m_packCanEdit{false};
    bool m_packCanRead{false};
    bool m_packInFlight{false};
    bool m_packLoaded{false};
    QString m_memState{QStringLiteral("idle")};
    QString m_memError;
    QVector<MemoryFetch> m_memRows;
    QVector<QJsonObject> m_memItems;
    int m_memPage{1};
    int m_memDownloadAt{0};
    bool m_memInFlight{false};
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
    /// Every slot the identity path will call, present. See the .cpp.
    bool identityOpsComplete() const;
    void loadIdentityLastGood();
    void resolveIdentityTrip();
    void listIdentityDays(int page);
    void listIdentitySegments(int page);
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
    /// K23. Read once per process, after auth: the store is keyed by the user
    /// id, and nothing knows that id until the login has come back.
    void loadGroupLastGood();
    /// K16 step 2, run once. A verdict already reached is not re-probed, so a
    /// denied login costs one request for the life of the process.
    void probeTravelerThen(std::function<void(bool)> done);
    /// K25. Snapshot ids first; the caption-style day list only if they are not
    /// all in hand. `false` means there is nothing legal to file against.
    void resolveGroupIdsThen(std::function<void(bool)> done);
    /// K6. Sends the one pending create, if there is one, before the list runs,
    /// so the feed the traveler sees already contains the tap they just made.
    void sendPendingCheckinThen(std::function<void()> done);
    void listGroup();
    bool groupIdsResolved() const;
    QString setShareOutcome(const QString &outcome);
    void finishGroup();
    void loadPackLastGood();
    void listPackScopes();
    void listPackPlans();
    void applyPackLive(const QJsonArray &plans);
    void persistPackLastGood();
    void finishPack(const QString &state, const QString &error);
    QJsonObject packCacheDoc() const;
    void listMemories(int page);
    void downloadMemoryFiles();
    void finishMemories(const QString &state, const QString &error);
    void logStep(const QString &step, const QString &detail = QString()) const;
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
    /// This channel's entry in whichever pool it is on. Never held across
    /// a turn of the event loop: the credentials can be re-set, and the
    /// entry that answers then is a different identity's.
    AssetLogin &loginState();
    /// The address the login is actually made with, defaulted the one place
    /// it was defaulted before - so the pool key and the POST body cannot
    /// name two different identities.
    QString loginEmail() const;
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
