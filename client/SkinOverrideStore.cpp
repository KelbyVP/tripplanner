#include "SkinOverrideStore.h"

#include "JsonFileStore.h"

namespace {

constexpr int kVersion = 1;

} // namespace

SkinOverrideStore::SkinOverrideStore(const QString &storeRoot)
    : m_root(storeRoot)
{
}

void SkinOverrideStore::setStoreRoot(const QString &storeRoot)
{
    m_root = storeRoot;
}

QString SkinOverrideStore::filePath() const
{
    if (m_root.isEmpty())
        return QString();
    return m_root + QStringLiteral("/skin/category-map.json");
}

QHash<QString, QString> SkinOverrideStore::load() const
{
    QHash<QString, QString> out;
    if (m_root.isEmpty())
        return out;

    QJsonObject body;
    if (!JsonFileStore::read(filePath(), &body))
        return out;
    if (body.value(QStringLiteral("version")).toInt() != kVersion)
        return out;

    const QJsonObject categories = body.value(QStringLiteral("categories")).toObject();
    for (const QString &categoryId : categories.keys())
        out.insert(categoryId, categories.value(categoryId).toString());
    return out;
}

bool SkinOverrideStore::save(const QJsonObject &categories) const
{
    if (m_root.isEmpty())
        return true;

    QJsonObject body;
    body.insert(QStringLiteral("version"), kVersion);
    body.insert(QStringLiteral("categories"), categories);
    return JsonFileStore::write(filePath(), body);
}
