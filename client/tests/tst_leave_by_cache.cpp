// Brief 13 PR 5. Two seams and their two callers:
//
//   1. JsonFileStore  - the one atomic JSON file write behind every last-good
//      store on this client. Finding F2: DayIdentityCache used to open the
//      destination with QIODevice::Truncate and write into it, so a kill
//      mid-write destroyed the last-good file, which is the one thing
//      DayIdentityCache.h promises never happens. The server fixed exactly this
//      defect once already, in writeJsonAtomic; this is that fix on the client.
//   2. LeaveByCache   - one file per date, snapshot plus inputs plus the engine
//      version, so a sea day can never inherit Halifax's answer.
//
// Temp roots throughout. No network, no PocketBase.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>

#include <optional>

#include "DayIdentity.h"
#include "DayIdentityCache.h"
#include "DayIdentityProject.h"
#include "FakeTripRepository.h"
#include "JsonFileStore.h"
#include "LeaveByCache.h"
#include "LeaveByEngine.h"
#include "LeaveByViewModel.h"
#include "SkinController.h"

namespace {

QJsonObject sampleBody()
{
    QJsonObject body;
    body.insert(QStringLiteral("port"), QStringLiteral("Halifax"));
    body.insert(QStringLiteral("leave_by_min"), 957);
    body.insert(QStringLiteral("has_leave_by"), true);
    return body;
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}

QStringList entriesIn(const QString &dir)
{
    QStringList names = QDir(dir).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    names.sort();
    return names;
}

QStringList sortedKeys(const QJsonObject &object)
{
    QStringList keys = object.keys();
    keys.sort();
    return keys;
}

/// The Halifax day the brief is pinned to, matching tst_leave_by_engine.
LeaveByInputs halifax()
{
    LeaveByInputs in;
    in.dayKind = QStringLiteral("port");
    in.date = QDate(2026, 9, 28);
    in.shipTimeOffsetMin = -180;
    in.allAboardMin = 990;
    in.arrivalMin = 480;
    in.tender = true;
    in.tenderBackMin = 12;
    in.gangwayQueueMin = 4;
    in.packHit = true;
    in.walkMin = 18;
    in.taxiMin = 8;
    in.contingencyWalkMin = 0;
    in.contingencyTaxiMin = 5;
    in.portAgent = QStringLiteral("+1 902 555 0100");
    in.bufferMin = 15;
    in.mode = QStringLiteral("walk");
    return in;
}

/// A UTC instant `minutes` past ship midnight on the Halifax day.
QDateTime shipClockAt(int minutes, QDate date = QDate(2026, 9, 28))
{
    const QDateTime ship(date, QTime(minutes / 60, minutes - (minutes / 60) * 60),
                         QTimeZone::UTC);
    return ship.addSecs(180 * 60);
}

QDateTime deviceClock()
{
    return QDateTime(QDate(2026, 9, 28), QTime(11, 47), QTimeZone::UTC);
}

LeaveBySnapshot halifaxSnapshot()
{
    return computeLeaveBy(halifax(), shipClockAt(14 * 60 + 47), deviceClock());
}

/// Field by field, because neither struct carries an operator==. A round trip
/// that quietly dropped a field would otherwise pass.
void compareSnapshots(const LeaveBySnapshot &back, const LeaveBySnapshot &want)
{
    QCOMPARE(back.hasLeaveBy, want.hasLeaveBy);
    QCOMPARE(back.slackLive, want.slackLive);
    QCOMPARE(back.unavailableReason, want.unavailableReason);
    QCOMPARE(back.leaveByMin, want.leaveByMin);
    QCOMPARE(back.slackMin, want.slackMin);
    QCOMPARE(back.ladder, want.ladder);
    QCOMPARE(back.leaveByText, want.leaveByText);
    QCOMPARE(back.allAboardText, want.allAboardText);
    QCOMPARE(back.travelMeta, want.travelMeta);
    QCOMPARE(back.locationTitle, want.locationTitle);
    QCOMPARE(back.locationMeta, want.locationMeta);
    QCOMPARE(back.slackLine, want.slackLine);
    QCOMPARE(back.clockLine, want.clockLine);
    QCOMPARE(back.deviceClockLine, want.deviceClockLine);
    QCOMPARE(back.positionLabel, want.positionLabel);
    QCOMPARE(back.primaryAction, want.primaryAction);
    QCOMPARE(back.portAgent, want.portAgent);
    QCOMPARE(back.journeyProgress, want.journeyProgress);
    QCOMPARE(back.inputsHash, want.inputsHash);
    QCOMPARE(back.rows.size(), want.rows.size());
    for (int i = 0; i < want.rows.size(); ++i) {
        QCOMPARE(back.rows.at(i).label, want.rows.at(i).label);
        QCOMPARE(back.rows.at(i).minutes, want.rows.at(i).minutes);
        QCOMPARE(back.rows.at(i).text, want.rows.at(i).text);
    }
}

void compareInputs(const LeaveByInputs &back, const LeaveByInputs &want)
{
    QCOMPARE(back.dayKind, want.dayKind);
    QCOMPARE(back.date, want.date);
    QCOMPARE(back.shipTimeOffsetMin, want.shipTimeOffsetMin);
    QCOMPARE(back.allAboardMin, want.allAboardMin);
    QCOMPARE(back.arrivalMin, want.arrivalMin);
    QCOMPARE(back.tender, want.tender);
    QCOMPARE(back.tenderBackMin, want.tenderBackMin);
    QCOMPARE(back.gangwayQueueMin, want.gangwayQueueMin);
    QCOMPARE(back.packHit, want.packHit);
    QCOMPARE(back.walkMin, want.walkMin);
    QCOMPARE(back.taxiMin, want.taxiMin);
    QCOMPARE(back.contingencyWalkMin, want.contingencyWalkMin);
    QCOMPARE(back.contingencyTaxiMin, want.contingencyTaxiMin);
    QCOMPARE(back.portAgent, want.portAgent);
    QCOMPARE(back.bufferMin, want.bufferMin);
    QCOMPARE(back.mode, want.mode);
}

DayRow halifaxRow()
{
    DayRow row;
    row.date = QDate(2026, 9, 28);
    row.kind = QStringLiteral("port");
    row.portName = QStringLiteral("Halifax");
    row.country = QStringLiteral("Canada");
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.dayNumber = 3;
    row.shipTimeOffsetMin = -180;
    row.allAboardMin = 990;
    return row;
}

/// A body no cache read can mistake for a snapshot. Written over a cache file
/// after a good write, it survives exactly when nothing wrote again - which is
/// how a "did not rewrite" case states itself without leaning on file mtimes.
QJsonObject sentinel()
{
    QJsonObject json;
    json.insert(QStringLiteral("sentinel"), true);
    return json;
}

bool sentinelSurvives(const QString &path)
{
    QJsonObject body;
    return JsonFileStore::read(path, &body)
        && body.value(QStringLiteral("sentinel")).toBool();
}

/// A two-day calendar, enough for DayIdentityCache to round-trip.
DayIdentitySnapshot twoDayCalendar()
{
    DayIdentitySnapshot snap;
    snap.trip.id = QStringLiteral("trip_escape");
    snap.trip.name = QStringLiteral("Norwegian Escape");
    snap.trip.ship = QStringLiteral("Norwegian Escape");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    const char *dates[] = {"2026-09-26", "2026-09-28"};
    const char *kinds[] = {"embark", "port"};
    for (int i = 0; i < 2; ++i) {
        DayIdentityRow row;
        row.id = QStringLiteral("day_%1").arg(i);
        row.date = QDate::fromString(QString::fromLatin1(dates[i]), Qt::ISODate);
        row.kind = QString::fromLatin1(kinds[i]);
        row.portName = QStringLiteral("Halifax");
        row.country = QStringLiteral("Canada");
        row.scope = QStringLiteral("scope_escape");
        snap.days.append(row);
    }
    return snap;
}

QString readSource(const QString &relative)
{
    QFile source(QStringLiteral(TP_CLIENT_ROOT) + QLatin1Char('/') + relative);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(source.readAll());
}

} // namespace

class TstLeaveByCache : public QObject
{
    Q_OBJECT

private slots:
    // ------------------------------------------------------ JsonFileStore ----
    void writeThenReadRoundTripsTheObject();
    void aSuccessfulWriteLeavesNoScratchFileBehind();
    void aBlockedCommitLeavesThePreviousGoodFileIntact();
    void writeCreatesAMissingParentDirectory();
    void writeUnderARootThatIsAFileReturnsFalse();
    void readOfAMissingFileIsAMiss();
    void readOfCorruptJsonIsAMiss();
    void readOfAJsonArrayIsAMiss();
    void readRecoversTheScratchFileWhenTheDestinationIsGone();
    void readWithNoOutputPointerIsAMiss();

    // ------------------------------------------------------- LeaveByCache ----
    void writeThenReadRoundTripsEverySnapshotFieldAndEveryInput();
    void theFileIsTheDateUnderTheRoot();
    void theBodyNamesAndTypesEveryKeyAndCarriesNoBag();
    void theCacheHoldsNoGroupRowsNoDemoOffsetAndNoNotificationIds();
    void aSecondDateWritesASecondFile();
    void readOfADateWithNoFileLeavesTheCallersSnapshotAlone();
    void readOfAForeignEngineVersionIsAMiss();
    void readOfASnapshotMissingHasLeaveByIsAMiss();
    void readOfABodyThatIsNotShapedLikeOneIsAMiss();
    void writeIsRefusedWhenThereIsNoLeaveBy();
    void writeIsRefusedForAnInvalidDate();
    void anEmptyRootNeitherWritesNorReads();
    void readWithNoOutputPointersIsAMiss();
    void theHeaderNamesItselfAnInterimStore();

    // -------------------------------------------- DayIdentityCache, moved ----
    void dayIdentityCacheCommitsThroughTheAtomicStore();

    // ------------------------------------------------- LeaveByViewModel ----
    void init();
    void cleanup();

    void aLiveComputeWritesAndAFixtureComputeDoesNot();
    void anUnchangedInputsHashDoesNotWriteAgain();
    void changedInputsWriteAgain();
    void aDemoActiveComputeWritesNothing();
    void aLookLockedPaintWritesNothing();
    void aViewModelWithNoCacheRootTouchesNoFile();
    void aQuietRepositoryRepaintsFromTheCache();
    void aSeaDayDoesNotReadHalifaxsFile();
    void anInFlightRefreshDoesNotClearThePaintedLastGood();
};

// -------------------------------------------------------- JsonFileStore ----

void TstLeaveByCache::writeThenReadRoundTripsTheObject()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));

    QVERIFY(JsonFileStore::write(path, sampleBody()));
    QJsonObject back;
    QVERIFY(JsonFileStore::read(path, &back));
    QCOMPARE(back, sampleBody());
}

void TstLeaveByCache::aSuccessfulWriteLeavesNoScratchFileBehind()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));

    QVERIFY(JsonFileStore::write(path, sampleBody()));
    QVERIFY(!QFileInfo::exists(JsonFileStore::tempPathFor(path)));
    QCOMPARE(entriesIn(tmp.path()), QStringList{QStringLiteral("body.json")});

    // A second write over a good file also lands clean: the scratch file is not
    // a leak that grows with every tick.
    QVERIFY(JsonFileStore::write(path, sampleBody()));
    QCOMPARE(entriesIn(tmp.path()), QStringList{QStringLiteral("body.json")});
}

void TstLeaveByCache::aBlockedCommitLeavesThePreviousGoodFileIntact()
{
    // F2, stated as a test. This is what the deleted truncate-then-write body
    // could not do: a write that cannot complete must leave the previous
    // last-good answer exactly where it was, not a truncated stub.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));
    QVERIFY(JsonFileStore::write(path, sampleBody()));

    // A directory standing where the scratch file belongs cannot be opened for
    // writing, so the commit never starts.
    QVERIFY(QDir().mkpath(JsonFileStore::tempPathFor(path)));

    QJsonObject second = sampleBody();
    second.insert(QStringLiteral("leave_by_min"), 1);
    QVERIFY(!JsonFileStore::write(path, second));

    QJsonObject back;
    QVERIFY(JsonFileStore::read(path, &back));
    QCOMPARE(back, sampleBody());
}

void TstLeaveByCache::writeCreatesAMissingParentDirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path =
        QDir(tmp.path()).filePath(QStringLiteral("nested/deeper/body.json"));
    QVERIFY(!QFileInfo::exists(QFileInfo(path).absolutePath()));

    QVERIFY(JsonFileStore::write(path, sampleBody()));
    QVERIFY(QFileInfo(QFileInfo(path).absolutePath()).isDir());
    QJsonObject back;
    QVERIFY(JsonFileStore::read(path, &back));
    QCOMPARE(back, sampleBody());
}

void TstLeaveByCache::writeUnderARootThatIsAFileReturnsFalse()
{
    // R4. The error branch this client can actually provoke on Windows: a plain
    // file standing where a directory has to be, so mkpath fails.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));

    const QString path = QDir(blocker).filePath(QStringLiteral("sub/body.json"));
    QVERIFY(!JsonFileStore::write(path, sampleBody()));
    QJsonObject back;
    QVERIFY(!JsonFileStore::read(path, &back));

    // A directory standing where the destination file belongs is the other
    // half: the scratch file opens, and the commit onto it cannot land. The
    // scratch file goes with the failure, so a caller never inherits a stray
    // file under a name it did not ask for.
    const QString taken = QDir(tmp.path()).filePath(QStringLiteral("taken.json"));
    QVERIFY(QDir().mkpath(taken));
    QVERIFY(!JsonFileStore::write(taken, sampleBody()));
    QVERIFY(!QFileInfo::exists(JsonFileStore::tempPathFor(taken)));
    QVERIFY(!JsonFileStore::read(taken, &back));
}

void TstLeaveByCache::readOfAMissingFileIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject back = sampleBody();
    QVERIFY(!JsonFileStore::read(
        QDir(tmp.path()).filePath(QStringLiteral("absent.json")), &back));
    QCOMPARE(back, sampleBody()); // a miss leaves the caller's object alone
}

void TstLeaveByCache::readOfCorruptJsonIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));
    QVERIFY(writeRaw(path, QByteArrayLiteral("{ not json")));

    QJsonObject back;
    QVERIFY(!JsonFileStore::read(path, &back));
    QVERIFY(back.isEmpty());
}

void TstLeaveByCache::readOfAJsonArrayIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));
    QVERIFY(writeRaw(path, QByteArrayLiteral("[1, 2, 3]")));

    QJsonObject back;
    QVERIFY(!JsonFileStore::read(path, &back));
}

void TstLeaveByCache::readRecoversTheScratchFileWhenTheDestinationIsGone()
{
    // The only instant a hand-rolled rename leaves uncovered is between
    // removing the old destination and moving the new file onto its name. A
    // process killed there has a complete scratch file and no destination, so
    // read() takes the scratch file rather than reporting a blank last-good.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));
    QVERIFY(writeRaw(JsonFileStore::tempPathFor(path),
                     QJsonDocument(sampleBody()).toJson()));
    QVERIFY(!QFileInfo::exists(path));

    QJsonObject back;
    QVERIFY(JsonFileStore::read(path, &back));
    QCOMPARE(back, sampleBody());

    // Only an absent destination. Something unreadable sitting on that name is
    // a miss, not a licence to serve the stale scratch file underneath it.
    QVERIFY(writeRaw(path, QByteArrayLiteral("{ not json")));
    QJsonObject blocked;
    QVERIFY(!JsonFileStore::read(path, &blocked));
}

void TstLeaveByCache::readWithNoOutputPointerIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("body.json"));
    QVERIFY(JsonFileStore::write(path, sampleBody()));
    QVERIFY(!JsonFileStore::read(path, nullptr));
}

// --------------------------------------------------------- LeaveByCache ----

void TstLeaveByCache::writeThenReadRoundTripsEverySnapshotFieldAndEveryInput()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());

    const LeaveBySnapshot snap = halifaxSnapshot();
    QVERIFY(snap.hasLeaveBy);
    QVERIFY(!snap.rows.isEmpty());
    QVERIFY(cache.write(QDate(2026, 9, 28), snap, halifax()));

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    compareSnapshots(backSnap, snap);
    compareInputs(backIn, halifax());
}

void TstLeaveByCache::theFileIsTheDateUnderTheRoot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());

    const QString path = cache.filePath(QDate(2026, 9, 28));
    QVERIFY(QFileInfo(path).isAbsolute());
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("2026-09-28.json"));
    QCOMPARE(QDir::cleanPath(QFileInfo(path).absolutePath()),
             QDir::cleanPath(QFileInfo(tmp.path()).absoluteFilePath()));

    // An unusable date names no file at all, rather than a file called ".json".
    QVERIFY(cache.filePath(QDate()).isEmpty());
}

void TstLeaveByCache::theBodyNamesAndTypesEveryKeyAndCarriesNoBag()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    const LeaveBySnapshot snap = halifaxSnapshot();
    QVERIFY(cache.write(QDate(2026, 9, 28), snap, halifax()));

    QJsonObject body;
    QVERIFY(JsonFileStore::read(cache.filePath(QDate(2026, 9, 28)), &body));
    QCOMPARE(sortedKeys(body),
             (QStringList{QStringLiteral("engine_version"), QStringLiteral("inputs"),
                          QStringLiteral("inputs_hash"), QStringLiteral("snapshot")}));
    QCOMPARE(body.value(QStringLiteral("engine_version")).toInt(-1), kEngineVersion);
    QCOMPARE(body.value(QStringLiteral("inputs_hash")).toString(), snap.inputsHash);

    // DayIdentityCache.cpp's rule, one screen over: every key named and typed,
    // never an untyped bag that would let a field reach the file with no type.
    QCOMPARE(sortedKeys(body.value(QStringLiteral("snapshot")).toObject()),
             (QStringList{
                 QStringLiteral("all_aboard_text"), QStringLiteral("clock_line"),
                 QStringLiteral("device_clock_line"), QStringLiteral("has_leave_by"),
                 QStringLiteral("journey_progress"), QStringLiteral("ladder"),
                 QStringLiteral("leave_by_min"), QStringLiteral("leave_by_text"),
                 QStringLiteral("location_meta"), QStringLiteral("location_title"),
                 QStringLiteral("port_agent"), QStringLiteral("position_label"),
                 QStringLiteral("primary_action"), QStringLiteral("rows"),
                 QStringLiteral("slack_line"), QStringLiteral("slack_live"),
                 QStringLiteral("slack_min"), QStringLiteral("travel_meta"),
                 QStringLiteral("unavailable_reason")}));
    QCOMPARE(sortedKeys(body.value(QStringLiteral("inputs")).toObject()),
             (QStringList{
                 QStringLiteral("all_aboard_min"), QStringLiteral("arrival_min"),
                 QStringLiteral("buffer_min"), QStringLiteral("contingency_taxi_min"),
                 QStringLiteral("contingency_walk_min"), QStringLiteral("date"),
                 QStringLiteral("day_kind"), QStringLiteral("gangway_queue_min"),
                 QStringLiteral("mode"), QStringLiteral("pack_hit"),
                 QStringLiteral("port_agent"), QStringLiteral("ship_time_offset_min"),
                 QStringLiteral("taxi_min"), QStringLiteral("tender"),
                 QStringLiteral("tender_back_min"), QStringLiteral("walk_min")}));

    // An absent optional writes JSON null under the same key, so the key set
    // never varies with the data and read() takes the null straight back.
    LeaveByInputs blind = halifax();
    blind.shipTimeOffsetMin.reset();
    blind.arrivalMin.reset();
    QVERIFY(cache.write(QDate(2026, 9, 28), snap, blind));
    QVERIFY(JsonFileStore::read(cache.filePath(QDate(2026, 9, 28)), &body));
    const QJsonObject inputs = body.value(QStringLiteral("inputs")).toObject();
    QVERIFY(inputs.value(QStringLiteral("ship_time_offset_min")).isNull());
    QVERIFY(inputs.value(QStringLiteral("arrival_min")).isNull());

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QVERIFY(!backIn.shipTimeOffsetMin.has_value());
    QVERIFY(!backIn.arrivalMin.has_value());
}

void TstLeaveByCache::theCacheHoldsNoGroupRowsNoDemoOffsetAndNoNotificationIds()
{
    // K4. The store is a leave-by answer, not a screen dump: group rows belong
    // to the repository, the demo offset is a test lever that must never
    // survive a restart, and a notification id belongs to the notifier.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    QVERIFY(cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));

    QFile file(cache.filePath(QDate(2026, 9, 28)));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(file.readAll());
    file.close();
    for (const char *banned : {"group", "demo", "notification", "alarm"})
        QVERIFY2(!text.contains(QString::fromLatin1(banned), Qt::CaseInsensitive), banned);
}

void TstLeaveByCache::aSecondDateWritesASecondFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());

    LeaveByInputs sydney = halifax();
    sydney.date = QDate(2026, 9, 29);
    sydney.walkMin = 25;
    const LeaveBySnapshot sydneySnap =
        computeLeaveBy(sydney, shipClockAt(14 * 60 + 47, QDate(2026, 9, 29)), deviceClock());

    QVERIFY(cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));
    QVERIFY(cache.write(QDate(2026, 9, 29), sydneySnap, sydney));
    QCOMPARE(entriesIn(tmp.path()),
             (QStringList{QStringLiteral("2026-09-28.json"),
                          QStringLiteral("2026-09-29.json")}));

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    compareSnapshots(backSnap, halifaxSnapshot());
    QVERIFY(cache.read(QDate(2026, 9, 29), &backSnap, &backIn));
    compareSnapshots(backSnap, sydneySnap);
}

void TstLeaveByCache::readOfADateWithNoFileLeavesTheCallersSnapshotAlone()
{
    // The sea-day case: per-date keys are what stop 2026-09-30 inheriting
    // Halifax's answer, and a miss must leave the caller holding what it had.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    QVERIFY(cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));

    LeaveBySnapshot backSnap = halifaxSnapshot();
    LeaveByInputs backIn = halifax();
    QVERIFY(!cache.read(QDate(2026, 9, 30), &backSnap, &backIn));
    compareSnapshots(backSnap, halifaxSnapshot());
    compareInputs(backIn, halifax());
    QVERIFY(!cache.read(QDate(), &backSnap, &backIn));
}

void TstLeaveByCache::readOfAForeignEngineVersionIsAMiss()
{
    // A snapshot produced by a formula this build does not run must not paint.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    QVERIFY(cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));

    QJsonObject body;
    const QString path = cache.filePath(QDate(2026, 9, 28));
    QVERIFY(JsonFileStore::read(path, &body));
    body.insert(QStringLiteral("engine_version"), kEngineVersion + 1);
    QVERIFY(JsonFileStore::write(path, body));

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(!cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QVERIFY(!backSnap.hasLeaveBy);
}

void TstLeaveByCache::readOfASnapshotMissingHasLeaveByIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    QVERIFY(cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));

    QJsonObject body;
    const QString path = cache.filePath(QDate(2026, 9, 28));
    QVERIFY(JsonFileStore::read(path, &body));
    QJsonObject snapshot = body.value(QStringLiteral("snapshot")).toObject();
    snapshot.remove(QStringLiteral("has_leave_by"));
    body.insert(QStringLiteral("snapshot"), snapshot);
    QVERIFY(JsonFileStore::write(path, body));

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(!cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
}

void TstLeaveByCache::readOfABodyThatIsNotShapedLikeOneIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    const QString path = cache.filePath(QDate(2026, 9, 28));

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(writeRaw(path, QByteArrayLiteral("{ not json")));
    QVERIFY(!cache.read(QDate(2026, 9, 28), &backSnap, &backIn));

    // Right version, but the snapshot is not an object at all.
    QJsonObject body;
    body.insert(QStringLiteral("engine_version"), kEngineVersion);
    body.insert(QStringLiteral("inputs_hash"), QStringLiteral("x"));
    body.insert(QStringLiteral("snapshot"), QStringLiteral("not an object"));
    body.insert(QStringLiteral("inputs"), QJsonObject());
    QVERIFY(JsonFileStore::write(path, body));
    QVERIFY(!cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
}

void TstLeaveByCache::writeIsRefusedWhenThereIsNoLeaveBy()
{
    // K4. A day with no leave-by has nothing to remember, and writing one would
    // let an empty answer overwrite yesterday's good one.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());

    LeaveByInputs sea = halifax();
    sea.dayKind = QStringLiteral("sea");
    sea.allAboardMin.reset();
    const LeaveBySnapshot snap =
        computeLeaveBy(sea, shipClockAt(14 * 60 + 47), deviceClock());
    QVERIFY(!snap.hasLeaveBy);

    QVERIFY(!cache.write(QDate(2026, 9, 28), snap, sea));
    QVERIFY(!QFileInfo::exists(cache.filePath(QDate(2026, 9, 28))));
}

void TstLeaveByCache::writeIsRefusedForAnInvalidDate()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    QVERIFY(!cache.write(QDate(), halifaxSnapshot(), halifax()));
    QCOMPARE(entriesIn(tmp.path()), QStringList{});
}

void TstLeaveByCache::anEmptyRootNeitherWritesNorReads()
{
    // A ViewModel built without a root - which is every direct construction in
    // the suite - does no file I/O at all, rather than writing beside the
    // working directory.
    LeaveByCache cache{QString()};
    QVERIFY(cache.filePath(QDate(2026, 9, 28)).isEmpty());
    QVERIFY(!cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));
    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(!cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QVERIFY(!QFileInfo::exists(QStringLiteral("2026-09-28.json")));
}

void TstLeaveByCache::readWithNoOutputPointersIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByCache cache(tmp.path());
    QVERIFY(cache.write(QDate(2026, 9, 28), halifaxSnapshot(), halifax()));

    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(!cache.read(QDate(2026, 9, 28), nullptr, &backIn));
    QVERIFY(!cache.read(QDate(2026, 9, 28), &backSnap, nullptr));
}

void TstLeaveByCache::theHeaderNamesItselfAnInterimStore()
{
    // K4, and the same promise DayIdentityCache.h carries: this class is
    // retired by TDD 01 Phase 3 step 3.5, and the header has to say so where
    // the next reader will see it.
    const QString header = readSource(QStringLiteral("src/leaveby/LeaveByCache.h"));
    QVERIFY(!header.isEmpty());
    QVERIFY(header.contains(QStringLiteral("INTERIM STORE")));
    QVERIFY(header.contains(QStringLiteral("Phase 3 step 3.5")));
}

// ------------------------------------------------ DayIdentityCache, moved ----

void TstLeaveByCache::dayIdentityCacheCommitsThroughTheAtomicStore()
{
    // F2, and the reason this PR deletes a production body rather than copying
    // it: DayIdentityCache used to open last-good.json with QIODevice::Truncate
    // and write into it, so a kill mid-write destroyed the calendar it exists
    // to protect. Its own suite is unchanged and still green; this case is the
    // new promise that suite could not make.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentityCache cache(tmp.path());
    QVERIFY(cache.write(twoDayCalendar()));
    QVERIFY(!QFileInfo::exists(JsonFileStore::tempPathFor(cache.filePath())));
    QCOMPARE(entriesIn(tmp.path()), QStringList{QStringLiteral("last-good.json")});

    // A commit that cannot start leaves the previous calendar exactly as it was.
    QVERIFY(QDir().mkpath(JsonFileStore::tempPathFor(cache.filePath())));
    DayIdentitySnapshot shorter = twoDayCalendar();
    shorter.days.removeLast();
    QVERIFY(!cache.write(shorter));

    DayIdentitySnapshot back;
    QVERIFY(cache.read(&back));
    QCOMPARE(back.days.size(), 2);
}

// ------------------------------------------------------ LeaveByViewModel ----

void TstLeaveByCache::init()
{
    SkinController::setLookLock(false);
}

void TstLeaveByCache::cleanup()
{
    SkinController::setLookLock(false);
}

void TstLeaveByCache::aLiveComputeWritesAndAFixtureComputeDoesNot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);
    QVERIFY(vm.hasLeaveBy());

    LeaveByCache cache(tmp.path());
    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QCOMPARE(backSnap.leaveByText, vm.leaveBy());
    QVERIFY(backIn.allAboardMin.has_value());
    QCOMPARE(*backIn.allAboardMin, 990);

    // A fixture answer is authored data, not an observation, so it must never
    // come back later dressed as last-good.
    QTemporaryDir fixtureRoot;
    QVERIFY(fixtureRoot.isValid());
    FakeTripRepository fixture;
    fixture.setVisibleRow(halifaxRow());
    QCOMPARE(fixture.source(), Source::Fixture);

    LeaveByViewModel fixtureVm(nullptr);
    fixtureVm.setCacheRoot(fixtureRoot.path());
    fixtureVm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    fixtureVm.setTripRepository(&fixture);
    QVERIFY(fixtureVm.hasLeaveBy());
    QCOMPARE(entriesIn(fixtureRoot.path()), QStringList{});
}

void TstLeaveByCache::anUnchangedInputsHashDoesNotWriteAgain()
{
    // F3.2, and the whole reason inputsHash exists. The tick recomputes once a
    // second; without the hash compare this file would be rewritten every
    // second for an answer that did not move.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);

    const QString path = LeaveByCache(tmp.path()).filePath(QDate(2026, 9, 28));
    QVERIFY(QFileInfo::exists(path));
    QVERIFY(JsonFileStore::write(path, sentinel()));

    // Two more minutes of ticks. The clock is not an input to the formula, so
    // the hash does not move and neither does the file.
    vm.setClocksForTest(shipClockAt(14 * 60 + 48), deviceClock());
    vm.setClocksForTest(shipClockAt(14 * 60 + 49), deviceClock());
    QVERIFY(sentinelSurvives(path));
}

void TstLeaveByCache::changedInputsWriteAgain()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);

    const QString path = LeaveByCache(tmp.path()).filePath(QDate(2026, 9, 28));
    QVERIFY(JsonFileStore::write(path, sentinel()));

    vm.setBufferMinutes(45);
    QVERIFY(!sentinelSurvives(path));

    LeaveByCache cache(tmp.path());
    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QCOMPARE(backIn.bufferMin, 45);
    QCOMPARE(backSnap.leaveByText, vm.leaveBy());
}

void TstLeaveByCache::aDemoActiveComputeWritesNothing()
{
    // K21. The demo lever shifts the ladder for a screenshot; it is a paint,
    // not an observation, and it must not survive the process.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    // The lever goes on first, so every compute that follows is a demo paint.
    vm.setDemoOffsetMinutes(200);
    vm.setTripRepository(&live);

    QCOMPARE(vm.borderState(), QStringLiteral("alert"));
    QCOMPARE(entriesIn(tmp.path()), QStringList{});
}

void TstLeaveByCache::aLookLockedPaintWritesNothing()
{
    // K29. Look-lock binds the authored fixture strings so the screenshots do
    // not move. Remembering one would make the mockup the last-good answer.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);

    QCOMPARE(entriesIn(tmp.path()), QStringList{});
}

void TstLeaveByCache::aViewModelWithNoCacheRootTouchesNoFile()
{
    // Every direct construction in this suite - 30-odd of them - has no root.
    // None of them may write anything anywhere.
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);
    QVERIFY(vm.hasLeaveBy());
    QVERIFY(!QFileInfo::exists(QStringLiteral("2026-09-28.json")));
}

void TstLeaveByCache::aQuietRepositoryRepaintsFromTheCache()
{
    // K14 step 2. The day the server stops answering for is the day the screen
    // most needs an answer, so last-good repaints rather than blanking.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);
    const QString painted = vm.leaveBy();
    QVERIFY(!painted.isEmpty());

    DayRow quiet = halifaxRow();
    quiet.allAboardMin.reset();
    live.setVisibleRow(quiet);
    live.setState(SyncState::Offline);
    live.emitChanged();

    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), painted);
    QVERIFY(vm.unavailableReason().isEmpty());
    QCOMPARE(live.state(), SyncState::Offline);
}

void TstLeaveByCache::aSeaDayDoesNotReadHalifaxsFile()
{
    // The per-date key is what makes this true: there is no row for a sea day
    // to fall through to, so a miss stays a miss.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);
    QVERIFY(QFileInfo::exists(
        LeaveByCache(tmp.path()).filePath(QDate(2026, 9, 28))));

    DayRow sea;
    sea.date = QDate(2026, 9, 30);
    sea.kind = QStringLiteral("sea");
    sea.portName = QStringLiteral("Atlantic crossing");
    sea.shipTimeOffsetMin = -180;
    live.setVisibleRow(sea);
    live.emitChanged();

    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());
    // A sea day hides the cue outright rather than naming a missing half: the
    // reason line belongs to a port day that could have had a leave-by.
    QVERIFY(vm.unavailableReason().isEmpty());
    QVERIFY(vm.leaveByMeta().isEmpty());
}

void TstLeaveByCache::anInFlightRefreshDoesNotClearThePaintedLastGood()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);
    const QString painted = vm.leaveBy();

    // A refresh in flight: the row is momentarily unanswerable and the state
    // says checking. The numeral must not flicker to empty and back.
    DayRow inFlight = halifaxRow();
    inFlight.allAboardMin.reset();
    live.setVisibleRow(inFlight);
    live.setState(SyncState::Checking);
    live.refresh();
    QCOMPARE(vm.leaveBy(), painted);

    // And when the refresh lands, the live answer takes over again.
    live.setVisibleRow(halifaxRow());
    live.setState(SyncState::Ready);
    live.refresh();
    QCOMPARE(vm.leaveBy(), painted);
    QVERIFY(vm.hasLeaveBy());
}

QTEST_MAIN(TstLeaveByCache)
#include "tst_leave_by_cache.moc"
