#pragma once

#include "capture/CaptureIndex.h"
#include "fake/FakeCaptureIndex.h"

#include <QString>

namespace tptest {

inline bool seedLocalCapture(FakeCaptureIndex &index, const QString &kind, const QString &id,
                             const QString &scopeId, qint64 byteCount)
{
    CaptureRecord row;
    row.id = id;
    row.kind = kind;
    row.source = QStringLiteral("app_capture");
    row.path = id + QStringLiteral(".dat");
    row.bytes = byteCount;
    row.mime = QStringLiteral("application/octet-stream");
    row.scopeKind = QStringLiteral("personal");
    row.scopeId = scopeId;
    row.backup = QStringLiteral("local_only");
    ClockObservation clock;
    return index.commitFile(row, QByteArray(byteCount, 'x'),
                            QByteArray(), QString(), clock);
}

} // namespace tptest
