#include "AssetChannel.h"
#include "OccasionChannel.h"

#include "AssetChannelDetail.h"
#include "ReplyJson.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>

using namespace tpchannel;

// ---------------------------------------------------------------------------
// Brief 11 occasion diary. The channel drives the descriptor's diary ops; it
// holds no knowledge of dress codes, sort order, or which row is red.
// ---------------------------------------------------------------------------

void OccasionChannel::setOccasionDay(const QDate &date, const QString &dayId,
                                  const QString &allAboard)
{
    const QString trimmed = dayId.trimmed();
    const QString aboard = allAboard.trimmed();
    // all_aboard joins the identity of the painted day: a curator who corrects
    // it moves the red row, and dropping that here would leave the diary
    // pointing at the wrong transit row until the day changed (K10).
    if (m_owner->m_occasionDate == date && m_owner->m_occasionDayId == trimmed
        && m_owner->m_occasionAllAboard == aboard)
        return;
    m_owner->m_occasionDate = date;
    m_owner->m_occasionDayId = trimmed;
    m_owner->m_occasionAllAboard = aboard;
    // K5 / Brief 10 K14: a new day starts from nothing painted. Yesterday's
    // rows must never be shown under today's date while the list is in flight.
    m_owner->m_occasionRows.clear();
    m_owner->m_occasionSource = kNone;
    m_owner->m_occasionState = kIdle;
    m_owner->m_occasionError.clear();
    m_owner->m_occasionAttempted = false;
}

QVector<Occasion> OccasionChannel::occasionRows() const
{
    return m_owner->m_occasionRows;
}

QString OccasionChannel::occasionState() const
{
    return m_owner->m_occasionState.isEmpty() ? kIdle : m_owner->m_occasionState;
}

QString OccasionChannel::occasionSource() const
{
    return m_owner->m_occasionSource.isEmpty() ? kNone : m_owner->m_occasionSource;
}

QString OccasionChannel::occasionLastError() const
{
    return m_owner->m_occasionError;
}

QString OccasionChannel::occasionDateKey() const
{
    return m_owner->m_occasionDate.toString(QStringLiteral("yyyy-MM-dd"));
}

void OccasionChannel::ensureOccasions()
{
    if (!m_owner->m_descriptor.occasions.listUrl)
        return; // artwork, caption and day identity carry no diary
    if (!m_owner->m_occasionDate.isValid() || m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty()
        || m_owner->m_occasionDayId.isEmpty()) {
        // Idle, an unusable date, and a missing day id all end the same way:
        // no request, no file read (K13), and no row painted from another day.
        // K8 deletes the date lookup that used to stand in for the day id.
        m_owner->m_occasionRows.clear();
        m_owner->m_occasionSource = kNone;
        m_owner->m_occasionState = kIdle;
        m_owner->m_occasionLogSource = kLogIdle;
        logOccasions(kIdle);
        return;
    }
    if (m_owner->m_occasionAttempted || m_owner->m_occasionInFlight)
        return; // K24: a repaint is not a re-list; the timer owns that
    m_owner->m_occasionError.clear();
    m_owner->m_occasionLogSource = kLogIdle;
    if (occasionListIsFresh(occasionDateKey())) {
        // K23 paying off: the prefetch (or an earlier visit) listed this day off
        // the wire moments ago, and the K24 interval has not run out. The store
        // holds the server's current answer, so the flip paints from it and
        // issues no second GET for a day already listed in this process.
        QJsonArray items;
        if (m_owner->m_descriptor.occasions.cacheRead(m_owner->m_cacheRoot, occasionDateKey(),
                                             m_owner->m_occasionDayId, &items)) {
            m_owner->m_occasionRows = m_owner->m_descriptor.occasions.map(items, m_owner->m_occasionDayId, m_owner->m_occasionAllAboard);
            // Those rows came off the wire, so the chip stays silent (K4): this
            // is not the stale last-good of a failed read.
            m_owner->m_occasionSource = items.isEmpty() ? kEmpty : kLive;
            m_owner->m_occasionLogSource = kLogCache;
            m_owner->m_occasionAttempted = true;
            finishOccasions(items.isEmpty() ? kEmpty : kReady, QString());
            return;
        }
    }
    m_owner->m_occasionAttempted = true;
    m_owner->m_occasionInFlight = true;
    loadOccasionLastGood(); // the cache paints before any request is made
    m_owner->m_occasionState = kChecking;
    m_owner->notifyChanged();
    // The day this request belongs to, captured at the moment it is issued.
    // Nothing cancels a request when the day flips, so the pair travels with
    // the callbacks and every leg checks it before it touches shared state.
    const QString dateKey = occasionDateKey();
    const QString dayId = m_owner->m_occasionDayId;
    m_owner->authenticateThen(false, [this, dateKey, dayId](bool ok) {
        if (occasionRequestIsStale(dateKey, dayId))
            return;
        if (!ok) {
            // K4 case 1: the painted rows stay, and the chip says why.
            finishOccasions(m_owner->m_authOutcome, QStringLiteral("login failed"));
            return;
        }
        listOccasions(dateKey, dayId);
    });
}

void OccasionChannel::loadOccasionLastGood()
{
    // The diary ops arrive as one set, and ensureOccasions has already checked
    // listUrl, so the store is here too. Same all-or-nothing rule the identity
    // path follows.
    QJsonArray items;
    if (!m_owner->m_descriptor.occasions.cacheRead(m_owner->m_cacheRoot, occasionDateKey(), m_owner->m_occasionDayId,
                                          &items))
        return;
    // K16: the store holds raw server rows, so every load remaps them.
    m_owner->m_occasionRows = m_owner->m_descriptor.occasions.map(items, m_owner->m_occasionDayId, m_owner->m_occasionAllAboard);
    m_owner->m_occasionSource = kLastGood;
    m_owner->m_occasionLogSource = kLogCache;
}

bool OccasionChannel::occasionListIsFresh(const QString &dateKey) const
{
    const QDateTime listedAt = m_owner->m_occasionListedAt.value(dateKey);
    if (!listedAt.isValid())
        return false;
    return listedAt.msecsTo(m_owner->m_core.now()) < occasionRefreshMs();
}

int OccasionChannel::occasionRefreshMs() const
{
    // K24 lives on the descriptor, so the interval and the freshness window are
    // one number rather than two that can drift apart.
    return m_owner->m_descriptor.refreshMs > 0 ? m_owner->m_descriptor.refreshMs
                                     : kDefaultOccasionRefreshMs;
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
bool OccasionChannel::occasionRequestIsStale(const QString &dateKey, const QString &dayId)
{
    if (dateKey == occasionDateKey() && dayId == m_owner->m_occasionDayId)
        return false;
    m_owner->m_occasionInFlight = false;
    ensureOccasions();
    return true;
}

void OccasionChannel::listOccasions(const QString &dateKey, const QString &dayId)
{
    const QUrl url = m_owner->m_descriptor.occasions.listUrl(QUrl(m_owner->m_baseUrl), dayId);
    m_owner->m_router.get(url, m_owner->m_token, [this, dateKey, dayId](const ArtworkReply &reply) {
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
        m_owner->m_occasionRows = m_owner->m_descriptor.occasions.map(items, m_owner->m_occasionDayId, m_owner->m_occasionAllAboard);
        // K4 case 2: a 200 with no items is the server saying "no rows". The
        // cached rows for that date go with it, so a cancelled excursion
        // leaves the phone instead of painting for ever.
        m_owner->m_occasionSource = items.isEmpty() ? kEmpty : kLive;
        m_owner->m_occasionLogSource = kLogLive;
        finishOccasions(items.isEmpty() ? kEmpty : kReady, QString());
    });
}

void OccasionChannel::storeOccasionList(const QString &dateKey, const QString &dayId,
                                     const QJsonArray &items)
{
    m_owner->m_descriptor.occasions.cacheWrite(m_owner->m_cacheRoot, dateKey, dayId, items);
    m_owner->m_occasionListedAt.insert(dateKey, m_owner->m_core.now());
}

void OccasionChannel::prefetchOccasions(const QDate &date, const QString &dayId)
{
    if (!m_owner->m_descriptor.occasions.listUrl)
        return; // artwork, caption and day identity carry no diary
    const QString id = dayId.trimmed();
    if (!date.isValid() || id.isEmpty())
        return; // K8 on this leg too: no day id, no request
    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty())
        return; // K13: an idle process reaches no host and opens no store
    const QString key = date.toString(QStringLiteral("yyyy-MM-dd"));
    if (key == occasionDateKey())
        return; // the visible day belongs to ensureOccasions, not to the walk
    if (occasionListIsFresh(key) || m_owner->m_occasionPrefetching.contains(key))
        return; // K23: one request per date
    QJsonArray cachedItems;
    if (m_owner->m_descriptor.occasions.cacheRead && m_owner->m_descriptor.occasions.cacheRead(m_owner->m_cacheRoot, key, id, &cachedItems)) {
        m_owner->m_occasionListedAt.insert(key, m_owner->m_core.now());
        return;
    }
    m_owner->m_occasionPrefetching.insert(key);
    m_owner->authenticateThen(false, [this, key, id](bool ok) {
        if (!ok) {
            m_owner->m_occasionPrefetching.remove(key);
            return; // K23: a date the walk cannot reach is skipped, silently
        }
        const QUrl url = m_owner->m_descriptor.occasions.listUrl(QUrl(m_owner->m_baseUrl), id);
        m_owner->m_router.get(url, m_owner->m_token, [this, key, id](const ArtworkReply &reply) {
            m_owner->m_occasionPrefetching.remove(key);
            if (reply.status != 200)
                return; // a failed date leaves the store as it was
            const QJsonArray items = itemsOf(reply);
            storeOccasionList(key, id, items);
            m_owner->logStep(QStringLiteral("occasion-list"),
                    QStringLiteral("prefetch ") + key + QLatin1Char(' ')
                        + QString::number(items.size()) + QLatin1Char(' ') + kLogLive);
        });
    });
    // No notifyChanged: the visible rows, state and source are untouched.
}

void OccasionChannel::refreshOccasions()
{
    if (!m_owner->m_descriptor.occasions.listUrl)
        return;
    if (m_owner->m_occasionInFlight)
        return; // one list at a time; a tick never stacks a second request
    // K24: the interval has run out for the visible day, so its stored answer
    // stops counting as current and the next ensure goes back to the server.
    m_owner->m_occasionListedAt.remove(occasionDateKey());
    m_owner->m_occasionAttempted = false;
    ensureOccasions();
}

void OccasionChannel::logOccasions(const QString &state) const
{
    // Brief 11 observability: one line per visible ensure. `fixture` is the
    // repository's source tag, never the channel's, so it cannot appear here.
    const QString key = m_owner->m_occasionDate.isValid() ? occasionDateKey()
                                                 : QStringLiteral("-");
    m_owner->logStep(QStringLiteral("occasion-list"),
            state + QLatin1Char(' ') + key + QLatin1Char(' ')
                + QString::number(m_owner->m_occasionRows.size()) + QLatin1Char(' ')
                + (m_owner->m_occasionLogSource.isEmpty() ? kLogIdle : m_owner->m_occasionLogSource));
}

void OccasionChannel::finishOccasions(const QString &state, const QString &error)
{
    m_owner->m_occasionInFlight = false;
    m_owner->m_occasionState = state; // never `checking`: the chip must always resolve
    m_owner->m_occasionError = error;
    logOccasions(state);
    m_owner->notifyChanged();
}

void AssetChannel::setOccasionDay(const QDate &date, const QString &dayId, const QString &allAboard) { m_occasions.setOccasionDay(date, dayId, allAboard); }
void AssetChannel::ensureOccasions() { m_occasions.ensureOccasions(); }
void AssetChannel::prefetchOccasions(const QDate &date, const QString &dayId) { m_occasions.prefetchOccasions(date, dayId); }
void AssetChannel::refreshOccasions() { m_occasions.refreshOccasions(); }
QVector<Occasion> AssetChannel::occasionRows() const { return m_occasions.occasionRows(); }
QString AssetChannel::occasionState() const { return m_occasions.occasionState(); }
QString AssetChannel::occasionSource() const { return m_occasions.occasionSource(); }
QString AssetChannel::occasionLastError() const { return m_occasions.occasionLastError(); }
