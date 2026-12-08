#include "store/DeviceStore.h"

#include <QDir>
#include <QFileInfo>

#include <utility>

namespace {

QString normalize(const QString &root)
{
    if (root.isEmpty())
        return QString();
    return QDir::cleanPath(QFileInfo(root).absoluteFilePath());
}

} // namespace

DeviceStore::DeviceStore(const QString &root, Backend backend)
    : m_root(normalize(root))
    , m_backend(backend)
    , m_schema()
{
    rebuild();
}

void DeviceStore::rebuild()
{
    m_fileStore.reset();
    m_sqliteStore.reset();
    if (m_backend == Backend::Sqlite)
        m_sqliteStore.emplace(m_root, m_schema);
    else
        m_fileStore.emplace(m_root, m_schema);
}

void DeviceStore::setRoot(const QString &root)
{
    m_root = normalize(root);
    rebuild();
}

QString DeviceStore::root() const
{
    return m_root;
}

QString DeviceStore::databasePath() const
{
    return m_sqliteStore ? m_sqliteStore->databasePath() : QString();
}

QString DeviceStore::pathFor(const QString &collection) const
{
    if (m_sqliteStore)
        return m_sqliteStore->pathFor(collection);
    if (m_root.isEmpty() || collection.isEmpty())
        return QString();
    return QDir(m_root).filePath(collection + QStringLiteral(".json"));
}

kvp::store::IRecordStore &DeviceStore::records()
{
    if (m_sqliteStore)
        return *m_sqliteStore;
    return *m_fileStore;
}

const kvp::store::IRecordStore &DeviceStore::records() const
{
    if (m_sqliteStore)
        return *m_sqliteStore;
    return *m_fileStore;
}
