#pragma once

#include "TripData.h"

#include <QDate>
#include <QHash>
#include <QString>

/// captions_manifest.json. Does not touch the artwork table.
class CaptionsManifest
{
public:
    bool load(const QString &path);
    void clear() { m_entries.clear(); }
    CaptionEntry entry(const QDate &date) const;
    const QHash<QString, CaptionEntry> &entries() const { return m_entries; }

private:
    QHash<QString, CaptionEntry> m_entries;
};
