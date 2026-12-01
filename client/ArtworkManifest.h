#pragma once

#include "TripData.h"

#include <QHash>
#include <QString>

/// artwork_manifest.json. A missing file leaves the table empty.
class ArtworkManifest
{
public:
    bool load(const QString &path);
    void clear() { m_entries.clear(); }
    ArtworkEntry entry(const QString &key) const { return m_entries.value(key); }
    const QHash<QString, ArtworkEntry> &entries() const { return m_entries; }

private:
    QHash<QString, ArtworkEntry> m_entries;
};
