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
};

struct DayIdentityTrip {
    QString id;
    QString name;
    QString ship;              // trips.ship, painted as the journal ship token
    QString reservation;
    QDate start;
    QDate end;
    int dayCount{0};           // start..end inclusive, else the listed count
};

struct DayIdentitySnapshot {
    DayIdentityTrip trip;
    QVector<DayIdentityRow> days;
    QDate liveDate;            // K8, not a server field
};
