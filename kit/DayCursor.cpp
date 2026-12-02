#include "DayCursor.h"

int DayCursor::indexOfLiveDate(const QVector<TripData> &days, QDate liveDate,
                               const IClock &clock)
{
    if (liveDate.isValid()) {
        for (int i = 0; i < days.size(); ++i) {
            if (days.at(i).date == liveDate)
                return i;
        }
    }
    const QDate today = clock.wallNow().date();
    for (int i = 0; i < days.size(); ++i) {
        if (days.at(i).date == today)
            return i;
    }
    if (!days.isEmpty()) {
        if (today > days.last().date)
            return days.size() - 1;
        return 0;
    }
    return 0;
}

int DayCursor::clamped(int index, int dayCount)
{
    if (dayCount <= 0)
        return 0;
    if (index < 0)
        return 0;
    if (index >= dayCount)
        return dayCount - 1;
    return index;
}

bool DayCursor::selectDate(const QVector<TripData> &days, QDate date)
{
    if (!date.isValid())
        return false;
    for (int i = 0; i < days.size(); ++i) {
        if (days.at(i).date != date)
            continue;
        m_selected = i;
        return true;
    }
    return false;
}

bool DayCursor::selectPrev(int dayCount)
{
    if (!canGoPrev() || dayCount <= 0)
        return false;
    --m_selected;
    return true;
}

bool DayCursor::selectNext(int dayCount)
{
    if (!canGoNext(dayCount))
        return false;
    ++m_selected;
    return true;
}

bool DayCursor::selectLive(const QVector<TripData> &days, QDate liveDate,
                           const IClock &clock)
{
    const int live = indexOfLiveDate(days, liveDate, clock);
    if (live == m_selected)
        return false;
    m_selected = live;
    return true;
}

bool DayCursor::isLiveDay(const QVector<TripData> &days, QDate liveDate) const
{
    return liveDate.isValid() && !days.isEmpty()
        && m_selected >= 0 && m_selected < days.size()
        && days.at(m_selected).date == liveDate;
}
