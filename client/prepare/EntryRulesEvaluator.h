#pragma once

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

struct PrepareDisplayRow {
    QString country;
    QString requirementType;
    QString status;
    QString chip;
    QString details;
};

class EntryRulesEvaluator
{
public:
    static QVector<PrepareDisplayRow> evaluate(const QDate &tripEnd,
                                               const QDate &passportExpiry,
                                               const QString &nationality,
                                               const QStringList &countries);
};
