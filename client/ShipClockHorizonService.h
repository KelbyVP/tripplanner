#pragma once

#include "ITripRepository.h"
#include <QString>
#include <QVector>
#include <QDate>
#include <optional>

struct ClockChangeAdvisory {
    QDate date; // The day the advisory applies to (tonight means going into date+1)
    int deltaMinutes{0}; // +60, -60, etc.
    QString message; // Human-readable message
};

class ShipClockHorizonService {
public:
    static ClockChangeAdvisory checkTonight(const QVector<DayRow>& days, QDate today);
    static QVector<ClockChangeAdvisory> allChanges(const QVector<DayRow>& days);
    static ClockChangeAdvisory checkTonight(const ITripRepository& repo);
};
