#pragma once

#include <QDate>
#include <QString>
#include <QVector>

// Plain fixture data. No QObject, no parsing, no Qt UI types.

/// One artwork_manifest.json entry. An empty file means the key is absent.
struct ArtworkEntry {
    QString file;
    int w{0};
    int h{0};
    QString sha256;
};

/// One captions_manifest.json entry, keyed by yyyy-MM-dd.
struct CaptionEntry {
    QString text;
    QString sha256;
    QString subjectKey;
};

/// One row of the Today occasion list.
///
/// `clock` and `meridiem` are the two halves of `time`, split once at load so
/// the diary can set them at different sizes. `critical` marks the one entry of
/// the day that carries a consequence; the screen never picks that row itself.
struct Occasion {
    QString time;
    QString clock;
    QString meridiem;
    QString name;
    QString note;
    QString eyebrow;
    QString detail;
    bool critical{false};
    QString artworkKey;
    QString dayId;
    QString start;
    QString id;
    QString kind;
    QString end;

    // One comparison for the 60 s poll and the diary paint, so a new field cannot
    // update one list and miss the other.
    bool operator==(const Occasion &) const = default;
};

/// One member of the travelling group on the Leave-by screen.
struct GroupRow {
    QString dot;
    QString line;
};

/// Voyage fields that sit on the fixture root, not on a day page.
struct TripHeader {
    QString label{QStringLiteral("fixture missing")};
    QString shipShortName;
    int dayCount{0};
    QDate liveDate;
    QString id;
    QString name;
    QString reservation;
    QString vehicleName;
    QDate start;
    QDate end;
};

/// Every value the design fixture carries. Empty until a document loads.
struct TripData {
    QString label{QStringLiteral("fixture missing")};
    QString shipShortName;
    int dayCount{0};
    QString ashoreRange;
    QString postcardNote;
    int dayNumber{0};
    QString artworkKey;
    QString dayKind;
    QDate date;
    QDate liveDate;
    QString portTitle;
    QString leaveBy;
    QString travelMeta;
    QString locationTitle;
    QString locationMeta;
    QString slackLine;
    int slackMinutes{0};
    QString allAboard;
    QString segmentTimeLabel;
    QString clockLabel;
    QString positionLabel;
    QString groupTitle;
    double journeyProgress{0};
    QVector<Occasion> occasions;
    QVector<GroupRow> groupRows;
    QString id;
    QString placeName;
    QString country;
    QString scope;
    int segmentTimeOffsetMin{0};
    QString vehicleName;
};
