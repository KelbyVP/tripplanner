#pragma once

#include "IClock.h"
#include "TripData.h"

#include <QDate>
#include <QVector>

/// The selected day of a loaded calendar. FixtureTrip owns one.
class DayCursor
{
public:
    int index() const { return m_selected; }
    void setIndex(int index) { m_selected = index; }

    static int indexOfLiveDate(const QVector<TripData> &days, QDate liveDate,
                               const IClock &clock);

    /// Clamps `index` into the day list. An empty list selects 0.
    static int clamped(int index, int dayCount);

    bool selectDate(const QVector<TripData> &days, QDate date);
    bool selectPrev(int dayCount);
    bool selectNext(int dayCount);
    bool selectLive(const QVector<TripData> &days, QDate liveDate, const IClock &clock);

    bool canGoPrev() const { return m_selected > 0; }
    bool canGoNext(int dayCount) const { return m_selected + 1 < dayCount; }
    bool isLiveDay(const QVector<TripData> &days, QDate liveDate) const;

private:
    int m_selected{0};
};
