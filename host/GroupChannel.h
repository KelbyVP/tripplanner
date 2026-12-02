#pragma once

#include "GroupFeed.h"

#include <QDate>
#include <QString>
#include <functional>

class AssetChannel;

/// Check-in half of the asset channel. The channel object still answers the
/// public calls; this type owns the gate, the send, and the list.
class GroupChannel
{
public:
    explicit GroupChannel(AssetChannel &owner) : m_owner(&owner) {}

    void setGroupIds(const QString &tripId, const QString &dayId, const QString &scope);
    void setGroupDate(const QDate &date);
    void ensureGroup();
    void refreshGroup();
    GroupFeed groupFeed() const;
    QString groupActorState() const;
    bool groupIsConfigured() const;
    bool groupCanRun() const;
    QString shareCheckin(const QString &status, bool hasSlack, int slackMinutes);
    QString shareOutcome() const;
    void loadGroupLastGood();
    void probeTravelerThen(std::function<void(bool)> done);
    void resolveGroupIdsThen(std::function<void(bool)> done);
    void sendPendingCheckinThen(std::function<void()> done);
    void listGroup();
    bool groupIdsResolved() const;
    QString setShareOutcome(const QString &outcome);
    void finishGroup();

private:
    AssetChannel *m_owner;
};
