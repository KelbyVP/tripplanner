#include "InTownInterviewVM.h"

#include "InTownViewModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QVariantMap>

InTownInterviewVM::InTownInterviewVM(InTownViewModel &owner)
    : m_owner(owner)
{
}

bool InTownInterviewVM::active() const
{
    return m_owner.m_session.isActive();
}

int InTownInterviewVM::questionCount() const
{
    return m_owner.m_session.questionCount();
}

int InTownInterviewVM::questionNumber() const
{
    return m_owner.m_session.currentNumber();
}

QString InTownInterviewVM::prompt() const
{
    return m_owner.m_session.currentQuestion().prompt;
}

QString InTownInterviewVM::type() const
{
    return m_owner.m_session.currentQuestion().type;
}

QVariantList InTownInterviewVM::chips() const
{
    QVariantList chips;
    const InterviewQuestion q = m_owner.m_session.currentQuestion();
    const QJsonArray chosen = m_owner.m_session.answersJson().value(QString::number(q.id)).toArray();
    for (const QString &label : q.chips) {
        QVariantMap chip;
        chip[QStringLiteral("label")] = label;
        chip[QStringLiteral("selected")] = QJsonArray(chosen).contains(label);
        chip[QStringLiteral("badge")] = QString();
        chips.append(chip);
    }
    if (q.type == QLatin1String("rank")) {
        // Q2 ranks the already-chosen interests from Q1; the badge is the tap order.
        const QJsonObject allAnswers = m_owner.m_session.answersJson();
        const QJsonArray ranked = allAnswers.value(QString::number(q.id)).toArray();
        chips.clear();
        QStringList seen;
        for (int i = 0; i < ranked.size(); ++i) {
            const QString label = ranked.at(i).toString();
            seen.append(label);
            QVariantMap chip;
            chip[QStringLiteral("label")] = label;
            chip[QStringLiteral("selected")] = true;
            chip[QStringLiteral("badge")] = QString::number(i + 1);
            chips.append(chip);
        }
        QStringList candidates = q.chips;
        if (candidates.isEmpty()) {
            const QJsonArray prevMulti = allAnswers.value(QStringLiteral("1")).toArray();
            for (const QJsonValue &val : prevMulti) {
                const QString tag = val.toString();
                if (!tag.isEmpty() && !candidates.contains(tag))
                    candidates.append(tag);
            }
            if (candidates.isEmpty() && ranked.isEmpty())
                candidates = m_owner.m_pack.interview.interestTags;
        }
        for (const QString &label : candidates) {
            if (seen.contains(label))
                continue;
            QVariantMap chip;
            chip[QStringLiteral("label")] = label;
            chip[QStringLiteral("selected")] = false;
            chip[QStringLiteral("badge")] = QString();
            chips.append(chip);
        }
    }
    return chips;
}

QStringList InTownInterviewVM::optionLabels() const
{
    return m_owner.m_session.currentQuestion().optionLabels;
}

QString InTownInterviewVM::progressLine() const
{
    return m_owner.m_session.progressLine();
}

int InTownInterviewVM::numberValue() const
{
    return m_owner.m_session.numberValueOrDefault();
}

void InTownInterviewVM::begin()
{
    m_owner.ensurePackLoaded();
    m_owner.m_session.reset(m_owner.m_pack.interview, m_owner.m_travelerId);
    m_owner.refresh();
}

void InTownInterviewVM::toggleChip(const QString &label)
{
    m_owner.m_session.toggleChip(label);
    m_owner.refresh();
}

void InTownInterviewVM::setChoice(const QString &label)
{
    m_owner.m_session.setChoice(label);
    m_owner.refresh();
}

void InTownInterviewVM::setNumber(int minutes)
{
    m_owner.m_session.setNumber(minutes);
    m_owner.refresh();
}

void InTownInterviewVM::setText(const QString &text)
{
    m_owner.m_session.setText(text);
    m_owner.refresh();
}

void InTownInterviewVM::next()
{
    m_owner.m_session.advance();
    m_owner.refresh();
}

void InTownInterviewVM::back()
{
    m_owner.m_session.retreat();
    m_owner.refresh();
}

void InTownInterviewVM::finish()
{
    if (!m_owner.m_session.isActive())
        return;
    // K3/K4: the profile lands on the traveler's personal T4 row through the
    // JsonFileStore session. Nothing trip-scope is written here.
    m_owner.m_taste.saveProfile(m_owner.m_session.buildProfile());
    m_owner.m_session = InTownInterviewSession();
    m_owner.refresh();
}
