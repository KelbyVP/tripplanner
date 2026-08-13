#pragma once

#include "TripData.h"

#include <QPair>
#include <QString>

class QJsonObject;

/// Reads one fixture document into plain data.
///
/// Parsing is separate from exposure: this function knows the JSON key names
/// and nothing else. A key that is absent keeps the value from `fallback`.
TripData parseTripData(const QJsonObject &object, const TripData &fallback);

/// Left and right of the first `sep`. No separator leaves the right empty.
QPair<QString, QString> splitOnce(const QString &input, QChar sep);

/// The clock half of a fixture time: "3:40 PM" reads as "3:40".
///
/// The rule is one split at the first space. A time with no space is all clock,
/// so a written time such as "noon" survives unchanged.
QString clockOf(const QString &time);

/// The meridiem half of a fixture time, in lower case: "3:40 PM" reads as "pm".
/// A time with no space has no meridiem, so the result is empty.
QString meridiemOf(const QString &time);
