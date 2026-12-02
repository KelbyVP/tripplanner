#pragma once

#include "media/CaptureRecord.h"

#include <QDate>
#include <QString>
#include <QVector>

#include <optional>

struct BinderDay {
    QDate date;
    QString id;
    std::optional<int> shipOffsetMin;
};

struct BinderOccasion {
    QString id;
    QDate day;
    QString start;
    QString end;
    std::optional<CaptureCoords> place;
};

struct TripWindow {
    QDate start;
    QDate end;
    QVector<BinderDay> days;
    QVector<BinderOccasion> occasions;
};
