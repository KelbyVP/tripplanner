#include "memories/VoyageStatsVM.h"
#include "memories/MemoriesViewModel.h"
#include "ITripRepository.h"
#include <QLocale>

void VoyageStatsVM::setTripRepository(ITripRepository *repo)
{
    // Brief 27 K4. The same seam Today and Leave-by use: one repository, its
    // refresh recalculating the answer. An old repository is disconnected
    // first so a dead session can never repaint this tab.
    if (m_owner.m_repo != repo) {
        if (m_owner.m_repo)
            QObject::disconnect(&m_owner.m_repo->notifier(), nullptr, this, nullptr);
        m_owner.m_repo = repo;
        if (m_owner.m_repo) {
            QObject::connect(&m_owner.m_repo->notifier(), &TripRepositorySignals::changed,
                             this, [this] { updateVoyageStats(); });
        }
    }
    updateVoyageStats();
}

void VoyageStatsVM::updateVoyageStats()
{
    // Brief 27 K3. No repository, or a calendar with no days, is no card at
    // all: every line goes empty rather than repeating a stale answer.
    const QVector<DayRow> days = m_owner.m_repo ? m_owner.m_repo->days() : QVector<DayRow>{};
    if (days.isEmpty()) {
        m_owner.m_voyageStatsAvailable = false;
        m_owner.m_voyageDistanceLine.clear();
        m_owner.m_voyageCountriesLine.clear();
        m_owner.m_voyageDurationLine.clear();
        m_owner.m_voyagePortSeaLine.clear();
        m_owner.m_voyageSpanLine.clear();
        emit m_owner.voyageStatsChanged();
        return;
    }

    const VoyageStats stats = m_owner.m_statsService.calculateStats(days);
    m_owner.m_voyageStatsAvailable = true;
    if (stats.totalDistanceNauticalMiles <= 0) {
        // Brief 27 K6. No leg to claim is a dash, never a zero.
        m_owner.m_voyageDistanceLine = QStringLiteral("\u2014");
    } else {
        m_owner.m_voyageDistanceLine = QStringLiteral("%1 nm")
                                   .arg(QLocale().toString(stats.totalDistanceNauticalMiles));
    }
    m_owner.m_voyageCountriesLine = QString::number(stats.uniqueCountriesCount);
    m_owner.m_voyageDurationLine = QStringLiteral("%1 days").arg(stats.voyageDurationDays);
    m_owner.m_voyagePortSeaLine = QStringLiteral("%1 ports \u00B7 %2 sea")
                              .arg(stats.portDaysCount)
                              .arg(stats.seaDaysCount);
    if (!stats.mostWesternPort.isEmpty() && !stats.mostEasternPort.isEmpty()
        && stats.mostWesternPort != stats.mostEasternPort) {
        // Brief 27 K7. The crossing reads west to east.
        m_owner.m_voyageSpanLine = QStringLiteral("%1 \u2192 %2")
                               .arg(stats.mostWesternPort, stats.mostEasternPort);
    } else {
        m_owner.m_voyageSpanLine.clear();
    }
    emit m_owner.voyageStatsChanged();
}

QString VoyageStatsVM::voyageHeaderTitle() const
{
    return QStringLiteral("Voyage Retrospective");
}

QString VoyageStatsVM::metricSailedLabel() const
{
    return QStringLiteral("Sailed");
}

QString VoyageStatsVM::metricCountriesLabel() const
{
    return QStringLiteral("Countries");
}

QString VoyageStatsVM::metricDaysLabel() const
{
    return QStringLiteral("Transatlantic");
}

QString VoyageStatsVM::metricPortsLabel() const
{
    return QStringLiteral("Calls & Sea");
}
