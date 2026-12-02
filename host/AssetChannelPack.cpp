#include "AssetChannel.h"
#include "PackChannel.h"

#include "ReplyJson.h"
#include "TravelerId.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QJsonValue>

namespace {

const QString kPackIdle = QStringLiteral("idle");
const QString kPackChecking = QStringLiteral("checking");
const QString kPackReady = QStringLiteral("ready");
const QString kPackOffline = QStringLiteral("offline");
const QString kPackFailed = QStringLiteral("failed");
const QString kPackEmpty = QStringLiteral("empty");

QString travelerUserIdOfPlan(const QJsonObject &plan)
{
    const QJsonObject traveler = plan.value(QStringLiteral("traveler")).toObject();
    const QJsonValue user = traveler.value(QStringLiteral("expand")).toObject()
                                .value(QStringLiteral("user"));
    if (user.isObject())
        return user.toObject().value(QStringLiteral("id")).toString();
    const QJsonValue nested = traveler.value(QStringLiteral("user"));
    if (nested.isObject())
        return nested.toObject().value(QStringLiteral("id")).toString();
    if (nested.isString())
        return nested.toString();
    return {};
}

} // namespace

QString PackChannel::packState() const
{
    return m_owner->m_packState;
}

QString PackChannel::packLastError() const
{
    return m_owner->m_packError;
}

QJsonArray PackChannel::packPlans() const
{
    return m_owner->m_packPlans;
}

QJsonObject PackChannel::packItemStates() const
{
    // D-1. `packing_plans.item_states` on the plan on screen. Derived rather
    // than cached, because the map is per plan now: a cached copy would keep
    // the previous traveler's answers until the next fetch landed.
    if (!m_owner->m_descriptor.pack.statesOf)
        return {};
    return m_owner->m_descriptor.pack.statesOf(selectedPackPlan());
}

QString PackChannel::packTravelerId() const
{
    return m_owner->m_packTravelerId;
}

bool PackChannel::packCanEdit() const
{
    return m_owner->m_packCanEdit;
}

bool PackChannel::packCanRead() const
{
    return m_owner->m_packCanRead;
}

QJsonObject PackChannel::selectedPackPlan() const
{
    for (const QJsonValue &value : m_owner->m_packPlans) {
        const QJsonObject plan = value.toObject();
        if (travelerIdOf(plan) == m_owner->m_packTravelerId)
            return plan;
    }
    if (m_owner->m_packPlans.isEmpty())
        return {};
    return m_owner->m_packPlans.at(0).toObject();
}

QStringList PackChannel::packIncludeIds() const
{
    QStringList ids;
    const QJsonArray lines = selectedPackPlan().value(QStringLiteral("lines")).toArray();
    for (const QJsonValue &value : lines) {
        const QJsonObject line = value.toObject();
        const QString decision = line.value(QStringLiteral("decision")).toString();
        if (!decision.isEmpty() && decision != QLatin1String("include"))
            continue;
        const QString id = line.value(QStringLiteral("item_id")).toString();
        if (!id.isEmpty())
            ids.append(id);
    }
    return ids;
}

QJsonObject PackChannel::packCacheDoc() const
{
    QJsonObject doc;
    doc.insert(QStringLiteral("packingEmail"), m_owner->m_email);
    doc.insert(QStringLiteral("tripId"), m_owner->m_tripId);
    doc.insert(QStringLiteral("selectedTravelerId"), m_owner->m_packTravelerId);
    // No item states and no pending list: the states ride on the plans, and
    // what this device still owes the server lives in the offline queue, which
    // is durable in its own right rather than a field of this cache.
    doc.insert(QStringLiteral("plans"), m_owner->m_packPlans);
    return doc;
}

void PackChannel::persistPackLastGood()
{
    if (!m_owner->m_descriptor.pack.cacheWrite)
        return;
    for (const QJsonValue &val : m_owner->m_packPlans) {
        const QJsonObject plan = val.toObject();
        if (!plan.contains(QStringLiteral("rev")) || !plan.value(QStringLiteral("rev")).isDouble())
            return;
        if (!plan.contains(QStringLiteral("item_states")))
            return;
    }
    m_owner->m_descriptor.pack.cacheWrite(m_owner->m_cacheRoot, m_owner->m_email, packCacheDoc());
}

void PackChannel::loadPackLastGood()
{
    if (m_owner->m_packLoaded || !m_owner->m_descriptor.pack.cacheRead)
        return;
    m_owner->m_packLoaded = true;
    QJsonObject doc;
    if (!m_owner->m_descriptor.pack.cacheRead(m_owner->m_cacheRoot, m_owner->m_email, m_owner->m_tripId, &doc))
        return;
    m_owner->m_packPlans = doc.value(QStringLiteral("plans")).toArray();
    m_owner->m_packTravelerId = doc.value(QStringLiteral("selectedTravelerId")).toString();
    m_owner->m_packCanRead = true;
    if (!m_owner->m_packPlans.isEmpty())
        m_owner->m_packState = kPackReady;
}

void PackChannel::finishPack(const QString &state, const QString &error)
{
    m_owner->m_packInFlight = false;
    m_owner->m_packState = state;
    m_owner->m_packError = error;
    if (state == kPackIdle) {
        m_owner->m_packCanEdit = false;
        m_owner->m_packCanRead = false;
    }
    m_owner->notifyChanged();
}

void PackChannel::ensurePack()
{
    if (!m_owner->m_descriptor.pack.plansUrl)
        return;
    if (m_owner->m_baseUrl.isEmpty() || m_owner->m_tripId.isEmpty() || m_owner->m_password.isEmpty()
        || !m_owner->m_descriptor.pack.emailAllowed || !m_owner->m_descriptor.pack.emailAllowed(m_owner->m_email)) {
        m_owner->m_packPlans = QJsonArray();
        m_owner->m_packTravelerId.clear();
        m_owner->m_packCanEdit = false;
        m_owner->m_packCanRead = false;
        finishPack(kPackIdle, {});
        return;
    }
    loadPackLastGood();
    m_owner->notifyChanged();
    if (m_owner->m_packInFlight)
        return;
    m_owner->m_packInFlight = true;
    if (m_owner->m_packPlans.isEmpty())
        m_owner->m_packState = kPackChecking;
    m_owner->notifyChanged();
    m_owner->authenticateThen(false, [this](bool ok) {
        if (!ok) {
            const QString state = m_owner->m_authOutcome == kPackOffline ? kPackOffline : kPackFailed;
            finishPack(state, QStringLiteral("login failed"));
            return;
        }
        listPackScopes();
    });
}

void PackChannel::listPackScopes()
{
    m_owner->m_router.get(m_owner->m_descriptor.pack.scopesUrl(QUrl(m_owner->m_baseUrl)), m_owner->m_token,
                 [this](const ArtworkReply &reply) {
                     if (reply.status == 0) {
                         finishPack(kPackOffline, reply.error);
                         return;
                     }
                     if (reply.status == 401 || reply.status == 403) {
                         finishPack(kPackFailed, QStringLiteral("scopes refused"));
                         return;
                     }
                     if (reply.status != 200) {
                         finishPack(kPackFailed, QStringLiteral("scopes failed"));
                         return;
                     }
                     const QJsonArray scopes = itemsOf(reply);
                     if (!m_owner->m_descriptor.pack.isWardrobeMember(scopes, m_owner->m_userId)) {
                         m_owner->m_packPlans = QJsonArray();
                         m_owner->m_packCanEdit = false;
                         m_owner->m_packCanRead = false;
                         finishPack(kPackIdle, {});
                         return;
                     }
                     m_owner->m_packCanRead = true;
                     m_owner->m_packCanEdit = m_owner->m_descriptor.pack.isWardrobeEditor(scopes, m_owner->m_userId);
                     listPackPlans();
                 });
}

void PackChannel::listPackPlans()
{
    m_owner->m_router.get(m_owner->m_descriptor.pack.plansUrl(QUrl(m_owner->m_baseUrl), m_owner->m_tripId), m_owner->m_token,
                 [this](const ArtworkReply &reply) {
                     if (reply.status == 0) {
                         finishPack(kPackOffline, reply.error);
                         return;
                     }
                     if (reply.status == 401 || reply.status == 403) {
                         finishPack(kPackFailed, QStringLiteral("plans refused"));
                         return;
                     }
                     if (reply.status == 404) {
                         m_owner->m_packPlans = QJsonArray();
                         if (m_owner->m_descriptor.pack.cacheClearTrip)
                             m_owner->m_descriptor.pack.cacheClearTrip(m_owner->m_cacheRoot, m_owner->m_email, m_owner->m_tripId);
                         finishPack(kPackEmpty, {});
                         return;
                     }
                     if (reply.status != 200) {
                         finishPack(kPackFailed, QStringLiteral("plans failed"));
                         return;
                     }
                     const QJsonArray visible =
                         m_owner->m_descriptor.pack.visiblePlans(itemsOf(reply));
                     if (visible.isEmpty()) {
                         m_owner->m_packPlans = QJsonArray();
                         if (m_owner->m_descriptor.pack.cacheClearTrip)
                             m_owner->m_descriptor.pack.cacheClearTrip(m_owner->m_cacheRoot, m_owner->m_email, m_owner->m_tripId);
                         finishPack(kPackEmpty, {});
                         return;
                     }
                     m_owner->m_packPlans = visible;
                     bool travelerOk = false;
                     for (const QJsonValue &value : m_owner->m_packPlans) {
                         if (travelerIdOf(value.toObject()) == m_owner->m_packTravelerId
                             && !m_owner->m_packTravelerId.isEmpty()) {
                             travelerOk = true;
                             break;
                         }
                     }
                     if (!travelerOk) {
                         QString match;
                         for (const QJsonValue &value : m_owner->m_packPlans) {
                             const QJsonObject plan = value.toObject();
                             if (travelerUserIdOfPlan(plan) == m_owner->m_userId) {
                                 match = travelerIdOf(plan);
                                 break;
                             }
                         }
                         if (match.isEmpty())
                             match = travelerIdOf(m_owner->m_packPlans.at(0).toObject());
                         m_owner->m_packTravelerId = match;
                     }
                     applyPackLive(m_owner->m_packPlans);
                 });
}

void PackChannel::applyPackLive(const QJsonArray &plans)
{
    m_owner->m_packPlans = plans;
    persistPackLastGood();
    const QJsonObject plan = selectedPackPlan();
    const QJsonArray lines = plan.value(QStringLiteral("lines")).toArray();
    const QJsonArray gaps = plan.value(QStringLiteral("gaps")).toArray();
    if (lines.isEmpty() && gaps.isEmpty())
        finishPack(kPackEmpty, {});
    else
        finishPack(kPackReady, {});
}

void PackChannel::setPackTravelerId(const QString &travelerId)
{
    if (travelerId == m_owner->m_packTravelerId)
        return;
    m_owner->m_packTravelerId = travelerId;
    persistPackLastGood();
    m_owner->notifyChanged();
    if (m_owner->m_packCanRead)
        ensurePack();
}

QJsonObject PackChannel::packTapStates(const QJsonObject &states, const QString &itemId,
                                        bool packed) const
{
    if (!m_owner->m_packCanEdit || !m_owner->m_descriptor.pack.tapStates)
        return {};
    if (!m_owner->m_descriptor.pack.emailAllowed || !m_owner->m_descriptor.pack.emailAllowed(m_owner->m_email))
        return {};
    return m_owner->m_descriptor.pack.tapStates(states, packIncludeIds(), itemId, packed);
}

void AssetChannel::ensurePack() { m_packChannel.ensurePack(); }
QString AssetChannel::packState() const { return m_packChannel.packState(); }
QString AssetChannel::packLastError() const { return m_packChannel.packLastError(); }
QJsonArray AssetChannel::packPlans() const { return m_packChannel.packPlans(); }
QJsonObject AssetChannel::packItemStates() const { return m_packChannel.packItemStates(); }
QString AssetChannel::packTravelerId() const { return m_packChannel.packTravelerId(); }
void AssetChannel::setPackTravelerId(const QString &travelerId) { m_packChannel.setPackTravelerId(travelerId); }
bool AssetChannel::packCanEdit() const { return m_packChannel.packCanEdit(); }
bool AssetChannel::packCanRead() const { return m_packChannel.packCanRead(); }
QJsonObject AssetChannel::selectedPackPlan() const { return m_packChannel.selectedPackPlan(); }
QStringList AssetChannel::packIncludeIds() const { return m_packChannel.packIncludeIds(); }
QJsonObject AssetChannel::packTapStates(const QJsonObject &states, const QString &itemId, bool packed) const { return m_packChannel.packTapStates(states, itemId, packed); }
