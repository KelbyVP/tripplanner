#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include "InTownFit.h"

// Brief 20 PR 2, K11/K32/K34. The In Town option pack reader: closed
// vocabularies, veto_on_cant (K8/K44), the 14 interview questions with their
// tags_from_answer targets, and per-place option rows mapped onto kit
// InTownOption. A miss or an unreadable pack loads empty; a miss never
// invents a venue (K15).

struct InterviewQuestion
{
    int id{0};
    QString prompt;
    QString type; // "chips" | "rank" | "choice" | "number" | "text"
    QString target;
    QStringList chips;
    QStringList optionLabels;
    QHash<QString, QString> optionValues; // label -> projected value
    int rankMax{0};
    int numberMin{0};
    int numberMax{0};
    int numberDefault{0};
};

struct InTownInterviewPack
{
    QStringList interestTags;
    QStringList cuisineTags;
    QStringList activityTags;
    QHash<QString, bool> vetoOnCant;
    QVector<InterviewQuestion> questions;

    bool isEmpty() const { return questions.isEmpty(); }
};

struct InTownPlace
{
    QString placeName;
    QString country;
    double townLat{0.0};
    double townLon{0.0};
    QVector<InTownOption> options;

    bool isEmpty() const { return options.isEmpty(); }
};

class InTownPack
{
public:
    InTownInterviewPack interview;
    QVector<InTownPlace> places;

    bool isEmpty() const { return interview.isEmpty() && places.isEmpty(); }

    const InTownPlace *findPlace(const QString &placeName, const QString &country) const;

    static InTownPlace buildGenericFallbackPlace(const QString &placeName,
                                                 const QString &country);
    static InTownPack load(const QString &path);
};
