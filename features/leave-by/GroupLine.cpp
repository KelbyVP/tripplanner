#include "GroupLine.h"

#include "CheckinVerb.h"
#include "GroupFeed.h"
#include "SlackLadder.h"

#include <QHash>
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

bool isNewer(const CheckinFact &candidate, const CheckinFact &best)
{
    if (candidate.created != best.created)
        return candidate.created > best.created;
    return candidate.id > best.id;
}

QHash<QString, CheckinFact> latestPerTraveler(const QVector<CheckinFact> &facts)
{
    QHash<QString, CheckinFact> newest;
    for (const CheckinFact &fact : facts) {
        if (newest.contains(fact.author) && !isNewer(fact, newest.value(fact.author)))
            continue;
        newest.insert(fact.author, fact);
    }
    return newest;
}

QVector<GroupLineRow> render(const QHash<QString, CheckinFact> &newest,
                             const QString &selfUserId,
                             const QDateTime &now)
{
    QVector<GroupLineRow> out;
    for (auto it = newest.constBegin(); it != newest.constEnd(); ++it) {
        const CheckinFact &fact = it.value();
        if (fact.created.date() != now.date())
            continue;
        const qint64 ageMin = fact.created.secsTo(now) / 60;
        if (ageMin > GroupLine::kDropFromMin)
            continue;

        const QString shape = templateFor(fact.status);
        if (shape.isEmpty())
            continue;

        const QString name = it.key() == selfUserId ? QString(kSelfName) : fact.displayName;
        if (name.isEmpty())
            continue;

        GroupLineRow painted;
        painted.sortName = name;
        painted.hasSlack = fact.hasSlack;
        painted.slackMinutes = fact.slackMinutes;
        painted.dot = painted.hasSlack ? ladderOf(painted.slackMinutes)
                                       : QStringLiteral("ok");

        if (ageMin > GroupLine::kStaleFromMin) {
            painted.line = QString(kLastSeen)
                               .arg(name, QString(kAgo).arg(QString::number(ageMin)));
            if (painted.dot != QLatin1String("alert"))
                painted.dot = QStringLiteral("warn");
        } else {
            painted.line = shape.arg(name);
        }
        out.push_back(painted);
    }

    std::sort(out.begin(), out.end(), [](const GroupLineRow &a, const GroupLineRow &b) {
        if (a.hasSlack != b.hasSlack)
            return a.hasSlack;
        if (a.hasSlack && a.slackMinutes != b.slackMinutes)
            return a.slackMinutes < b.slackMinutes;
        return a.sortName < b.sortName;
    });
    return out;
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
    return render(latestPerTraveler(checkinsFromWire(rawRows)), selfUserId, nowUtc.toUTC());
}
