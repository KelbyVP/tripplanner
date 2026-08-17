#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

struct DayOffset;

/// Raw tags from one library item. Never a system zone.
struct InstantInput {
    bool isVideo{false};
    QString dateTimeOriginal;
    QString offsetTimeOriginal;
    QString gpsDateStamp;
    QString gpsTimeStamp;
    qint64 dateTakenMs{0};
    qint64 mtimeMs{0};
    QString qtCreationDate;
    QString udtaDate;
    qint64 mvhdCreationTime{0};
    qint64 videoDateTakenMs{0};
};

struct InstantFacts {
    QDateTime utc;
    QString offsetSource;
    QString confidence;
    bool bindable{true};
};

/// First source that answers. A missing offset never becomes UTC or 0.
InstantFacts resolveInstant(const InstantInput &in);
InstantFacts resolveInstant(const InstantInput &in, const QVector<DayOffset> &days);
InstantInput instantFromBytes(const QByteArray &bytes, bool isVideo, qint64 mtimeMs);
