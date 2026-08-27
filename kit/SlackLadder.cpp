#include "SlackLadder.h"

#include <QLatin1String>

QString ladderOf(int slackMin)
{
    if (slackMin >= kCalmFromMin)
        return QStringLiteral("ok");
    if (slackMin >= 0)
        return QStringLiteral("warn");
    return QStringLiteral("alert");
}
