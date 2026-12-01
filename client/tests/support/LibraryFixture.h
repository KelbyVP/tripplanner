#pragma once

#include "capture/DayBinder.h"
#include "capture/LibraryScanner.h"
#include "support/RepoBytes.h"

#include <QDateTime>
#include <QString>
#include <QTimeZone>
#include <QVector>

namespace tptest {

inline LibraryItem photoItem(const QString &key, qint64 generation, const QDateTime &mtime,
                             const QByteArray &bytes)
{
    LibraryItem item;
    item.key = key;
    item.filename = key + QStringLiteral(".jpg");
    item.mime = QStringLiteral("image/jpeg");
    item.kind = QStringLiteral("photo");
    item.bytes = bytes;
    item.thumbnail = bytes;
    item.bytesSize = bytes.size();
    item.generationAdded = generation;
    item.dateAddedMs = mtime.toMSecsSinceEpoch();
    item.mtime = mtime;
    item.relativePath = item.filename;
    return item;
}

inline TripWindow binderTrip()
{
    TripWindow w;
    w.start = QDate(2026, 9, 26);
    w.end = QDate(2026, 10, 12);
    for (QDate d = w.start.addDays(-1); d <= w.end.addDays(2); d = d.addDays(1)) {
        BinderDay day;
        day.date = d;
        day.id = d.toString(Qt::ISODate);
        day.shipOffsetMin = 0;
        w.days.append(day);
    }
    return w;
}

inline QDateTime utc(int month, int day, int h = 15)
{
    return QDateTime(QDate(2026, month, day), QTime(h, 0, 0), QTimeZone::UTC);
}

inline void appendNeedsDayVideos(QVector<LibraryItem> &all, const QByteArray &thumbA,
                                 const QByteArray &thumbB, qint64 takenAMs, qint64 takenBMs)
{
    LibraryItem a;
    a.key = QStringLiteral("v4a");
    a.filename = QStringLiteral("v4a.mp4");
    a.mime = QStringLiteral("video/mp4");
    a.kind = QStringLiteral("video");
    a.isVideo = true;
    a.bytes = QByteArrayLiteral("notmp4a");
    a.thumbnail = thumbA;
    a.dateTakenMs = takenAMs;
    a.generationAdded = 4;
    LibraryItem b = a;
    b.key = QStringLiteral("v4b");
    b.filename = QStringLiteral("v4b.mp4");
    b.bytes = QByteArrayLiteral("notmp4b");
    b.thumbnail = thumbB;
    b.dateTakenMs = takenBMs;
    b.generationAdded = 5;
    all << a << b;
}

} // namespace tptest
