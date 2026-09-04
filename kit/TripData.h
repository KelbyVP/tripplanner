#pragma once

#include <QDate>
#include <QString>
#include <QVector>

#include <optional>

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
/// `kind` and `end` are Brief 11 additions. Both are C++ only: the diary paints
/// neither, and `OccasionModel` gives neither a role. `kind` is what the K10
/// critical rule reads, and `end` is the row's closing time, carried so a later
/// brief has it without a second list.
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
};

/// Every value the design fixture carries. Empty until a document loads.
struct TripData {
    QString label{QStringLiteral("fixture missing")};
    QString shipShortName;
    int dayCount{0};
    QString ashoreRange;
    // Brief 12 K12. The structured pair behind ashoreRange, in the server's own
    // shape, so the authored sentence can be checked against the formatter.
    // allAboardHhmm is days.all_aboard - NOT the display allAboard below.
    QString gangwayOpen;   // days.gangway_open shape, "08:00"
    QString allAboardHhmm; // days.all_aboard shape, "16:30"
    // Brief 13 C1. days.segment_time_offset_min, so the fixture path runs the same
    // engine code as the live path instead of being exempted from K7. Optional
    // because 0 is a legal offset and "no offset given" is a different fact.
    std::optional<int> segmentTimeOffsetMin;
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
    QString shipTimeLabel;
    QString clockLabel;
    QString positionLabel;
    QString groupTitle;
    double journeyProgress{0};
    QVector<Occasion> occasions;
    QVector<GroupRow> groupRows;
};
