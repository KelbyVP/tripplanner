#include "store/FileKeyValueStore.h"

#include "JsonFileStore.h"

#include <QJsonObject>

FileKeyValueStore::FileKeyValueStore(const QString &path)
    : m_path(path)
{
    QJsonObject doc;
    if (!JsonFileStore::read(m_path, &doc))
        return;
    for (auto it = doc.begin(); it != doc.end(); ++it)
        m_values.insert(it.key(), it.value().toString());
}

kvp::Result<QString> FileKeyValueStore::value(const QString &key)
{
    const auto it = m_values.constFind(key);
    if (it == m_values.constEnd())
        return kvp::Result<QString>::failure(
            kvp::ErrorCode::NotFound,
            QStringLiteral("no value stored under ") + key);
    return kvp::Result<QString>::success(it.value());
}

kvp::Result<void> FileKeyValueStore::setValue(const QString &key,
                                              const QString &value)
{
    if (key.isEmpty())
        return kvp::Result<void>::failure(
            kvp::ErrorCode::NotFound,
            QStringLiteral("a key is required"));
    m_values.insert(key, value);
    QJsonObject doc;
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
        doc.insert(it.key(), it.value());
    if (JsonFileStore::write(m_path, doc))
        return kvp::Result<void>::success();
    m_values.remove(key);
    return kvp::Result<void>::failure(
        kvp::ErrorCode::Unknown,
        QStringLiteral("could not write ") + m_path);
}
