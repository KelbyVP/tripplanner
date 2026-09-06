#pragma once

#include "capture/ClockAnchor.h"
#include "capture/DayBinder.h"

#include <QDate>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

/// K39 ranked shortlist for a Needs-a-day item. Brief 18 paints chips.

struct NeedsDayItem {
    QString id;
    qint64 wallMs{0};
    std::optional<qint64> utcMs;
    QString offsetSource;
    QString mediaRung;
    bool selfDating{false};
    qint64 generationAdded{0};
    QString deviceLocalId;
    bool cameraWritten{true};
    QString directory;
    bool hasGps{false};
    qint64 gpsUtcMs{0};
    bool mtimeOnly{false};
};

struct NeighbourDay {
    QString id;
    qint64 generationAdded{0};
    QString dayDate;
    QString dayId;
    QString deviceLocalId;
    bool cameraWritten{true};
    QString directory;
    bool placed{true};
    qint64 dateFieldMs{0};
};

struct ShortlistChip {
    QString dayDate;
    QString dayId;
    double weight{0};
};

struct DayShortlist {
    QString confidenceWord;
    QString reasonLine;
    QString useForNext7;
    QVector<ShortlistChip> chips;
    QStringList plainDays;
    bool preselected{false};
    bool estimateMarker{false};
    QString rung;
    QString shipClockHour;
    bool anchorsRead{false};
    QVector<int> candidateOffsetsMin;
};

struct ShortlistInput {
    NeedsDayItem item;
    QVector<ClockAnchor> anchors;
    TripWindow trip;
    QVector<NeighbourDay> neighbours;
    QVector<NeedsDayItem> sessionItems;
    QString confirmedDay;
    /// nullopt follows clockJumpRungsAvailable(), which on Windows answers from
    /// the recorded W4 reading: off until this device has been seen to sleep.
    std::optional<bool> jumpRungsOverride;
    QSet<QDate> scheduledJumpNights;
};

QSet<QDate> scheduledJumpNights(const TripWindow &trip);
DayShortlist rankNeedsDay(const ShortlistInput &in);
/// Camera wall for a GPS (A2) photo. Distinct from gpsUtcMs so 5b can
/// solve skew. Prefers DateTimeOriginal (alt), then DATE_TAKEN.
qint64 gpsSessionWallMs(qint64 gpsUtcMs, qint64 dateTakenMs, qint64 altMs, bool hasAlt);
