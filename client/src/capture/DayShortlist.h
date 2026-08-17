#pragma once

#include "ClockAnchor.h"
#include "DayBinder.h"
#include "MediaInstant.h"

#include <QString>
#include <QVector>

struct ShortlistCandidate {
    QString dayDate;
    QString dayId;
    double weight{0};
    qint64 uncertaintyMs{0};
    QString trustedSource;
};

struct ShortlistResult {
    QString word;
    QString reason;
    QString useForNext;
    QVector<ShortlistCandidate> chips;
    QVector<QString> plainDays;
    bool preselect{false};
    QString rung;
    bool estimateMarker{false};
    QString shipClockHour;
    int anchorReads{0};
};

struct NeighbourBound {
    QString itemId;
    qint64 generationAdded{0};
    qint64 dateTakenMs{0};
    QString dayDate;
    QString dayId;
    QString deviceId;
    QString folderRoot;
    bool cameraWritten{false};
    bool placed{false};
};

struct GpsPhoto {
    QString bootId;
    qint64 wallMs{0};
    qint64 gpsUtcMs{0};
};

struct Confirmation {
    QString bootId;
    qint64 pinnedBootWall{0};
    QString dayDate;
};

struct ShortlistItem {
    QString itemId;
    QString deviceId;
    QString folderRoot;
    bool cameraWritten{false};
    qint64 generationAdded{0};
    qint64 itemWallMs{0};
    InstantInput tags;
    InstantFacts facts;
};

struct ShortlistInput {
    ShortlistItem item;
    QVector<ClockAnchor> anchors;
    QVector<DayOffset> days;
    QVector<NeighbourBound> neighbours;
    QVector<GpsPhoto> gpsPhotos;
    QVector<Confirmation> confirmations;
};

struct BracketEnd {
    ClockAnchor anchor;
    bool present{false};
};

struct Bracket {
    BracketEnd left;
    BracketEnd right;
    bool ok{false};
    bool sameBoot{false};
    bool jumped{false};
    qint64 jumpMs{0};
    qint64 monoSpanMs{0};
};

struct WeightedDay {
    QString dayDate;
    QString dayId;
    double share{0};
    qint64 uncertaintyMs{0};
    QString trustedSource;
};

/// R1/R2/R5 stay off on Windows until W4 is measured.
QString jumpRungAvailability();

bool isSelfDating(const InstantInput &in);

Bracket bracketItem(qint64 itemWallMs, const QVector<ClockAnchor> &anchors);

QVector<WeightedDay> weightBracket(const Bracket &br, qint64 itemWallMs,
                                   const QVector<DayOffset> &days,
                                   const QVector<Confirmation> &pins = {});

bool scheduledSixtyMinuteJump(const Bracket &br, const QVector<DayOffset> &days);

ShortlistResult rankDays(const ShortlistInput &in);
