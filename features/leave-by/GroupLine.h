#pragma once

#include "GroupFeed.h"

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

/// The pure composer behind YOUR GROUP.
///
/// Raw `checkins` rows in - exactly the objects the collection returns, with
/// `expand.created_by.display_name` - and painted rows out. There is no clock
/// read in here: `nowUtc` is an argument, the same seam LeaveByEngine uses, so
/// staleness is arithmetic rather than a wait.
///
/// It reads six keys and no others: `id`, `created`, `created_by`, `status`,
/// `slack_minutes`, and the expanded display name. A `line` or `dot` key that
/// somehow reached the cache is ignored, because a stored line is a string no
/// one reviewed (K23).
namespace GroupLine {

/// K12. Past this the verb stops being a claim about now.
constexpr int kStaleFromMin = 45;
/// K12. Past this the row is not shown at all.
constexpr int kDropFromMin = 240;

/// K14. Every string this composer can paint, so one test can read all of them
/// and hold the whole surface to the word cap and the banned stems.
QStringList templates();

QVector<GroupLineRow> compose(const QVector<QJsonObject> &rawRows,
                              const QString &selfUserId,
                              const QDateTime &nowUtc);

} // namespace GroupLine
