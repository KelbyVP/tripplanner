#include "SegmentEditor.h"

#include "RecordId.h"

namespace SegmentEditor {

bool isKnownKind(const QString &kind)
{
    return kind == QLatin1String("sail") || kind == QLatin1String("flight")
        || kind == QLatin1String("drive") || kind == QLatin1String("stay");
}

QString add(SegmentCatalogStore *store, const QString &tripId, const QString &kind,
            const QString &operatorName)
{
    if (!store || tripId.isEmpty() || !isKnownKind(kind))
        return {};

    SegmentCatalogEntry seg;
    seg.id = newPbRecordId();
    seg.tripId = tripId;
    seg.kind = kind;
    seg.operatorName = operatorName;
    store->saveSegment(seg);
    return seg.id;
}

} // namespace SegmentEditor
