#include "PackItemStore.h"

#include "AppPaths.h"

#include <algorithm>

PackItemStore *PackItemStore::defaultStore()
{
    static PackItemStore store;
    return &store;
}

PackItemStore::PackItemStore(QObject *parent)
    : QObject(parent)
    , m_backend(QStringLiteral("pack_items"), QStringLiteral("pack_items"))
{
    load();
}

void PackItemStore::setStoragePath(const QString &path)
{
    if (m_storagePath == path)
        return;
    m_storagePath = path;
    load();
    emit itemsChanged();
}

QString PackItemStore::storagePath() const
{
    return m_storagePath.isEmpty() ? defaultStoragePath() : m_storagePath;
}

QString PackItemStore::databasePath() const
{
    return m_backend.databasePath();
}

void PackItemStore::setScopeId(const QString &scopeId)
{
    const QString normalized = ScopedCatalogStore::normalizeScopeId(scopeId);
    if (m_scopeId == normalized)
        return;
    m_scopeId = normalized;
    load();
    emit itemsChanged();
}

QVector<CustomPackItem> PackItemStore::forTrip(const QString &tripId) const
{
    QVector<CustomPackItem> out;
    for (const CustomPackItem &item : m_items) {
        if (item.tripId == tripId)
            out.append(item);
    }
    return out;
}

bool PackItemStore::contains(const QString &id) const
{
    for (const CustomPackItem &item : m_items) {
        if (item.id == id)
            return true;
    }
    return false;
}

void PackItemStore::saveItem(const CustomPackItem &item)
{
    if (item.id.trimmed().isEmpty() || item.name.trimmed().isEmpty())
        return;

    CustomPackItem normalized = item;
    normalized.name = normalized.name.trimmed();
    if (normalized.category.trimmed().isEmpty())
        normalized.category = QStringLiteral("essential");

    bool found = false;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == normalized.id) {
            m_items[i] = normalized;
            found = true;
            break;
        }
    }
    if (!found)
        m_items.append(normalized);

    m_backend.configure(storagePath(), m_scopeId);
    m_backend.upsert(normalized.id, normalized.toJson());
    emit itemsChanged();
}

bool PackItemStore::setPacked(const QString &id, bool packed)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id) {
            if (m_items.at(i).packed == packed)
                return true;
            m_items[i].packed = packed;
            m_backend.configure(storagePath(), m_scopeId);
            m_backend.upsert(m_items.at(i).id, m_items.at(i).toJson());
            emit itemsChanged();
            return true;
        }
    }
    return false;
}

void PackItemStore::removeItem(const QString &id)
{
    const auto before = m_items.size();
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(),
                                 [&](const CustomPackItem &i) { return i.id == id; }),
                  m_items.end());
    if (m_items.size() == before)
        return;

    m_backend.configure(storagePath(), m_scopeId);
    m_backend.remove(id);
    emit itemsChanged();
}

void PackItemStore::clear()
{
    m_items.clear();
    m_backend.configure(storagePath(), m_scopeId);
    m_backend.clearScope();
    emit itemsChanged();
}

void PackItemStore::load()
{
    m_items.clear();
    m_backend.configure(storagePath(), m_scopeId);
    const QVector<QJsonObject> rows = m_backend.loadAll();
    for (const QJsonObject &obj : rows) {
        const CustomPackItem item = CustomPackItem::fromJson(obj);
        if (!item.id.isEmpty() && !item.name.isEmpty())
            m_items.append(item);
    }
}

QString PackItemStore::defaultStoragePath() const
{
    return AppPaths::appData() + QStringLiteral("/pack_items.sqlite");
}
