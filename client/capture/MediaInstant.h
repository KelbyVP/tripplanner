#pragma once

#include "capture/DayBinder.h"

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>

enum class InstantConfidence { None, Low, Medium, High };

struct MediaInstantInput {
    QString kind;
    QByteArray bytes;
    qint64 dateTakenMs{0};
    QDateTime mtime;
    QDate tripStart;
    QDate tripEnd;
    TripWindow trip;
};

struct MediaInstant {
    QDateTime utc;
    QString offsetSource;
    InstantConfidence confidence{InstantConfidence::None};
    QString rung;
    bool valid{false};
    bool forceNeedsDay{false};
    QDateTime altUtc;
    bool hasAlt{false};
};

MediaInstant resolveMediaInstant(const MediaInstantInput &in);
