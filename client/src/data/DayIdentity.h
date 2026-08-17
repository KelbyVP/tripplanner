#pragma once

#include <QDate>
#include <QString>
#include <QVector>

// Projected day identity. portTitle and dayNumber are memory-only so a
// last-good file cannot freeze composed copy or a list index.

struct DayIdentityRow {
    QString id;
    QDate date;
    QString kind;
    QString portName;
    QString country;
    QString scope;
    int shipTimeOffsetMin{0};
    QString portTitle;
    int dayNumber{0};
};

struct DayIdentityTrip {
    QString id;
    QString name;
    QString ship;
    QString reservation;
    QDate start;
    QDate end;
    int dayCount{0};
};

struct DayIdentitySnapshot {
    DayIdentityTrip trip;
    QVector<DayIdentityRow> days;
    QDate liveDate;
};
