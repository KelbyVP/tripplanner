#pragma once

#include "DayIdentity.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

/// First ten characters as yyyy-MM-dd. Anything else is invalid.
QDate parsePbDate(const QString &raw);

/// Empty port_name stays empty. No country fallback.
QString composePortTitle(const QString &portName, const QString &country);

/// Calendar delta from trip start. Either invalid date is 0.
int dayNumber(const QDate &start, const QDate &date);

/// Inclusive span. Either invalid date is 0.
int dayCount(const QDate &start, const QDate &end);

DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson);

/// Sorts by date. Drops a row whose date does not parse.
DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QDate &liveDate);
