#pragma once

#include <QString>
#include <QVector>

/// Brief 18 consume ABI. This slice does not paint a tray.
struct ScanProposal {
    QString itemId;
    QVector<QString> groupMemberIds;
    QString suggestedId;
    QString dayDate;
    QVector<QString> occasionChips;
    QString route{QStringLiteral("scan")};
};
