#pragma once

#include "SegmentCatalogStore.h"

#include <QString>

namespace SegmentEditor {

bool isKnownKind(const QString &kind);

// Writes id, trip, kind, and operator, then saves. Empty when the store,
// the trip, or the kind cannot take the row.
QString add(SegmentCatalogStore *store, const QString &tripId, const QString &kind,
            const QString &operatorName);

}
