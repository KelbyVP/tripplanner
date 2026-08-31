#pragma once

#include "DayIdentity.h"

#include <QDateTime>
#include <QString>

#include <optional>

/// Brief 15 K9 / K22. Pure stamp math. No EXIF field: the in-app path cannot
/// treat a self-written tag as a source.

struct DayStamp {
    QString date;
    QString dayId;
    QString portName;
    std::optional<int> shipOffsetMin;
    QString offsetSource;
    QString occasionId;
};

struct ClockInput {
    QDateTime utc;
    QDateTime wall;
    int dayOffsetMin{0};
    QString offsetSource;
};

struct ClockStamp {
    QDateTime shipAt;
    QDateTime wallAt;
    int detectedOffsetMin{0};
    double confidence{0};
    QString source;
};

DayStamp dayStampFrom(const DayIdentityRow *day);
ClockStamp stamp(const ClockInput &in);
