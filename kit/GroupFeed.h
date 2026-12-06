#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QVector>

/// One composed leave-by group row (Brief 14 K10, K13, K14, K18).
///
/// `line` is always built from a template constant - never copied out of
/// the stored row - and `dot` is always ladderOf's answer, so the card holds no
/// second ladder and no unreviewed string.
struct GroupLineRow {
    QString line;
    /// "ok" | "warn" | "alert", from the one slack ladder.
    QString dot;
    /// K18's sort keys, kept so the ViewModel does not re-derive them.
    bool hasSlack{false};
    int slackMinutes{0};
    QString sortName;
};

/// One check-in after the group-feed wire row has been read. GroupLine paints
/// these and does not read the JSON itself.
struct CheckinFact {
    QString author;
    QString id;
    QDateTime created;
    QString status;
    QString displayName;
    bool hasSlack{false};
    int slackMinutes{0};
};

QVector<CheckinFact> checkinsFromWire(const QVector<QJsonObject> &rows);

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
