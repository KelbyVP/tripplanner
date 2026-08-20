#pragma once

#include "TripData.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QVector>

enum class Source { Fixture, LastGood, Live };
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
    WriteState state{WriteState::Queued};
    RepoError error;
};

/// Visible-day projection. Fixture era: the same fields the screens already paint.
using DayRow = TripData;

struct TripSnapshot {
    Source source{Source::Fixture};
    SyncState state{SyncState::Idle};
    QDateTime asOf;          // invalid on fixture
    RepoError lastError;
    TripHeader header;
    QVector<DayRow> days;
    int selectedIndex{0};
    bool isChecklistMember{false};
    bool canEditChecklist{false};
    /// Bundled catalogs for K14 fallback. Empty on a store that has none.
    QHash<QString, ArtworkEntry> artworkByKey;
    QHash<QString, CaptionEntry> captionByDate; // key yyyy-MM-dd
};

class TripRepositorySignals : public QObject
{
    Q_OBJECT
public:
    explicit TripRepositorySignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void changed();
    void writeSettled(QString writeId);
    void writeConflicted(QString writeId, QString collection, QString uuid, QString field);
};

class ITripRepository
{
public:
    virtual ~ITripRepository() = default;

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

    virtual QString enqueue(const FieldWrite &write) = 0;
    virtual QVector<WriteReceipt> pending() const = 0;

protected:
    ITripRepository() = default;
    ITripRepository(const ITripRepository &) = delete;
    ITripRepository &operator=(const ITripRepository &) = delete;
};
