#include "InTownInterviewSession.h"

#include <QJsonArray>

namespace {

QJsonArray toArray(const QJsonValue &value)
{
    return value.isArray() ? value.toArray() : QJsonArray();
}

void appendUnique(QStringList &list, const QString &value)
{
    if (!list.contains(value))
        list.append(value);
}

} // namespace

void InTownInterviewSession::reset(const InTownInterviewPack &pack, const QString &travelerId)
{
    m_pack = pack;
    m_travelerId = travelerId;
    m_index = 0;
    m_answers.clear();
    m_active = !pack.isEmpty() && !travelerId.isEmpty();
}

int InTownInterviewSession::currentIndex() const
{
    return qBound(0, m_index, qMax(0, m_pack.questions.size() - 1));
}

int InTownInterviewSession::currentNumber() const
{
    return isActive() ? currentIndex() + 1 : 0;
}

InterviewQuestion InTownInterviewSession::currentQuestion() const
{
    if (!isActive() || m_pack.questions.isEmpty())
        return InterviewQuestion();
    return m_pack.questions.at(currentIndex());
}

QString InTownInterviewSession::progressLine() const
{
    if (!isActive())
        return QString();
    return QStringLiteral("%1 of %2").arg(currentNumber()).arg(questionCount());
}

void InTownInterviewSession::storeAnswer(const QJsonValue &value)
{
    if (isActive())
        m_answers.insert(currentQuestion().id, value);
}

void InTownInterviewSession::toggleChip(const QString &label)
{
    if (!isActive())
        return;
    const InterviewQuestion q = currentQuestion();
    if (q.type != QLatin1String("chips") && q.type != QLatin1String("rank"))
        return;
    if (q.type == QLatin1String("chips") && !q.chips.isEmpty() && !q.chips.contains(label))
        return; // K34: closed list. Unknown tags are refused at the source.

    QJsonArray arr = toArray(m_answers.value(q.id));
    if (arr.contains(label)) {
        for (int i = 0; i < arr.size(); ++i) {
            if (arr.at(i).toString() == label) {
                arr.removeAt(i);
                break;
            }
        }
    } else if (q.type == QLatin1String("rank")) {
        if (q.rankMax > 0 && arr.size() >= q.rankMax)
            return; // Q2: rank up to 3.
        arr.append(label);
    } else {
        arr.append(label);
    }
    m_answers.insert(q.id, arr);
}

void InTownInterviewSession::setChoice(const QString &label)
{
    if (!isActive())
        return;
    const InterviewQuestion q = currentQuestion();
    if (q.type != QLatin1String("choice"))
        return;
    if (!q.optionLabels.isEmpty() && !q.optionLabels.contains(label))
        return;
    storeAnswer(label);
}

void InTownInterviewSession::setNumber(int minutes)
{
    if (!isActive())
        return;
    const InterviewQuestion q = currentQuestion();
    if (q.type != QLatin1String("number"))
        return;
    storeAnswer(qBound(q.numberMin, minutes, q.numberMax));
}

void InTownInterviewSession::setText(const QString &text)
{
    if (!isActive())
        return;
    const InterviewQuestion q = currentQuestion();
    if (q.type != QLatin1String("text"))
        return;
    storeAnswer(text);
}

void InTownInterviewSession::advance()
{
    if (!isActive())
        return;
    if (m_index < m_pack.questions.size() - 1)
        ++m_index;
}

void InTownInterviewSession::retreat()
{
    if (m_index > 0)
        --m_index;
}

int InTownInterviewSession::numberValueOrDefault() const
{
    const InterviewQuestion q = currentQuestion();
    const QJsonValue value = m_answers.value(q.id);
    if (value.isDouble())
        return qBound(q.numberMin, value.toInt(q.numberDefault), q.numberMax);
    return q.numberDefault > 0 ? q.numberDefault : 20;
}

QStringList InTownInterviewSession::validatedChips(int questionId, const QStringList &closedList) const
{
    QStringList out;
    for (const QJsonValue &value : toArray(m_answers.value(questionId))) {
        const QString tag = value.toString();
        if (closedList.contains(tag))
            appendUnique(out, tag); // K34: unknown tags never project.
    }
    return out;
}

QString InTownInterviewSession::chosenLabel(int questionId) const
{
    const QJsonValue value = m_answers.value(questionId);
    return value.isString() ? value.toString() : QString();
}

InterviewQuestion InTownInterviewSession::questionById(int id) const
{
    for (const InterviewQuestion &q : m_pack.questions) {
        if (q.id == id)
            return q;
    }
    return InterviewQuestion();
}

void InTownInterviewSession::applyInterestTags(TasteProfile &profile) const
{
    // Q1 chips -> interest_tags.
    QStringList interests = validatedChips(1, m_pack.interestTags);

    // Q4 mood and Q8 lunch style are choice questions whose projected value is
    // itself an interest tag.
    const InterviewQuestion q4 = questionById(4);
    const QString mood = chosenLabel(4);
    if (!mood.isEmpty() && q4.optionValues.contains(mood)) {
        const QString tag = q4.optionValues.value(mood);
        if (m_pack.interestTags.contains(tag))
            appendUnique(interests, tag);
    }
    const InterviewQuestion q8 = questionById(8);
    const QString lunch = chosenLabel(8);
    if (!lunch.isEmpty() && q8.optionValues.contains(lunch)) {
        const QString tag = q8.optionValues.value(lunch);
        if (m_pack.interestTags.contains(tag))
            appendUnique(interests, tag);
    }

    // Q2 rank up to 3: ranked interests lead, the rest keep their order.
    QStringList ranked;
    for (const QJsonValue &value : toArray(m_answers.value(2))) {
        const QString tag = value.toString();
        if (interests.contains(tag))
            ranked.append(tag);
    }
    QStringList ordered = ranked;
    for (const QString &tag : interests) {
        if (!ordered.contains(tag))
            ordered.append(tag);
    }
    profile.interestTags = ordered;
}

void InTownInterviewSession::applyFoodTags(TasteProfile &profile) const
{
    // Q3 mobility: love it -> high, a bit -> moderate, keep it short -> low.
    const InterviewQuestion q3 = questionById(3);
    const QString walk = chosenLabel(3);
    if (!walk.isEmpty() && q3.optionValues.contains(walk))
        profile.mobility = q3.optionValues.value(walk);

    // Q5 likes land soft; Q6 dislikes route through Q7's hard-no answer.
    const InterviewQuestion q7 = questionById(7);
    const QString hardness = chosenLabel(7);
    const bool hardNo = q7.optionValues.value(hardness) == QLatin1String("hard_food");
    const QStringList dislikes = validatedChips(6, m_pack.cuisineTags);
    for (const QString &tag : dislikes) {
        if (hardNo)
            appendUnique(profile.hardFood, tag);
        else
            appendUnique(profile.softFood, tag);
    }
    const QStringList likes = validatedChips(5, m_pack.cuisineTags);
    for (const QString &tag : likes) {
        if (!profile.hardFood.contains(tag))
            appendUnique(profile.softFood, tag);
    }

    // Q9 -> soft_activity unless Q11 already promoted the tag (K8).
    profile.hardActivity = validatedChips(11, m_pack.activityTags);
    const QStringList spoilers = validatedChips(9, m_pack.activityTags);
    for (const QString &tag : spoilers) {
        if (!profile.hardActivity.contains(tag))
            appendUnique(profile.softActivity, tag);
    }
}

void InTownInterviewSession::applyLimits(TasteProfile &profile) const
{
    // Q10: max_walk_min 5-40, default 20 (T4 only).
    const InterviewQuestion q10 = questionById(10);
    const QJsonValue walkValue = m_answers.value(10);
    if (walkValue.isDouble())
        profile.maxWalkMin = qBound(q10.numberMin, walkValue.toInt(q10.numberDefault), q10.numberMax);
    else
        profile.maxWalkMin = q10.numberDefault > 0 ? q10.numberDefault : 20;

    // Q12 split: yes/sometimes -> true, rather not -> false.
    const InterviewQuestion q12 = questionById(12);
    const QString split = chosenLabel(12);
    if (!split.isEmpty() && q12.optionValues.contains(split))
        profile.splitOk = q12.optionValues.value(split) == QLatin1String("true");

    // Q13/Q14 stay on the T4 row only (K4).
    profile.pairWith = chosenLabel(13);
    profile.notes = chosenLabel(14);
}

TasteProfile InTownInterviewSession::buildProfile() const
{
    TasteProfile profile;
    profile.travelerId = m_travelerId;
    applyInterestTags(profile);
    applyFoodTags(profile);
    applyLimits(profile);
    return profile;
}

QJsonObject InTownInterviewSession::answersJson() const
{
    QJsonObject obj;
    for (auto it = m_answers.constBegin(); it != m_answers.constEnd(); ++it)
        obj.insert(QString::number(it.key()), it.value());
    return obj;
}
