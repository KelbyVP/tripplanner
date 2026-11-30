#include "InviteCode.h"

#include <QtEnvironmentVariables>

InviteCode::InviteCode(QString text)
    : m_text(std::move(text))
{
}

InviteCode InviteCode::normalize(const QString &raw)
{
    const QString trimmed = raw.trimmed().toLower();
    QString result;
    bool inSeparator = false;
    for (const QChar ch : trimmed) {
        if (ch.isLetterOrNumber()) {
            result.append(ch);
            inSeparator = false;
        } else if (ch.isSpace() || ch == QLatin1Char('-') || ch == QLatin1Char(',')
                   || ch == QLatin1Char('.') || ch == QLatin1Char('_') || ch == QLatin1Char('/')
                   || ch == QLatin1Char('\\') || ch == QChar(0x00B7)) {
            // Any separator the traveler might type becomes one hyphen.
            if (!result.isEmpty() && !inSeparator) {
                result.append(QLatin1Char('-'));
                inSeparator = true;
            }
        }
    }
    while (result.endsWith(QLatin1Char('-')))
        result.chop(1);
    return InviteCode(result);
}

InviteCode InviteCode::fromArguments(const QStringList &args)
{
    for (int i = 0; i < args.size(); ++i) {
        if (args.at(i) == QLatin1String("--invite")) {
            if (i + 1 < args.size())
                return InviteCode(args.at(i + 1).trimmed());
            return InviteCode(QString());
        }
    }
    return InviteCode(QString());
}

InviteCode InviteCode::fromEnvironment()
{
    return InviteCode(qEnvironmentVariable("TP_INVITE_CODE").trimmed());
}

bool InviteCode::isEmpty() const
{
    return m_text.isEmpty();
}

QString InviteCode::text() const
{
    return m_text;
}
