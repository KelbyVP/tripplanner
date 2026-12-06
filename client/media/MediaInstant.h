#pragma once

#include "media/TripWindow.h"

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>

#include <functional>

enum class InstantConfidence { None, Low, Medium, High };

struct MediaInstantInput {
    QString kind;
    QByteArray bytes;
    qint64 dateTakenMs{0};
    QDateTime mtime;
    QDate tripStart;
    QDate tripEnd;
    TripWindow trip;
    std::function<bool(const QDateTime &, const QDateTime &)> daysDiffer;
};

struct MediaInstant {
    QDateTime utc;
    QString offsetSource;
    InstantConfidence confidence{InstantConfidence::None};
    QString rung;
    bool valid{false};
    bool forceNeedsDay{false};
    QDateTime altUtc;
    bool hasAlt{false};
};

/// One JPEG TIFF walk. A1 (OffsetTimeOriginal) preferred over A2 (GPS UTC).
struct JpegExif {
    bool hasA1{false};
    bool hasA2{false};
    QDateTime utc;
    QDateTime gpsUtc;
    QDateTime naiveWall;
    QString capturedAt;
    QString make;
    QString model;
    QString device;
};

JpegExif parseJpegExif(const QByteArray &jpeg);
MediaInstant resolveMediaInstant(const MediaInstantInput &in);
