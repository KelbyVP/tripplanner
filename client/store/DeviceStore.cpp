#include "store/DeviceStore.h"

#include <QDir>
#include <QFileInfo>

#include <utility>

namespace {

/// An empty root stays empty. `QFileInfo("").absoluteFilePath()` is the working
/// directory, so normalising an empty root would turn "this store holds
/// nothing" into "this store writes wherever the app happened to start".
QString normalize(const QString &root)
{
    if (root.isEmpty())
        return QString();
    return QDir::cleanPath(QFileInfo(root).absoluteFilePath());
}

} // namespace

DeviceStore::DeviceStore(const QString &root)
    : m_root(normalize(root)), m_schema(), m_store(std::in_place, m_root, m_schema)
{
}

void DeviceStore::setRoot(const QString &root)
{
    m_root = normalize(root);
    m_store.emplace(m_root, m_schema);
}

QString DeviceStore::root() const
{
    return m_root;
}

QString DeviceStore::pathFor(const QString &collection) const
{
    return m_store->pathFor(collection);
}

kvp::store::IRecordStore &DeviceStore::records()
{
    return *m_store;
}

const kvp::store::IRecordStore &DeviceStore::records() const
{
    return *m_store;
}
