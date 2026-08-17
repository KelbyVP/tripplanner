#pragma once

#include <QString>
#include <QVector>

/// Consume ABI. This slice does not paint a tray.
struct ScanProposal {
    QString itemId;
    QVector<QString> groupMemberIds;
    QString suggestedId;
    QString dayDate;
    QVector<QString> occasionChips;
    QString route{QStringLiteral("scan")};
};
