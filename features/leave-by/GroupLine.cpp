#include "GroupLine.h"

#include "CheckinVerb.h"
#include "SlackLadder.h"

#include <QHash>
#include <QLatin1Char>
#include <QLatin1String>

#include <algorithm>

namespace {

/// K13. The reader is never named. Their own display_name is on the same
/// screen already, and a card that reported on them by name would read as a
/// report about a stranger.
const QLatin1String kSelfName("You");

/// K14. The four painted shapes and the one relative-age fragment, spelled
/// once. Each is at most six words, and none of them makes a claim about where
/// anybody is - "heading back" is a direction of travel, not a position.
const QLatin1String kHeadingBack("%1 - heading back");
const QLatin1String kAtPier("%1 - at the pier");
const QLatin1String kStillOut("%1 - still ashore");
const QLatin1String kLastSeen("%1 - last seen %2");
const QLatin1String kAgo("%1 min ago");

/// The stored `created` stamp spells its date and time with a space where ISO
/// 8601 wants a T, so it is normalised before it is parsed. An
/// unparseable or absent stamp comes back invalid, which is the omission K12
/// asks for: a row with no age must never paint as though it were current.
QDateTime parseStamp(const QString &raw)
{
    QString iso = raw.trimmed();
    iso.replace(QLatin1Char(' '), QLatin1Char('T'));
    return QDateTime::fromString(iso, Qt::ISODateWithMs).toUTC();
}

QString displayNameOf(const QJsonObject &row)
{
    return row.value(QStringLiteral("expand"))
        .toObject()
        .value(QStringLiteral("created_by"))
        .toObject()
        .value(QStringLiteral("display_name"))
        .toString()
        .trimmed();
}

/// K8. Absent is not zero. A traveler with no leave-by answer yet sends no
/// slack key at all, and an absent number must not paint as a tight one.
bool hasSlackOn(const QJsonObject &row)
{
    const QJsonValue value = row.value(QStringLiteral("slack_minutes"));
    return !value.isUndefined() && !value.isNull();
}

/// The status verb's template. An unknown verb has no template, so it paints
/// nothing: a card that invented a line for a value it did not recognise would
/// be reporting a guess.
QString templateFor(const QString &status)
{
    switch (checkinVerbFromString(status)) {
    case CheckinVerb::HeadingBack:
        return kHeadingBack;
    case CheckinVerb::AtPier:
        return kAtPier;
    case CheckinVerb::StillOut:
        return kStillOut;
    case CheckinVerb::Stopped:
    case CheckinVerb::Unknown:
        break;
    }
    return QString();
}

/// K10. Append-only means an author has a history and the card has one line.
/// `created` decides, and `id` breaks a tie - two taps inside the same
/// millisecond are a legal append, and an unordered pick would paint whichever
/// one the list happened to hand over first.
bool isNewer(const QJsonObject &candidate, const QDateTime &candidateAt,
             const QJsonObject &best, const QDateTime &bestAt)
{
    if (candidateAt != bestAt)
        return candidateAt > bestAt;
    return candidate.value(QStringLiteral("id")).toString()
        > best.value(QStringLiteral("id")).toString();
}

} // namespace

QStringList GroupLine::templates()
{
    return QStringList{kHeadingBack, kAtPier, kStillOut, kLastSeen, kAgo};
}

QVector<GroupLineRow> GroupLine::compose(const QVector<QJsonObject> &rawRows,
                                         const QString &selfUserId,
                                         const QDateTime &nowUtc)
{
    const QDateTime now = nowUtc.toUTC();

    // K10, first pass: newest row per author, before any painting decision, so
    // an older row can never win by being the only one that survives a filter.
    QHash<QString, QJsonObject> newest;
    QHash<QString, QDateTime> newestAt;
    for (const QJsonObject &row : rawRows) {
        const QDateTime created = parseStamp(row.value(QStringLiteral("created")).toString());
        if (!created.isValid())
            continue;
        const QString author = row.value(QStringLiteral("created_by")).toString();
        if (newest.contains(author)
            && !isNewer(row, created, newest.value(author), newestAt.value(author)))
            continue;
        newest.insert(author, row);
        newestAt.insert(author, created);
    }

    QVector<GroupLineRow> out;
    for (auto it = newest.constBegin(); it != newest.constEnd(); ++it) {
        const QJsonObject &row = it.value();
        const QDateTime created = newestAt.value(it.key());

        // K12. Another day is not today's port call even when it is inside the
        // four-hour drop, and four hours is long enough that the verb is no
        // longer about this afternoon at all.
        if (created.date() != now.date())
            continue;
        const qint64 ageMin = created.secsTo(now) / 60;
        if (ageMin > kDropFromMin)
            continue;

        // K7. `stopped` is the withdrawal of consent, so it paints nothing -
        // not a greyed row, which would still be a report about a person.
        const QString shape = templateFor(row.value(QStringLiteral("status")).toString());
        if (shape.isEmpty())
            continue;

        const QString name = it.key() == selfUserId ? QString(kSelfName) : displayNameOf(row);
        if (name.isEmpty())
            continue;

        GroupLineRow painted;
        painted.sortName = name;
        painted.hasSlack = hasSlackOn(row);
        painted.slackMinutes = row.value(QStringLiteral("slack_minutes")).toInt();
        // K9. One ladder, the engine's. A missing number is not a bad number.
        painted.dot = painted.hasSlack ? ladderOf(painted.slackMinutes)
                                       : QStringLiteral("ok");

        if (ageMin > kStaleFromMin) {
            painted.line = QString(kLastSeen)
                               .arg(name, QString(kAgo).arg(QString::number(ageMin)));
            // A stale row cannot read as calm; it also cannot quietly downgrade
            // an alert that was already standing when it was said.
            if (painted.dot != QLatin1String("alert"))
                painted.dot = QStringLiteral("warn");
        } else {
            painted.line = shape.arg(name);
        }
        out.push_back(painted);
    }

    // K18. Tightest first, because that is the row someone has to act on; an
    // author with no number sorts last rather than sorting as zero; ties go to
    // the name, so the order does not move between paints.
    std::sort(out.begin(), out.end(), [](const GroupLineRow &a, const GroupLineRow &b) {
        if (a.hasSlack != b.hasSlack)
            return a.hasSlack;
        if (a.hasSlack && a.slackMinutes != b.slackMinutes)
            return a.slackMinutes < b.slackMinutes;
        return a.sortName < b.sortName;
    });
    return out;
}
