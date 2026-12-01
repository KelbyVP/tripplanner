#pragma once

#include "core/RepoTypes.h"

class IPackingChecklist
{
public:
    virtual ~IPackingChecklist() = default;

    virtual bool isChecklistMember() const = 0;
    virtual bool canEditChecklist() const = 0;

    /// Brief 17. Packing plans for the packing identity. Answers at once.
    virtual QJsonArray packingPlans() const = 0;
    virtual QJsonObject packingItemStates() const = 0;
    virtual QString packState() const = 0;
    virtual QString packingTravelerId() const = 0;
    virtual QString packingWriteMessage() const = 0;
    virtual void setPackingTravelerId(const QString &travelerId) = 0;
    virtual void setPacked(const QString &itemId, bool packed) = 0;
    virtual void refreshPack() = 0;
};
