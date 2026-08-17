#include "AssetDescriptor.h"

#include <QStringList>

namespace AssetKeys {

QString slugPart(const QString &value)
{
    const QString lowered = value.toLower().normalized(QString::NormalizationForm_D);
    QString out;
    bool dash = false;
    for (const QChar ch : lowered) {
        const QChar::Category cat = ch.category();
        if (cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining
            || cat == QChar::Mark_Enclosing) {
            continue;
        }
        const ushort u = ch.unicode();
        const bool alnum = (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9');
        if (alnum) {
            out += ch;
            dash = false;
        } else if (!out.isEmpty() && !dash) {
            out += QLatin1Char('-');
            dash = true;
        }
    }
    if (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    return out;
}

QString quoteFilter(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString daySubjectKey(const QString &country, const QString &portName)
{
    return QStringLiteral("days:") + slugPart(country) + QLatin1Char('/')
        + slugPart(portName);
}

QString getUniqueID(const QString &occasionId)
{
    return slugPart(occasionId);
}

QString occasionSubjectKey(const QString &uniqueId)
{
    return QStringLiteral("occasions:") + getUniqueID(uniqueId);
}

QString occasionSubjectKey(const QString &dayId, const QString &start,
                           const QString &label)
{
    return QStringLiteral("occasions:") + slugPart(dayId) + QLatin1Char('/')
        + slugPart(start) + QLatin1Char('/') + slugPart(label);
}

QString startFromTime(const QString &time)
{
    const QString trimmed = time.trimmed();
    if (trimmed.isEmpty())
        return {};
    QString clock;
    QString mer;
    const int sp = trimmed.indexOf(QLatin1Char(' '));
    if (sp < 0) {
        clock = trimmed;
    } else {
        clock = trimmed.left(sp);
        mer = trimmed.mid(sp + 1).trimmed().toUpper();
    }
    const QStringList parts = clock.split(QLatin1Char(':'));
    if (parts.size() < 2)
        return {};
    bool okH = false;
    bool okM = false;
    int h = parts.at(0).toInt(&okH);
    int m = parts.at(1).toInt(&okM);
    if (!okH || !okM)
        return {};
    if (mer == QLatin1String("PM") && h < 12)
        h += 12;
    if (mer == QLatin1String("AM") && h == 12)
        h = 0;
    return QStringLiteral("%1:%2")
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'));
}

void parsePortTitle(const QString &title, QString *portName, QString *country)
{
    if (!portName || !country)
        return;
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        *portName = title.trimmed();
        country->clear();
    } else {
        *portName = title.left(comma).trimmed();
        *country = title.mid(comma + 1).trimmed();
    }
}

} // namespace AssetKeys
