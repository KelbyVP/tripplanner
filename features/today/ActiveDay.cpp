#include "ActiveDay.h"

#include "ITripRepository.h"
#include "LastDateStore.h"

void ActiveDay::setRepository(ITripRepository *repo)
{
    m_repo = repo;
}

void ActiveDay::selectPrevDay()
{
    if (m_repo)
        m_repo->selectPrevDay();
    if (const DayRow *day = visibleDay())
        LastDateStore::save(day->date);
}

void ActiveDay::selectNextDay()
{
    if (m_repo)
        m_repo->selectNextDay();
    if (const DayRow *day = visibleDay())
        LastDateStore::save(day->date);
}

void ActiveDay::selectLiveDay()
{
    if (m_repo)
        m_repo->selectLiveDay();
    if (const DayRow *day = visibleDay())
        LastDateStore::save(day->date);
}

void ActiveDay::selectDate(const QDate &date)
{
    if (m_repo)
        m_repo->selectDate(date);
    LastDateStore::save(date);
}

bool ActiveDay::restoreLastDate()
{
    const QDate lastDate = LastDateStore::load();
    if (lastDate.isValid() && m_repo) {
        m_repo->selectDate(lastDate);
        return true;
    }
    return false;
}

bool ActiveDay::canGoPrev() const
{
    return m_repo && m_repo->snapshot().canGoPrev;
}

bool ActiveDay::canGoNext() const
{
    return m_repo && m_repo->snapshot().canGoNext;
}

bool ActiveDay::isLiveDay() const
{
    return m_repo && m_repo->snapshot().isLiveDay;
}

const DayRow *ActiveDay::visibleDay() const
{
    return m_repo ? m_repo->visibleDay() : nullptr;
}
