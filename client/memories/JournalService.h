#pragma once

#include "ITripRepository.h"
#include "capture/CaptureIndex.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

struct DayClockStatus {
    QString dayDate;
    int offsetMinutes{0};
    double confidence{0.0};
    QString source;
    QString confidenceLabel;
    QString summaryLine;
};

struct JournalEntry {
    QString dayDate;
    QString text;
    bool isDraft{false};
    QString updatedAt;
};

class JournalService
{
public:
    explicit JournalService(const QString &storageRoot = {});

    void setStorageRoot(const QString &storageRoot);
    QString storageRoot() const { return m_storageRoot; }
    QString filePath() const;

    QString composeDraft(const QString &dayDate,
                         const ITripRepository *repo,
                         const CaptureIndex *index) const;
    QString draftJournalForDay(const QString &dayDate,
                               const ITripRepository *repo,
                               const CaptureIndex *index);
    bool saveJournalForDay(const QString &dayDate, const QString &text);
    JournalEntry entryForDay(const QString &dayDate) const;
    QString journalTextForDay(const QString &dayDate) const;
    QVector<JournalEntry> allEntries() const;

    bool attachMemoryToOccasion(const QString &captureId, const QString &occasionId);
    QString occasionForMemory(const QString &captureId) const;
    QStringList memoriesForOccasion(const QString &occasionId) const;

    DayClockStatus clockStatusForDay(const QString &dayDate,
                                     const ITripRepository *repo,
                                     const CaptureIndex *index) const;
    DayClockStatus adjustDayClockOffset(const QString &dayDate,
                                        int deltaMinutes,
                                        const ITripRepository *repo,
                                        CaptureIndex *index);

private:
    void ensureLoaded() const;
    bool persist() const;

    QString m_storageRoot;
    mutable bool m_loaded{false};
    mutable QHash<QString, JournalEntry> m_entries;
    mutable QHash<QString, QString> m_occasionByCapture;
    mutable QHash<QString, int> m_manualClockOffsets;
};
