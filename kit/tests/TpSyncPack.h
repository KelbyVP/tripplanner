#pragma once

// The shipped synced-collections pack, read from the tree.
//
// Shared harness rather than a helper per suite: three test files needed the
// same two lines, and a copy of them is exactly the second author the pack
// exists to stop - a suite that drifted to a different pack file, or picked a
// collection by name, would be testing something the migrations never agreed
// to. `host/tests/schema/synced_collections_twin.test.js` holds this file's
// contents to the schema in both directions, so what a suite reads here has
// already been checked.

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

namespace TpSyncPack {

inline QJsonObject shippedSyncPack()
{
    QFile file(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/kit/data/sync_collections/packs/2026.09.1.json"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

/// The first collection the pack declares. A suite needs A synced collection,
/// not a particular one; naming one would pin it to a product decision the
/// pack is allowed to revisit.
inline QString firstSyncedCollection(const QJsonObject &pack)
{
    const QJsonArray rows = pack.value(QStringLiteral("syncs")).toArray();
    return rows.isEmpty() ? QString()
                          : rows.at(0).toObject().value(QStringLiteral("name")).toString();
}

} // namespace TpSyncPack
