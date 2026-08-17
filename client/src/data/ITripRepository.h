#pragma once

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

/// Sync chip input. LastError is non-empty exactly when this is Failed.
enum class SyncState { Idle, Checking, Ready, Offline, Failed };

enum class WriteState { Queued, Sent, Settled, Conflicted, Rejected };

/// Connection class for the refresh interval. Unknown counts as metered.
enum class Metered { Yes, No, Unknown };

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

/// Domain day. Formatted strings stay on TripData until the ViewModel owns them.
struct DayRow {
    QDate date;
    QString kind;
    QString portName;
    QString country;
    std::optional<int> shipTimeOffsetMin;
    std::optional<int> allAboardMin;
    std::optional<int> arrivalMin;
    std::optional<int> gangwayOpenMin;
    bool tender{false};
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
    const int comma = data.portTitle.indexOf(QLatin1Char(','));
    if (comma < 0) {
        row.portName = data.portTitle;
    } else {
        row.portName = data.portTitle.left(comma);
        row.country = data.portTitle.mid(comma + 1).trimmed();
    }
    return row;
}

/// Refresh interval: metered multiplies the floor; failure doubles to a ceiling.
struct TripRefreshPolicy {
    static constexpr int kCeilingMs = 30 * 60 * 1000;
    static constexpr int kMeteredFactor = 4;

    int floorMs{60 * 1000};
    Metered metered{Metered::Unknown};
    int backoffMs{0};

    int scaledFloorMs() const;
    int intervalMs() const;
    bool preferTextBeforeBytes() const;
    bool timerRuns(SyncState state) const;
    void noteFailure();
    void noteSuccess();
};

/// ViewModels depend on this and nothing else. Not a QObject.
class ITripRepository
{
public:
    virtual ~ITripRepository() = default;

    virtual TripRepositorySignals &notifier() = 0;

    virtual const TripSnapshot &snapshot() const = 0;
    virtual const DayRow *visibleDay() const = 0;
    virtual QVector<Occasion> occasions() const = 0;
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
