#include "PackingDescriptor.h"

#include "ArtworkEnsure.h"
#include "JsonFileStore.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>
#include <QUrlQuery>
#include <QVector>

// Brief 17 K1, K4, K5, K7, K11, K25. Every packing-specific is a value here:
// the two endpoint shapes, the wardrobe gates, the last-good file keyed on
// sanitized TP_PACKING_EMAIL, and the tap rules over item state. AssetChannel
// runs them and learns nothing about travelers or suitcases.
//
// D-1: K9 used to read "PATCH items.state". Migration 020 step 1.20 deletes
// that column - one item's state was shared by every trip (S12) - and
// `packing_plans.item_states` carries it per (trip, traveler). So the state is
// a field of the plan row this file already fetches, and the write is an
// envelope on the shared offline queue rather than a PATCH from here.

namespace {

const QLatin1StringView kServiceEmail("artwork-client@tripplanner.local");
const QLatin1StringView kPackingEmailKey("packingEmail");
const QLatin1StringView kTripIdKey("tripId");
const QLatin1StringView kPlansKey("plans");
const QLatin1StringView kTravelerKey("selectedTravelerId");

QUrl recordsUrl(const QUrl &base, const QString &collection)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/") + collection
                + QStringLiteral("/records"));
    return url;
}

QUrl packingScopesUrl(const QUrl &base)
{
    QUrl url = recordsUrl(base, QStringLiteral("scopes"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    url.setQuery(query);
    return url;
}

QUrl packingPlansUrl(const QUrl &base, const QString &tripId)
{
    QUrl url = recordsUrl(base, QStringLiteral("packing_plans"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("trip=") + ArtworkEnsure::quoteFilter(tripId));
    query.addQueryItem(QStringLiteral("expand"), QStringLiteral("traveler.user"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    url.setQuery(query);
    return url;
}

QJsonObject packingStatesOf(const QJsonObject &plan)
{
    return plan.value(QStringLiteral("item_states")).toObject();
}

QJsonObject packingTapStates(const QJsonObject &states, const QStringList &includeIds,
                             const QString &itemId, bool packed)
{
    // An item this plan does not include has no state to change, and an empty
    // id names none at all. Both answer with nothing rather than a map.
    if (itemId.isEmpty() || !includeIds.contains(itemId))
        return {};
    const QString current = states.value(itemId).toString();
    // K9: `worn` and `to_buy` are not a packed/unpacked axis, so a tap on one
    // is not an edit the screen may make.
    if (current == QLatin1String("worn") || current == QLatin1String("to_buy"))
        return {};
    const QString target = packed ? QStringLiteral("packed") : QStringLiteral("owned");
    if (current == target)
        return {};
    // The WHOLE map, because `packing_plans.item_states` is one JSON field and
    // section 6.9 merges a field, not a key inside one.
    QJsonObject next = states;
    next.insert(itemId, target);
    return next;
}

bool packingEmailAllowed(const QString &email)
{
    const QString trimmed = email.trimmed();
    if (trimmed.isEmpty())
        return false;
    return trimmed.compare(kServiceEmail, Qt::CaseInsensitive) != 0;
}

QString packingSanitizeEmail(const QString &email)
{
    QString out;
    out.reserve(email.size());
    const QString lower = email.trimmed().toLower();
    for (const QChar ch : lower) {
        const char latin = ch.toLatin1();
        if ((latin >= 'a' && latin <= 'z') || (latin >= '0' && latin <= '9'))
            out.append(ch);
        else
            out.append(QLatin1Char('_'));
    }
    return out;
}

QStringList idListOf(const QJsonValue &value)
{
    QStringList ids;
    if (value.isString()) {
        const QString id = value.toString();
        if (!id.isEmpty())
            ids.append(id);
        return ids;
    }
    if (!value.isArray())
        return ids;
    for (const QJsonValue &entry : value.toArray()) {
        if (entry.isString()) {
            const QString id = entry.toString();
            if (!id.isEmpty())
                ids.append(id);
        } else if (entry.isObject()) {
            const QString id = entry.toObject().value(QStringLiteral("id")).toString();
            if (!id.isEmpty())
                ids.append(id);
        }
    }
    return ids;
}

bool moduleIsWardrobe(const QJsonValue &modules)
{
    if (modules.isString())
        return modules.toString() == QLatin1String("wardrobe");
    if (!modules.isArray())
        return false;
    for (const QJsonValue &entry : modules.toArray()) {
        if (entry.toString() == QLatin1String("wardrobe"))
            return true;
    }
    return false;
}

bool packingIsWardrobeMember(const QJsonArray &scopes, const QString &userId)
{
    if (userId.isEmpty())
        return false;
    for (const QJsonValue &value : scopes) {
        const QJsonObject scope = value.toObject();
        if (!moduleIsWardrobe(scope.value(QStringLiteral("enabled_modules"))))
            continue;
        if (idListOf(scope.value(QStringLiteral("members"))).contains(userId))
            return true;
    }
    return false;
}

bool packingIsWardrobeEditor(const QJsonArray &scopes, const QString &userId)
{
    if (userId.isEmpty())
        return false;
    for (const QJsonValue &value : scopes) {
        const QJsonObject scope = value.toObject();
        if (!moduleIsWardrobe(scope.value(QStringLiteral("enabled_modules"))))
            continue;
        if (idListOf(scope.value(QStringLiteral("editors"))).contains(userId))
            return true;
    }
    return false;
}

QString travelerIdOf(const QJsonObject &plan)
{
    const QJsonValue traveler = plan.value(QStringLiteral("traveler"));
    if (traveler.isString())
        return traveler.toString();
    if (traveler.isObject())
        return traveler.toObject().value(QStringLiteral("id")).toString();
    return {};
}

int statusRank(const QString &status)
{
    if (status == QLatin1String("active"))
        return 0;
    if (status == QLatin1String("packed"))
        return 1;
    if (status == QLatin1String("draft"))
        return 2;
    return 3;
}

QJsonArray packingVisiblePlans(const QJsonArray &items)
{
    QVector<QJsonObject> picked;
    QHash<QString, int> indexByTraveler;
    for (const QJsonValue &value : items) {
        const QJsonObject plan = value.toObject();
        const QString status = plan.value(QStringLiteral("status")).toString();
        if (status == QLatin1String("archived"))
            continue;
        const QString traveler = travelerIdOf(plan);
        const int rank = statusRank(status);
        const auto found = indexByTraveler.constFind(traveler);
        if (found == indexByTraveler.cend()) {
            indexByTraveler.insert(traveler, picked.size());
            picked.append(plan);
            continue;
        }
        const int at = found.value();
        if (rank < statusRank(picked.at(at).value(QStringLiteral("status")).toString()))
            picked[at] = plan;
    }
    QJsonArray out;
    for (const QJsonObject &plan : picked)
        out.append(plan);
    return out;
}

QString lastGoodPath(const QString &root, const QString &email)
{
    const QString safe = packingSanitizeEmail(email);
    if (root.isEmpty() || safe.isEmpty())
        return {};
    return QDir(root).filePath(QStringLiteral("last-good-") + safe
                               + QStringLiteral(".json"));
}

bool packingCacheRead(const QString &root, const QString &email, const QString &tripId,
                      QJsonObject *out)
{
    if (!out || email.trimmed().isEmpty() || tripId.isEmpty())
        return false;
    if (!packingEmailAllowed(email))
        return false;
    QJsonObject doc;
    if (!JsonFileStore::read(lastGoodPath(root, email), &doc))
        return false;
    if (doc.value(kPackingEmailKey).toString().compare(email, Qt::CaseInsensitive) != 0)
        return false;
    if (doc.value(kTripIdKey).toString() != tripId)
        return false;
    *out = doc;
    return true;
}

bool packingCacheWrite(const QString &root, const QString &email, const QJsonObject &doc)
{
    if (!packingEmailAllowed(email))
        return false;
    const QString path = lastGoodPath(root, email);
    if (path.isEmpty())
        return false;
    return JsonFileStore::write(path, doc);
}

void packingCacheClearTrip(const QString &root, const QString &email, const QString &tripId)
{
    if (!packingEmailAllowed(email) || tripId.isEmpty())
        return;
    QJsonObject doc;
    if (!JsonFileStore::read(lastGoodPath(root, email), &doc))
        return;
    if (doc.value(kTripIdKey).toString() != tripId)
        return;
    QFile::remove(lastGoodPath(root, email));
}

} // namespace

const AssetDescriptor kPackingDescriptor{
    QLatin1StringView("packing"),
    QLatin1StringView("packing_plans"),
    false, // D-1: the client writes packing_plans.item_states, and only via the queue.
    false,
    nullptr,
    nullptr,
    nullptr,
    {nullptr, nullptr},
    0, // no poll; PackScreen visibility is the only ensure
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
     nullptr, nullptr, nullptr},
    {
        packingScopesUrl,
        packingPlansUrl,
        packingStatesOf,
        packingTapStates,
        packingEmailAllowed,
        packingSanitizeEmail,
        packingIsWardrobeMember,
        packingIsWardrobeEditor,
        packingVisiblePlans,
        packingCacheRead,
        packingCacheWrite,
        packingCacheClearTrip,
    },
};
