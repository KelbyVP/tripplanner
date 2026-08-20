#pragma once

#include "DayIdentity.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

QDate parsePbDate(const QString &value);
QString composePortTitle(const QString &placeName, const QString &country);
int dayNumber(QDate start, QDate date);
int dayCount(QDate start, QDate end);
QString firstVehicleName(const QJsonArray &segmentItems);
DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson);
DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QJsonArray &segmentItems,
                                    QDate liveDate);
