#pragma once

#include <QString>
#include <QStringView>

/// TDD 01 6.4.3, Plane 4. Free functions, no QObject, no I/O, no device clock.
/// Ship time is canonical (product-spec 10.2); the device zone is never a clock.
///
/// Only the two functions Briefs 12 and 13 both need land here. offsetFor,
/// shipTime and solve are later Plane 4 work and are deliberately absent - an
/// unbuilt declaration is the shape that let gap C46 survive its own fix.
namespace TimeDomain {

/// Minutes since ship midnight, 0..1439, or -1. Zero-padded HH:MM only, no
/// trim: an unpadded "9:00" is invalid here exactly as Brief 05 K12 makes it
/// invalid on the server. A caller that wants tolerance trims first.
int parseShipHhmm(QStringView hhmm);

/// 12-hour clock, no AM/PM, no leading hour zero. 957 -> "3:57", 0 -> "12:00".
/// Empty for anything outside 0..1439, so an out-of-range value is never a clock.
QString formatShip12(int minutes);

} // namespace TimeDomain
