#pragma once

#include "backup/DriveBackupController.h"
#include "capture/CaptureIndex.h"

#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

struct PurgeCandidate {
    QString captureId;
    QString dayDate;
    QString kind;
    QString reason;
    QString clusterKeepId;
    qint64 bytes{0};
};

struct PurgePlan {
    int reviewedCount{0};
    int proposedCount{0};
    int keptCount{0};
    qint64 proposedBytes{0};
    bool withheldForUnbackedScope{false};
    QString warningLine;
    QVector<PurgeCandidate> candidates;
};

struct PurgeExecutionResult {
    bool executed{false};
    bool withheldForUnbackedScope{false};
    int reviewedCount{0};
    int proposedCount{0};
    int trashedCount{0};
    int keptCount{0};
    qint64 recoveredBytes{0};
    QString warningLine;
    QString summaryLine;
};

class MediaPurgeService
{
public:
    static QString unbackedWarningText();
    static QString manualTrashWarningText();
    static bool isScopeBackedUp(const DriveBackupController *drive, const QString &scopeId);

    PurgePlan buildPlan(const CaptureIndex *index,
                        const QSet<QString> &albumLockedIds,
                        const DriveBackupController *drive,
                        const QString &scopeId,
                        const QString &dayDate = {},
                        bool overrideUnbacked = false) const;

    PurgeExecutionResult executePurge(CaptureIndex *index,
                                      const QSet<QString> &albumLockedIds,
                                      const DriveBackupController *drive,
                                      const QString &scopeId,
                                      const QStringList &approvedIds,
                                      const QString &dayDate = {},
                                      bool overrideUnbacked = false) const;

    static QString formatSummary(int reviewed, int proposed, int kept, qint64 recoveredBytes);
};
