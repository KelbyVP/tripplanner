#pragma once

#include <QString>
#include <QStringList>

/// The four people this trip is for. Screens read the list from here.
inline QStringList travelerIds()
{
    return {QStringLiteral("kelby"), QStringLiteral("jill"), QStringLiteral("clint"),
            QStringLiteral("dawnell")};
}

inline QString travelerLabel(const QString &id)
{
    if (id.compare(QStringLiteral("kelby"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Kelby");
    if (id.compare(QStringLiteral("jill"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Jill");
    if (id.compare(QStringLiteral("clint"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Clint");
    if (id.compare(QStringLiteral("dawnell"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Dawnell");
    return id;
}
