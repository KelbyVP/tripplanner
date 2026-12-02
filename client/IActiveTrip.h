#pragma once

#include "TripCatalogStore.h"

#include <QString>

// The active-trip choice. The gate paints it and emits; it does not decide it.
class IActiveTrip
{
public:
    struct Pick {
        QString id;
        bool openSelect{false};
    };

    explicit IActiveTrip(TripCatalogStore *store = nullptr);

    void bind(TripCatalogStore *store);

    QString id() const { return m_id; }
    QString name() const;
    QString kind() const;
    QString startIso() const;
    QString endIso() const;

    // False when the id did not change, so the gate emits nothing.
    bool select(const QString &id);

    // Last stored trip when it still exists, else the only trip, else none.
    // openSelect is set when more than one trip remains and none was chosen.
    Pick pickLastOpen() const;

private:
    TripCatalogEntry entry() const;

    TripCatalogStore *m_store{nullptr};
    QString m_id;
};
