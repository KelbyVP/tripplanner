#pragma once

#include "ITripRepository.h"
#include "media/TripWindow.h"

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <optional>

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

bool bindingsDiffer(const QDateTime &a, const QDateTime &b, const TripWindow &trip);

/// Voyage days plus a C45 closing BinderDay on last.date.addDays(1) when absent.
/// Does not mutate the repository calendar (no extra Today swipe page).
TripWindow tripWindowFrom(const QVector<DayRow> &days);
