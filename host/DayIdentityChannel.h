#pragma once

#include "DayIdentity.h"

#include <QDate>
#include <QString>

class AssetChannel;

/// Calendar half of the asset channel. The channel object still answers the
/// public calls; this type owns the walk.
class DayIdentityChannel
{
public:
    explicit DayIdentityChannel(AssetChannel &owner) : m_owner(&owner) {}

    void setTripId(const QString &id);
    void clearIdentitySnapshot();
    void setReservation(const QString &reservation);
    void setLiveDateOverride(const QDate &date);
    QString identityState() const;
    QString identityLastError() const;
    const DayIdentitySnapshot &identitySnapshot() const;
    bool identityIsLastGood() const;
    bool identityOpsComplete() const;
    void ensureIdentity();
    void refresh();
    void startIdentity();
    void loadIdentityLastGood();
    void resolveIdentityTrip();
    void listIdentityDays(int page);
    void listIdentitySegments(int page);
    void applyIdentity();
    void finishIdentity(const QString &state, const QString &error);

private:
    AssetChannel *m_owner;
};
