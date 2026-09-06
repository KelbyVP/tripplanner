#include "sync/SyncedCollections.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>

using kvp::sync::CollectionRegistry;
using kvp::sync::ConflictPolicyKind;
using kvp::sync::SyncedCollection;

namespace SyncedCollections {

namespace {

void refuse(QStringList *refusals, const QString &reason)
{
    if (refusals)
        refusals->append(reason);
}

/// The qrc path of the shipped pack, aliased the way the walk manifest is: the
/// version lives in `pack_version` INSIDE the file, never in the path, so a
/// pack bump does not silently leave this reader pointing at a file that is no
/// longer there.
const char *const kShippedPackPath =
    ":/qt/qml/TripPlanner/assets/sync/synced_collections.json";

} // namespace

bool policyFromName(const QString &name, ConflictPolicyKind *out)
{
    if (!out)
        return false;
    if (name == QLatin1String("preserve-every-version")) {
        *out = ConflictPolicyKind::PreserveEveryVersion;
        return true;
    }
    if (name == QLatin1String("remote-envelope-wins")) {
        *out = ConflictPolicyKind::RemoteEnvelopeWins;
        return true;
    }
    return false;
}

CollectionRegistry fromPack(const QJsonObject &pack, QStringList *refusals)
{
    CollectionRegistry registry;
    const QJsonValue rows = pack.value(QStringLiteral("syncs"));
    if (!rows.isArray()) {
        refuse(refusals, QStringLiteral("the pack declares no syncs list"));
        return registry;
    }

    for (const QJsonValue &value : rows.toArray()) {
        const QJsonObject row = value.toObject();
        const QString name = row.value(QStringLiteral("name")).toString();
        if (name.isEmpty()) {
            refuse(refusals, QStringLiteral("a row with no name declares nothing"));
            continue;
        }

        SyncedCollection declared;
        declared.name = name;
        const QJsonValue key = row.value(QStringLiteral("natural_key"));
        if (!key.isArray()) {
            // Left empty on purpose: the library refuses a row with no natural
            // key and says why, so the refusal reads the same whether the key
            // was missing or malformed.
            refuse(refusals, name + QStringLiteral(": natural_key is not a list"));
        } else {
            for (const QJsonValue &field : key.toArray())
                declared.naturalKey.append(field.toString());
        }
        declared.tombstones = row.value(QStringLiteral("tombstones")).toBool();

        const QString policy = row.value(QStringLiteral("policy")).toString();
        if (!policyFromName(policy, &declared.policy)) {
            refuse(refusals,
                   name + QStringLiteral(": ") + policy
                       + QStringLiteral(" is not a policy this build can resolve"));
            continue;
        }

        const QStringList wrong = registry.declare(declared);
        for (const QString &reason : wrong)
            refuse(refusals, reason);
    }
    return registry;
}

CollectionRegistry shipped()
{
    // Parsed once: the pack is immutable curated data, and every enqueue asks
    // the registry whether the collection may leave the device.
    static const CollectionRegistry registry = [] {
        QFile file{QString::fromLatin1(kShippedPackPath)};
        if (!file.open(QIODevice::ReadOnly))
            return CollectionRegistry();
        return fromPack(QJsonDocument::fromJson(file.readAll()).object());
    }();
    return registry;
}

} // namespace SyncedCollections
