#include "AssetChannel.h"
#include "GroupChannel.h"

#include "AssetChannelDetail.h"
#include "ReplyJson.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>

using namespace tpchannel;

// ---------------------------------------------------------------------------
// Brief 14 opt-in check-ins. The channel drives the descriptor's group ops; it
// holds no knowledge of consent, of who may share, or of what a check-in may
// carry. What it does own is the ORDER: gate, resolve, send, list - and the
// rule that every one of those stops the ones after it.
// ---------------------------------------------------------------------------

void GroupChannel::setGroupIds(const QString &tripId, const QString &dayId,
                               const QString &scope)
{
    m_owner->m_groupTripId = tripId.trimmed();
    m_owner->m_groupDayId = dayId.trimmed();
    m_owner->m_groupScope = scope.trimmed();
}

void GroupChannel::setGroupDate(const QDate &date)
{
    m_owner->m_groupDate = date;
}

bool GroupChannel::groupIdsResolved() const
{
    return !m_owner->m_groupTripId.isEmpty() && !m_owner->m_groupDayId.isEmpty() && !m_owner->m_groupScope.isEmpty();
}

QString GroupChannel::groupActorState() const
{
    return m_owner->m_groupActor.isEmpty() ? kUnknown : m_owner->m_groupActor;
}

bool GroupChannel::groupIsConfigured() const
{
    if (!m_owner->m_descriptor.group.listUrl)
        return false;
    return !m_owner->m_baseUrl.isEmpty() && !m_owner->m_password.isEmpty();
}

bool GroupChannel::groupCanRun() const
{
    if (!groupIsConfigured())
        return false;
    if (!m_owner->m_descriptor.group.actorAllowed(m_owner->m_email))
        return false;
    return m_owner->m_groupActor != kDenied;
}

GroupFeed GroupChannel::groupFeed() const
{
    GroupFeed feed;
    feed.listedKnown = m_owner->m_groupListedKnown;
    feed.listed = m_owner->m_groupListed;
    feed.selfUserId = m_owner->m_userId;
    feed.items.reserve(m_owner->m_groupItems.size());
    for (const QJsonValue &value : m_owner->m_groupItems)
        feed.items.append(value.toObject());
    return feed;
}

QString GroupChannel::shareOutcome() const
{
    return m_owner->m_groupShareOutcome;
}

QString GroupChannel::setShareOutcome(const QString &outcome)
{
    m_owner->m_groupShareOutcome = outcome;
    return outcome;
}

void GroupChannel::ensureGroup()
{
    if (!m_owner->m_descriptor.group.listUrl)
        return; // artwork, caption, day identity and occasions carry no group
    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty())
        return; // K11: an unconfigured build reaches no host and opens no store
    if (!m_owner->m_descriptor.group.actorAllowed(m_owner->m_email)) {
        // K16 step 1. The verdict is read off the login, so the service account
        // costs no request at all - not even the probe.
        m_owner->m_groupActor = kDenied;
        return;
    }
    if (m_owner->m_groupActor == kDenied)
        return; // K16: a login with no travelers row is not re-probed
    if (m_owner->m_groupInFlight || m_owner->m_groupAttempted)
        return; // the 15 s tick owns the re-list; a repaint is not a request
    m_owner->m_groupInFlight = true;
    m_owner->m_groupAttempted = true;
    m_owner->authenticateThen(false, [this](bool ok) {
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

void GroupChannel::refreshGroup()
{
    if (!m_owner->m_descriptor.group.listUrl)
        return;
    if (m_owner->m_groupInFlight)
        return; // one pass at a time; a tick never stacks a second request
    m_owner->m_groupAttempted = false;
    ensureGroup();
}

void GroupChannel::loadGroupLastGood()
{
    if (m_owner->m_groupLoaded || m_owner->m_userId.isEmpty())
        return;
    m_owner->m_groupLoaded = true;
    bool listed = false;
    QJsonArray items;
    if (!m_owner->m_descriptor.group.cacheRead(m_owner->m_cacheRoot, m_owner->m_userId, &listed, &items))
        return;
    m_owner->m_groupListed = listed;
    m_owner->m_groupListedKnown = true;
    m_owner->m_groupItems = items;
}

void GroupChannel::probeTravelerThen(std::function<void(bool)> done)
{
    if (m_owner->m_groupActor == kAllowed) {
        done(true);
        return;
    }
    const QUrl url = m_owner->m_descriptor.group.travelerProbeUrl(QUrl(m_owner->m_baseUrl), m_owner->m_userId);
    m_owner->m_router.get(url, m_owner->m_token, [this, done](const ArtworkReply &reply) {
        if (reply.status != 200) {
            // Unreachable is not denied. The verdict stays unknown so the next
            // tick asks again, rather than silencing the card for the voyage.
            done(false);
            return;
        }
        const bool hasRow = !itemsOf(reply).isEmpty();
        m_owner->m_groupActor = hasRow ? kAllowed : kDenied;
        done(hasRow);
    });
}

void GroupChannel::resolveGroupIdsThen(std::function<void(bool)> done)
{
    if (groupIdsResolved()) {
        // K25. The Brief 10 snapshot answered already; asking again would be a
        // request whose filter carries no trip clause, which is how another
        // trip's day gets picked up on a two-trip database.
        done(true);
        return;
    }
    if (!m_owner->m_groupDate.isValid()) {
        done(false);
        return;
    }
    const QUrl url = m_owner->m_descriptor.group.dayByDateUrl(
        QUrl(m_owner->m_baseUrl), m_owner->m_groupDate.toString(QStringLiteral("yyyy-MM-dd")));
    m_owner->m_router.get(url, m_owner->m_token, [this, done](const ArtworkReply &reply) {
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
        m_owner->m_groupDayId = day.value(QStringLiteral("id")).toString();
        m_owner->m_groupTripId = day.value(QStringLiteral("trip")).toString();
        m_owner->m_groupScope = day.value(QStringLiteral("scope")).toString();
        done(groupIdsResolved());
    });
}

void GroupChannel::sendPendingCheckinThen(std::function<void()> done)
{
    QJsonObject body;
    if (!m_owner->m_descriptor.group.pendingRead(m_owner->m_cacheRoot, m_owner->m_email, &body)) {
        done();
        return;
    }
    // The ids may have been resolved after the tap was recorded, so the body is
    // stamped with the ones in hand now rather than with the ones it was
    // written with - a queued tap that waited for a day id still lands on it.
    body.insert(QStringLiteral("trip"), m_owner->m_groupTripId);
    body.insert(QStringLiteral("day"), m_owner->m_groupDayId);
    body.insert(QStringLiteral("scope"), m_owner->m_groupScope);
    const QUrl url = m_owner->m_descriptor.group.createUrl(QUrl(m_owner->m_baseUrl));
    m_owner->m_router.post(url, m_owner->m_token, QJsonDocument(body).toJson(QJsonDocument::Compact),
                  [this, done](const ArtworkReply &reply) {
                      if (reply.status == 200 || reply.status == 201) {
                          m_owner->m_descriptor.group.pendingClear(m_owner->m_cacheRoot, m_owner->m_email);
                          setShareOutcome(kShareSent);
                      } else if (reply.status == 0) {
                          // Still no signal. The tap keeps its place in the one
                          // pending slot and the next tick tries again.
                          setShareOutcome(kShareQueued);
                      } else {
                          // A 400 is the server saying this row is not legal.
                          // Retrying it every fifteen seconds for the rest of
                          // the voyage would be a loop, not a recovery.
                          m_owner->m_descriptor.group.pendingClear(m_owner->m_cacheRoot, m_owner->m_email);
                          setShareOutcome(kShareRefused);
                      }
                      done();
                  });
}

void GroupChannel::listGroup()
{
    const QUrl url = m_owner->m_descriptor.group.listUrl(QUrl(m_owner->m_baseUrl), m_owner->m_groupTripId);
    m_owner->m_router.get(url, m_owner->m_token, [this](const ArtworkReply &reply) {
        if (reply.status != 200) {
            // The painted rows and the store are untouched: a failed list is
            // not the server saying nobody has shared.
            finishGroup();
            return;
        }
        // A 200 with no items is an ANSWER - nobody has shared - so `listed`
        // becomes true and the rows go with it. That is what stops the two
        // authored fixture names from coming back on a configured build.
        m_owner->m_groupItems = itemsOf(reply);
        m_owner->m_groupListed = true;
        m_owner->m_groupListedKnown = true;
        m_owner->m_descriptor.group.cacheWrite(m_owner->m_cacheRoot, m_owner->m_userId, true, m_owner->m_groupItems);
        finishGroup();
    });
}

void GroupChannel::finishGroup()
{
    m_owner->m_groupInFlight = false;
    m_owner->notifyChanged();
}

QString GroupChannel::shareCheckin(const QString &status, bool hasSlack, int slackMinutes)
{
    if (!m_owner->m_descriptor.group.createUrl || m_owner->m_baseUrl.isEmpty() || m_owner->m_password.isEmpty())
        return setShareOutcome(kShareOff);
    if (!m_owner->m_descriptor.group.actorAllowed(m_owner->m_email) || m_owner->m_groupActor == kDenied)
        return setShareOutcome(kDenied);
    if (!groupIdsResolved())
        return setShareOutcome(kShareNoDay);
    const QJsonObject body = m_owner->m_descriptor.group.createBody(
        status, hasSlack, slackMinutes, m_owner->m_groupTripId, m_owner->m_groupDayId, m_owner->m_groupScope);
    // K6. The tap records; the tick sends. Three taps with no signal are one
    // append carrying the newest verb, not three appends of a mind being
    // changed - and a tap that posted here would send the FIRST of them.
    m_owner->m_descriptor.group.pendingWrite(m_owner->m_cacheRoot, m_owner->m_email, body);
    return setShareOutcome(kShareQueued);
}

void AssetChannel::setGroupIds(const QString &tripId, const QString &dayId, const QString &scope) { m_groupChannel.setGroupIds(tripId, dayId, scope); }
void AssetChannel::setGroupDate(const QDate &date) { m_groupChannel.setGroupDate(date); }
void AssetChannel::ensureGroup() { m_groupChannel.ensureGroup(); }
void AssetChannel::refreshGroup() { m_groupChannel.refreshGroup(); }
GroupFeed AssetChannel::groupFeed() const { return m_groupChannel.groupFeed(); }
QString AssetChannel::groupActorState() const { return m_groupChannel.groupActorState(); }
bool AssetChannel::groupIsConfigured() const { return m_groupChannel.groupIsConfigured(); }
bool AssetChannel::groupCanRun() const { return m_groupChannel.groupCanRun(); }
QString AssetChannel::shareCheckin(const QString &status, bool hasSlack, int slackMinutes) { return m_groupChannel.shareCheckin(status, hasSlack, slackMinutes); }
QString AssetChannel::shareOutcome() const { return m_groupChannel.shareOutcome(); }
