#pragma once

#include "TripData.h"

#include <QJsonArray>
#include <QString>
#include <QVector>

struct OccasionDraft {
    QString id;
    QString dayId;
    QString kind;
    QString label;
    QString start;
    QString end;
    QString dressCode;
    QString eyebrow;
    QString detail;
};

QString formatShipTime(const QString &hhmm);
int shipTimeMinutes(const QString &hhmm);
bool isCriticalReturn(const QString &kind, const QString &label);
QVector<Occasion> mapOccasions(const QVector<OccasionDraft> &drafts);
QVector<Occasion> mapOccasionItems(const QJsonArray &items,
                                   const QString &visibleDayId);
