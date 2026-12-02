#include "memories/ShareGate.h"
#include "memories/MemoriesViewModel.h"
#include "screening/ScreeningService.h"

QString ShareGate::shareDayLabel() const
{
    return QStringLiteral("Share this day with the trip");
}

bool ShareGate::shareDayEnabled() const
{
    // Brief 19 K4. One question, asked of the classifier through the service
    // that mirrors it (K7). There is no second condition here and no local
    // override: the control is live exactly when the app can actually judge
    // what it is about to propose.
    return m_owner.m_screening && m_owner.m_screening->ready();
}

QString ShareGate::shareDayBlockedLine() const
{
    // Silent once the control works. The same four words otherwise - the line
    // was true before a model existed and is still true on a build without one.
    if (shareDayEnabled())
        return {};
    return QStringLiteral("Screening is not ready.");
}

void ShareGate::setScreening(const ScreeningService *screening)
{
    if (m_owner.m_screening == screening)
        return;
    m_owner.m_screening = screening;
    emit m_owner.screeningChanged();
}

void ShareGate::shareDay(const QString &dayDate)
{
    if (!shareDayEnabled() || dayDate.isEmpty())
        return;
    emit m_owner.shareDayRequested(dayDate);
}

namespace {

const ScreeningService *&productionSlot()
{
    static const ScreeningService *installed = nullptr;
    return installed;
}

} // namespace

void ShareGate::setProduction(const ScreeningService *screening)
{
    productionSlot() = screening;
}

const ScreeningService *ShareGate::production()
{
    return productionSlot();
}
