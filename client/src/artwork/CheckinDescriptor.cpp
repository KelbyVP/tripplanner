#include "CheckinDescriptor.h"

#include "ArtworkEnsure.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonValue>
#include <QUrlQuery>

// Brief 14 K15, K16, K23, K25. Every check-in specific is a value here: the
// three endpoint shapes, the create body, the actor gate, the {listed, items}
// store and the one pending create. AssetChannel runs them and learns nothing
// about travelers, consent, or what a check-in may carry.

namespace {

/// K16. The artwork worker is a member of Scope A - seed-artwork-client.mjs
/// makes it one - so the server would serve it every check-in in the party. It
/// is not a person on a pier, so the client never asks. Spelled here because
/// this is the file that decides who may share; ArtworkSession spells the same
/// name for the opposite purpose, as the DEFAULT login.
const QLatin1StringView kServiceEmail("artwork-client@tripplanner.local");

const QLatin1StringView kItemsKey("items");
const QLatin1StringView kListedKey("listed");

QUrl recordsUrl(const QUrl &base, const QString &collection)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/") + collection
                + QStringLiteral("/records"));
    return url;
}

/// K16 step 2. One row is all the answer there is; the row's contents are not
/// read, only its existence.
QUrl checkinTravelerProbeUrl(const QUrl &base, const QString &userId)
{
    QUrl url = recordsUrl(base, QStringLiteral("travelers"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("user = ") + ArtworkEnsure::quoteFilter(userId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    url.setQuery(query);
    return url;
}

/// K25's fallback. The caption path's own day lookup, by date. It carries no
/// trip clause because there is nothing here to clause it with - which is
/// exactly why the Brief 10 snapshot ids are tried first, and why the trip and
/// scope are copied OFF the returned day rather than assumed.
QUrl checkinDayByDateUrl(const QUrl &base, const QString &date)
{
    QUrl url = recordsUrl(base, QStringLiteral("days"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("date ~ ") + ArtworkEnsure::quoteFilter(date));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    url.setQuery(query);
    return url;
}

/// K6, K10, K23. Newest first because latest-per-author is the rule; the author
/// expanded because the card paints a display name and never an id; 200 rows
/// because four travelers tapping through an afternoon outrun the default page
/// of 30, and a dropped page drops a whole author from the card.
QUrl checkinListUrl(const QUrl &base, const QString &tripId)
{
    QUrl url = recordsUrl(base, QStringLiteral("checkins"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("200"));
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("-created"));
    query.addQueryItem(QStringLiteral("expand"), QStringLiteral("created_by"));
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("trip = ") + ArtworkEnsure::quoteFilter(tripId));
    url.setQuery(query);
    return url;
}

QUrl checkinCreateUrl(const QUrl &base)
{
    return recordsUrl(base, QStringLiteral("checkins"));
}

/// K5 and K8. Five keys at most, and there is no sixth that could carry a
/// position: the collection has no column for one, and this body has no place
/// to invent one. A missing slack is MISSING, not zero - zero is a traveler
/// with no minutes left, which is the loudest thing the card can say.
QJsonObject checkinCreateBody(const QString &status, bool hasSlack, int slackMinutes,
                             const QString &tripId, const QString &dayId,
                             const QString &scope)
{
    QJsonObject body;
    body.insert(QStringLiteral("status"), status);
    body.insert(QStringLiteral("trip"), tripId);
    if (!dayId.isEmpty())
        body.insert(QStringLiteral("day"), dayId);
    if (!scope.isEmpty())
        body.insert(QStringLiteral("scope"), scope);
    if (hasSlack)
        body.insert(QStringLiteral("slack_minutes"), slackMinutes);
    return body;
}

bool checkinActorAllowed(const QString &email)
{
    const QString trimmed = email.trimmed();
    // An empty login is the service account too: AssetChannel falls back to it
    // when no email was configured, so treating empty as "some other person"
    // would open the gate for the very login it exists to close.
    if (trimmed.isEmpty())
        return false;
    return trimmed.compare(kServiceEmail, Qt::CaseInsensitive) != 0;
}

QString storePath(const QString &root, const QString &userId, const QString &suffix)
{
    return QDir(root).filePath(userId + suffix);
}

QJsonObject readObject(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

bool writeObject(const QString &root, const QString &path, const QJsonObject &object)
{
    if (!QDir().mkpath(root))
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(QJsonDocument(object).toJson(QJsonDocument::Compact)) >= 0;
}

bool checkinCacheRead(const QString &root, const QString &userId, bool *listed,
                      QJsonArray *items)
{
    if (root.isEmpty() || userId.isEmpty() || !listed || !items)
        return false; // an unset root is a miss, never the working directory
    const QJsonObject store = readObject(
        storePath(root, userId, QStringLiteral(".json")));
    if (!store.value(kListedKey).isBool() || !store.value(kItemsKey).isArray())
        return false;
    // An empty array is a HIT: the trip is known to carry no shared rows, and
    // the card must stay empty rather than refilling from the design fixture.
    *listed = store.value(kListedKey).toBool();
    *items = store.value(kItemsKey).toArray();
    return true;
}

bool checkinCacheWrite(const QString &root, const QString &userId, bool listed,
                       const QJsonArray &items)
{
    if (root.isEmpty() || userId.isEmpty())
        return false;
    QJsonObject store;
    store.insert(kListedKey, listed);
    store.insert(kItemsKey, items); // raw server rows, never a painted line
    return writeObject(root, storePath(root, userId, QStringLiteral(".json")), store);
}

/// The pending file's name. A login is not a filename - it carries an `@` and
/// dots - so every character outside a-z0-9 becomes a dash. Two logins still
/// map to two names, which is the property that matters: a tap queued by one
/// traveler must never be sent as another.
QString pendingPathFor(const QString &root, const QString &actorKey)
{
    QString safe;
    safe.reserve(actorKey.size());
    for (const QChar ch : actorKey.toLower()) {
        safe.append((ch.isLetterOrNumber() && ch.unicode() < 128) ? ch
                                                                  : QLatin1Char('-'));
    }
    return QDir(root).filePath(safe + QStringLiteral(".pending.json"));
}

bool checkinPendingRead(const QString &root, const QString &actorKey, QJsonObject *out)
{
    if (root.isEmpty() || actorKey.isEmpty() || !out)
        return false;
    const QJsonObject body = readObject(pendingPathFor(root, actorKey));
    if (body.value(QStringLiteral("status")).toString().isEmpty())
        return false;
    *out = body;
    return true;
}

bool checkinPendingWrite(const QString &root, const QString &actorKey,
                         const QJsonObject &body)
{
    if (root.isEmpty() || actorKey.isEmpty())
        return false;
    // One file per login, truncated: K6's "the newest tap replaces the one
    // before it" is the write mode, not a list the sender has to prune.
    return writeObject(root, pendingPathFor(root, actorKey), body);
}

void checkinPendingClear(const QString &root, const QString &actorKey)
{
    if (root.isEmpty() || actorKey.isEmpty())
        return;
    QFile::remove(pendingPathFor(root, actorKey));
}

} // namespace

const AssetDescriptor kCheckinDescriptor{
    QLatin1StringView("checkins"),
    QLatin1StringView("checkins"),
    false, // K6: this one appends. It never PATCHes and never DELETEs.
    false,
    nullptr,
    nullptr,
    nullptr,
    {nullptr, nullptr},
    15000, // the repository owns the timer; this is its interval.
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr},
    {
        checkinTravelerProbeUrl,
        checkinDayByDateUrl,
        checkinListUrl,
        checkinCreateUrl,
        checkinCreateBody,
        checkinActorAllowed,
        checkinCacheRead,
        checkinCacheWrite,
        checkinPendingRead,
        checkinPendingWrite,
        checkinPendingClear,
    },
};
