#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct GroupCabinAssignment {
    QString id;
    QString cabinNumber;
    QString deck;
    QString shipName;
    QStringList travelers;
    QString notes;

    QJsonObject toJson() const;
    static GroupCabinAssignment fromJson(const QJsonObject &obj);
};

struct GroupMeetingPoint {
    QString id;
    QString dayIso;
    QString timeHhmm;
    QString place;
    QString fallbackNote;

    QJsonObject toJson() const;
    static GroupMeetingPoint fromJson(const QJsonObject &obj);
};

struct GroupExcursionBallot {
    QString id;
    QString dayKey;
    QString traveler;
    QString activity;
    int rank{1};

    QJsonObject toJson() const;
    static GroupExcursionBallot fromJson(const QJsonObject &obj);
};

struct GroupExcursionDayTally {
    QString dayKey;
    QString topActivity;
    QString tallyLine;
    bool splitParty{false};
    QString splitSummaryLine;
    int voterCount{0};
};

struct GroupPartyTask {
    QString id;
    QString item;
    QString assignedTo;
    bool done{false};

    QJsonObject toJson() const;
    static GroupPartyTask fromJson(const QJsonObject &obj);
};

class GroupCoordinationService
{
public:
    GroupCoordinationService() = default;

    void setStorageDir(const QString &storageDir);
    QString storageDir() const { return m_storageDir; }

    void setVotesFilePath(const QString &votesPath);
    QString resolvedVotesFilePath() const;

    static QStringList splitTravelersCsv(const QString &csv);

    QString saveCabinAssignment(const QString &tripId, const GroupCabinAssignment &input);
    bool removeCabinAssignment(const QString &tripId, const QString &id);
    QVector<GroupCabinAssignment> cabinAssignments(const QString &tripId) const;

    QString saveMeetingPoint(const QString &tripId, const GroupMeetingPoint &input);
    bool removeMeetingPoint(const QString &tripId, const QString &id);
    QVector<GroupMeetingPoint> meetingPoints(const QString &tripId) const;

    QString recordExcursionBallot(const QString &tripId,
                                  const QString &dayKey,
                                  const QString &traveler,
                                  const QString &activity,
                                  int rank = 1);
    bool removeExcursionBallot(const QString &tripId, const QString &id);
    QVector<GroupExcursionBallot> excursionBallots(const QString &tripId) const;
    QVector<GroupExcursionDayTally> excursionTallies(const QString &tripId) const;
    QString splitPartyOverview(const QString &tripId) const;

    QString savePartyTask(const QString &tripId, const GroupPartyTask &input);
    bool togglePartyTaskDone(const QString &tripId, const QString &id);
    bool setPartyTaskDone(const QString &tripId, const QString &id, bool done);
    bool removePartyTask(const QString &tripId, const QString &id);
    QVector<GroupPartyTask> partyTasks(const QString &tripId) const;

private:
    QJsonObject loadTripSection(const QString &tripId) const;
    bool saveTripSection(const QString &tripId, const QJsonObject &section) const;

    QString m_storageDir;
    QString m_votesFilePath;
};
