#pragma once

#include "TasteProfile.h"
#include <QJsonObject>
#include <QString>
#include <QStringList>

class TasteProfileService
{
public:
    explicit TasteProfileService(const QString &storageDir = QString());
    virtual ~TasteProfileService() = default;

    virtual TasteProfile loadProfile(const QString &travelerId) const;
    bool saveProfile(const TasteProfile &profile);

    // K3: first open with no profile starts the interview. A profile exists
    // iff a saved T4 row is on disk for this traveler.
    bool hasProfile(const QString &travelerId) const;

    // K5: Strip out mobility, max_walk_min, hard_*, soft_*, pair_with, notes.
    // Exports only interest_tags[] and split_ok.
    QJsonObject exportTripInterests(const QString &travelerId) const;

    // K41: Hard-tag conflict projection. Returns true if candidate tags match any hard food/activity restriction.
    bool hasHardConflict(const QString &travelerId, const QStringList &candidateTags) const;

    QString storagePathFor(const QString &travelerId) const;

private:
    QString m_storageDir;
};
