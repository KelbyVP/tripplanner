#include "AssetChannel.h"

#include "AssetLoginPool.h"

#include <memory>

#include "ArtworkCache.h"
#include "ArtworkPipelineLog.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kFailed = QStringLiteral("failed");
const QString kOffline = QStringLiteral("offline");
const QString kPostcard = QStringLiteral("postcard");
const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
// Brief 11 K4. `empty` is an answer, not a fault: the server said "no rows".
const QString kEmpty = QStringLiteral("empty");
const QString kNone = QStringLiteral("none");
const QString kLastGood = QStringLiteral("lastGood");
const QString kLive = QStringLiteral("live");
// Brief 11 observability vocabulary: where the painted rows came from, which is
// a different question from the K4 source the sync chip reads.
const QString kLogLive = QStringLiteral("live");
const QString kLogCache = QStringLiteral("cache");
const QString kLogIdle = QStringLiteral("idle");

QString captionRowText(const QJsonObject &row)
{
    return row.value(QStringLiteral("text")).toString().trimmed();
}

bool captionInFlight(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("requested")
        || status == QStringLiteral("generating")
        || status == QStringLiteral("review");
}

bool captionTerminal(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("failed")
        || status == QStringLiteral("rejected")
        || status == QStringLiteral("superseded");
}

void scanCaptionRows(const QJsonArray &items, QJsonObject *approved, QJsonObject *published,
                     QJsonObject *inFlight, QJsonObject *terminal)
{
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        const QString status = row.value(QStringLiteral("status")).toString();
        if (approved && approved->isEmpty() && status == QStringLiteral("approved")
            && !captionRowText(row).isEmpty()) {
            *approved = row;
        }
        if (published && published->isEmpty() && status == QStringLiteral("published")
            && !captionRowText(row).isEmpty()) {
            *published = row;
        }
        if (inFlight && inFlight->isEmpty() && captionInFlight(row))
            *inFlight = row;
        if (terminal && terminal->isEmpty() && captionTerminal(row))
            *terminal = row;
    }
}

QJsonObject pickLiveCaption(const QJsonArray &items)
{
    QJsonObject approved;
    QJsonObject published;
    scanCaptionRows(items, &approved, &published, nullptr, nullptr);
    if (!approved.isEmpty())
        return approved;
    return published;
}

QString collectionRecordsPath(const AssetDescriptor &descriptor)
{
    return QStringLiteral("/api/collections/") + QString(descriptor.collection)
        + QStringLiteral("/records");
}

QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

/// One page of a records-API list response, or nothing. The two identity walks
/// below - days, then segments - are the only pagers on this channel, and this
/// is the only place either of them learns the shape of a page.
///
/// They used to read `body.value("items").toArray()` and
/// `body.value("totalPages").toInt()` straight, and BOTH of those coercions
/// answer for a body that carries no such key: an empty array, and zero. So a
/// 200 that is not a list page at all - a proxy's sign-in page, a captive
/// portal, an error envelope, a body that is not even an object - read as "a
/// page with no rows, and there are no more pages". Nothing downstream can
/// tell that apart from the real thing, because both of those ARE legitimate
/// answers: a trip may genuinely list no legs, and a one-page answer genuinely
/// has no page two. The consequences differ only in how bad they are. On the
/// segment walk every vehicle name resolves to empty and is written over a
/// good last-good file. On the day walk a mid-walk page vanishes and the
/// calendar is written back SHORT - non-empty, so `applyIdentity`'s empty-days
/// guard never fires, and the days on the lost page are gone from the device.
///
/// The envelope is the only signal there is, so it is checked rather than
/// coerced: a page must carry an `items` array and a numeric `totalPages`.
/// This is deliberately not about the number of rows - an answered empty page
/// is a hit, and the walk goes on to project a trip that names no vehicle.
bool listPageOf(const ArtworkReply &reply, QJsonArray *items, int *totalPages)
{
    const QJsonObject body = objectOf(reply);
    const QJsonValue rows = body.value(QStringLiteral("items"));
    const QJsonValue pages = body.value(QStringLiteral("totalPages"));
    if (!rows.isArray() || !pages.isDouble())
        return false;
    *items = rows.toArray();
    *totalPages = pages.toInt();
    return true;
}

void logStep(const QString &step, const QString &detail = QString())
{
    ArtworkPipelineLog::instance().write(step, detail);
}

QJsonObject matchOccasion(const QJsonArray &items, const QString &start, const QString &label)
{
    if (!label.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString rowLabel = row.value(QStringLiteral("label")).toString();
            if (rowLabel.compare(label, Qt::CaseInsensitive) == 0
                || ArtworkEnsure::slugPart(rowLabel) == ArtworkEnsure::slugPart(label)) {
                return row;
            }
        }
        return {};
    }
    if (!start.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            if (row.value(QStringLiteral("start")).toString() == start)
                return row;
        }
    }
    return {};
}

void parsePortTitle(const QString &title, QString *portName, QString *country)
{
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        *portName = title.trimmed();
        country->clear();
    } else {
        *portName = title.left(comma).trimmed();
        *country = title.mid(comma + 1).trimmed();
    }
}

} // namespace

AssetChannel::AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor)
    : m_transport(transport)
    , m_router(transport)
    , m_descriptor(descriptor)
    , m_packState(QStringLiteral("idle"))
    , m_ensure({})
{
    if (m_descriptor.refreshMs > 0)
        m_pollIntervalMs = m_descriptor.refreshMs;
    bindHeroHost();
}

IAssetTransport &AssetChannel::transport() const
{
    return m_transport;
}

const AssetDescriptor &AssetChannel::descriptor() const
{
    return m_descriptor;
}

AssetChannelSignals *AssetChannel::channelSignals() const
{
    return &m_channelSignals;
}

AssetChannelSignals *AssetChannel::captionSignals() const
{
    return &m_channelSignals;
}

void AssetChannel::notifyChanged()
{
    if (m_runningJob.kind == AssetJob::Kind::Occasion
        && !m_runningOccasionLabel.isEmpty() && !m_subjectKey.isEmpty()) {
        m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(m_runningOccasionLabel),
                                       m_subjectKey);
        if (!m_dayOccasionKeys.contains(m_subjectKey))
            m_dayOccasionKeys.append(m_subjectKey);
    }
    emit m_channelSignals.changed();
}

void AssetChannel::bindHeroHost()
{
    m_ensure.bindHost({
        &m_transport,
        &m_router,
        &m_baseUrl,
        &m_token,
        &m_userId,
        &m_cacheRoot,
        &m_pollIntervalMs,
        &m_pollTimeoutMs,
        &m_cachedByKey,
        &m_cachedFileUrl,
        &m_state,
        &m_lastError,
        &m_subjectKey,
        &m_subjectId,
        &m_subjectCollection,
        &m_role,
        &m_dayScope,
        [this] { notifyChanged(); },
        [this] { onEnsureFinished(); },
    });
}

void AssetChannel::bindPrefetchHost()
{
    m_ensure.bindHost({
        &m_transport,
        &m_router,
        &m_baseUrl,
        &m_token,
        &m_userId,
        &m_cacheRoot,
        &m_pollIntervalMs,
        &m_pollTimeoutMs,
        &m_cachedByKey,
        &m_scratchFileUrl,
        &m_scratchState,
        &m_scratchError,
        &m_scratchSubjectKey,
        &m_scratchSubjectId,
        &m_scratchCollection,
        &m_scratchRole,
        &m_scratchScope,
        [this] { notifyChanged(); },
        [this] { onEnsureFinished(); },
    });
}

void AssetChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
}

void AssetChannel::setEmail(const QString &email)
{
    m_email = email.trimmed();
}

void AssetChannel::setPassword(const QString &password)
{
    m_password = password;
}

void AssetChannel::setLoginPool(AssetLoginPool *pool)
{
    m_logins = pool ? pool : &m_ownLogins;
}

AssetLoginPool *AssetChannel::loginPool() const
{
    return m_logins;
}

QString AssetChannel::loginEmail() const
{
    return m_email.isEmpty() ? QStringLiteral("artwork-client@tripplanner.local") : m_email;
}

AssetLogin &AssetChannel::loginState()
{
    return m_logins->loginFor(m_baseUrl, loginEmail(), m_password);
}

void AssetChannel::setNowForTest(const QDateTime &now)
{
    m_nowOverride = now;
}

QDateTime AssetChannel::now() const
{
    return m_nowOverride.isValid() ? m_nowOverride : QDateTime::currentDateTimeUtc();
}

void AssetChannel::setPortTitle(const QString &title)
{
    m_portTitle = title;
    parsePortTitle(title, &m_portName, &m_country);
}

void AssetChannel::setVisibleDate(const QDate &date)
{
    m_visibleDate = date;
}

void AssetChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
}

// ---------------------------------------------------------------------------
// Brief 10 day identity. The channel drives the descriptor's calendar ops; it
// holds no knowledge of trips or days beyond what those slots supply.
// ---------------------------------------------------------------------------

void AssetChannel::setTripId(const QString &id)
{
    m_tripId = id.trimmed();
}

void AssetChannel::setReservation(const QString &reservation)
{
    m_reservation = reservation.trimmed();
}

void AssetChannel::setLiveDateOverride(const QDate &date)
{
    m_liveDateOverride = date;
}

QString AssetChannel::identityState() const
{
    return m_identityState.isEmpty() ? kIdle : m_identityState;
}

QString AssetChannel::identityLastError() const
{
    return m_identityError;
}

const DayIdentitySnapshot &AssetChannel::identitySnapshot() const
{
    return m_identity;
}

bool AssetChannel::identityIsLastGood() const
{
    return m_identityFromCache;
}

/// All-or-nothing. The identity path is gated on `listUrl` alone below, which
/// was safe while these ops were written by hand as a full set or as an empty
/// one. K-12 added an eighth slot, and a descriptor that fills seven of eight
/// reaches a null function pointer at the moment the request is made - a crash
/// that names neither the descriptor nor the slot, and only on the path that
/// happens to run first. The contract is stated once, here, and a half-wired
/// descriptor fails by name instead.
///
/// The static_assert is the half that cannot rot: adding a ninth slot changes
/// the size of the struct and stops this file compiling until the new slot is
/// named below. A hand-written census with no such pin is exactly what
/// `descriptorIsAValueNotAChannelClass` was when K-12 landed - it still listed
/// seven.
bool AssetChannel::identityOpsComplete() const
{
    const AssetIdentityOps &ops = m_descriptor.identity;
    static_assert(sizeof(AssetIdentityOps) == 8 * sizeof(void (*)()),
                  "AssetIdentityOps gained or lost a slot: name it here too");
    return ops.tripByIdUrl && ops.tripListUrl && ops.listUrl && ops.segmentListUrl
        && ops.pickTrip && ops.projectAll && ops.cacheRead && ops.cacheWrite;
}

void AssetChannel::ensureIdentity()
{
    if (!m_descriptor.identity.listUrl)
        return; // artwork and caption carry no calendar
    if (!identityOpsComplete()) {
        finishIdentity(kFailed, QStringLiteral("identity ops incomplete"));
        return;
    }
    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_identityState = kIdle; // K6: an idle process never reads the file
        return;
    }
    if (m_identityState == kReady && !m_identity.days.isEmpty())
        return; // K25 ready skip: a pager swipe starts no request
    startIdentity();
}

void AssetChannel::refresh()
{
    if (!m_descriptor.identity.listUrl)
        return;
    if (!identityOpsComplete()) {
        finishIdentity(kFailed, QStringLiteral("identity ops incomplete"));
        return;
    }
    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_identityState = kIdle;
        return;
    }
    startIdentity();
}

void AssetChannel::startIdentity()
{
    if (m_identityInFlight)
        return; // a second refresh while one is in flight is dropped
    m_identityInFlight = true;
    m_identityTrip = QJsonObject();
    m_identityItems = QJsonArray();
    m_identitySegments = QJsonArray();
    loadIdentityLastGood(); // the cache paints before any request is made
    m_identityState = kChecking;
    notifyChanged();
    authenticateThen(false, [this](bool ok) {
        if (!ok) {
            finishIdentity(m_authOutcome, QStringLiteral("login failed"));
            return;
        }
        resolveIdentityTrip();
    });
}

void AssetChannel::loadIdentityLastGood()
{
    if (!m_identity.days.isEmpty())
        return; // memory already paints a calendar; do not re-read the file
    DayIdentitySnapshot cached;
    if (!m_descriptor.identity.cacheRead(m_cacheRoot, &cached))
        return;
    if (m_liveDateOverride.isValid())
        cached.liveDate = m_liveDateOverride; // K8: the override still wins
    m_identity = cached;
    m_identityFromCache = true;
}

void AssetChannel::resolveIdentityTrip()
{
    const QUrl base(m_baseUrl);
    if (!m_tripId.isEmpty()) {
        m_router.get(m_descriptor.identity.tripByIdUrl(base, m_tripId), m_token,
                     [this](const ArtworkReply &reply) {
                         const QJsonObject record = objectOf(reply);
                         if (reply.status != 200
                             || record.value(QStringLiteral("id")).toString().isEmpty()) {
                             // K9: a trip-id miss never lists days.
                             finishIdentity(reply.status == 0 ? kOffline : kFailed,
                                            QStringLiteral("trip lookup failed"));
                             return;
                         }
                         m_identityTrip = record;
                         listIdentityDays(1);
                     });
        return;
    }
    m_router.get(m_descriptor.identity.tripListUrl(base), m_token,
                 [this](const ArtworkReply &reply) {
                     if (reply.status != 200) {
                         finishIdentity(reply.status == 0 ? kOffline : kFailed,
                                        QStringLiteral("trip lookup failed"));
                         return;
                     }
                     const QJsonObject picked = m_descriptor.identity.pickTrip(
                         itemsOf(reply), m_reservation);
                     if (picked.isEmpty()) {
                         finishIdentity(kFailed, QStringLiteral("no trip"));
                         return;
                     }
                     m_identityTrip = picked;
                     listIdentityDays(1);
                 });
}

void AssetChannel::listIdentityDays(int page)
{
    const QUrl url = m_descriptor.identity.listUrl(
        QUrl(m_baseUrl), m_identityTrip.value(QStringLiteral("id")).toString(), page);
    m_router.get(url, m_token, [this, page](const ArtworkReply &reply) {
        if (reply.status != 200) {
            finishIdentity(reply.status == 0 ? kOffline : kFailed,
                           QStringLiteral("day list failed"));
            return;
        }
        QJsonArray items;
        int totalPages = 0;
        if (!listPageOf(reply, &items, &totalPages)) {
            // A 200 that is not a list page. Read by coercion it was a page
            // with no rows and no page after it, so a walk that lost its
            // second page still wrote a half calendar over the good file.
            finishIdentity(kFailed, QStringLiteral("day list failed"));
            return;
        }
        for (const QJsonValue &item : items)
            m_identityItems.append(item);
        if (page < totalPages) {
            listIdentityDays(page + 1);
            return;
        }
        listIdentitySegments(1);
    });
}

/// K-12. The trip's legs, after its days and before the projection. A failure
/// here fails the whole refresh exactly as a day-list failure does: degrading to
/// "no segments" would resolve every vehicle name to empty and then write that
/// over a good last-good file, which is the blanking `applyIdentity`'s
/// empty-days guard exists to stop.
void AssetChannel::listIdentitySegments(int page)
{
    const QUrl url = m_descriptor.identity.segmentListUrl(
        QUrl(m_baseUrl), m_identityTrip.value(QStringLiteral("id")).toString(), page);
    m_router.get(url, m_token, [this, page](const ArtworkReply &reply) {
        if (reply.status != 200) {
            finishIdentity(reply.status == 0 ? kOffline : kFailed,
                           QStringLiteral("segment list failed"));
            return;
        }
        QJsonArray items;
        int totalPages = 0;
        if (!listPageOf(reply, &items, &totalPages)) {
            // An EMPTY page is a hit - a trip may list no legs at all. What is
            // refused here is a body that is not a page: read by coercion it
            // is indistinguishable from that empty answer, and it would blank
            // every vehicle name and write the blank over a good file.
            finishIdentity(kFailed, QStringLiteral("segment list failed"));
            return;
        }
        for (const QJsonValue &item : items)
            m_identitySegments.append(item);
        if (page < totalPages) {
            listIdentitySegments(page + 1);
            return;
        }
        applyIdentity();
    });
}

void AssetChannel::applyIdentity()
{
    const DayIdentitySnapshot next = m_descriptor.identity.projectAll(
        m_identityTrip, m_identityItems, m_identitySegments, m_liveDateOverride);
    if (next.days.isEmpty()) {
        // A 200 that carries no usable day never overwrites last-good (K5).
        finishIdentity(kFailed, QStringLiteral("empty days"));
        return;
    }
    m_identity = next;
    m_identityFromCache = false;
    m_descriptor.identity.cacheWrite(m_cacheRoot, next);
    finishIdentity(kReady, QString());
}

void AssetChannel::finishIdentity(const QString &state, const QString &error)
{
    m_identityInFlight = false;
    m_identityTrip = QJsonObject();
    m_identityItems = QJsonArray();
    m_identitySegments = QJsonArray();
    m_identityState = state;
    m_identityError = error;
    logStep(QStringLiteral("day-identity"),
            state + QLatin1Char(' ') + QString::number(m_identity.days.size()));
    notifyChanged();
}

// ---------------------------------------------------------------------------
// Brief 11 occasion diary. The channel drives the descriptor's diary ops; it
// holds no knowledge of dress codes, sort order, or which row is red.
// ---------------------------------------------------------------------------

void AssetChannel::setOccasionDay(const QDate &date, const QString &dayId,
                                  const QString &allAboard)
{
    const QString trimmed = dayId.trimmed();
    const QString aboard = allAboard.trimmed();
    // all_aboard joins the identity of the painted day: a curator who corrects
    // it moves the red row, and dropping that here would leave the diary
    // pointing at the wrong transit row until the day changed (K10).
    if (m_occasionDate == date && m_occasionDayId == trimmed
        && m_occasionAllAboard == aboard)
        return;
    m_occasionDate = date;
    m_occasionDayId = trimmed;
    m_occasionAllAboard = aboard;
    // K5 / Brief 10 K14: a new day starts from nothing painted. Yesterday's
    // rows must never be shown under today's date while the list is in flight.
    m_occasionRows.clear();
    m_occasionSource = kNone;
    m_occasionState = kIdle;
    m_occasionError.clear();
    m_occasionAttempted = false;
}

QVector<Occasion> AssetChannel::occasionRows() const
{
    return m_occasionRows;
}

QString AssetChannel::occasionState() const
{
    return m_occasionState.isEmpty() ? kIdle : m_occasionState;
}

QString AssetChannel::occasionSource() const
{
    return m_occasionSource.isEmpty() ? kNone : m_occasionSource;
}

QString AssetChannel::occasionLastError() const
{
    return m_occasionError;
}

QString AssetChannel::occasionDateKey() const
{
    return m_occasionDate.toString(QStringLiteral("yyyy-MM-dd"));
}

void AssetChannel::ensureOccasions()
{
    if (!m_descriptor.occasions.listUrl)
        return; // artwork, caption and day identity carry no diary
    if (!m_occasionDate.isValid() || m_baseUrl.isEmpty() || m_password.isEmpty()
        || m_occasionDayId.isEmpty()) {
        // Idle, an unusable date, and a missing day id all end the same way:
        // no request, no file read (K13), and no row painted from another day.
        // K8 deletes the date lookup that used to stand in for the day id.
        m_occasionRows.clear();
        m_occasionSource = kNone;
        m_occasionState = kIdle;
        m_occasionLogSource = kLogIdle;
        logOccasions(kIdle);
        return;
    }
    if (m_occasionAttempted || m_occasionInFlight)
        return; // K24: a repaint is not a re-list; the timer owns that
    m_occasionError.clear();
    m_occasionLogSource = kLogIdle;
    if (occasionListIsFresh(occasionDateKey())) {
        // K23 paying off: the prefetch (or an earlier visit) listed this day off
        // the wire moments ago, and the K24 interval has not run out. The store
        // holds the server's current answer, so the flip paints from it and
        // issues no second GET for a day already listed in this process.
        QJsonArray items;
        if (m_descriptor.occasions.cacheRead(m_cacheRoot, occasionDateKey(),
                                             m_occasionDayId, &items)) {
            m_occasionRows = m_descriptor.occasions.map(items, m_occasionDayId, m_occasionAllAboard);
            // Those rows came off the wire, so the chip stays silent (K4): this
            // is not the stale last-good of a failed read.
            m_occasionSource = items.isEmpty() ? kEmpty : kLive;
            m_occasionLogSource = kLogCache;
            m_occasionAttempted = true;
            finishOccasions(items.isEmpty() ? kEmpty : kReady, QString());
            return;
        }
    }
    m_occasionAttempted = true;
    m_occasionInFlight = true;
    loadOccasionLastGood(); // the cache paints before any request is made
    m_occasionState = kChecking;
    notifyChanged();
    // The day this request belongs to, captured at the moment it is issued.
    // Nothing cancels a request when the day flips, so the pair travels with
    // the callbacks and every leg checks it before it touches shared state.
    const QString dateKey = occasionDateKey();
    const QString dayId = m_occasionDayId;
    authenticateThen(false, [this, dateKey, dayId](bool ok) {
        if (occasionRequestIsStale(dateKey, dayId))
            return;
        if (!ok) {
            // K4 case 1: the painted rows stay, and the chip says why.
            finishOccasions(m_authOutcome, QStringLiteral("login failed"));
            return;
        }
        listOccasions(dateKey, dayId);
    });
}

void AssetChannel::loadOccasionLastGood()
{
    // The diary ops arrive as one set, and ensureOccasions has already checked
    // listUrl, so the store is here too. Same all-or-nothing rule the identity
    // path follows.
    QJsonArray items;
    if (!m_descriptor.occasions.cacheRead(m_cacheRoot, occasionDateKey(), m_occasionDayId,
                                          &items))
        return;
    // K16: the store holds raw server rows, so every load remaps them.
    m_occasionRows = m_descriptor.occasions.map(items, m_occasionDayId, m_occasionAllAboard);
    m_occasionSource = kLastGood;
    m_occasionLogSource = kLogCache;
}

bool AssetChannel::occasionListIsFresh(const QString &dateKey) const
{
    const QDateTime listedAt = m_occasionListedAt.value(dateKey);
    if (!listedAt.isValid())
        return false;
    return listedAt.msecsTo(QDateTime::currentDateTimeUtc()) < occasionRefreshMs();
}

int AssetChannel::occasionRefreshMs() const
{
    // K24 lives on the descriptor, so the interval and the freshness window are
    // one number rather than two that can drift apart.
    return m_descriptor.refreshMs > 0 ? m_descriptor.refreshMs : 60000;
}

/// True when the day moved on while this request was in flight, in which case
/// the caller must touch nothing.
///
/// setOccasionDay clears the painted rows and cancels nothing, and
/// ensureOccasions for the NEW day early-returns on the in-flight flag - so an
/// unguarded reply for the old day would be stored under the new day's date
/// key, mapped with the new day's id stamped over every row, judged against the
/// new day's all-aboard, and left in last-good.json as the new day's answer
/// across restarts. Releasing the flag and re-driving ensure here is what
/// actually fetches the day the user is now looking at: it was refused its own
/// request, and nothing else would ask again until the K24 timer came round.
bool AssetChannel::occasionRequestIsStale(const QString &dateKey, const QString &dayId)
{
    if (dateKey == occasionDateKey() && dayId == m_occasionDayId)
        return false;
    m_occasionInFlight = false;
    ensureOccasions();
    return true;
}

void AssetChannel::listOccasions(const QString &dateKey, const QString &dayId)
{
    const QUrl url = m_descriptor.occasions.listUrl(QUrl(m_baseUrl), dayId);
    m_router.get(url, m_token, [this, dateKey, dayId](const ArtworkReply &reply) {
        if (reply.status != 200) {
            if (occasionRequestIsStale(dateKey, dayId))
                return;
            // K4 case 1 again, on the list leg. Rows and source are untouched.
            finishOccasions(reply.status == 0 ? kOffline : kFailed,
                            QStringLiteral("occasion list failed"));
            return;
        }
        const QJsonArray items = itemsOf(reply);
        // Stored under the date that was ASKED for, whether or not the visible
        // day has moved: these rows are that day's truth either way, so its
        // next visit is a cache hit rather than a second GET.
        storeOccasionList(dateKey, dayId, items);
        if (occasionRequestIsStale(dateKey, dayId))
            return;
        m_occasionRows = m_descriptor.occasions.map(items, m_occasionDayId, m_occasionAllAboard);
        // K4 case 2: a 200 with no items is the server saying "no rows". The
        // cached rows for that date go with it, so a cancelled excursion
        // leaves the phone instead of painting for ever.
        m_occasionSource = items.isEmpty() ? kEmpty : kLive;
        m_occasionLogSource = kLogLive;
        finishOccasions(items.isEmpty() ? kEmpty : kReady, QString());
    });
}

void AssetChannel::storeOccasionList(const QString &dateKey, const QString &dayId,
                                     const QJsonArray &items)
{
    m_descriptor.occasions.cacheWrite(m_cacheRoot, dateKey, dayId, items);
    m_occasionListedAt.insert(dateKey, QDateTime::currentDateTimeUtc());
}

void AssetChannel::prefetchOccasions(const QDate &date, const QString &dayId)
{
    if (!m_descriptor.occasions.listUrl)
        return; // artwork, caption and day identity carry no diary
    const QString id = dayId.trimmed();
    if (!date.isValid() || id.isEmpty())
        return; // K8 on this leg too: no day id, no request
    if (m_baseUrl.isEmpty() || m_password.isEmpty())
        return; // K13: an idle process reaches no host and opens no store
    const QString key = date.toString(QStringLiteral("yyyy-MM-dd"));
    if (key == occasionDateKey())
        return; // the visible day belongs to ensureOccasions, not to the walk
    if (occasionListIsFresh(key) || m_occasionPrefetching.contains(key))
        return; // K23: one request per date
    QJsonArray cachedItems;
    if (m_descriptor.occasions.cacheRead && m_descriptor.occasions.cacheRead(m_cacheRoot, key, id, &cachedItems)) {
        m_occasionListedAt.insert(key, QDateTime::currentDateTimeUtc());
        return;
    }
    m_occasionPrefetching.insert(key);
    authenticateThen(false, [this, key, id](bool ok) {
        if (!ok) {
            m_occasionPrefetching.remove(key);
            return; // K23: a date the walk cannot reach is skipped, silently
        }
        const QUrl url = m_descriptor.occasions.listUrl(QUrl(m_baseUrl), id);
        m_router.get(url, m_token, [this, key, id](const ArtworkReply &reply) {
            m_occasionPrefetching.remove(key);
            if (reply.status != 200)
                return; // a failed date leaves the store as it was
            const QJsonArray items = itemsOf(reply);
            storeOccasionList(key, id, items);
            logStep(QStringLiteral("occasion-list"),
                    QStringLiteral("prefetch ") + key + QLatin1Char(' ')
                        + QString::number(items.size()) + QLatin1Char(' ') + kLogLive);
        });
    });
    // No notifyChanged: the visible rows, state and source are untouched.
}

void AssetChannel::refreshOccasions()
{
    if (!m_descriptor.occasions.listUrl)
        return;
    if (m_occasionInFlight)
        return; // one list at a time; a tick never stacks a second request
    // K24: the interval has run out for the visible day, so its stored answer
    // stops counting as current and the next ensure goes back to the server.
    m_occasionListedAt.remove(occasionDateKey());
    m_occasionAttempted = false;
    ensureOccasions();
}

void AssetChannel::logOccasions(const QString &state) const
{
    // Brief 11 observability: one line per visible ensure. `fixture` is the
    // repository's source tag, never the channel's, so it cannot appear here.
    const QString key = m_occasionDate.isValid() ? occasionDateKey()
                                                 : QStringLiteral("-");
    logStep(QStringLiteral("occasion-list"),
            state + QLatin1Char(' ') + key + QLatin1Char(' ')
                + QString::number(m_occasionRows.size()) + QLatin1Char(' ')
                + (m_occasionLogSource.isEmpty() ? kLogIdle : m_occasionLogSource));
}

void AssetChannel::finishOccasions(const QString &state, const QString &error)
{
    m_occasionInFlight = false;
    m_occasionState = state; // never `checking`: the chip must always resolve
    m_occasionError = error;
    logOccasions(state);
    notifyChanged();
}

// ---------------------------------------------------------------------------
// Brief 14 opt-in check-ins. The channel drives the descriptor's group ops; it
// holds no knowledge of consent, of who may share, or of what a check-in may
// carry. What it does own is the ORDER: gate, resolve, send, list - and the
// rule that every one of those stops the ones after it.
// ---------------------------------------------------------------------------

namespace {

const QString kUnknown = QStringLiteral("unknown");
const QString kAllowed = QStringLiteral("allowed");
const QString kDenied = QStringLiteral("denied");
const QString kShareOff = QStringLiteral("off");
const QString kShareNoDay = QStringLiteral("no-day");
const QString kShareQueued = QStringLiteral("queued");
const QString kShareRefused = QStringLiteral("refused");
const QString kShareSent = QStringLiteral("sent");

} // namespace

void AssetChannel::setGroupIds(const QString &tripId, const QString &dayId,
                               const QString &scope)
{
    m_groupTripId = tripId.trimmed();
    m_groupDayId = dayId.trimmed();
    m_groupScope = scope.trimmed();
}

void AssetChannel::setGroupDate(const QDate &date)
{
    m_groupDate = date;
}

bool AssetChannel::groupIdsResolved() const
{
    return !m_groupTripId.isEmpty() && !m_groupDayId.isEmpty() && !m_groupScope.isEmpty();
}

QString AssetChannel::groupActorState() const
{
    return m_groupActor.isEmpty() ? kUnknown : m_groupActor;
}

bool AssetChannel::groupIsConfigured() const
{
    if (!m_descriptor.group.listUrl)
        return false;
    return !m_baseUrl.isEmpty() && !m_password.isEmpty();
}

bool AssetChannel::groupCanRun() const
{
    if (!groupIsConfigured())
        return false;
    if (!m_descriptor.group.actorAllowed(m_email))
        return false;
    return m_groupActor != kDenied;
}

GroupFeed AssetChannel::groupFeed() const
{
    GroupFeed feed;
    feed.listedKnown = m_groupListedKnown;
    feed.listed = m_groupListed;
    feed.selfUserId = m_userId;
    feed.items.reserve(m_groupItems.size());
    for (const QJsonValue &value : m_groupItems)
        feed.items.append(value.toObject());
    return feed;
}

QString AssetChannel::shareOutcome() const
{
    return m_groupShareOutcome;
}

QString AssetChannel::setShareOutcome(const QString &outcome)
{
    m_groupShareOutcome = outcome;
    return outcome;
}

void AssetChannel::ensureGroup()
{
    if (!m_descriptor.group.listUrl)
        return; // artwork, caption, day identity and occasions carry no group
    if (m_baseUrl.isEmpty() || m_password.isEmpty())
        return; // K11: an unconfigured build reaches no host and opens no store
    if (!m_descriptor.group.actorAllowed(m_email)) {
        // K16 step 1. The verdict is read off the login, so the service account
        // costs no request at all - not even the probe.
        m_groupActor = kDenied;
        return;
    }
    if (m_groupActor == kDenied)
        return; // K16: a login with no travelers row is not re-probed
    if (m_groupInFlight || m_groupAttempted)
        return; // the 15 s tick owns the re-list; a repaint is not a request
    m_groupInFlight = true;
    m_groupAttempted = true;
    authenticateThen(false, [this](bool ok) {
        if (!ok) {
            finishGroup();
            return;
        }
        loadGroupLastGood();
        probeTravelerThen([this](bool allowed) {
            if (!allowed) {
                finishGroup();
                return;
            }
            resolveGroupIdsThen([this](bool resolved) {
                if (!resolved) {
                    // K25. Nothing to file against, so nothing is asked for
                    // either: `listed` stays unset rather than becoming false,
                    // because nobody has said whether anybody has shared.
                    finishGroup();
                    return;
                }
                sendPendingCheckinThen([this] { listGroup(); });
            });
        });
    });
}

void AssetChannel::refreshGroup()
{
    if (!m_descriptor.group.listUrl)
        return;
    if (m_groupInFlight)
        return; // one pass at a time; a tick never stacks a second request
    m_groupAttempted = false;
    ensureGroup();
}

void AssetChannel::loadGroupLastGood()
{
    if (m_groupLoaded || m_userId.isEmpty())
        return;
    m_groupLoaded = true;
    bool listed = false;
    QJsonArray items;
    if (!m_descriptor.group.cacheRead(m_cacheRoot, m_userId, &listed, &items))
        return;
    m_groupListed = listed;
    m_groupListedKnown = true;
    m_groupItems = items;
}

void AssetChannel::probeTravelerThen(std::function<void(bool)> done)
{
    if (m_groupActor == kAllowed) {
        done(true);
        return;
    }
    const QUrl url = m_descriptor.group.travelerProbeUrl(QUrl(m_baseUrl), m_userId);
    m_router.get(url, m_token, [this, done](const ArtworkReply &reply) {
        if (reply.status != 200) {
            // Unreachable is not denied. The verdict stays unknown so the next
            // tick asks again, rather than silencing the card for the voyage.
            done(false);
            return;
        }
        const bool hasRow = !itemsOf(reply).isEmpty();
        m_groupActor = hasRow ? kAllowed : kDenied;
        done(hasRow);
    });
}

void AssetChannel::resolveGroupIdsThen(std::function<void(bool)> done)
{
    if (groupIdsResolved()) {
        // K25. The Brief 10 snapshot answered already; asking again would be a
        // request whose filter carries no trip clause, which is how another
        // trip's day gets picked up on a two-trip database.
        done(true);
        return;
    }
    if (!m_groupDate.isValid()) {
        done(false);
        return;
    }
    const QUrl url = m_descriptor.group.dayByDateUrl(
        QUrl(m_baseUrl), m_groupDate.toString(QStringLiteral("yyyy-MM-dd")));
    m_router.get(url, m_token, [this, done](const ArtworkReply &reply) {
        if (reply.status != 200) {
            done(false);
            return;
        }
        const QJsonArray items = itemsOf(reply);
        if (items.isEmpty()) {
            done(false);
            return;
        }
        // The trip and the scope are COPIED off the day, never assumed: a day
        // from another trip then yields a server 400 rather than a row filed
        // across a trip boundary.
        const QJsonObject day = items.at(0).toObject();
        m_groupDayId = day.value(QStringLiteral("id")).toString();
        m_groupTripId = day.value(QStringLiteral("trip")).toString();
        m_groupScope = day.value(QStringLiteral("scope")).toString();
        done(groupIdsResolved());
    });
}

void AssetChannel::sendPendingCheckinThen(std::function<void()> done)
{
    QJsonObject body;
    if (!m_descriptor.group.pendingRead(m_cacheRoot, m_email, &body)) {
        done();
        return;
    }
    // The ids may have been resolved after the tap was recorded, so the body is
    // stamped with the ones in hand now rather than with the ones it was
    // written with - a queued tap that waited for a day id still lands on it.
    body.insert(QStringLiteral("trip"), m_groupTripId);
    body.insert(QStringLiteral("day"), m_groupDayId);
    body.insert(QStringLiteral("scope"), m_groupScope);
    const QUrl url = m_descriptor.group.createUrl(QUrl(m_baseUrl));
    m_router.post(url, m_token, QJsonDocument(body).toJson(QJsonDocument::Compact),
                  [this, done](const ArtworkReply &reply) {
                      if (reply.status == 200 || reply.status == 201) {
                          m_descriptor.group.pendingClear(m_cacheRoot, m_email);
                          setShareOutcome(kShareSent);
                      } else if (reply.status == 0) {
                          // Still no signal. The tap keeps its place in the one
                          // pending slot and the next tick tries again.
                          setShareOutcome(kShareQueued);
                      } else {
                          // A 400 is the server saying this row is not legal.
                          // Retrying it every fifteen seconds for the rest of
                          // the voyage would be a loop, not a recovery.
                          m_descriptor.group.pendingClear(m_cacheRoot, m_email);
                          setShareOutcome(kShareRefused);
                      }
                      done();
                  });
}

void AssetChannel::listGroup()
{
    const QUrl url = m_descriptor.group.listUrl(QUrl(m_baseUrl), m_groupTripId);
    m_router.get(url, m_token, [this](const ArtworkReply &reply) {
        if (reply.status != 200) {
            // The painted rows and the store are untouched: a failed list is
            // not the server saying nobody has shared.
            finishGroup();
            return;
        }
        // A 200 with no items is an ANSWER - nobody has shared - so `listed`
        // becomes true and the rows go with it. That is what stops the two
        // authored fixture names from coming back on a configured build.
        m_groupItems = itemsOf(reply);
        m_groupListed = true;
        m_groupListedKnown = true;
        m_descriptor.group.cacheWrite(m_cacheRoot, m_userId, true, m_groupItems);
        finishGroup();
    });
}

void AssetChannel::finishGroup()
{
    m_groupInFlight = false;
    notifyChanged();
}

QString AssetChannel::shareCheckin(const QString &status, bool hasSlack, int slackMinutes)
{
    if (!m_descriptor.group.createUrl || m_baseUrl.isEmpty() || m_password.isEmpty())
        return setShareOutcome(kShareOff);
    if (!m_descriptor.group.actorAllowed(m_email) || m_groupActor == kDenied)
        return setShareOutcome(kDenied);
    if (!groupIdsResolved())
        return setShareOutcome(kShareNoDay);
    const QJsonObject body = m_descriptor.group.createBody(
        status, hasSlack, slackMinutes, m_groupTripId, m_groupDayId, m_groupScope);
    // K6. The tap records; the tick sends. Three taps with no signal are one
    // append carrying the newest verb, not three appends of a mind being
    // changed - and a tap that posted here would send the FIRST of them.
    m_descriptor.group.pendingWrite(m_cacheRoot, m_email, body);
    return setShareOutcome(kShareQueued);
}

void AssetChannel::setPollIntervalMs(int ms)
{
    m_pollIntervalMs = ms;
}

int AssetChannel::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

void AssetChannel::setPollTimeoutMs(int ms)
{
    m_pollTimeoutMs = ms;
}

void AssetChannel::resetPipeline()
{
    m_running = false;
    // The chain this replaces is over, including any login continuation it was
    // waiting on. The login itself is kept: other channels of this session are
    // waiting on the same one, and dropping it would strand them (D-16).
    ++m_pipelineGeneration;
    m_router.cancelAll();
    m_queue.clear();
    m_ensure.endPoll();
    endCaptionPoll();
    m_runningOccasionLabel.clear();
    m_lastError.clear();
    m_cachedFileUrl.clear();
    m_dayId.clear();
    m_dayScope.clear();
    m_subjectKey.clear();
    m_subjectId.clear();
    m_dayOccasionKeys.clear();
    m_dayOccasionKeyByLabel.clear();
    m_subjectCollection = QStringLiteral("days");
    m_role = kPostcard;
    notifyChanged();
}

void AssetChannel::pump()
{
    if (m_running || m_router.pendingCount() != 0 || isPolling())
        return;
    if (m_queue.isEmpty())
        return;
    m_running = true;
    startJob(m_queue.takeFirst());
}

void AssetChannel::finishChain()
{
    m_running = false;
    pump();
}

void AssetChannel::onEnsureFinished()
{
    if (m_descriptor.binaryPayload && m_runningJob.kind == AssetJob::Kind::Primary
        && !m_dayId.isEmpty()) {
        AssetJob occ;
        occ.kind = AssetJob::Kind::PrefetchOccasionList;
        occ.dayId = m_dayId;
        // The date of the day this hero just resolved - m_dayId was looked up
        // with `date ~ m_runningJob.date`. Without it every occasion in the
        // walk is keyed on nothing and refused (C40).
        occ.date = m_runningJob.date;
        occ.scope = m_dayScope;
        m_queue.append(occ);
    }
    finishChain();
}

void AssetChannel::ensurePostcard()
{
    if (m_running && m_runningJob.kind == AssetJob::Kind::Primary
        && m_runningJob.date == m_visibleDate
        && m_runningJob.portTitle == m_portTitle) {
        return;
    }
    resetPipeline();
    AssetJob job;
    job.kind = AssetJob::Kind::Primary;
    job.date = m_visibleDate;
    job.portTitle = m_portTitle;
    m_queue.append(job);
    pump();
}

void AssetChannel::prefetchPostcard()
{
    AssetJob job;
    job.kind = AssetJob::Kind::Prefetch;
    job.date = m_visibleDate;
    job.portTitle = m_portTitle;
    m_queue.append(job);
    pump();
}

void AssetChannel::startJob(const AssetJob &job)
{
    m_runningJob = job;
    if (job.kind != AssetJob::Kind::Occasion)
        m_runningOccasionLabel.clear();
    switch (job.kind) {
    case AssetJob::Kind::Primary:
        if (m_descriptor.binaryPayload)
            startHero(job);
        else
            startCaption(job);
        break;
    case AssetJob::Kind::Prefetch:
        startPrefetchHero(job);
        break;
    case AssetJob::Kind::Occasion:
        startOccasion(job);
        break;
    case AssetJob::Kind::PrefetchOccasionList:
        startPrefetchOccasionList(job);
        break;
    case AssetJob::Kind::RetryPending:
        startRetryPending();
        break;
    }
}

void AssetChannel::authenticateThen(bool affectHero, std::function<void(bool)> done)
{
    // The session decides, not "is the string empty". A token is re-used only
    // while it is still alive: the server's auth tokens expire, the voyage runs
    // seventeen days, and the guard this replaced re-sent a dead token forever
    // because the only line that clears it sits inside the callback below.
    AssetLogin *const login = &loginState();
    if (login->session.authenticated(now())) {
        m_token = login->session.token(now());
        m_userId = login->session.userId();
        if (done)
            done(true);
        return;
    }

    // Defect D-16. Nothing recorded that a login was already in the air, so
    // every channel that asked started its own - and five of the seven channels
    // an ArtworkSession runs carry the same credentials. A cold start signed
    // one traveler in five times, and production logged each attempt.
    //
    // The waiter adopts the ONE result as its OWN: the bearer it sends, the
    // author it stamps, and - only if this caller asked for it - the hero
    // chrome. K4 makes that state the channel's, never the login's: two
    // channels on one login paint two screens, and a gate that swallowed the
    // result would leave the joiner at `checking` with no request in the air
    // and no error, which is a hang no retry clears.
    const int generation = m_pipelineGeneration;
    const std::weak_ptr<int> alive = m_alive;
    auto adopt = [this, login, affectHero, done, generation, alive](bool ok) {
        if (alive.expired())
            return; // the channel that asked for this login is gone
        if (generation != m_pipelineGeneration)
            return; // a later ensure replaced the chain that asked for this login
        m_token = login->session.token(now());
        m_userId = login->session.userId();
        if (!ok) {
            m_authOutcome = login->outcome;
            if (affectHero) {
                m_state = login->outcome;
                m_lastError = login->error;
                notifyChanged();
            }
        }
        if (done)
            done(ok);
    };
    if (!login->gate.join(adopt))
        return; // this identity is already signing in; `adopt` runs on its result

    m_token.clear();

    QUrl authUrl(m_baseUrl);
    authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
    QJsonObject body;
    body.insert(QStringLiteral("identity"), loginEmail());
    body.insert(QStringLiteral("password"), m_password);
    m_router.post(
        authUrl, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this, login](const ArtworkReply &auth) {
            if (auth.status == 0) {
                // Offline keeps the identity: nothing said the credentials were
                // wrong, and the next attempt is the same traveler.
                login->outcome = kOffline;
                login->error = auth.error;
                login->gate.settle(false);
                return;
            }
            if (auth.status != 200) {
                // 401 and every other refusal end the same way, and always did:
                // the two branches this replaces differed by a comment. A failed
                // login leaves no identity either - userId is stamped into
                // `created_by` on a caption request, and a stale one would
                // author a row as whoever logged in last.
                login->session.clear();
                login->outcome = kFailed;
                login->error = QStringLiteral("login failed");
                login->gate.settle(false);
                return;
            }
            const QJsonObject rec = objectOf(auth);
            const QString token = rec.value(QStringLiteral("token")).toString();
            const QString userId = rec.value(QStringLiteral("record")).toObject()
                                       .value(QStringLiteral("id")).toString();
            // adopt() is the one place a token is accepted, and it refuses an
            // empty one, a method this channel does not permit, and a token
            // whose `exp` has already passed - so a server handing back
            // something dead is a failed login here rather than a 401 later.
            const kvp::Result<void> taken = login->session.adopt(
                token, kvp::auth::AuthIdentity{userId, loginEmail()},
                kvp::auth::AuthMethod::Password, now());
            if (!taken.ok()) {
                login->session.clear();
                login->outcome = kFailed;
                login->error = QStringLiteral("login failed");
                login->gate.settle(false);
                return;
            }
            login->outcome.clear();
            login->error.clear();
            login->gate.settle(true);
        },
        AssetReplyRouter::Lifetime::Kept);
}

void AssetChannel::lookupDayThen(std::function<void(bool)> done)
{
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(m_country)
        + QStringLiteral(" && place_name = ")
        + ArtworkEnsure::quoteFilter(m_portName);
    if (m_visibleDate.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + ArtworkEnsure::quoteFilter(
                m_visibleDate.toString(QStringLiteral("yyyy-MM-dd")));
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_router.get(daysUrl, m_token, [this, done](const ArtworkReply &days) {
        if (days.status == 0) {
            m_state = kOffline;
            m_lastError = days.error;
            notifyChanged();
            done(false);
            return;
        }
        if (days.status != 200) {
            m_state = kFailed;
            m_lastError = QStringLiteral("day lookup failed");
            notifyChanged();
            done(false);
            return;
        }
        const QJsonArray dayItems = itemsOf(days);
        if (dayItems.isEmpty()) {
            m_state = kFailed;
            m_lastError = QStringLiteral("no day");
            notifyChanged();
            done(false);
            return;
        }
        const QJsonObject day = dayItems.at(0).toObject();
        m_dayId = day.value(QStringLiteral("id")).toString();
        m_dayScope = day.value(QStringLiteral("scope")).toString();
        done(true);
    });
}

void AssetChannel::lookupDayFromJob(
    const AssetJob &job,
    std::function<void(bool, QString, QString, QString, QString)> done)
{
    QString portName;
    QString country;
    parsePortTitle(job.portTitle, &portName, &country);
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(country)
        + QStringLiteral(" && place_name = ")
        + ArtworkEnsure::quoteFilter(portName);
    if (job.date.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + ArtworkEnsure::quoteFilter(job.date.toString(QStringLiteral("yyyy-MM-dd")));
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    m_router.get(daysUrl, m_token,
                 [done, portName, country](const ArtworkReply &days) {
                     if (days.status == 0 || days.status != 200) {
                         done(false, QString(), QString(), QString(), QString());
                         return;
                     }
                     const QJsonArray dayItems = itemsOf(days);
                     if (dayItems.isEmpty()) {
                         done(false, QString(), QString(), QString(), QString());
                         return;
                     }
                     const QJsonObject day = dayItems.at(0).toObject();
                     done(true,
                          day.value(QStringLiteral("id")).toString(),
                          day.value(QStringLiteral("scope")).toString(),
                          country,
                          portName);
                 });
}

void AssetChannel::startHero(const AssetJob &job)
{
    bindHeroHost();
    setPortTitle(job.portTitle);
    m_visibleDate = job.date;

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }
    if (m_portName.trimmed().isEmpty()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }

    m_state = kChecking;
    m_subjectKey = ArtworkEnsure::daySubjectKey(m_country, m_portName);
    notifyChanged();
    qInfo().noquote() << QStringLiteral("artwork-ensure") << m_subjectKey;
    logStep(QStringLiteral("ensure start"), m_subjectKey);

    authenticateThen(true, [this](bool ok) {
        if (!ok) {
            finishChain();
            return;
        }
        lookupDayThen([this](bool dayOk) {
            if (!dayOk) {
                finishChain();
                return;
            }
            ArtworkEnsure::Job ej;
            ej.collection = QStringLiteral("days");
            ej.subjectId = m_dayId;
            ej.subjectKey = m_subjectKey;
            ej.role = kPostcard;
            ej.scope = m_dayScope;
            ej.primary = true;
            ej.allowPoll = true;
            m_ensure.ensure(ej);
        });
    });
}

void AssetChannel::startPrefetchHero(const AssetJob &job)
{
    QString portName;
    QString country;
    parsePortTitle(job.portTitle, &portName, &country);
    if (m_baseUrl.isEmpty() || m_password.isEmpty() || portName.trimmed().isEmpty()) {
        finishChain();
        return;
    }

    authenticateThen(false, [this, job](bool ok) {
        if (!ok) {
            finishChain();
            return;
        }
        lookupDayFromJob(
            job,
            [this](bool dayOk, const QString &dayId, const QString &scope,
                   const QString &country, const QString &portName) {
                if (!dayOk) {
                    finishChain();
                    return;
                }
                m_scratchState.clear();
                m_scratchError.clear();
                m_scratchFileUrl.clear();
                m_scratchSubjectKey = ArtworkEnsure::daySubjectKey(country, portName);
                m_scratchSubjectId = dayId;
                m_scratchCollection = QStringLiteral("days");
                m_scratchRole = kPostcard;
                m_scratchScope = scope;
                bindPrefetchHost();
                ArtworkEnsure::Job ej;
                ej.collection = QStringLiteral("days");
                ej.subjectId = dayId;
                ej.subjectKey = m_scratchSubjectKey;
                ej.role = kPostcard;
                ej.scope = scope;
                ej.primary = false;
                ej.allowPoll = false;
                m_ensure.ensure(ej);
            });
    });
}

void AssetChannel::startOccasion(const AssetJob &job)
{
    // C40: an occasion plate is keyed on the day's DATE, so a job that carries
    // no date can only ask for a key the server never writes. The server
    // refuses the same case rather than keying on an empty segment
    // (hasParentKeyValues, host/pb_hooks/pipeline/enqueue.js), so this leg
    // refuses too: no request, no row, no plate cached under a key nothing
    // will ever match.
    if (!job.date.isValid()) {
        finishChain();
        return;
    }
    m_runningOccasionLabel = job.label;
    bindHeroHost();
    const QString resolvedDay = job.dayId.trimmed().isEmpty() ? m_dayId : job.dayId;
    auto runEnsure = [this, job, resolvedDay](QString occId, QString occStart,
                                              QString occLabel, QString scope) {
        if (!scope.trimmed().isEmpty())
            m_dayScope = scope;
        ArtworkEnsure::Job ej;
        ej.collection = QStringLiteral("occasions");
        ej.subjectId = occId;
        ej.subjectKey = ArtworkEnsure::occasionSubjectKey(job.date, occStart, occLabel);
        ej.role = kPostcard;
        ej.scope = m_dayScope;
        ej.primary = false;
        ej.allowPoll = true;
        const QString key = m_ensure.ensure(ej);
        if (!key.isEmpty() && !occLabel.trimmed().isEmpty())
            m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(occLabel), key);
    };

    QString occId = job.occasionId.trimmed();
    if (!occId.isEmpty()) {
        if (!m_baseUrl.isEmpty() && !m_password.isEmpty() && m_token.isEmpty()) {
            authenticateThen(false, [this, job, occId, runEnsure](bool) {
                runEnsure(occId, job.start, job.label, job.scope);
            });
            return;
        }
        runEnsure(occId, job.start, job.label, job.scope);
        return;
    }

    if (resolvedDay.trimmed().isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty()) {
        finishChain();
        return;
    }
    authenticateThen(false, [this, job, resolvedDay, runEnsure](bool ok) {
        if (!ok) {
            runEnsure(QString(), job.start, job.label, job.scope);
            return;
        }
        QUrlQuery query;
        query.addQueryItem(
            QStringLiteral("filter"),
            QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(resolvedDay));
        query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
        QUrl url(m_baseUrl);
        url.setPath(QStringLiteral("/api/collections/occasions/records"));
        url.setQuery(query);
        m_router.get(url, m_token, [this, job, runEnsure](const ArtworkReply &reply) {
            if (reply.status != 200) {
                finishChain();
                return;
            }
            const QJsonObject row = matchOccasion(itemsOf(reply), job.start, job.label);
            const QString occId = row.value(QStringLiteral("id")).toString();
            if (occId.isEmpty()) {
                finishChain();
                return;
            }
            QString occStart = job.start;
            QString occLabel = job.label;
            const QString liveStart = row.value(QStringLiteral("start")).toString();
            const QString liveLabel = row.value(QStringLiteral("label")).toString();
            if (!liveStart.isEmpty())
                occStart = liveStart;
            if (!liveLabel.isEmpty())
                occLabel = liveLabel;
            QString scope = job.scope;
            if (!row.value(QStringLiteral("scope")).toString().isEmpty()
                && scope.trimmed().isEmpty()) {
                m_dayScope = row.value(QStringLiteral("scope")).toString();
                scope = m_dayScope;
            }
            runEnsure(occId, occStart, occLabel, scope);
        });
    });
}

void AssetChannel::startPrefetchOccasionList(const AssetJob &job)
{
    QUrlQuery query;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(job.dayId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    url.setQuery(query);
    m_router.get(url, m_token, [this, job](const ArtworkReply &reply) {
        if (reply.status != 200) {
            finishChain();
            return;
        }
        const QJsonArray items = itemsOf(reply);
        m_dayOccasionKeys.clear();
        m_dayOccasionKeyByLabel.clear();
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString id = row.value(QStringLiteral("id")).toString();
            if (id.isEmpty())
                continue;
            AssetJob occ;
            occ.kind = AssetJob::Kind::Occasion;
            occ.occasionId = id;
            occ.dayId = job.dayId;
            occ.date = job.date;
            occ.start = row.value(QStringLiteral("start")).toString();
            occ.label = row.value(QStringLiteral("label")).toString();
            occ.scope = row.value(QStringLiteral("scope")).toString();
            m_queue.append(occ);
        }
        finishChain();
    });
}

void AssetChannel::startRetryPending()
{
    ArtworkCache cache(m_cacheRoot);
    const QJsonArray pending = cache.pendingRequests();
    if (pending.isEmpty()) {
        finishChain();
        return;
    }
    QJsonArray remaining;
    bool started = false;
    for (const QJsonValue &value : pending) {
        const QJsonObject request = value.toObject();
        const QString key = request.value(QStringLiteral("subject_key")).toString();
        if (key.isEmpty())
            continue;
        if (!cache.pathIfPresent(key, kPostcard).isEmpty())
            continue;
        if (m_token.isEmpty() || started) {
            remaining.append(request);
            continue;
        }
        ArtworkEnsure::Job ej;
        ej.collection = request.value(QStringLiteral("subject_collection")).toString();
        ej.subjectId = request.value(QStringLiteral("subject_id")).toString();
        ej.role = request.value(QStringLiteral("role")).toString();
        ej.subjectKey = key;
        ej.scope = request.value(QStringLiteral("scope")).toString();
        const bool visibleHero =
            (ej.collection.isEmpty() || ej.collection == QStringLiteral("days"))
            && key == m_subjectKey;
        ej.primary = visibleHero;
        ej.allowPoll = visibleHero;
        if (visibleHero)
            bindHeroHost();
        else
            bindPrefetchHost();
        started = true;
        m_ensure.ensure(ej);
    }
    cache.savePending(remaining);
    if (!started)
        finishChain();
}

void AssetChannel::tick()
{
    if (!(isPolling() && m_running && m_router.pendingCount() == 0))
        return;
    if (m_descriptor.binaryPayload)
        m_ensure.tick();
    else
        tickCaption();
}

void AssetChannel::ensureHeroCaption()
{
    resetPipeline();
    AssetJob job;
    job.kind = AssetJob::Kind::Primary;
    job.date = m_visibleDate;
    m_queue.append(job);
    pump();
}

QString AssetChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                       const QDate &date, const QString &start,
                                       const QString &label, const QString &scope)
{
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_dayId : dayId;
    AssetJob job;
    job.kind = AssetJob::Kind::Occasion;
    job.occasionId = occasionId;
    job.dayId = resolvedDay;
    job.date = date;
    job.start = start;
    job.label = label;
    job.scope = scope;
    const QString key = ArtworkEnsure::occasionSubjectKey(date, start, label);
    m_queue.append(job);
    pump();
    return key;
}

void AssetChannel::prefetchDayOccasions()
{
    if (m_baseUrl.isEmpty() || m_token.isEmpty() || m_dayId.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::PrefetchOccasionList;
    job.dayId = m_dayId;
    // lookupDayThen resolved m_dayId with `date ~ m_visibleDate`, so this is
    // that day's own date - the one its occasion plates are keyed on.
    job.date = m_visibleDate;
    job.scope = m_dayScope;
    m_queue.append(job);
    pump();
}

void AssetChannel::retryPending()
{
    if (m_cacheRoot.isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty())
        return;
    AssetJob job;
    job.kind = AssetJob::Kind::RetryPending;
    m_queue.append(job);
    pump();
}

QString AssetChannel::artworkState() const
{
    return m_state;
}

QString AssetChannel::captionState() const
{
    return m_state;
}

bool AssetChannel::isPolling() const
{
    return m_ensure.isPolling() || m_polling;
}

bool AssetChannel::isBusy() const
{
    return m_running || !m_queue.isEmpty() || isPolling() || m_router.pendingCount() > 0;
}

QString AssetChannel::cachedFileUrl() const
{
    return m_cachedFileUrl;
}

QString AssetChannel::cachedText() const
{
    return m_cachedText;
}

QString AssetChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    const QString remembered = m_cachedByKey.value(subjectKey);
    if (!remembered.isEmpty())
        return remembered;
    if (m_cacheRoot.isEmpty() || subjectKey.isEmpty())
        return {};
    ArtworkCache cache(m_cacheRoot);
    return ArtworkCache::fileUrl(cache.pathIfPresent(subjectKey, kPostcard));
}

QString AssetChannel::cachedFileUrlForOccasion(const QDate &date, const QString &start,
                                                 const QString &label) const
{
    const QString exact = ArtworkEnsure::occasionSubjectKey(date, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_dayOccasionKeyByLabel.value(ArtworkEnsure::slugPart(label));
    if (!byLabel.isEmpty())
        return cachedFileUrlFor(byLabel);
    return {};
}

QString AssetChannel::cachedFileUrlForDayOccasion(int index) const
{
    if (index < 0 || index >= m_dayOccasionKeys.size())
        return {};
    return cachedFileUrlFor(m_dayOccasionKeys.at(index));
}

QString AssetChannel::lastError() const
{
    return m_lastError;
}

QString AssetChannel::password() const
{
    return m_password;
}

QString AssetChannel::token() const
{
    return m_token;
}

QString AssetChannel::country() const
{
    return m_country;
}

QString AssetChannel::portName() const
{
    return m_portName;
}

QString AssetChannel::dayId() const
{
    return m_dayId;
}

QString AssetChannel::dayScope() const
{
    return m_dayScope;
}

QString AssetChannel::subjectKey() const
{
    return m_subjectKey;
}

QString AssetChannel::role() const
{
    return m_role;
}

QString AssetChannel::subjectCollection() const
{
    return m_subjectCollection;
}

void AssetChannel::startCaption(const AssetJob &job)
{
    m_visibleDate = job.date;
    if (!m_visibleDate.isValid()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }
    AssetJob keyJob = job;
    keyJob.date = m_visibleDate;
    m_subjectKey = m_descriptor.subjectKey ? m_descriptor.subjectKey(keyJob)
                                           : QStringLiteral("days:") + m_visibleDate.toString(
                                                 QStringLiteral("yyyy-MM-dd"));
    if (m_cachedText.isEmpty())
        loadCachedText();

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        notifyChanged();
        finishChain();
        return;
    }

    m_state = kChecking;
    notifyChanged();

    auto afterAuth = [this]() {
        const QString dateIso = m_visibleDate.toString(QStringLiteral("yyyy-MM-dd"));
        QUrlQuery daysQuery;
        daysQuery.addQueryItem(QStringLiteral("filter"),
                               QStringLiteral("date ~ ") + ArtworkEnsure::quoteFilter(dateIso));
        daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
        QUrl daysUrl(m_baseUrl);
        daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
        daysUrl.setQuery(daysQuery);
        m_router.get(daysUrl, m_token, [this](const ArtworkReply &days) {
            if (days.status == 0) {
                m_state = kOffline;
                m_lastError = days.error;
                notifyChanged();
                finishChain();
                return;
            }
            if (days.status != 200) {
                m_state = kFailed;
                m_lastError = QStringLiteral("day lookup failed");
                notifyChanged();
                finishChain();
                return;
            }
            const QJsonArray dayItems = itemsOf(days);
            if (dayItems.isEmpty()) {
                m_state = kFailed;
                m_lastError = QStringLiteral("no day");
                notifyChanged();
                finishChain();
                return;
            }
            const QJsonObject day = dayItems.at(0).toObject();
            m_dayId = day.value(QStringLiteral("id")).toString();
            m_dayScope = day.value(QStringLiteral("scope")).toString();

            listCaptions([this](const ArtworkReply &caps) {
                if (caps.status == 0) {
                    m_state = kOffline;
                    m_lastError = caps.error;
                    notifyChanged();
                    finishChain();
                    return;
                }
                if (caps.status != 200) {
                    m_state = kFailed;
                    m_lastError = QStringLiteral("caption lookup failed");
                    notifyChanged();
                    finishChain();
                    return;
                }
                const QJsonArray items = itemsOf(caps);
                const QJsonObject live = pickLiveCaption(items);
                if (!live.isEmpty()) {
                    applyLiveCaption(live);
                    finishChain();
                    return;
                }
                QJsonObject inFlight;
                scanCaptionRows(items, nullptr, nullptr, &inFlight, nullptr);
                if (!inFlight.isEmpty()) {
                    beginCaptionPoll();
                    return;
                }
                createCaptionRequested();
            });
        });
    };

    // One handshake, not two. This function held its own copy of the login,
    // short-circuiting on `if (!m_token.isEmpty())` and writing m_token without
    // telling the session - so the day-fifteen expiry fix landed on the artwork
    // door and the caption door still resent a dead token forever. The copy is
    // why one of them could be fixed alone; authenticateThen is the one door now.
    authenticateThen(true, [this, afterAuth](bool ok) {
        if (!ok) {
            finishChain();
            return;
        }
        afterAuth();
    });
}

void AssetChannel::loadCachedText()
{
    if (m_subjectKey.isEmpty() || m_cacheRoot.isEmpty() || !m_descriptor.cache.load)
        return;
    const QString text = m_descriptor.cache.load(m_cacheRoot, m_subjectKey);
    if (!text.isEmpty())
        m_cachedText = text;
}

void AssetChannel::persistCachedText()
{
    if (!m_descriptor.cache.store)
        return;
    m_descriptor.cache.store(m_cacheRoot, m_subjectKey, m_cachedText);
}

void AssetChannel::tickCaption()
{
    listCaptions([this](const ArtworkReply &caps) {
        if (caps.status == 0) {
            endCaptionPoll();
            m_state = kOffline;
            m_lastError = caps.error;
            notifyChanged();
            finishChain();
            return;
        }
        if (caps.status != 200) {
            endCaptionPoll();
            m_state = kFailed;
            m_lastError = QStringLiteral("caption lookup failed");
            notifyChanged();
            finishChain();
            return;
        }

        const QJsonArray items = itemsOf(caps);
        const QJsonObject live = pickLiveCaption(items);
        if (!live.isEmpty()) {
            applyLiveCaption(live);
            finishChain();
            return;
        }
        QJsonObject inFlight;
        QJsonObject terminal;
        scanCaptionRows(items, nullptr, nullptr, &inFlight, &terminal);
        if (inFlight.isEmpty() && !terminal.isEmpty()) {
            endCaptionPoll();
            m_state = kFailed;
            m_lastError = QStringLiteral("caption failed");
            notifyChanged();
            finishChain();
            return;
        }

        m_pollElapsedMs += m_pollIntervalMs;
        if (m_pollElapsedMs >= m_pollTimeoutMs) {
            endCaptionPoll();
            m_state = kFailed;
            m_lastError = QStringLiteral("poll timeout");
            notifyChanged();
            finishChain();
        }
    });
}

void AssetChannel::listCaptions(std::function<void(ArtworkReply)> done)
{
    AssetJob filterJob;
    filterJob.subjectKey = m_subjectKey;
    filterJob.date = m_visibleDate;
    const QString filter = m_descriptor.filter
        ? m_descriptor.filter(filterJob)
        : QStringLiteral("subject_key = ") + ArtworkEnsure::quoteFilter(m_subjectKey);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"), filter);
    QUrl url(m_baseUrl);
    url.setPath(collectionRecordsPath(m_descriptor));
    url.setQuery(query);
    m_router.get(url, m_token, std::move(done));
}

void AssetChannel::applyLiveCaption(const QJsonObject &live)
{
    endCaptionPoll();
    const QString text = m_descriptor.project ? m_descriptor.project(live)
                                              : captionRowText(live);
    if (text.isEmpty())
        return;
    m_cachedText = text;
    persistCachedText();
    m_state = kReady;
    notifyChanged();
}

void AssetChannel::beginCaptionPoll()
{
    m_polling = true;
    m_pollElapsedMs = 0;
    m_state = kRequesting;
    notifyChanged();
}

void AssetChannel::endCaptionPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}

void AssetChannel::createCaptionRequested()
{
    if (m_descriptor.readOnly) {
        m_state = kFailed;
        m_lastError = QStringLiteral("create failed");
        notifyChanged();
        finishChain();
        return;
    }
    m_state = kRequesting;
    notifyChanged();
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_dayScope);
    body.insert(QStringLiteral("created_by"), m_userId);
    body.insert(QStringLiteral("subject_collection"), QStringLiteral("days"));
    body.insert(QStringLiteral("subject_id"), m_dayId);
    body.insert(QStringLiteral("role"), QStringLiteral("hero"));
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(m_baseUrl);
    createUrl.setPath(collectionRecordsPath(m_descriptor));
    m_router.post(
        createUrl, m_token, QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this](const ArtworkReply &created) {
            if (created.status == 0) {
                m_state = kOffline;
                m_lastError = created.error;
                notifyChanged();
                finishChain();
                return;
            }
            if (ArtworkEnsure::uniqueConflict(created)) {
                listCaptions([this](const ArtworkReply &again) {
                    if (again.status == 0) {
                        m_state = kOffline;
                        m_lastError = again.error;
                        notifyChanged();
                        finishChain();
                        return;
                    }
                    if (again.status != 200) {
                        m_state = kFailed;
                        m_lastError = QStringLiteral("caption lookup failed");
                        notifyChanged();
                        finishChain();
                        return;
                    }
                    const QJsonObject live = pickLiveCaption(itemsOf(again));
                    if (!live.isEmpty()) {
                        applyLiveCaption(live);
                        finishChain();
                        return;
                    }
                    QJsonObject inFlight;
                    scanCaptionRows(itemsOf(again), nullptr, nullptr, &inFlight, nullptr);
                    if (!inFlight.isEmpty()) {
                        beginCaptionPoll();
                        return;
                    }
                    m_state = kFailed;
                    m_lastError = QStringLiteral("create conflict");
                    notifyChanged();
                    finishChain();
                });
                return;
            }
            if (created.status != 200 && created.status != 201) {
                m_state = kFailed;
                m_lastError = QStringLiteral("create failed");
                notifyChanged();
                finishChain();
                return;
            }
            beginCaptionPoll();
        });
}

#include "moc_AssetChannel.cpp"
