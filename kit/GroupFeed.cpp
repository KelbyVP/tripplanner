#include "GroupFeed.h"

#include "TravelerId.h"

#include <QLatin1Char>

namespace {

QDateTime parseStamp(const QString &raw)
{
    QString iso = raw.trimmed();
    iso.replace(QLatin1Char(' '), QLatin1Char('T'));
    return QDateTime::fromString(iso, Qt::ISODateWithMs).toUTC();
}

bool hasSlackOn(const QJsonObject &row)
{
    const QJsonValue value = row.value(QStringLiteral("slack_minutes"));
    return !value.isUndefined() && !value.isNull();
}

} // namespace

QVector<CheckinFact> checkinsFromWire(const QVector<QJsonObject> &rows)
{
    QVector<CheckinFact> facts;
    for (const QJsonObject &row : rows) {
        const QDateTime created = parseStamp(row.value(QStringLiteral("created")).toString());
        if (!created.isValid())
            continue;
        CheckinFact fact;
        fact.author = row.value(QStringLiteral("created_by")).toString();
        fact.id = row.value(QStringLiteral("id")).toString();
        fact.created = created;
        fact.status = row.value(QStringLiteral("status")).toString();
        fact.displayName = displayNameOf(row);
        fact.hasSlack = hasSlackOn(row);
        fact.slackMinutes = row.value(QStringLiteral("slack_minutes")).toInt();
        facts.append(fact);
    }
    return facts;
}
