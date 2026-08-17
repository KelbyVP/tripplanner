#pragma once

#include <optional>

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringView>
#include <QVector>

// Ship time is canonical. The device zone is never a clock.
namespace TimeDomain {

int parseShipHhmm(QStringView text);
QString formatShip12(int minutes);

// Presence of the offset is the fact. A missing value is blocked, not UTC.
struct DayRow {
    std::optional<int> shipTimeOffsetMin;
};

std::optional<int> offsetFor(const DayRow &day);

QDateTime shipTime(QDateTime utc, int offsetMin);
QDate shipToday(QDateTime utc, int offsetMin);

struct DeviceClock {
    QString deviceId;
    QString segmentId;
    int offsetMin{0};
    bool solved{false};
    double confidence{0};
};

struct PhotoStamp {
    QString deviceId;
    QDateTime wallAt;
    std::optional<int> offsetMin;
};

struct Itinerary {
    QString segmentId;
};

DeviceClock solve(const QVector<PhotoStamp> &stamps, const Itinerary &itinerary);
QVector<DeviceClock> splitOnJump(const DeviceClock &clock, const QVector<PhotoStamp> &stamps);
int propagate(const DeviceClock &clock, const PhotoStamp &stamp);

} // namespace TimeDomain
