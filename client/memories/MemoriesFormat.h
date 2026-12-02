#pragma once

#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QString>

// One formatter for the memories parts. The list and the detail both stamp
// a photo with the same US clock, and the empty library uses one sentence.

inline QString memoriesWordCountEmpty()
{
    return QStringLiteral("Nothing captured.");
}

inline bool memoriesIsIsoDay(const QString &dayDate)
{
    return dayDate.size() == 10 && QDate::fromString(dayDate, Qt::ISODate).isValid();
}

inline QString memoriesWhenStamp(const QString &iso, const QString &pattern)
{
    const QDateTime at = QDateTime::fromString(iso, Qt::ISODate);
    if (!at.isValid())
        return {};
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(at.toLocalTime(), pattern);
}
