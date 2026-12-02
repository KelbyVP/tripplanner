#pragma once

#include <QObject>
#include <QString>

class ITripRepository;

class MemoriesViewModel;

class VoyageStatsVM : public QObject
{
    Q_OBJECT
public:
    explicit VoyageStatsVM(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    void setTripRepository(ITripRepository *repo);
    void updateVoyageStats();
    QString voyageHeaderTitle() const;
    QString metricSailedLabel() const;
    QString metricCountriesLabel() const;
    QString metricDaysLabel() const;
    // VoyageStatsVM 6
    QString metricPortsLabel() const;

private:
    MemoriesViewModel &m_owner;
};
