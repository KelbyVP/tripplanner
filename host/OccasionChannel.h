#pragma once

#include "TripData.h"

#include <QDate>
#include <QJsonArray>
#include <QString>
#include <QVector>

class AssetChannel;

/// Diary half of the asset channel. The channel object still answers the
/// public calls; this type owns the list.
class OccasionChannel
{
public:
    explicit OccasionChannel(AssetChannel &owner) : m_owner(&owner) {}

    void setOccasionDay(const QDate &date, const QString &dayId, const QString &allAboard);
    void ensureOccasions();
    void prefetchOccasions(const QDate &date, const QString &dayId);
    void refreshOccasions();
    QVector<Occasion> occasionRows() const;
    QString occasionState() const;
    QString occasionSource() const;
    QString occasionLastError() const;
    QString occasionDateKey() const;
    void loadOccasionLastGood();
    bool occasionListIsFresh(const QString &dateKey) const;
    int occasionRefreshMs() const;
    void listOccasions(const QString &dateKey, const QString &dayId);
    bool occasionRequestIsStale(const QString &dateKey, const QString &dayId);
    void storeOccasionList(const QString &dateKey, const QString &dayId, const QJsonArray &items);
    void logOccasions(const QString &state) const;
    void finishOccasions(const QString &state, const QString &error);

private:
    AssetChannel *m_owner;
};
