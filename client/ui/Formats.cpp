#include "ui/Formats.h"

namespace Formats {

QPair<QString, QString> splitReason(const QString &reason)
{
    const QStringList parts =
        reason.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return {};
    QStringList lead;
    QStringList rest;
    for (int i = 0; i < parts.size(); ++i) {
        if (i < 12)
            lead.append(parts.at(i));
        else
            rest.append(parts.at(i));
    }
    return {lead.join(QLatin1Char(' ')), rest.join(QLatin1Char(' '))};
}

bool rowIsAddressable(const QModelIndex &index, const QAbstractItemModel *model, int count)
{
    return index.isValid() && index.model() == model
        && index.row() >= 0 && index.row() < count;
}

bool isLandDay(const DayRow &day)
{
    if (!day.date.isValid())
        return false;
    if (day.portName.trimmed().isEmpty())
        return false;
    return day.kind == QLatin1String("port")
        || day.kind == QLatin1String("embark")
        || day.kind == QLatin1String("disembark");
}

} // namespace Formats
