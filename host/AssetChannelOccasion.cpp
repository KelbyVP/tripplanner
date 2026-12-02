#include "AssetChannel.h"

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
    return listedAt.msecsTo(now()) < occasionRefreshMs();
}

int AssetChannel::occasionRefreshMs() const
{
    // K24 lives on the descriptor, so the interval and the freshness window are
    // one number rather than two that can drift apart.
    return m_descriptor.refreshMs > 0 ? m_descriptor.refreshMs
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
    m_occasionListedAt.insert(dateKey, now());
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
        m_occasionListedAt.insert(key, now());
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

