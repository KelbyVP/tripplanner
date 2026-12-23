#include "plan/GroupCoordinationService.h"

#include "AppPaths.h"
#include "JsonFileStore.h"
#include "RecordId.h"
#include "plan/PlanTripStore.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QMap>
#include <QSet>
#include <algorithm>

namespace {

QString fileName()
{
    return QStringLiteral("group_coordination.json");
}

QString deriveDayGroupFromOptionId(const QString &optionId)
{
    const QString clean = optionId.trimmed();
    int sep = clean.indexOf(QLatin1Char('-'));
    if (sep < 0)
        sep = clean.indexOf(QLatin1Char('_'));
    if (sep > 0)
        return clean.left(sep);
    return QStringLiteral("intown");
}

QString prettifyOptionTitle(const QString &raw)
{
    QString out = raw.trimmed();
    out.replace(QLatin1Char('-'), QLatin1Char(' '));
    out.replace(QLatin1Char('_'), QLatin1Char(' '));
    return out.simplified();
}

struct VoteItem {
    QString dayKey;
    QString traveler;
    QString activity;
    int rank{1};
};

} // namespace

QJsonObject GroupCabinAssignment::toJson() const
{
    QJsonArray people;
    for (const QString &person : travelers)
        people.append(person);
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("cabinNumber"), cabinNumber);
    obj.insert(QStringLiteral("deck"), deck);
    obj.insert(QStringLiteral("shipName"), shipName);
    obj.insert(QStringLiteral("travelers"), people);
    obj.insert(QStringLiteral("notes"), notes);
    return obj;
}

GroupCabinAssignment GroupCabinAssignment::fromJson(const QJsonObject &obj)
{
    GroupCabinAssignment item;
    item.id = obj.value(QStringLiteral("id")).toString().trimmed();
    item.cabinNumber = obj.value(QStringLiteral("cabinNumber")).toString().trimmed();
    item.deck = obj.value(QStringLiteral("deck")).toString().trimmed();
    item.shipName = obj.value(QStringLiteral("shipName")).toString().trimmed();
    for (const QJsonValue &val : obj.value(QStringLiteral("travelers")).toArray()) {
        const QString name = val.toString().trimmed();
        if (!name.isEmpty())
            item.travelers.append(name);
    }
    item.notes = obj.value(QStringLiteral("notes")).toString().trimmed();
    return item;
}

QJsonObject GroupMeetingPoint::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("dayIso"), dayIso);
    obj.insert(QStringLiteral("timeHhmm"), timeHhmm);
    obj.insert(QStringLiteral("place"), place);
    obj.insert(QStringLiteral("fallbackNote"), fallbackNote);
    return obj;
}

GroupMeetingPoint GroupMeetingPoint::fromJson(const QJsonObject &obj)
{
    GroupMeetingPoint pt;
    pt.id = obj.value(QStringLiteral("id")).toString().trimmed();
    pt.dayIso = obj.value(QStringLiteral("dayIso")).toString().trimmed();
    pt.timeHhmm = obj.value(QStringLiteral("timeHhmm")).toString().trimmed();
    pt.place = obj.value(QStringLiteral("place")).toString().trimmed();
    pt.fallbackNote = obj.value(QStringLiteral("fallbackNote")).toString().trimmed();
    return pt;
}

QJsonObject GroupExcursionBallot::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("dayKey"), dayKey);
    obj.insert(QStringLiteral("traveler"), traveler);
    obj.insert(QStringLiteral("activity"), activity);
    obj.insert(QStringLiteral("rank"), rank);
    return obj;
}

GroupExcursionBallot GroupExcursionBallot::fromJson(const QJsonObject &obj)
{
    GroupExcursionBallot b;
    b.id = obj.value(QStringLiteral("id")).toString().trimmed();
    b.dayKey = obj.value(QStringLiteral("dayKey")).toString().trimmed();
    b.traveler = obj.value(QStringLiteral("traveler")).toString().trimmed();
    b.activity = obj.value(QStringLiteral("activity")).toString().trimmed();
    b.rank = std::clamp(obj.value(QStringLiteral("rank")).toInt(1), 1, 3);
    return b;
}

QJsonObject GroupPartyTask::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("item"), item);
    obj.insert(QStringLiteral("assignedTo"), assignedTo);
    obj.insert(QStringLiteral("done"), done);
    return obj;
}

GroupPartyTask GroupPartyTask::fromJson(const QJsonObject &obj)
{
    GroupPartyTask task;
    task.id = obj.value(QStringLiteral("id")).toString().trimmed();
    task.item = obj.value(QStringLiteral("item")).toString().trimmed();
    task.assignedTo = obj.value(QStringLiteral("assignedTo")).toString().trimmed();
    task.done = obj.value(QStringLiteral("done")).toBool(false);
    return task;
}

void GroupCoordinationService::setStorageDir(const QString &storageDir)
{
    m_storageDir = storageDir.trimmed();
}

void GroupCoordinationService::setVotesFilePath(const QString &votesPath)
{
    m_votesFilePath = votesPath.trimmed();
}

QString GroupCoordinationService::resolvedVotesFilePath() const
{
    if (!m_votesFilePath.isEmpty())
        return m_votesFilePath;
    if (!m_storageDir.isEmpty()) {
        const QString localVotes = QDir(m_storageDir).filePath(QStringLiteral("intown_votes.json"));
        if (QFileInfo::exists(localVotes))
            return localVotes;
    }
    const QString appDataDir = AppPaths::appData();
    if (appDataDir.isEmpty())
        return {};
    return QDir(appDataDir).filePath(QStringLiteral("intown_votes.json"));
}

QStringList GroupCoordinationService::splitTravelersCsv(const QString &csv)
{
    QStringList out;
    for (const QString &part : csv.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString clean = part.trimmed();
        if (!clean.isEmpty() && !out.contains(clean))
            out.append(clean);
    }
    return out;
}

QJsonObject GroupCoordinationService::loadTripSection(const QString &tripId) const
{
    return PlanTripStore::readTripSection(m_storageDir, fileName(), tripId);
}

bool GroupCoordinationService::saveTripSection(const QString &tripId, const QJsonObject &section) const
{
    return PlanTripStore::writeTripSection(m_storageDir, fileName(), tripId, section);
}

QString GroupCoordinationService::saveCabinAssignment(const QString &tripId,
                                                      const GroupCabinAssignment &input)
{
    if (tripId.trimmed().isEmpty() || input.cabinNumber.trimmed().isEmpty() || m_storageDir.isEmpty())
        return {};

    GroupCabinAssignment clean;
    clean.id = input.id.trimmed().isEmpty() ? newPbRecordId() : input.id.trimmed();
    clean.cabinNumber = input.cabinNumber.trimmed();
    clean.deck = input.deck.trimmed();
    clean.shipName = input.shipName.trimmed();
    for (const QString &person : input.travelers) {
        const QString trimmed = person.trimmed();
        if (!trimmed.isEmpty() && !clean.travelers.contains(trimmed))
            clean.travelers.append(trimmed);
    }
    clean.notes = input.notes.trimmed();

    QJsonObject section = loadTripSection(tripId);
    QJsonArray arr = section.value(QStringLiteral("cabins")).toArray();
    QJsonArray updated;
    bool replaced = false;
    for (const QJsonValue &val : arr) {
        const GroupCabinAssignment existing = GroupCabinAssignment::fromJson(val.toObject());
        if (existing.id == clean.id) {
            updated.append(clean.toJson());
            replaced = true;
        } else if (!existing.cabinNumber.isEmpty()) {
            updated.append(val);
        }
    }
    if (!replaced)
        updated.append(clean.toJson());
    section.insert(QStringLiteral("cabins"), updated);
    return saveTripSection(tripId, section) ? clean.id : QString();
}

bool GroupCoordinationService::removeCabinAssignment(const QString &tripId, const QString &id)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("cabins")).toArray();
    QJsonArray kept;
    bool removed = false;
    for (const QJsonValue &val : arr) {
        if (val.toObject().value(QStringLiteral("id")).toString().trimmed() == target)
            removed = true;
        else
            kept.append(val);
    }
    if (!removed)
        return false;
    section.insert(QStringLiteral("cabins"), kept);
    return saveTripSection(tripId, section);
}

QVector<GroupCabinAssignment> GroupCoordinationService::cabinAssignments(const QString &tripId) const
{
    QVector<GroupCabinAssignment> out;
    const QJsonArray arr = loadTripSection(tripId).value(QStringLiteral("cabins")).toArray();
    out.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const GroupCabinAssignment item = GroupCabinAssignment::fromJson(val.toObject());
        if (!item.id.isEmpty() && !item.cabinNumber.isEmpty())
            out.append(item);
    }
    return out;
}

QString GroupCoordinationService::saveMeetingPoint(const QString &tripId,
                                                   const GroupMeetingPoint &input)
{
    if (tripId.trimmed().isEmpty() || input.place.trimmed().isEmpty() || m_storageDir.isEmpty())
        return {};

    GroupMeetingPoint clean;
    clean.id = input.id.trimmed().isEmpty() ? newPbRecordId() : input.id.trimmed();
    clean.dayIso = input.dayIso.trimmed();
    clean.timeHhmm = input.timeHhmm.trimmed();
    clean.place = input.place.trimmed();
    clean.fallbackNote = input.fallbackNote.trimmed();

    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("meetings")).toArray();
    QJsonArray updated;
    bool replaced = false;
    for (const QJsonValue &val : arr) {
        const GroupMeetingPoint existing = GroupMeetingPoint::fromJson(val.toObject());
        if (existing.id == clean.id) {
            updated.append(clean.toJson());
            replaced = true;
        } else if (!existing.place.isEmpty()) {
            updated.append(val);
        }
    }
    if (!replaced)
        updated.append(clean.toJson());
    section.insert(QStringLiteral("meetings"), updated);
    return saveTripSection(tripId, section) ? clean.id : QString();
}

bool GroupCoordinationService::removeMeetingPoint(const QString &tripId, const QString &id)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("meetings")).toArray();
    QJsonArray kept;
    bool removed = false;
    for (const QJsonValue &val : arr) {
        if (val.toObject().value(QStringLiteral("id")).toString().trimmed() == target)
            removed = true;
        else
            kept.append(val);
    }
    if (!removed)
        return false;
    section.insert(QStringLiteral("meetings"), kept);
    return saveTripSection(tripId, section);
}

QVector<GroupMeetingPoint> GroupCoordinationService::meetingPoints(const QString &tripId) const
{
    QVector<GroupMeetingPoint> out;
    const QJsonArray arr = loadTripSection(tripId).value(QStringLiteral("meetings")).toArray();
    out.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const GroupMeetingPoint pt = GroupMeetingPoint::fromJson(val.toObject());
        if (!pt.id.isEmpty() && !pt.place.isEmpty())
            out.append(pt);
    }
    std::sort(out.begin(), out.end(), [](const GroupMeetingPoint &a, const GroupMeetingPoint &b) {
        if (a.dayIso != b.dayIso)
            return a.dayIso < b.dayIso;
        return a.timeHhmm < b.timeHhmm;
    });
    return out;
}

QString GroupCoordinationService::recordExcursionBallot(const QString &tripId,
                                                        const QString &dayKey,
                                                        const QString &traveler,
                                                        const QString &activity,
                                                        int rank)
{
    const QString cleanDay = dayKey.trimmed();
    const QString cleanTraveler = traveler.trimmed();
    const QString cleanActivity = activity.trimmed();
    if (tripId.trimmed().isEmpty() || cleanDay.isEmpty() || cleanTraveler.isEmpty()
        || cleanActivity.isEmpty() || m_storageDir.isEmpty()) {
        return {};
    }

    const int clampedRank = std::clamp(rank, 1, 3);
    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("ballots")).toArray();
    QJsonArray updated;
    QString assignedId;
    for (const QJsonValue &val : arr) {
        const GroupExcursionBallot existing = GroupExcursionBallot::fromJson(val.toObject());
        if (existing.dayKey.compare(cleanDay, Qt::CaseInsensitive) == 0
            && existing.traveler.compare(cleanTraveler, Qt::CaseInsensitive) == 0
            && existing.rank == clampedRank) {
            GroupExcursionBallot next = existing;
            if (next.id.isEmpty())
                next.id = newPbRecordId();
            next.dayKey = cleanDay;
            next.traveler = cleanTraveler;
            next.activity = cleanActivity;
            assignedId = next.id;
            updated.append(next.toJson());
        } else if (!existing.activity.isEmpty()) {
            updated.append(val);
        }
    }
    if (assignedId.isEmpty()) {
        GroupExcursionBallot fresh;
        fresh.id = newPbRecordId();
        fresh.dayKey = cleanDay;
        fresh.traveler = cleanTraveler;
        fresh.activity = cleanActivity;
        fresh.rank = clampedRank;
        assignedId = fresh.id;
        updated.append(fresh.toJson());
    }
    section.insert(QStringLiteral("ballots"), updated);
    return saveTripSection(tripId, section) ? assignedId : QString();
}

bool GroupCoordinationService::removeExcursionBallot(const QString &tripId, const QString &id)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("ballots")).toArray();
    QJsonArray kept;
    bool removed = false;
    for (const QJsonValue &val : arr) {
        if (val.toObject().value(QStringLiteral("id")).toString().trimmed() == target)
            removed = true;
        else
            kept.append(val);
    }
    if (!removed)
        return false;
    section.insert(QStringLiteral("ballots"), kept);
    return saveTripSection(tripId, section);
}

QVector<GroupExcursionBallot> GroupCoordinationService::excursionBallots(const QString &tripId) const
{
    QVector<GroupExcursionBallot> out;
    const QJsonArray arr = loadTripSection(tripId).value(QStringLiteral("ballots")).toArray();
    out.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const GroupExcursionBallot b = GroupExcursionBallot::fromJson(val.toObject());
        if (!b.id.isEmpty() && !b.dayKey.isEmpty() && !b.traveler.isEmpty() && !b.activity.isEmpty())
            out.append(b);
    }
    return out;
}

QVector<GroupExcursionDayTally> GroupCoordinationService::excursionTallies(const QString &tripId) const
{
    QVector<VoteItem> allVotes;
    QSet<QString> seenBallotKeys;

    for (const GroupExcursionBallot &b : excursionBallots(tripId)) {
        const QString dedup = b.dayKey.toLower() + QLatin1Char('|')
            + b.traveler.toLower() + QLatin1Char('|') + QString::number(b.rank);
        seenBallotKeys.insert(dedup);
        allVotes.append({b.dayKey, b.traveler, b.activity, b.rank});
    }

    const QString votesPath = resolvedVotesFilePath();
    if (!votesPath.isEmpty()) {
        QJsonObject votesRoot;
        if (JsonFileStore::read(votesPath, &votesRoot)) {
            const QJsonObject travelersObj = votesRoot.value(QStringLiteral("travelers")).toObject();
            for (auto tIt = travelersObj.constBegin(); tIt != travelersObj.constEnd(); ++tIt) {
                const QString traveler = tIt.key().trimmed();
                if (traveler.isEmpty() || !tIt.value().isObject())
                    continue;
                const QJsonObject marksObj = tIt.value().toObject();
                for (auto mIt = marksObj.constBegin(); mIt != marksObj.constEnd(); ++mIt) {
                    QString mark;
                    int rank = 0;
                    QString explicitDay;
                    QString title;
                    if (mIt.value().isObject()) {
                        const QJsonObject entry = mIt.value().toObject();
                        mark = entry.value(QStringLiteral("mark")).toString();
                        rank = entry.value(QStringLiteral("rank")).toInt(0);
                        explicitDay = entry.value(QStringLiteral("day")).toString().trimmed();
                        title = entry.value(QStringLiteral("title")).toString().trimmed();
                    } else if (mIt.value().isDouble()) {
                        mark = QStringLiteral("up");
                        rank = mIt.value().toInt(0);
                    }
                    if (mark != QLatin1String("up") || rank < 1 || rank > 3)
                        continue;
                    const QString dayKey = explicitDay.isEmpty()
                        ? deriveDayGroupFromOptionId(mIt.key())
                        : explicitDay;
                    const QString activity = title.isEmpty()
                        ? prettifyOptionTitle(mIt.key())
                        : title;
                    const QString dedup = dayKey.toLower() + QLatin1Char('|')
                        + traveler.toLower() + QLatin1Char('|') + QString::number(rank);
                    if (seenBallotKeys.contains(dedup))
                        continue;
                    seenBallotKeys.insert(dedup);
                    allVotes.append({dayKey, traveler, activity, rank});
                }
            }
        }
    }

    QMap<QString, QVector<VoteItem>> byDay;
    for (const VoteItem &v : allVotes)
        byDay[v.dayKey].append(v);

    QVector<GroupExcursionDayTally> results;
    results.reserve(byDay.size());

    for (auto dayIt = byDay.constBegin(); dayIt != byDay.constEnd(); ++dayIt) {
        const QString &dayKey = dayIt.key();
        const QVector<VoteItem> &dayVotes = dayIt.value();

        QMap<QString, int> activityPoints;
        QMap<QString, int> activityFirstPicks;
        QMap<QString, VoteItem> bestPerTraveler;

        for (const VoteItem &v : dayVotes) {
            const int pts = std::max(1, 4 - v.rank);
            activityPoints[v.activity] += pts;
            auto prevIt = bestPerTraveler.find(v.traveler);
            if (prevIt == bestPerTraveler.end() || v.rank < prevIt->rank)
                bestPerTraveler.insert(v.traveler, v);
        }

        QSet<QString> distinctTopPicks;
        QStringList travelerTopDescriptions;
        for (auto trIt = bestPerTraveler.constBegin(); trIt != bestPerTraveler.constEnd(); ++trIt) {
            distinctTopPicks.insert(trIt->activity);
            activityFirstPicks[trIt->activity] += 1;
            travelerTopDescriptions.append(
                QStringLiteral("%1 picked %2").arg(trIt.key(), trIt->activity));
        }

        QStringList rankedActivities = activityPoints.keys();
        std::sort(rankedActivities.begin(), rankedActivities.end(),
                  [&activityPoints, &activityFirstPicks](const QString &a, const QString &b) {
                      if (activityPoints.value(a) != activityPoints.value(b))
                          return activityPoints.value(a) > activityPoints.value(b);
                      if (activityFirstPicks.value(a) != activityFirstPicks.value(b))
                          return activityFirstPicks.value(a) > activityFirstPicks.value(b);
                      return a < b;
                  });

        QStringList scoreParts;
        for (const QString &act : rankedActivities) {
            scoreParts.append(
                QStringLiteral("%1 (%2 pts)").arg(act).arg(activityPoints.value(act)));
        }

        GroupExcursionDayTally row;
        row.dayKey = dayKey;
        row.topActivity = rankedActivities.isEmpty() ? QString() : rankedActivities.first();
        row.tallyLine = scoreParts.join(QStringLiteral(" · "));
        row.voterCount = bestPerTraveler.size();
        row.splitParty = distinctTopPicks.size() > 1;
        if (row.splitParty) {
            row.splitSummaryLine = QStringLiteral("Split party — ")
                + travelerTopDescriptions.join(QStringLiteral("; "));
        } else if (row.voterCount > 1) {
            row.splitSummaryLine =
                QStringLiteral("Together — all %1 travelers picked %2")
                    .arg(row.voterCount)
                    .arg(row.topActivity);
        } else {
            row.splitSummaryLine =
                QStringLiteral("1 traveler picked %1").arg(row.topActivity);
        }
        results.append(row);
    }

    return results;
}

QString GroupCoordinationService::splitPartyOverview(const QString &tripId) const
{
    const QVector<GroupExcursionDayTally> tallies = excursionTallies(tripId);
    if (tallies.isEmpty())
        return QStringLiteral("No excursion votes recorded yet.");
    int splitCount = 0;
    for (const GroupExcursionDayTally &t : tallies) {
        if (t.splitParty)
            ++splitCount;
    }
    if (splitCount == 0) {
        return QStringLiteral("Party agrees on top excursion across %1 voted day(s).")
            .arg(tallies.size());
    }
    return QStringLiteral("%1 split-party day(s) flagged across %2 voted day(s).")
        .arg(splitCount)
        .arg(tallies.size());
}

QString GroupCoordinationService::savePartyTask(const QString &tripId,
                                                const GroupPartyTask &input)
{
    if (tripId.trimmed().isEmpty() || input.item.trimmed().isEmpty() || m_storageDir.isEmpty())
        return {};

    GroupPartyTask clean;
    clean.id = input.id.trimmed().isEmpty() ? newPbRecordId() : input.id.trimmed();
    clean.item = input.item.trimmed();
    clean.assignedTo = input.assignedTo.trimmed();
    clean.done = input.done;

    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("tasks")).toArray();
    QJsonArray updated;
    bool replaced = false;
    for (const QJsonValue &val : arr) {
        const GroupPartyTask existing = GroupPartyTask::fromJson(val.toObject());
        if (existing.id == clean.id) {
            updated.append(clean.toJson());
            replaced = true;
        } else if (!existing.item.isEmpty()) {
            updated.append(val);
        }
    }
    if (!replaced)
        updated.append(clean.toJson());
    section.insert(QStringLiteral("tasks"), updated);
    return saveTripSection(tripId, section) ? clean.id : QString();
}

bool GroupCoordinationService::togglePartyTaskDone(const QString &tripId, const QString &id)
{
    for (const GroupPartyTask &task : partyTasks(tripId)) {
        if (task.id == id.trimmed())
            return setPartyTaskDone(tripId, id, !task.done);
    }
    return false;
}

bool GroupCoordinationService::setPartyTaskDone(const QString &tripId,
                                               const QString &id,
                                               bool done)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("tasks")).toArray();
    QJsonArray updated;
    bool found = false;
    for (const QJsonValue &val : arr) {
        GroupPartyTask task = GroupPartyTask::fromJson(val.toObject());
        if (task.id == target) {
            task.done = done;
            found = true;
            updated.append(task.toJson());
        } else {
            updated.append(val);
        }
    }
    if (!found)
        return false;
    section.insert(QStringLiteral("tasks"), updated);
    return saveTripSection(tripId, section);
}

bool GroupCoordinationService::removePartyTask(const QString &tripId, const QString &id)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    QJsonObject section = loadTripSection(tripId);
    const QJsonArray arr = section.value(QStringLiteral("tasks")).toArray();
    QJsonArray kept;
    bool removed = false;
    for (const QJsonValue &val : arr) {
        if (val.toObject().value(QStringLiteral("id")).toString().trimmed() == target)
            removed = true;
        else
            kept.append(val);
    }
    if (!removed)
        return false;
    section.insert(QStringLiteral("tasks"), kept);
    return saveTripSection(tripId, section);
}

QVector<GroupPartyTask> GroupCoordinationService::partyTasks(const QString &tripId) const
{
    QVector<GroupPartyTask> out;
    const QJsonArray arr = loadTripSection(tripId).value(QStringLiteral("tasks")).toArray();
    out.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const GroupPartyTask task = GroupPartyTask::fromJson(val.toObject());
        if (!task.id.isEmpty() && !task.item.isEmpty())
            out.append(task);
    }
    return out;
}
