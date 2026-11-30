#pragma once

#include <QString>
#include <QStringList>

/// Brief 14 check-in verbs, in the migration's order:
/// still_out, heading_back, at_pier, stopped.
enum class CheckinVerb { StillOut, HeadingBack, AtPier, Stopped, Unknown };

CheckinVerb checkinVerbFromString(const QString &status);
QString checkinVerbToString(CheckinVerb verb);

/// The four known verbs, in pack order. Unknown is not in the list.
QStringList checkinVerbNames();
