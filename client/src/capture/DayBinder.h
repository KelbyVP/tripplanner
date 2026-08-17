#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QVector>

struct DayOffset {
    QString date;
    QString dayId;
    int offsetMin{0};
    bool hasOffset{false};
};

struct OccasionWindow {
    QString id;
    QString chip;
    int startMin{0};
    int endMin{0};
    bool hasPlace{false};
    double lat{0};
    double lon{0};
};

struct BindInput {
    QDateTime utc;
    QVector<DayOffset> days;
    QVector<OccasionWindow> occasions;
    bool hasFix{false};
    double lat{0};
    double lon{0};
};

struct BindResult {
    QString dayDate;
    QString dayId;
    QString occasionId;
    QVector<QString> occasionChips;
    QString label;
    int offsetMin{0};
    bool needsDay{false};
};

struct TripWindow {
    QDate first{QDate(2026, 9, 26)};
    QDate last{QDate(2026, 10, 12)};
};

/// Each end of the day uses its own offset. A missing offset fails closed.
BindResult bindDay(const BindInput &in);
bool inWidenedWindow(const QDateTime &utc, const TripWindow &window);
QDateTime dayStartUtc(const DayOffset &day);
QDateTime dayEndUtc(const DayOffset &day, const DayOffset &next);
