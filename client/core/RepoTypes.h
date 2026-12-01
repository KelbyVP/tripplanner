#pragma once

#include "GroupFeed.h"
#include "TimeDomain.h"
#include "TripData.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QVector>

#include <optional>

/// Where the rows on screen came from. A ViewModel never branches on this.
enum class Source { Fixture, LastGood, Live };

enum class WriteState { Queued, Sent, Settled, Conflicted, Rejected };

struct RepoError {
    QString code;
    QString subject;
    QString detail;
};

struct FieldWrite {
    QString collection;
    QString uuid;
    QString field;
    /// The value this write was changed FROM. TDD 6.9 merges three ways, and
    /// `kvp::sync::FieldChange` says why it is not optional: a client that
    /// sends only its new value cannot be merged at all, only applied over the
    /// top, which is the last-write-wins product-spec 13.2 forbids.
    QJsonValue base;
    QJsonValue value;
    /// The `rev` this writer last saw on the row. **Absent, never 0.**
    /// `sync_lib.decideField` calls `base_rev == server_rev` SEQUENTIAL and
    /// applies the write, so a default of 0 let a writer that had read nothing
    /// win a merge against a row still at rev 0. `WriteProject::writeFor`
    /// reads it off the wire row and `WriteQueue::enqueue` refuses a write
    /// that carries none.
    std::optional<int> baseRev;
};

struct WriteReceipt {
    QString writeId;
    WriteState state{WriteState::Rejected};
    RepoError error;
};

/// Domain day. Display strings stay on TripData.
///
/// portTitle and dayNumber are projections, not server columns: the repository
/// composes them once so no ViewModel splits a string or counts a calendar
/// (Brief 10 K10, K11).
struct DayRow {
    QDate date;
    QString kind;
    QString portName;
    QString country;
    QString portTitle;
    int dayNumber{0};
    int dayCount{0};
    QString vehicleName;
    std::optional<int> segmentTimeOffsetMin;
    std::optional<int> allAboardMin;
    std::optional<int> arrivalMin;
    std::optional<int> gangwayOpenMin;
    bool tender{false};
    // Brief 12 K9. Durations, not clocks: a duration has a meaningful zero, so
    // these are plain ints where the three clocks above are optionals.
    int tenderOutMin{0};    // days.tender_out_min
    int tenderBackMin{0};   // days.tender_back_min
    int gangwayQueueMin{0}; // days.gangway_queue_min
    int slackMinutes{0};
    QString id;
    QString scope;
};

/// Local answer for one screen paint. Callers must not hold this across a turn.
struct TripSnapshot {
    TripData visible;
    QVector<TripData> days;
    QHash<QString, ArtworkEntry> artwork;
    QHash<QString, CaptionEntry> captions;
    bool canGoPrev{false};
    bool canGoNext{false};
    bool isLiveDay{false};
};

inline DayRow dayRowFrom(const TripData &data)
{
    DayRow row;
    row.date = data.date;
    row.kind = data.dayKind;
    row.slackMinutes = data.slackMinutes;
    row.portTitle = data.portTitle;
    row.dayNumber = data.dayNumber;
    row.dayCount = data.dayCount;
    row.vehicleName = data.shipShortName;
    const int comma = data.portTitle.indexOf(QLatin1Char(','));
    if (comma < 0) {
        row.portName = data.portTitle;
    } else {
        row.portName = data.portTitle.left(comma);
        row.country = data.portTitle.mid(comma + 1).trimmed();
    }
    // Brief 12. The fixture path's one parse site, and the only one on this
    // path: the clock becomes minutes here and stays minutes everywhere after,
    // so nothing downstream owns a second parse. An unusable value stays absent
    // rather than becoming 0, because 00:00 is midnight, not "no time given".
    const int open = TimeDomain::parseShipHhmm(data.gangwayOpen);
    if (open >= 0)
        row.gangwayOpenMin = open;
    const int aboard = TimeDomain::parseShipHhmm(data.allAboardHhmm);
    if (aboard >= 0)
        row.allAboardMin = aboard;
    // Brief 13 C1. The offset arrives already as minutes, so it is a copy and
    // not a parse; only the Halifax day carries one, which is what lets the
    // other sixteen days exercise K7's blocked clock from the same fixture.
    row.segmentTimeOffsetMin = data.segmentTimeOffsetMin;
    // The fixture carries no arrival and no tender numbers, so arrivalMin stays
    // absent and the three durations stay 0 on this path.
    return row;
}
