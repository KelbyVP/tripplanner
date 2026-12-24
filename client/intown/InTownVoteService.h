#pragma once

#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QStringList>

struct InTownVoteMark
{
    QString optionId;
    int rank{0}; // 1, 2, 3 for "up"; 0 for unmarked / skip / cant
    QString mark; // "up" | "skip" | "cant" | "unmarked"
};

class TasteProfileService;

class InTownVoteService
{
public:
    explicit InTownVoteService() = default;

    /// Optional disk backing at `<storagePath>` (for example `<appData>/intown_votes.json`).
    /// An empty path performs no disk I/O so isolated unit tests remain pure.
    void setStoragePath(const QString &filePath, const QString &travelerId = QString());
    void switchTraveler(const QString &travelerId);
    QHash<QString, InTownVoteMark> marksForTraveler(const QString &travelerId) const;
    void setTravelerTopPick(const QString &travelerId, const QString &optionId);

    // K24: Ranks 1-3 are unique per voter per window.
    // Tap cycles: unmarked -> 1 -> 2 -> 3 -> unmarked.
    // A second card set to 1 demotes the previous 1.
    void cycleRank(const QString &optionId);

    void setMark(const QString &optionId, const QString &mark, int rank = 0);
    InTownVoteMark getMark(const QString &optionId) const;

    // K41: Projects local T4 hard tags against candidate cards.
    // Automatically marks conflicting cards as "cant".
    void projectHardConstraints(const QString &travelerId,
                                const QHash<QString, QStringList> &cardTags,
                                const TasteProfileService &tasteService);

    QJsonObject toJson() const;
    void fromJson(const QJsonObject &marksObj);

    int getRankForOption(const QString &optionId) const;
    QString getMarkTypeForOption(const QString &optionId) const;

private:
    void ensureUniqueRank(int rank, const QString &exemptOptionId);
    void loadFromDisk();
    void saveToDisk();

    QHash<QString, InTownVoteMark> m_marks;
    QHash<QString, QJsonObject> m_byTraveler;
    QString m_storagePath;
    QString m_activeTraveler;
};
