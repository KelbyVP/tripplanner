#pragma once

#include "GroupFeed.h"
#include "SyncChip.h"
#include "TimeDomain.h"
#include "TripData.h"
#include "TripRepositorySignals.h"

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

    /// Brief 17. Packing plans for the packing identity. Answers at once.
    virtual QJsonArray packingPlans() const = 0;
    virtual QJsonObject packingItemStates() const = 0;
    virtual QString packState() const = 0;
    virtual QString packingTravelerId() const = 0;
    virtual QString packingWriteMessage() const = 0;
    virtual void setPackingTravelerId(const QString &travelerId) = 0;
    virtual void setPacked(const QString &itemId, bool packed) = 0;
    virtual void refreshPack() = 0;

    /// Brief 20 K47. InTown windows returned from host GET / last-good.
    virtual QJsonArray inTownWindows() const { return {}; }

    /// Returns a writeId. A refusing stub returns empty and queues nothing.
    virtual QString enqueue(const FieldWrite &write) = 0;
    virtual QVector<WriteReceipt> pending() const = 0;

    /// Brief 14 K11, K15, K23. The opt-in group feed, or nothing at all.
    ///
    /// The optional is the distinction K11 rung 2 turns on, and it is not the
    /// same question as `listed`. Absent means there is no group channel here -
    /// an unconfigured build, or the design fixture - so the card may still
    /// paint the authored rows. Present with `listedKnown` false means a channel
    /// exists and has not answered yet, which is a reason to paint NOTHING.
    ///
    /// This is the seam the ViewModel depends on, and the only one: it names no
    /// channel and no transport, so Leave-by keeps its no-network guarantee
    /// while the live rows arrive through the interface it already had.
    virtual std::optional<GroupFeed> groupFeed() const = 0;

    /// Brief 14 K25. One tap. `slackMinutes` is a COPY of the number already on
    /// the screen and is absent on a day with no leave-by answer - never zero,
    /// which would read as a traveler with no minutes left.
    ///
    /// Returns nothing: the outcome is read back from shareOutcome() below,
    /// because a tap that reached the wire settles later than it returns, and
    /// two answers to one question would be two authorities on it.
    virtual void shareCheckin(const QString &status,
                              std::optional<int> slackMinutes) = 0;

    /// "" | off | denied | no-day | queued | refused | sent (K25). Empty until
    /// a tap has happened. A refusing repository still answers here, because
    /// K25's rule is that a tap never does nothing.
    virtual QString shareOutcome() const = 0;
};
