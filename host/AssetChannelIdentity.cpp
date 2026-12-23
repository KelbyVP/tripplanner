#include "AssetChannel.h"
#include "DayIdentityChannel.h"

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

void DayIdentityChannel::setTripId(const QString &id)
{
    m_owner->m_tripId = id.trimmed();
}

void DayIdentityChannel::clearIdentitySnapshot()
{
    m_owner->m_identity = DayIdentitySnapshot{};
    m_owner->m_identityTrip = QJsonObject();
    m_owner->m_identityItems = QJsonArray();
    m_owner->m_identitySegments = QJsonArray();
    m_owner->m_identityFromCache = false;
    m_owner->m_identityInFlight = false;
    m_owner->m_identityState = kIdle;
    m_owner->m_identityError.clear();
    m_owner->notifyChanged();
}

void DayIdentityChannel::setReservation(const QString &reservation)
{
    m_owner->m_reservation = reservation.trimmed();
}

void DayIdentityChannel::setLiveDateOverride(const QDate &date)
{
    m_owner->m_liveDateOverride = date;
}

QString DayIdentityChannel::identityState() const
{
    return m_owner->m_identityState.isEmpty() ? kIdle : m_owner->m_identityState;
}

QString DayIdentityChannel::identityLastError() const
{
    return m_owner->m_identityError;
}

const DayIdentitySnapshot &DayIdentityChannel::identitySnapshot() const
{
    return m_owner->m_identity;
}

bool DayIdentityChannel::identityIsLastGood() const
{
    return m_owner->m_identityFromCache;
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
bool DayIdentityChannel::identityOpsComplete() const
{
    const AssetIdentityOps &ops = m_owner->m_descriptor.identity;
    static_assert(sizeof(AssetIdentityOps) == 8 * sizeof(void (*)()),
                  "AssetIdentityOps gained or lost a slot: name it here too");
    return ops.tripByIdUrl && ops.tripListUrl && ops.listUrl && ops.segmentListUrl
        && ops.pickTrip && ops.projectAll && ops.cacheRead && ops.cacheWrite;
}

void DayIdentityChannel::ensureIdentity()
{
    if (!m_owner->m_descriptor.identity.listUrl)
        return; // artwork and caption carry no calendar
    if (!identityOpsComplete()) {
        finishIdentity(kFailed, QStringLiteral("identity ops incomplete"));
        return;
    }
    if (m_owner->m_baseUrl.isEmpty() || !m_owner->hasCredentials()) {
        m_owner->m_identityState = kIdle; // K6: an idle process never reads the file
        return;
    }
    if (m_owner->m_identityState == kReady && !m_owner->m_identity.days.isEmpty())
        return; // K25 ready skip: a pager swipe starts no request
    startIdentity();
}

void DayIdentityChannel::refresh()
{
    if (!m_owner->m_descriptor.identity.listUrl)
        return;
    if (!identityOpsComplete()) {
        finishIdentity(kFailed, QStringLiteral("identity ops incomplete"));
        return;
    }
    if (m_owner->m_baseUrl.isEmpty() || !m_owner->hasCredentials()) {
        m_owner->m_identityState = kIdle;
        return;
    }
    startIdentity();
}

void DayIdentityChannel::startIdentity()
{
    if (m_owner->m_identityInFlight)
        return; // a second refresh while one is in flight is dropped
    m_owner->m_identityInFlight = true;
    m_owner->m_identityTrip = QJsonObject();
    m_owner->m_identityItems = QJsonArray();
    m_owner->m_identitySegments = QJsonArray();
    loadIdentityLastGood(); // the cache paints before any request is made
    m_owner->m_identityState = kChecking;
    m_owner->notifyChanged();
    m_owner->authenticateThen(false, [this](bool ok) {
        if (!ok) {
            finishIdentity(m_owner->m_authOutcome, QStringLiteral("login failed"));
            return;
        }
        resolveIdentityTrip();
    });
}

void DayIdentityChannel::loadIdentityLastGood()
{
    if (!m_owner->m_identity.days.isEmpty())
        return; // memory already paints a calendar; do not re-read the file
    DayIdentitySnapshot cached;
    if (!m_owner->m_descriptor.identity.cacheRead(m_owner->m_cacheRoot, &cached))
        return;
    // One file holds the last calendar. It belongs to one trip. Painting it
    // for a different open trip shows that trip's ports under the new name.
    if (!m_owner->m_tripId.isEmpty() && !cached.trip.id.isEmpty()
        && cached.trip.id != m_owner->m_tripId)
        return;
    if (m_owner->m_liveDateOverride.isValid())
        cached.liveDate = m_owner->m_liveDateOverride; // K8: the override still wins
    m_owner->m_identity = cached;
    m_owner->m_identityFromCache = true;
}

void DayIdentityChannel::resolveIdentityTrip()
{
    const QUrl base(m_owner->m_baseUrl);
    if (!m_owner->m_tripId.isEmpty()) {
        m_owner->m_router.get(m_owner->m_descriptor.identity.tripByIdUrl(base, m_owner->m_tripId), m_owner->m_token,
                     [this](const ArtworkReply &reply) {
                         const QJsonObject record = objectOf(reply);
                         if (reply.status != 200
                             || record.value(QStringLiteral("id")).toString().isEmpty()) {
                             // K9: a trip-id miss never lists days.
                             finishIdentity(reply.status == 0 ? kOffline : kFailed,
                                            QStringLiteral("trip lookup failed"));
                             return;
                         }
                         m_owner->m_identityTrip = record;
                         listIdentityDays(1);
                     });
        return;
    }
    m_owner->m_router.get(m_owner->m_descriptor.identity.tripListUrl(base), m_owner->m_token,
                 [this](const ArtworkReply &reply) {
                     if (reply.status != 200) {
                         finishIdentity(reply.status == 0 ? kOffline : kFailed,
                                        QStringLiteral("trip lookup failed"));
                         return;
                     }
                     const QJsonObject picked = m_owner->m_descriptor.identity.pickTrip(
                         itemsOf(reply), m_owner->m_reservation);
                     if (picked.isEmpty()) {
                         finishIdentity(kFailed, QStringLiteral("no trip"));
                         return;
                     }
                     m_owner->m_identityTrip = picked;
                     listIdentityDays(1);
                 });
}

void DayIdentityChannel::listIdentityDays(int page)
{
    const QUrl url = m_owner->m_descriptor.identity.listUrl(
        QUrl(m_owner->m_baseUrl), m_owner->m_identityTrip.value(QStringLiteral("id")).toString(), page);
    m_owner->m_router.get(url, m_owner->m_token, [this, page](const ArtworkReply &reply) {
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
            m_owner->m_identityItems.append(item);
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
void DayIdentityChannel::listIdentitySegments(int page)
{
    const QUrl url = m_owner->m_descriptor.identity.segmentListUrl(
        QUrl(m_owner->m_baseUrl), m_owner->m_identityTrip.value(QStringLiteral("id")).toString(), page);
    m_owner->m_router.get(url, m_owner->m_token, [this, page](const ArtworkReply &reply) {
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
            m_owner->m_identitySegments.append(item);
        if (page < totalPages) {
            listIdentitySegments(page + 1);
            return;
        }
        applyIdentity();
    });
}

void DayIdentityChannel::applyIdentity()
{
    const DayIdentitySnapshot next = m_owner->m_descriptor.identity.projectAll(
        m_owner->m_identityTrip, m_owner->m_identityItems, m_owner->m_identitySegments, m_owner->m_liveDateOverride);
    if (next.days.isEmpty()) {
        // A 200 that carries no usable day never overwrites last-good (K5).
        finishIdentity(kFailed, QStringLiteral("empty days"));
        return;
    }
    m_owner->m_identity = next;
    m_owner->m_identityFromCache = false;
    m_owner->m_descriptor.identity.cacheWrite(m_owner->m_cacheRoot, next);
    finishIdentity(kReady, QString());
}

void DayIdentityChannel::finishIdentity(const QString &state, const QString &error)
{
    m_owner->m_identityInFlight = false;
    m_owner->m_identityTrip = QJsonObject();
    m_owner->m_identityItems = QJsonArray();
    m_owner->m_identitySegments = QJsonArray();
    m_owner->m_identityState = state;
    m_owner->m_identityError = error;
    m_owner->logStep(QStringLiteral("day-identity"),
            state + QLatin1Char(' ') + QString::number(m_owner->m_identity.days.size()));
    m_owner->notifyChanged();
}


void AssetChannel::setTripId(const QString &id) { m_dayIdentity.setTripId(id); }
void AssetChannel::clearIdentitySnapshot() { m_dayIdentity.clearIdentitySnapshot(); }
void AssetChannel::setReservation(const QString &reservation) { m_dayIdentity.setReservation(reservation); }
void AssetChannel::setLiveDateOverride(const QDate &date) { m_dayIdentity.setLiveDateOverride(date); }
void AssetChannel::ensureIdentity() { m_dayIdentity.ensureIdentity(); }
void AssetChannel::refresh() { m_dayIdentity.refresh(); }
QString AssetChannel::identityState() const { return m_dayIdentity.identityState(); }
QString AssetChannel::identityLastError() const { return m_dayIdentity.identityLastError(); }
const DayIdentitySnapshot &AssetChannel::identitySnapshot() const { return m_dayIdentity.identitySnapshot(); }
bool AssetChannel::identityIsLastGood() const { return m_dayIdentity.identityIsLastGood(); }
