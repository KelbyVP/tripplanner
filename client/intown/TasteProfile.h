#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// Brief 20 K4, K8. T4 Personal taste profile on traveler scope.
// Author-only. Raw answers and hard_* NEVER sit on trip-scope travelers.
struct TasteProfile
{
    QString travelerId;
    QStringList interestTags;
    QString mobility{QStringLiteral("moderate")}; // "high" | "moderate" | "low"
    int maxWalkMin{20};
    bool splitOk{true};

    QStringList hardFood;
    QStringList softFood;
    QStringList hardActivity;
    QStringList softActivity;

    QString pairWith;
    QString notes;

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj[QStringLiteral("traveler_id")] = travelerId;
        obj[QStringLiteral("mobility")] = mobility;
        obj[QStringLiteral("max_walk_min")] = maxWalkMin;
        obj[QStringLiteral("split_ok")] = splitOk;
        obj[QStringLiteral("pair_with")] = pairWith;
        obj[QStringLiteral("notes")] = notes;

        auto toJsonArray = [](const QStringList &list) {
            QJsonArray arr;
            for (const auto &item : list) arr.append(item);
            return arr;
        };

        obj[QStringLiteral("interest_tags")] = toJsonArray(interestTags);
        obj[QStringLiteral("hard_food")] = toJsonArray(hardFood);
        obj[QStringLiteral("soft_food")] = toJsonArray(softFood);
        obj[QStringLiteral("hard_activity")] = toJsonArray(hardActivity);
        obj[QStringLiteral("soft_activity")] = toJsonArray(softActivity);
        return obj;
    }

    static TasteProfile fromJson(const QJsonObject &obj)
    {
        TasteProfile p;
        p.travelerId = obj[QStringLiteral("traveler_id")].toString();
        p.mobility = obj[QStringLiteral("mobility")].toString(QStringLiteral("moderate"));
        p.maxWalkMin = obj[QStringLiteral("max_walk_min")].toInt(20);
        p.splitOk = obj[QStringLiteral("split_ok")].toBool(true);
        p.pairWith = obj[QStringLiteral("pair_with")].toString();
        p.notes = obj[QStringLiteral("notes")].toString();

        auto fromJsonArray = [](const QJsonValue &val) {
            QStringList list;
            for (const auto &item : val.toArray()) list.append(item.toString());
            return list;
        };

        p.interestTags = fromJsonArray(obj[QStringLiteral("interest_tags")]);
        p.hardFood = fromJsonArray(obj[QStringLiteral("hard_food")]);
        p.softFood = fromJsonArray(obj[QStringLiteral("soft_food")]);
        p.hardActivity = fromJsonArray(obj[QStringLiteral("hard_activity")]);
        p.softActivity = fromJsonArray(obj[QStringLiteral("soft_activity")]);
        return p;
    }

    // K5: Trip-visible profile (T2 intown_interests on Scope A).
    // Contains interest_tags[] and split_ok ONLY. No stairs, cuisine, minutes, or health.
    QJsonObject toTripInterestsJson() const
    {
        QJsonObject obj;
        QJsonArray arr;
        for (const auto &tag : interestTags) arr.append(tag);
        obj[QStringLiteral("interest_tags")] = arr;
        obj[QStringLiteral("split_ok")] = splitOk;
        return obj;
    }

    // K41: Projects local hard_* tags against card pack tags.
    // Returns true if any hard tag matches any card tag (yielding T2 "cant").
    bool hasHardConflict(const QStringList &cardTags) const
    {
        for (const auto &tag : cardTags) {
            if (hardFood.contains(tag) || hardActivity.contains(tag))
                return true;
        }
        return false;
    }
};
