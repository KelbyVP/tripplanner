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
    QString portName;          // days.port_name
    QString country;           // days.country
    QString scope;
    // days.ship_time_offset_min - persisted, K26. Optional because a clock has
    // no meaningful zero to spend on "absent": 0 is UTC. tdd-01 6.4.3 C13 wants
    // nullopt, never 0, and DayRow has always declared it that way.
    std::optional<int> shipTimeOffsetMin;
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
