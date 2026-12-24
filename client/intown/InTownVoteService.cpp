#include "InTownVoteService.h"
#include "JsonFileStore.h"
#include "TasteProfileService.h"

void InTownVoteService::setStoragePath(const QString &filePath, const QString &travelerId)
{
    m_storagePath = filePath;
    if (!travelerId.trimmed().isEmpty())
        m_activeTraveler = travelerId.trimmed();
    loadFromDisk();
}

void InTownVoteService::switchTraveler(const QString &travelerId)
{
    const QString clean = travelerId.trimmed();
    if (clean.isEmpty() || clean == m_activeTraveler)
        return;
    if (!m_activeTraveler.isEmpty())
        m_byTraveler.insert(m_activeTraveler, toJson());
    m_activeTraveler = clean;
    fromJson(m_byTraveler.value(m_activeTraveler));
}

QHash<QString, InTownVoteMark> InTownVoteService::marksForTraveler(const QString &travelerId) const
{
    const QString clean = travelerId.trimmed();
    if (clean.isEmpty() || clean == m_activeTraveler)
        return m_marks;
    InTownVoteService temp;
    temp.fromJson(m_byTraveler.value(clean));
    return temp.m_marks;
}

void InTownVoteService::setTravelerTopPick(const QString &travelerId, const QString &optionId)
{
    const QString clean = travelerId.trimmed();
    if (clean.isEmpty() || optionId.trimmed().isEmpty())
        return;
    if (clean == m_activeTraveler) {
        ensureUniqueRank(1, optionId);
        setMark(optionId, QStringLiteral("up"), 1);
        return;
    }
    InTownVoteService temp;
    temp.fromJson(m_byTraveler.value(clean));
    temp.ensureUniqueRank(1, optionId);
    temp.setMark(optionId, QStringLiteral("up"), 1);
    m_byTraveler.insert(clean, temp.toJson());
    saveToDisk();
}

void InTownVoteService::loadFromDisk()
{
    m_byTraveler.clear();
    if (m_storagePath.isEmpty())
        return;
    QJsonObject root;
    if (!JsonFileStore::read(m_storagePath, &root))
        return;
    const QJsonObject travelers = root.value(QStringLiteral("travelers")).toObject();
    for (auto it = travelers.constBegin(); it != travelers.constEnd(); ++it) {
        if (it.value().isObject())
            m_byTraveler.insert(it.key(), it.value().toObject());
    }
    if (!m_activeTraveler.isEmpty() && m_byTraveler.contains(m_activeTraveler))
        fromJson(m_byTraveler.value(m_activeTraveler));
}

void InTownVoteService::saveToDisk()
{
    if (!m_activeTraveler.isEmpty())
        m_byTraveler.insert(m_activeTraveler, toJson());
    if (m_storagePath.isEmpty())
        return;
    QJsonObject travelers;
    for (auto it = m_byTraveler.constBegin(); it != m_byTraveler.constEnd(); ++it)
        travelers.insert(it.key(), it.value());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("travelers"), travelers);
    JsonFileStore::write(m_storagePath, root);
}

void InTownVoteService::ensureUniqueRank(int rank, const QString &exemptOptionId)
{
    if (rank <= 0) return;

    for (auto it = m_marks.begin(); it != m_marks.end(); ++it) {
        if (it.key() != exemptOptionId && it.value().rank == rank) {
            it.value().rank = 0;
            it.value().mark = QStringLiteral("unmarked");
        }
    }
}

void InTownVoteService::cycleRank(const QString &optionId)
{
    InTownVoteMark current = getMark(optionId);

    if (current.mark != QStringLiteral("up")) {
        // K24: a fourth up is refused. Three ranks exist; a fourth card cannot
        // take one, and the existing marks stay exactly where they are.
        int upCount = 0;
        for (auto it = m_marks.constBegin(); it != m_marks.constEnd(); ++it) {
            if (it.value().mark == QStringLiteral("up"))
                ++upCount;
        }
        if (upCount >= 3)
            return;
        ensureUniqueRank(1, optionId);
        setMark(optionId, QStringLiteral("up"), 1);
        return;
    }

    if (current.rank == 1) {
        ensureUniqueRank(2, optionId);
        setMark(optionId, QStringLiteral("up"), 2);
    } else if (current.rank == 2) {
        ensureUniqueRank(3, optionId);
        setMark(optionId, QStringLiteral("up"), 3);
    } else {
        // Rank 3 -> unmarked
        setMark(optionId, QStringLiteral("unmarked"), 0);
    }
}

void InTownVoteService::setMark(const QString &optionId, const QString &mark, int rank)
{
    if (optionId.isEmpty()) return;

    InTownVoteMark m;
    m.optionId = optionId;
    m.mark = mark;
    m.rank = rank;
    m_marks.insert(optionId, m);
    saveToDisk();
}

InTownVoteMark InTownVoteService::getMark(const QString &optionId) const
{
    return m_marks.value(optionId, InTownVoteMark{optionId, 0, QStringLiteral("unmarked")});
}

int InTownVoteService::getRankForOption(const QString &optionId) const
{
    return getMark(optionId).rank;
}

QString InTownVoteService::getMarkTypeForOption(const QString &optionId) const
{
    return getMark(optionId).mark;
}

void InTownVoteService::projectHardConstraints(const QString &travelerId,
                                              const QHash<QString, QStringList> &cardTags,
                                              const TasteProfileService &tasteService)
{
    // hasHardConflict reads the profile file. One projection reads it once.
    const TasteProfile profile = tasteService.loadProfile(travelerId);
    for (auto it = cardTags.constBegin(); it != cardTags.constEnd(); ++it) {
        if (profile.hasHardConflict(it.value()))
            setMark(it.key(), QStringLiteral("cant"), 0);
    }
}

QJsonObject InTownVoteService::toJson() const
{
    QJsonObject obj;
    for (auto it = m_marks.constBegin(); it != m_marks.constEnd(); ++it) {
        QJsonObject markObj;
        markObj[QStringLiteral("mark")] = it.value().mark;
        markObj[QStringLiteral("rank")] = it.value().rank;
        obj[it.key()] = markObj;
    }
    return obj;
}

void InTownVoteService::fromJson(const QJsonObject &marksObj)
{
    m_marks.clear();
    for (auto it = marksObj.constBegin(); it != marksObj.constEnd(); ++it) {
        InTownVoteMark m;
        m.optionId = it.key();
        if (it.value().isObject()) {
            QJsonObject o = it.value().toObject();
            m.mark = o[QStringLiteral("mark")].toString(QStringLiteral("unmarked"));
            m.rank = o[QStringLiteral("rank")].toInt(0);
        } else if (it.value().isString()) {
            m.mark = it.value().toString();
            m.rank = 0;
        } else if (it.value().isDouble()) {
            m.mark = QStringLiteral("up");
            m.rank = it.value().toInt();
        }
        m_marks.insert(m.optionId, m);
    }
}
