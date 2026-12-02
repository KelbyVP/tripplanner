#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

/// The traveler relation on a packing plan: a bare id, or an expanded object.
inline QString travelerIdOf(const QJsonObject &plan)
{
    const QJsonValue traveler = plan.value(QStringLiteral("traveler"));
    if (traveler.isString())
        return traveler.toString();
    if (traveler.isObject())
        return traveler.toObject().value(QStringLiteral("id")).toString();
    return {};
}

/// Display name for a packing plan (traveler.user) or a check-in row
/// (expand.created_by). The first non-empty answer wins.
inline QString displayNameOf(const QJsonObject &row)
{
    const QString author = row.value(QStringLiteral("expand"))
                               .toObject()
                               .value(QStringLiteral("created_by"))
                               .toObject()
                               .value(QStringLiteral("display_name"))
                               .toString()
                               .trimmed();
    if (!author.isEmpty())
        return author;

    const QJsonObject traveler = row.value(QStringLiteral("traveler")).toObject();
    QString name = traveler.value(QStringLiteral("expand"))
                       .toObject()
                       .value(QStringLiteral("user"))
                       .toObject()
                       .value(QStringLiteral("display_name"))
                       .toString()
                       .trimmed();
    if (name.isEmpty()) {
        name = traveler.value(QStringLiteral("user"))
                   .toObject()
                   .value(QStringLiteral("display_name"))
                   .toString()
                   .trimmed();
    }
    return name;
}
