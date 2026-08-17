#pragma once

#include "CaptureClock.h"
#include "CaptureIndex.h"
#include "PhotoPicker.h"

#include <QString>
#include <QVector>

class ClockSource;
class IPlatformServices;
class StorageSource;

/// Copy-whole import of picked bytes. Never downscales or re-encodes.
class MediaImport
{
public:
    MediaImport(const QString &capturesRoot, CaptureIndex *index,
                StorageSource *storage, ClockSource *clock,
                const IPlatformServices *platform);

    void setDayStamp(const DayStamp &stamp);
    void setJoinScope(const QString &scopeKind, const QString &scopeId);

    struct Outcome {
        int imported{0};
        int duplicates{0};
        int refused{0};
        QString toast;
        QVector<CaptureRecord> rows;
    };

    Outcome importPicked(const QVector<PickedMedia> &items);

private:
    QString m_root;
    CaptureIndex *m_index{nullptr};
    StorageSource *m_storage{nullptr};
    ClockSource *m_clock{nullptr};
    const IPlatformServices *m_platform{nullptr};
    DayStamp m_day;
    QString m_scopeKind;
    QString m_scopeId;
};
