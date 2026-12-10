#include "store/CatalogSyncMarks.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {

const QString kMarksKey = QStringLiteral("sync_marks");
const QString kDirty = QStringLiteral("dirty");
const QString kAcked = QStringLiteral("acked");
const QString kTomb = QStringLiteral("tomb");
const QString kEcho = QStringLiteral("echo");
const QString kGen = QStringLiteral("gen");
const QString kUpdated = QStringLiteral("updated");

} // namespace

CatalogSyncMarks::CatalogSyncMarks(ScopedCatalogStore &store)
    : m_store(store)
{
}

QJsonObject CatalogSyncMarks::load() const
{
    bool found = false;
    const QString raw = m_store.metaValue(kMarksKey, &found);
    if (!found || raw.isEmpty())
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    return doc.isObject() ? doc.object() : QJsonObject();
}

void CatalogSyncMarks::save(const QJsonObject &all)
{
    m_store.setMetaValue(kMarksKey,
                         QString::fromUtf8(QJsonDocument(all).toJson(QJsonDocument::Compact)));
}

QJsonObject CatalogSyncMarks::rowOf(const QJsonObject &all, const QString &id)
{
    return all.value(id).toObject();
}

bool CatalogSyncMarks::dirty(const QString &id) const
{
    return rowOf(load(), id).value(kDirty).toBool();
}

bool CatalogSyncMarks::acked(const QString &id) const
{
    return rowOf(load(), id).value(kAcked).toBool();
}

bool CatalogSyncMarks::tombstoned(const QString &id) const
{
    return rowOf(load(), id).value(kTomb).toBool();
}

bool CatalogSyncMarks::awaitingEcho(const QString &id) const
{
    return rowOf(load(), id).value(kEcho).toBool();
}

int CatalogSyncMarks::generation(const QString &id) const
{
    return rowOf(load(), id).value(kGen).toInt();
}

QString CatalogSyncMarks::updated(const QString &id) const
{
    return rowOf(load(), id).value(kUpdated).toString();
}

QStringList CatalogSyncMarks::tombstones() const
{
    QStringList ids;
    const QJsonObject all = load();
    for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
        if (it.value().toObject().value(kTomb).toBool())
            ids.append(it.key());
    }
    ids.sort();
    return ids;
}

int CatalogSyncMarks::noteLocal(const QString &id)
{
    if (id.isEmpty())
        return 0;
    QJsonObject all = load();
    QJsonObject row = rowOf(all, id);
    const int gen = row.value(kGen).toInt() + 1;
    row.insert(kGen, gen);
    row.insert(kDirty, true);
    row.insert(kEcho, false);
    row.insert(kTomb, false);
    if (!row.contains(kAcked))
        row.insert(kAcked, false);
    all.insert(id, row);
    save(all);
    return gen;
}

void CatalogSyncMarks::noteRemote(const QString &id, const QString &remoteUpdated)
{
    if (id.isEmpty())
        return;
    QJsonObject all = load();
    QJsonObject row = rowOf(all, id);
    if (row.value(kTomb).toBool())
        return;
    row.insert(kDirty, false);
    row.insert(kAcked, true);
    row.insert(kEcho, false);
    row.insert(kTomb, false);
    if (!remoteUpdated.isEmpty())
        row.insert(kUpdated, remoteUpdated);
    all.insert(id, row);
    save(all);
}

void CatalogSyncMarks::ackIfGeneration(const QString &id, int generation,
                                       const QString &serverUpdated)
{
    if (id.isEmpty())
        return;
    QJsonObject all = load();
    QJsonObject row = rowOf(all, id);
    if (row.value(kTomb).toBool() || row.value(kGen).toInt() != generation)
        return;
    row.insert(kDirty, false);
    row.insert(kAcked, true);
    row.insert(kEcho, true);
    if (!serverUpdated.isEmpty())
        row.insert(kUpdated, serverUpdated);
    all.insert(id, row);
    save(all);
}

void CatalogSyncMarks::noteServerHasRow(const QString &id)
{
    if (id.isEmpty())
        return;
    QJsonObject all = load();
    QJsonObject row = rowOf(all, id);
    if (row.value(kTomb).toBool())
        return;
    row.insert(kAcked, true);
    all.insert(id, row);
    save(all);
}

int CatalogSyncMarks::noteTombstone(const QString &id)
{
    if (id.isEmpty())
        return 0;
    QJsonObject all = load();
    QJsonObject row = rowOf(all, id);
    const int gen = row.value(kGen).toInt() + 1;
    row.insert(kGen, gen);
    row.insert(kTomb, true);
    row.insert(kDirty, false);
    row.insert(kEcho, false);
    row.insert(kAcked, false);
    all.insert(id, row);
    save(all);
    return gen;
}

void CatalogSyncMarks::forgetMissingTombstones(const QSet<QString> &remoteIds)
{
    QJsonObject all = load();
    bool changed = false;
    const QStringList ids = all.keys();
    for (const QString &id : ids) {
        QJsonObject row = rowOf(all, id);
        if (!row.value(kTomb).toBool() || remoteIds.contains(id))
            continue;
        all.remove(id);
        changed = true;
    }
    if (changed)
        save(all);
}

void CatalogSyncMarks::dropTombstone(const QString &id)
{
    if (id.isEmpty())
        return;
    QJsonObject all = load();
    if (!rowOf(all, id).value(kTomb).toBool())
        return;
    all.remove(id);
    save(all);
}

void CatalogSyncMarks::clear()
{
    save(QJsonObject());
}
