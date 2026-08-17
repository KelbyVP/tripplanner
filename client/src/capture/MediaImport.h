#pragma once

#include "CaptureClock.h"
#include "CaptureIndex.h"
#include "PhotoPicker.h"

#include <QDateTime>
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
    void setImportRoute(const QString &route);
    void setWriteOccasion(bool on);
    void setBoundDay(const QString &dayDate, const QString &dayId, int offsetMin,
                     const QString &offsetSource, const QDateTime &wall);
    void setBoundInstant(const QDateTime &wall, const QString &offsetSource);
    void setLibraryOrder(qint64 generationAdded, const QString &folderRoot);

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
    QString m_importRoute{QStringLiteral("picker")};
    bool m_writeOccasion{true};
    bool m_hasBoundDay{false};
    QString m_boundDate;
    QString m_boundDayId;
    int m_boundOffset{0};
    QString m_boundOffsetSource;
    QDateTime m_boundWall;
    qint64 m_generationAdded{0};
    QString m_folderRoot;
};
