#pragma once

#include "core/RepoTypes.h"
#include "TripRepositorySignals.h"

#include <QDate>

class ITripDays
{
public:
    virtual ~ITripDays() = default;

    virtual TripRepositorySignals &notifier() = 0;
    virtual const TripSnapshot &snapshot() const = 0;
    virtual const DayRow *visibleDay() const = 0;
    /// The active calendar as domain rows - live, last-good, or fixture. The
    /// caller keys artwork and captions off these and never asks which source
    /// answered (Brief 10 K5, K14).
    virtual QVector<DayRow> days() const = 0;
    virtual bool selectDate(QDate date) = 0;
    virtual bool selectPrevDay() = 0;
    virtual bool selectNextDay() = 0;
    virtual bool selectLiveDay() = 0;
    virtual void refresh() = 0;
    virtual Source source() const = 0;
};
