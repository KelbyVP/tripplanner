#pragma once

#include <QDate>
#include <QString>
#include <QVector>

// Projection and last-good types. Not a ViewModel row; DayRow stays TripData.

struct DayIdentityRow {
    QString id;
    QDate date;
    QString kind;
    QString placeName;
    QString country;
    QString scope;
    int segmentTimeOffsetMin{0};
    QString portTitle;
    int dayNumber{0};
};

struct DayIdentityTrip {
    QString id;
    QString name;
    QString vehicleName;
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
