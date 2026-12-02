#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class AssetChannel;

/// Packing half of the asset channel. The channel object still answers the
/// public calls; this type owns the plan read.
class PackChannel
{
public:
    explicit PackChannel(AssetChannel &owner) : m_owner(&owner) {}

    void ensurePack();
    QString packState() const;
    QString packLastError() const;
    QJsonArray packPlans() const;
    QJsonObject packItemStates() const;
    QString packTravelerId() const;
    void setPackTravelerId(const QString &travelerId);
    bool packCanEdit() const;
    bool packCanRead() const;
    QJsonObject selectedPackPlan() const;
    QStringList packIncludeIds() const;
    QJsonObject packTapStates(const QJsonObject &states, const QString &itemId, bool packed) const;
    void loadPackLastGood();
    void listPackScopes();
    void listPackPlans();
    void applyPackLive(const QJsonArray &plans);
    void persistPackLastGood();
    void finishPack(const QString &state, const QString &error);
    QJsonObject packCacheDoc() const;

private:
    AssetChannel *m_owner;
};
