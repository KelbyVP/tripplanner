#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>

/// Visible-day stamp. date is yyyy-MM-dd or empty when no day is bound.
struct DayStamp {
    QString date;
    QString dayId;
    QString portName;
    int shipOffsetMin{0};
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
    double confidence{0.0};
    QString source;
};

/// Offset from extra.ship_time_offset_min. A present 0 is a hit.
DayStamp resolveDayOffset(const QJsonObject &extra);

/// Same mapper. fixtureOffset is used only when the extra key is not a number.
DayStamp resolveDayOffset(const QJsonObject &extra, int fixtureOffset);

/// Ship and wall stamps. Source is day_field or unknown; never an EXIF path.
ClockStamp stampClock(const ClockInput &in);
