#include "AssetChannel.h"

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

QJsonObject packObjectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray packItemsOf(const ArtworkReply &reply)
{
    return packObjectOf(reply).value(QStringLiteral("items")).toArray();
}

QString travelerIdOfPlan(const QJsonObject &plan)
{
    const QJsonValue traveler = plan.value(QStringLiteral("traveler"));
    if (traveler.isString())
        return traveler.toString();
    if (traveler.isObject())
        return traveler.toObject().value(QStringLiteral("id")).toString();
    return {};
}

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

QString AssetChannel::packState() const
{
    return m_packState;
}

QString AssetChannel::packLastError() const
{
    return m_packError;
}

QJsonArray AssetChannel::packPlans() const
{
    return m_packPlans;
}

QJsonObject AssetChannel::packItemStates() const
{
    // D-1. `packing_plans.item_states` on the plan on screen. Derived rather
    // than cached, because the map is per plan now: a cached copy would keep
    // the previous traveler's answers until the next fetch landed.
    if (!m_descriptor.pack.statesOf)
        return {};
    return m_descriptor.pack.statesOf(selectedPackPlan());
}

QString AssetChannel::packTravelerId() const
{
    return m_packTravelerId;
}

bool AssetChannel::packCanEdit() const
{
    return m_packCanEdit;
}

bool AssetChannel::packCanRead() const
{
    return m_packCanRead;
}

QJsonObject AssetChannel::selectedPackPlan() const
{
    for (const QJsonValue &value : m_packPlans) {
        const QJsonObject plan = value.toObject();
        if (travelerIdOfPlan(plan) == m_packTravelerId)
            return plan;
    }
    if (m_packPlans.isEmpty())
        return {};
    return m_packPlans.at(0).toObject();
}

QStringList AssetChannel::packIncludeIds() const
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

QJsonObject AssetChannel::packCacheDoc() const
{
    QJsonObject doc;
    doc.insert(QStringLiteral("packingEmail"), m_email);
    doc.insert(QStringLiteral("tripId"), m_tripId);
    doc.insert(QStringLiteral("selectedTravelerId"), m_packTravelerId);
    // No item states and no pending list: the states ride on the plans, and
    // what this device still owes the server lives in the offline queue, which
    // is durable in its own right rather than a field of this cache.
    doc.insert(QStringLiteral("plans"), m_packPlans);
    return doc;
}

void AssetChannel::persistPackLastGood()
{
    if (!m_descriptor.pack.cacheWrite)
        return;
    for (const QJsonValue &val : m_packPlans) {
        const QJsonObject plan = val.toObject();
        if (!plan.contains(QStringLiteral("rev")) || !plan.value(QStringLiteral("rev")).isDouble())
            return;
        if (!plan.contains(QStringLiteral("item_states")))
            return;
    }
    m_descriptor.pack.cacheWrite(m_cacheRoot, m_email, packCacheDoc());
}

void AssetChannel::loadPackLastGood()
{
    if (m_packLoaded || !m_descriptor.pack.cacheRead)
        return;
    m_packLoaded = true;
    QJsonObject doc;
    if (!m_descriptor.pack.cacheRead(m_cacheRoot, m_email, m_tripId, &doc))
        return;
    m_packPlans = doc.value(QStringLiteral("plans")).toArray();
    m_packTravelerId = doc.value(QStringLiteral("selectedTravelerId")).toString();
    m_packCanRead = true;
    if (!m_packPlans.isEmpty())
        m_packState = kPackReady;
}

void AssetChannel::finishPack(const QString &state, const QString &error)
{
    m_packInFlight = false;
    m_packState = state;
    m_packError = error;
    if (state == kPackIdle) {
        m_packCanEdit = false;
        m_packCanRead = false;
    }
    notifyChanged();
}

void AssetChannel::ensurePack()
{
    if (!m_descriptor.pack.plansUrl)
        return;
    if (m_baseUrl.isEmpty() || m_tripId.isEmpty() || m_password.isEmpty()
        || !m_descriptor.pack.emailAllowed || !m_descriptor.pack.emailAllowed(m_email)) {
        m_packPlans = QJsonArray();
        m_packTravelerId.clear();
        m_packCanEdit = false;
        m_packCanRead = false;
        finishPack(kPackIdle, {});
        return;
    }
    loadPackLastGood();
    notifyChanged();
    if (m_packInFlight)
        return;
    m_packInFlight = true;
    if (m_packPlans.isEmpty())
        m_packState = kPackChecking;
    notifyChanged();
    authenticateThen(false, [this](bool ok) {
        if (!ok) {
            const QString state = m_authOutcome == kPackOffline ? kPackOffline : kPackFailed;
            finishPack(state, QStringLiteral("login failed"));
            return;
        }
        listPackScopes();
    });
}

void AssetChannel::listPackScopes()
{
    m_router.get(m_descriptor.pack.scopesUrl(QUrl(m_baseUrl)), m_token,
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
                     const QJsonArray scopes = packItemsOf(reply);
                     if (!m_descriptor.pack.isWardrobeMember(scopes, m_userId)) {
                         m_packPlans = QJsonArray();
                         m_packCanEdit = false;
                         m_packCanRead = false;
                         finishPack(kPackIdle, {});
                         return;
                     }
                     m_packCanRead = true;
                     m_packCanEdit = m_descriptor.pack.isWardrobeEditor(scopes, m_userId);
                     listPackPlans();
                 });
}

void AssetChannel::listPackPlans()
{
    m_router.get(m_descriptor.pack.plansUrl(QUrl(m_baseUrl), m_tripId), m_token,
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
                         m_packPlans = QJsonArray();
                         if (m_descriptor.pack.cacheClearTrip)
                             m_descriptor.pack.cacheClearTrip(m_cacheRoot, m_email, m_tripId);
                         finishPack(kPackEmpty, {});
                         return;
                     }
                     if (reply.status != 200) {
                         finishPack(kPackFailed, QStringLiteral("plans failed"));
                         return;
                     }
                     const QJsonArray visible =
                         m_descriptor.pack.visiblePlans(packItemsOf(reply));
                     if (visible.isEmpty()) {
                         m_packPlans = QJsonArray();
                         if (m_descriptor.pack.cacheClearTrip)
                             m_descriptor.pack.cacheClearTrip(m_cacheRoot, m_email, m_tripId);
                         finishPack(kPackEmpty, {});
                         return;
                     }
                     m_packPlans = visible;
                     bool travelerOk = false;
                     for (const QJsonValue &value : m_packPlans) {
                         if (travelerIdOfPlan(value.toObject()) == m_packTravelerId
                             && !m_packTravelerId.isEmpty()) {
                             travelerOk = true;
                             break;
                         }
                     }
                     if (!travelerOk) {
                         QString match;
                         for (const QJsonValue &value : m_packPlans) {
                             const QJsonObject plan = value.toObject();
                             if (travelerUserIdOfPlan(plan) == m_userId) {
                                 match = travelerIdOfPlan(plan);
                                 break;
                             }
                         }
                         if (match.isEmpty())
                             match = travelerIdOfPlan(m_packPlans.at(0).toObject());
                         m_packTravelerId = match;
                     }
                     applyPackLive(m_packPlans);
                 });
}

void AssetChannel::applyPackLive(const QJsonArray &plans)
{
    m_packPlans = plans;
    persistPackLastGood();
    const QJsonObject plan = selectedPackPlan();
    const QJsonArray lines = plan.value(QStringLiteral("lines")).toArray();
    const QJsonArray gaps = plan.value(QStringLiteral("gaps")).toArray();
    if (lines.isEmpty() && gaps.isEmpty())
        finishPack(kPackEmpty, {});
    else
        finishPack(kPackReady, {});
}

void AssetChannel::setPackTravelerId(const QString &travelerId)
{
    if (travelerId == m_packTravelerId)
        return;
    m_packTravelerId = travelerId;
    persistPackLastGood();
    notifyChanged();
    if (m_packCanRead)
        ensurePack();
}

QJsonObject AssetChannel::packTapStates(const QJsonObject &states, const QString &itemId,
                                        bool packed) const
{
    if (!m_packCanEdit || !m_descriptor.pack.tapStates)
        return {};
    if (!m_descriptor.pack.emailAllowed || !m_descriptor.pack.emailAllowed(m_email))
        return {};
    return m_descriptor.pack.tapStates(states, packIncludeIds(), itemId, packed);
}
