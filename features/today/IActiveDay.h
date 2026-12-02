#pragma once

#include <QDate>

class ITripRepository;
struct DayRow;

/// The active day selection Today holds: prev, next, live, a date, and the
/// last date the device remembered.
class IActiveDay
{
public:
    virtual ~IActiveDay() = default;

    virtual void setRepository(ITripRepository *repo) = 0;
    virtual void selectPrevDay() = 0;
    virtual void selectNextDay() = 0;
    virtual void selectLiveDay() = 0;
    virtual void selectDate(const QDate &date) = 0;
    virtual bool restoreLastDate() = 0;
    virtual bool canGoPrev() const = 0;
    virtual bool canGoNext() const = 0;
    virtual bool isLiveDay() const = 0;
    virtual const DayRow *visibleDay() const = 0;
};
