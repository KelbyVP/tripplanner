#include "TimeDomain.h"

#include <algorithm>

namespace TimeDomain {

namespace {

bool isAsciiDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('9');
}

int digitValue(QChar c)
{
    return c.unicode() - QLatin1Char('0').unicode();
}

// Vector order is not time. The earliest wall stamp starts the segment.
QVector<PhotoStamp> anchoredByWall(const QVector<PhotoStamp> &stamps)
{
    QVector<PhotoStamp> anchored;
    for (const PhotoStamp &stamp : stamps) {
        if (stamp.offsetMin)
            anchored.push_back(stamp);
    }
    std::sort(anchored.begin(), anchored.end(), [](const PhotoStamp &a, const PhotoStamp &b) {
        return a.wallAt < b.wallAt;
    });
    return anchored;
}

} // namespace

int parseShipHhmm(QStringView text)
{
    const QString s = text.toString().trimmed();
    if (s.size() != 5 || s.at(2) != QLatin1Char(':'))
        return -1;
    if (!isAsciiDigit(s.at(0)) || !isAsciiDigit(s.at(1))
        || !isAsciiDigit(s.at(3)) || !isAsciiDigit(s.at(4))) {
        return -1;
    }
    const int hour = digitValue(s.at(0)) * 10 + digitValue(s.at(1));
    const int minute = digitValue(s.at(3)) * 10 + digitValue(s.at(4));
    if (hour > 23 || minute > 59)
        return -1;
    return hour * 60 + minute;
}

QString formatShip12(int minutes)
{
    if (minutes < 0 || minutes >= 24 * 60)
        return {};
    const int hour24 = minutes / 60;
    const int minute = minutes % 60;
    int hour12 = hour24 % 12;
    if (hour12 == 0)
        hour12 = 12;
    return QStringLiteral("%1:%2").arg(hour12).arg(minute, 2, 10, QLatin1Char('0'));
}

std::optional<int> offsetFor(const DayRow &day)
{
    return day.shipTimeOffsetMin;
}

QDateTime shipTime(QDateTime utc, int offsetMin)
{
    if (!utc.isValid())
        return {};
    return utc.addSecs(static_cast<qint64>(offsetMin) * 60);
}

QDate shipToday(QDateTime utc, int offsetMin)
{
    return shipTime(utc, offsetMin).date();
}

DeviceClock solve(const QVector<PhotoStamp> &stamps, const Itinerary &itinerary)
{
    DeviceClock clock;
    clock.segmentId = itinerary.segmentId;
    if (!stamps.isEmpty())
        clock.deviceId = stamps.front().deviceId;
    const QVector<PhotoStamp> anchored = anchoredByWall(stamps);
    if (anchored.isEmpty())
        return clock;
    const PhotoStamp &stamp = anchored.front();
    clock.deviceId = stamp.deviceId;
    clock.offsetMin = *stamp.offsetMin;
    clock.solved = true;
    clock.confidence = 1.0;
    return clock;
}

QVector<DeviceClock> splitOnJump(const DeviceClock &clock, const QVector<PhotoStamp> &stamps)
{
    const QVector<PhotoStamp> anchored = anchoredByWall(stamps);

    QVector<DeviceClock> out;
    DeviceClock current = clock;
    for (const PhotoStamp &stamp : anchored) {
        if (current.solved && *stamp.offsetMin == current.offsetMin)
            continue;
        if (current.solved)
            out.push_back(current);
        if (!stamp.deviceId.isEmpty())
            current.deviceId = stamp.deviceId;
        current.offsetMin = *stamp.offsetMin;
        current.solved = true;
        current.confidence = 1.0;
    }
    out.push_back(current);
    return out;
}

int propagate(const DeviceClock &clock, const PhotoStamp &stamp)
{
    if (stamp.offsetMin)
        return *stamp.offsetMin;
    // 0 is also UTC. The caller must read clock.solved before it treats this as a measurement.
    return clock.offsetMin;
}

} // namespace TimeDomain
