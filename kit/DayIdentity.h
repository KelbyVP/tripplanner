#pragma once

#include <QDate>
#include <QString>
#include <QVector>

#include <optional>

// Brief 10: the values Today needs to name the visible day. Plain structs, no
// QObject, no network. TripData stays the fat fixture struct; these rows carry
// server fields only, plus two values projection computes in memory.
//
// K26: portTitle and dayNumber are memory-only. They are never written to the
// last-good file, because projection re-runs on every read.

struct DayIdentityRow {
    QString id;
    QDate date;
    QString kind;              // days.kind -> TripData.dayKind
    QString portName;          // days.place_name
    QString country;           // days.country
    QString scope;
    // days.segment_time_offset_min - persisted, K26. Optional because a clock has
    // no meaningful zero to spend on "absent": 0 is UTC. tdd-01 6.4.3 C13 wants
    // nullopt, never 0, and DayRow has always declared it that way.
    std::optional<int> segmentTimeOffsetMin;
    // Brief 12 K9 - persisted on last-good. Empty string / 0 / false when
    // absent. Seven named, typed fields, never an untyped extra bag.
    //
    // The clocks stay HH:MM strings here on purpose: this layer is the wire and
    // the last-good file, and it must round-trip what the server sent. Writing
    // a minute count back would silently normalize a malformed curator value
    // and destroy the K5 hide on the next read. DayRow carries the same facts
    // as minutes, and DayTripRepository's rowFrom is the one converter.
    QString arrival;           // days.arrival
    QString gangwayOpen;       // days.gangway_open
    QString allAboardHhmm;     // days.all_aboard (not the fixture display "4:30")
    bool tender{false};        // days.tender
    // Durations, not clocks, so a plain int: 0 is a meaningful "no wait".
    int tenderOutMin{0};       // days.tender_out_min
    int tenderBackMin{0};      // days.tender_back_min
    int gangwayQueueMin{0};    // days.gangway_queue_min - the ONLY queue column
    QString portTitle;         // composed in memory only, K11
    int dayNumber{0};          // from trips.start, K10 - memory only
    // K-12. segments.vehicle_name of the segment that spans this day's date,
    // resolved in memory like portTitle and dayNumber and, like them, never
    // written to the last-good file. Empty when no segment covers the day:
    // an unknown vehicle paints nothing rather than the wrong thing.
    //
    // Per DAY, not per trip, because migration 021 moved the name off `trips`.
    // A trip that sails and then flies home names two vehicles, and the column
    // that held one of them for the whole trip could not say which.
    QString vehicleName;
};

/// One `segments` row (002_collections.js), as the client needs to read it.
/// `start` and `end` are optional columns, so either can arrive invalid; a
/// segment that cannot state both ends of its span covers no date at all.
struct TripSegment {
    QString id;
    QString kind;              // sail | flight | drive | stay
    QDate start;
    QDate end;                 // inclusive
    QString vehicleName;       // segments.vehicle_name, 021 G.5
};

struct DayIdentityTrip {
    QString id;
    QString name;
    QString reservation;
    QDate start;
    QDate end;
    int dayCount{0};           // start..end inclusive, else the listed count
};

struct DayIdentitySnapshot {
    DayIdentityTrip trip;
    QVector<DayIdentityRow> days;
    // The trip's legs, as server rows. They are carried rather than reduced to
    // the per-day answer so the last-good file can store what the server sent
    // and re-run the same resolution on read: one author of the covering rule,
    // on the live path and the cached path alike.
    QVector<TripSegment> segments;
    QDate liveDate;            // K8, not a server field
};
