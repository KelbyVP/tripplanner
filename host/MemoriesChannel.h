#pragma once

#include "media/CaptureRecord.h"

#include <QByteArray>
#include <QString>
#include <QVector>

class AssetChannel;

struct MemoryFetch {
    CaptureRecord record;
    QByteArray bytes;
};

/// Memories half of the asset channel. The channel object still answers the
/// public calls; this type owns the list and the file download.
class MemoriesChannel
{
public:
    explicit MemoriesChannel(AssetChannel &owner) : m_owner(&owner) {}

    void ensureMemories();
    void refreshMemories();
    QString memoryState() const;
    QString memoryLastError() const;
    QVector<MemoryFetch> memoryRows() const;
    void listMemories(int page);
    void downloadMemoryFiles();
    void finishMemories(const QString &state, const QString &error);

private:
    AssetChannel *m_owner;
};
