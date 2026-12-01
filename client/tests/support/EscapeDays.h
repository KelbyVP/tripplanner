#pragma once

#include "ITripRepository.h"

#include <QDate>
#include <QString>
#include <QVector>

namespace tptest {

inline DayRow escapeDay(const QDate &date, const QString &kind, const QString &portName,
                        const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

inline QVector<DayRow> escapeDays()
{
    return {
        escapeDay(QDate(2026, 9, 26), QStringLiteral("embark"), QStringLiteral("New York"),
                  QStringLiteral("USA")),
        escapeDay(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"),
                  QString()),
        escapeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"),
                  QStringLiteral("Canada")),
        escapeDay(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"),
                  QStringLiteral("Canada")),
        escapeDay(QDate(2026, 9, 30), QStringLiteral("sea"),
                  QStringLiteral("Atlantic crossing"), QString()),
        escapeDay(QDate(2026, 10, 1), QStringLiteral("sea"),
                  QStringLiteral("Atlantic crossing"), QString()),
        escapeDay(QDate(2026, 10, 2), QStringLiteral("sea"),
                  QStringLiteral("Atlantic crossing"), QString()),
        escapeDay(QDate(2026, 10, 3), QStringLiteral("sea"),
                  QStringLiteral("Atlantic crossing"), QString()),
        escapeDay(QDate(2026, 10, 4), QStringLiteral("port"),
                  QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        escapeDay(QDate(2026, 10, 5), QStringLiteral("sea"), QString(), QString()),
        escapeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"),
                  QStringLiteral("Portugal")),
        escapeDay(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"),
                  QStringLiteral("UK territory")),
        escapeDay(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"),
                  QStringLiteral("Spain")),
        escapeDay(QDate(2026, 10, 9), QStringLiteral("port"), QStringLiteral("Melilla"),
                  QStringLiteral("Spain")),
        escapeDay(QDate(2026, 10, 10), QStringLiteral("port"), QStringLiteral("Ibiza"),
                  QStringLiteral("Spain")),
        escapeDay(QDate(2026, 10, 11), QStringLiteral("port"),
                  QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain")),
        escapeDay(QDate(2026, 10, 12), QStringLiteral("disembark"),
                  QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
}

} // namespace tptest
