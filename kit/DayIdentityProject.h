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

/// Every `segments` row, in the order the server listed them. A non-object item
/// is skipped; a row whose start or end will not parse is KEPT, because it is
/// still a leg of the trip - it simply covers no date (see vehicleNameFor).
QVector<TripSegment> projectSegments(const QJsonArray &segmentItems);

/// K-12. The vehicle name of the segment that spans `date`, or an empty string.
/// The single author of that rule, called on the live path and on the last-good
/// path alike.
///
/// A segment covers `date` when it is a conveyance, both its ends parsed, and
/// start <= date <= end. A `stay` is the one kind that is not a conveyance: it
/// covers its dates and still answers nothing, because a hotel night has no
/// vehicle and would otherwise shadow the sailing it overlaps with an empty
/// name (see isConveyance in the .cpp for why the KIND decides and not the
/// presence of a name).
/// An absent end is NOT an open-ended leg: naming a vehicle on every later day
/// of a trip on the strength of a blank column is the guess K-12 forbids.
/// Two segments covering one date resolve to the earlier start, then to the
/// lower id - a total order, so arrival order never decides. The winner's name
/// is the answer even when it is empty: a dated leg with no vehicle curated yet
/// is still the covering leg, and falling through to the next one would paint
/// the wrong vehicle.
QString vehicleNameFor(const QVector<TripSegment> &segments, const QDate &date);

/// One days row. kind maps 1:1 to dayKind. segment_time_offset_min parses as an
/// integer; missing, null or non-numeric is nullopt, never 0 (C13).
///
/// The segments are a required argument, never defaulted: a caller that has
/// none says so. Defaulted, a new call site would silently hand back a row
/// whose vehicleName is always empty - which is the defect this seam closes.
DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson,
                          const QVector<TripSegment> &segments);

/// Trip header, every `segments` row, and every days row sorted by date. A day
/// row with an unusable date is dropped. An invalid liveDate falls back to the
/// first day (K8).
DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QJsonArray &segmentItems,
                                    const QDate &liveDate);

} // namespace DayIdentityProject
