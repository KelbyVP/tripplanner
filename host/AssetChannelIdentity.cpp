#include "AssetChannel.h"

#include "AssetChannelDetail.h"
#include "ReplyJson.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>

using namespace tpchannel;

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

