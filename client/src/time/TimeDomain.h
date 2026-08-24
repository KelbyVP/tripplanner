#pragma once

#include <QDateTime>
#include <QString>
#include <QStringView>

/// TDD 01 6.4.3, Plane 4. Free functions, no QObject, no I/O, no device clock.
/// Ship time is canonical (product-spec 10.2); the device zone is never a clock.
///
/// Only the functions a landed brief actually calls live here. Brief 13 PR 2
/// added shipTime, with a caller in the same change. offsetFor and solve are
/// later Plane 4 work and are still deliberately absent - an unbuilt
/// declaration is the shape that let gap C46 survive its own fix. offsetFor in
/// particular would be a one-line accessor over an already-optional DayRow
/// field, and it would make this module depend on src/data.
namespace TimeDomain {

/// Minutes since ship midnight, 0..1439, or -1. Zero-padded HH:MM only, no
/// trim: an unpadded "9:00" is invalid here exactly as Brief 05 K12 makes it
/// invalid on the server. A caller that wants tolerance trims first.
int parseShipHhmm(QStringView hhmm);

/// 12-hour clock, no AM/PM, no leading hour zero. 957 -> "3:57", 0 -> "12:00".
/// Empty for anything outside 0..1439, so an out-of-range value is never a clock.
QString formatShip12(int minutes);

/// The ship's wall clock at one instant, as a UTC-spec QDateTime so a caller
/// reading .date() and .time() gets the ship's answer and never the device
/// zone's. An invalid instant in gives an invalid instant out; 0 is a legal
/// offset, and "no offset given" is the caller's std::optional, never this
/// function's business.
QDateTime shipTime(QDateTime utc, int offsetMin);

} // namespace TimeDomain
