#pragma once

#include "ITripRepository.h"
#include "capture/CaptureIndex.h"

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

struct BinderDay {
    QDate date;
    QString id;
    std::optional<int> shipOffsetMin;
};

struct BinderOccasion {
    QString id;
    QDate day;
    QString start;
    QString end;
    std::optional<CaptureCoords> place;
};

struct TripWindow {
    QDate start;
    QDate end;
    QVector<BinderDay> days;
    QVector<BinderOccasion> occasions;
};

struct BindResult {
    bool inWindow{false};
    bool needsDay{false};
    QString dayDate;
    QString dayId;
    std::optional<int> shipOffsetMin;
    QString occasionId;
    QStringList occasionChips;
};

BindResult bindDay(const QDateTime &utc, const TripWindow &trip,
                   std::optional<CaptureCoords> fix = std::nullopt);

/// Voyage days plus a C45 closing BinderDay on last.date.addDays(1) when absent.
/// Does not mutate the repository calendar (no extra Today swipe page).
TripWindow tripWindowFrom(const QVector<DayRow> &days);
