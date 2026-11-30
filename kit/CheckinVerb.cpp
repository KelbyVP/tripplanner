#include "CheckinVerb.h"

#include <QLatin1String>
#include <QStringList>

CheckinVerb checkinVerbFromString(const QString &status)
{
    if (status == QLatin1String("still_out"))
        return CheckinVerb::StillOut;
    if (status == QLatin1String("heading_back"))
        return CheckinVerb::HeadingBack;
    if (status == QLatin1String("at_pier"))
        return CheckinVerb::AtPier;
    if (status == QLatin1String("stopped"))
        return CheckinVerb::Stopped;
    return CheckinVerb::Unknown;
}

QString checkinVerbToString(CheckinVerb verb)
{
    switch (verb) {
    case CheckinVerb::StillOut:
        return QStringLiteral("still_out");
    case CheckinVerb::HeadingBack:
        return QStringLiteral("heading_back");
    case CheckinVerb::AtPier:
        return QStringLiteral("at_pier");
    case CheckinVerb::Stopped:
        return QStringLiteral("stopped");
    case CheckinVerb::Unknown:
        break;
    }
    return QString();
}

QStringList checkinVerbNames()
{
    return {QStringLiteral("still_out"), QStringLiteral("heading_back"),
            QStringLiteral("at_pier"), QStringLiteral("stopped")};
}
