#pragma once

#include "TimeDomain.h"
#include "TripData.h"
#include "TripRepositorySignals.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QJsonValue>
#include <QString>
#include <QVector>

#include <optional>

/// Where the rows on screen came from. A ViewModel never branches on this.
enum class Source { Fixture, LastGood, Live };

/// Sync chip input. lastError is nonempty exactly when this is Failed.
enum class SyncState { Idle, Checking, Ready, Offline, Failed };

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
    QJsonValue value;
    qint64 baseRev{0};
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
    std::optional<int> shipTimeOffsetMin;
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
    row.shipTimeOffsetMin = data.shipTimeOffsetMin;
    // The fixture carries no arrival and no tender numbers, so arrivalMin stays
    // absent and the three durations stay 0 on this path.
    return row;
}

/// ViewModels depend on this and nothing else. Not a QObject.
class ITripRepository
{
public:
    virtual ~ITripRepository() = default;

    virtual TripRepositorySignals &notifier() = 0;

    virtual const TripSnapshot &snapshot() const = 0;
    virtual const DayRow *visibleDay() const = 0;
    /// The active calendar as domain rows - live, last-good, or fixture. The
    /// caller keys artwork and captions off these and never asks which source
    /// answered (Brief 10 K5, K14).
    virtual QVector<DayRow> days() const = 0;
    virtual QVector<Occasion> occasions() const = 0;
    /// Brief 11 K4 and K13. The diary resolves its own source behind this
    /// interface, so a ViewModel paints occasions() and never branches on
    /// where they came from. occasionState() is the sync chip's input -
    /// idle | checking | ready | empty | offline | failed - and `empty` is an
    /// answered day with no rows, not a fault. occasionSource() is
    /// live | lastGood | fixture | empty | none, for tests and for the log.
    virtual QString occasionState() const = 0;
    virtual QString occasionSource() const = 0;
    virtual bool selectDate(QDate date) = 0;
    virtual bool selectPrevDay() = 0;
    virtual bool selectNextDay() = 0;
    virtual bool selectLiveDay() = 0;
    virtual void refresh() = 0;
    virtual Source source() const = 0;
    virtual SyncState state() const = 0;
    virtual QDateTime asOf() const = 0;
    virtual RepoError lastError() const = 0;
    virtual bool isChecklistMember() const = 0;
    virtual bool canEditChecklist() const = 0;

    /// Returns a writeId. A refusing stub returns empty and queues nothing.
    virtual QString enqueue(const FieldWrite &write) = 0;
    virtual QVector<WriteReceipt> pending() const = 0;
};
