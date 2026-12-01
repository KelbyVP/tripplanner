#pragma once

#include <QHash>
#include <QJsonObject>
#include <QString>

#include "InTownPack.h"
#include "TasteProfile.h"

// Brief 20 PR 2, K3/K4/K8/K34. One interview per traveler, on device, no LLM.
// Raw answers stay in the session, keyed by question id; buildProfile()
// projects them onto the T4 taste profile exactly once, resolving Q7 (hard no
// vs preference) after Q6 and promoting Q11's hard tags ahead of Q9's soft
// ones, exactly as the pack's tags_from_answer table orders them. Nothing
// private (hard_*, mobility, minutes, notes) ever reaches the trip-visible
// interests row (K5).
class InTownInterviewSession
{
public:
    void reset(const InTownInterviewPack &pack, const QString &travelerId);

    bool isActive() const { return m_active; }
    int questionCount() const { return m_pack.questions.size(); }
    int currentIndex() const;
    int currentNumber() const; // 1-based, for "3 of 14"
    InterviewQuestion currentQuestion() const;
    QString progressLine() const;

    void toggleChip(const QString &label);
    void setChoice(const QString &label);
    void setNumber(int minutes);
    void setText(const QString &text);
    void advance();
    void retreat();

    TasteProfile buildProfile() const;

    QJsonObject answersJson() const;

    // The number question's current value, or the pack default when untouched.
    int numberValueOrDefault() const;

private:
    void storeAnswer(const QJsonValue &value);
    QStringList validatedChips(int questionId, const QStringList &closedList) const;
    QString chosenLabel(int questionId) const;
    InterviewQuestion questionById(int id) const;
    void applyInterestTags(TasteProfile &profile) const;
    void applyFoodTags(TasteProfile &profile) const;
    void applyLimits(TasteProfile &profile) const;

    InTownInterviewPack m_pack;
    QString m_travelerId;
    int m_index{0};
    bool m_active{false};
    QHash<int, QJsonValue> m_answers;
};
