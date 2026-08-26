#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

/// One composed leave-by group row (Brief 14 K10, K13, K14, K18).
///
/// `line` is always built from a template constant below - never copied out of
/// the stored row - and `dot` is always ladderOf's answer, so the card holds no
/// second ladder and no unreviewed string.
struct GroupLineRow {
    QString line;
    /// "ok" | "warn" | "alert", from LeaveByEngine's one ladder.
    QString dot;
    /// K18's sort keys, kept so the ViewModel does not re-derive them.
    bool hasSlack{false};
    int slackMinutes{0};
    QString sortName;
};

/// What a group feed hands the painter (Brief 14 K23).
///
/// Exactly the cache's own shape - a `listed` flag and the raw rows - and
/// nothing else. It names no channel and no transport, which is what lets the
/// whole paint decision be tested with no network at all and lets the live half
/// arrive later as a caller rather than as a rewrite.
///
/// `listedKnown` is the third state the flag really has. A channel that has not
/// answered yet has not said "nobody has shared"; it has said nothing, and the
/// two must not paint the same (K11).
///
/// `selfUserId` rides along because only whoever listed the feed knows which of
/// these authors is the person holding the phone (K13). It is a fact ABOUT the
/// feed, not a second painted value: the composer uses it to decide which row
/// says You, and nothing else reads it.
struct GroupFeed {
    bool listedKnown{false};
    bool listed{false};
    QVector<QJsonObject> items;
    QString selfUserId;
};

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
