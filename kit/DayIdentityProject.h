#pragma once

#include "DayIdentity.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

/// Brief 10 projection. Pure: no network, no device clock, no file access.
/// The server sends a date field as either "2026-09-28" or a full datetime
/// body, so every date arrives here as text and leaves as a QDate.
namespace DayIdentityProject {

/// "2026-09-28", "2026-09-28 00:00:00.000Z", "2026-09-28T00:00:00.000Z".
/// Anything shorter than ten characters, or a first ten that are not an ISO
/// date, is invalid.
QDate parsePbDate(const QString &raw);

/// K11. Trim both sides. Empty port -> empty title, with no country fallback.
/// Empty country -> port alone. Otherwise port + ", " + country. Case is kept.
QString composePortTitle(const QString &portName, const QString &country);

/// K10. Calendar delta from trips.start, one-based. Either date invalid -> 0.
int dayNumber(const QDate &tripStart, const QDate &date);

/// Inclusive calendar span. Invalid or reversed -> 0; the caller then uses the
/// listed day count.
int dayCount(const QDate &tripStart, const QDate &tripEnd);

/// One days row. kind maps 1:1 to dayKind. segment_time_offset_min parses as an
/// integer; missing, null or non-numeric is nullopt, never 0 (C13).
DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson);

/// Trip header plus every days row, sorted by date. A row with an unusable date
/// is dropped. An invalid liveDate falls back to the first day (K8).
DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QDate &liveDate);

} // namespace DayIdentityProject
