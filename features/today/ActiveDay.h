#pragma once

#include "IActiveDay.h"

class ActiveDay final : public IActiveDay
{
public:
    void setRepository(ITripRepository *repo) override;
    void selectPrevDay() override;
    void selectNextDay() override;
    void selectLiveDay() override;
    void selectDate(const QDate &date) override;
    bool restoreLastDate() override;
    bool canGoPrev() const override;
    bool canGoNext() const override;
    bool isLiveDay() const override;
    const DayRow *visibleDay() const override;

private:
    ITripRepository *m_repo{nullptr};
};
