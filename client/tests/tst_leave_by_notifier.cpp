// Brief 13 PR 7a. The seam is snapshot -> trigger list -> platform.
//
//   K18  local notices are Android only and carry time only. Never a place, a
//        person, a port, a traveller, an agent, or the ship. Reschedule only
//        when slackLive; cancel when the leave-by goes away.
//   K19  Windows runs the engine and paints the page, and schedules nothing.
//        The production desktop platform is constructed and driven here, not
//        only its test double: dead code in a shared file is still dead.
//   K21  a demo offset schedules nothing.
//   K26  the four bodies are locked, byte for byte, and {h12} is the snapshot's
//        own numeral rather than a second format call.
//   K29  look-lock schedules nothing.
//   K30  ship-today gates every alarm, so an August desktop cannot fire
//        "Behind." on launch, and no past trigger bursts when the app opens.
//
// The Android platform itself is deferred (7b): IPlatformServices does not
// exist under client/src, and the exact-alarm API is unnamed. Stubbing it with
// no implementation would be the C46 shape, so this file pins the arithmetic,
// the bodies, the persistence and the two states, and nothing else.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>

#include "FakeTripRepository.h"
#include "LeaveByEngine.h"
#include "LeaveByNotifier.h"
#include "LeaveByViewModel.h"
#include "SkinController.h"

namespace {

const int kOffsetMin = -180;
const QDate kDay(2026, 9, 28);

/// A UTC instant `minutes` past ship midnight on the Halifax day.
QDateTime shipClockAt(int minutes, QDate date = kDay)
{
    const QDateTime ship(date, QTime(minutes / 60, minutes - (minutes / 60) * 60),
                         QTimeZone::UTC);
    return ship.addSecs(-kOffsetMin * 60);
}

QDateTime deviceClock()
{
    return QDateTime(kDay, QTime(11, 47), QTimeZone::UTC);
}

/// The Halifax day the brief pins: all aboard 16:30, walk 18, buffer 15, so the
/// leave-by is 957 and the numeral is the one K26's two live bodies carry.
LeaveByInputs halifax()
{
    LeaveByInputs in;
    in.dayKind = QStringLiteral("port");
    in.date = kDay;
    in.shipTimeOffsetMin = kOffsetMin;
    in.allAboardMin = 990;
    in.arrivalMin = 480;
    in.packHit = true;
    in.walkMin = 18;
    in.taxiMin = 8;
    in.bufferMin = 15;
    in.mode = QStringLiteral("walk");
    return in;
}

DayRow halifaxRow()
{
    DayRow row;
    row.date = kDay;
    row.kind = QStringLiteral("port");
    row.portName = QStringLiteral("Halifax");
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.dayNumber = 3;
    row.shipTimeOffsetMin = kOffsetMin;
    row.allAboardMin = 990;
    return row;
}

LeaveBySnapshot snapshotAt(int shipMin, const LeaveByInputs &in = halifax())
{
    return computeLeaveBy(in, shipClockAt(shipMin), deviceClock());
}

struct ScheduleCall
{
    QString id;
    QDateTime whenUtc;
    QString body;
};

/// The test double. It counts, it never talks to an operating system, and it
/// can be told to refuse - a platform that accepts a schedule and a platform
/// that drops it are different answers, and only one of them is "on".
class FakePlatform : public INotifierPlatform
{
public:
    bool supported() const override { return m_supported; }
    bool permitted() const override { return m_permitted; }

    bool schedule(const QString &id, const QDateTime &whenUtc,
                  const QString &body) override
    {
        calls.append({id, whenUtc, body});
        return m_accepts;
    }

    void cancelAll() override { ++cancels; }

    void setSupported(bool supported) { m_supported = supported; }
    void setPermitted(bool permitted) { m_permitted = permitted; }
    void setAccepts(bool accepts) { m_accepts = accepts; }

    QStringList scheduledIds() const
    {
        QStringList ids;
        for (const ScheduleCall &call : calls)
            ids.append(call.id);
        return ids;
    }

    QVector<ScheduleCall> calls;
    int cancels{0};

private:
    bool m_supported{true};
    bool m_permitted{true};
    bool m_accepts{true};
};

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

/// Every port name and every country the curated pack carries, read from the
/// pack itself rather than restated here. A body that named one of them would
/// put a place on a lock screen, which is the whole of K18.
QStringList packPlaces()
{
    const QJsonObject pack =
        QJsonDocument::fromJson(readFile(QStringLiteral(TP_CLIENT_ROOT)
                                         + QStringLiteral("/assets/leaveby/walk_2026.08.1.json")))
            .object();
    const QJsonObject byPort = pack.value(QStringLiteral("by_port")).toObject();
    QStringList places;
    for (auto it = byPort.constBegin(); it != byPort.constEnd(); ++it) {
        places.append(it.key());
        places.append(it.value().toObject().value(QStringLiteral("country")).toString());
    }
    return places;
}

/// The travellers, taken from the fixture's own group rows so this file keeps
/// no second copy of the four names.
QStringList fixtureTravellers()
{
    const QJsonObject trip =
        QJsonDocument::fromJson(readFile(QStringLiteral(TP_FIXTURE_JSON))).object();
    QStringList names;
    const QJsonArray days = trip.value(QStringLiteral("days")).toArray();
    for (const QJsonValue &day : days) {
        const QJsonArray rows =
            day.toObject().value(QStringLiteral("groupRows")).toArray();
        for (const QJsonValue &row : rows) {
            const QString line = row.toObject().value(QStringLiteral("line")).toString();
            const QString lead = line.section(QChar(0x00B7), 0, 0);
            for (const QString &part : lead.split(QLatin1Char('&'), Qt::SkipEmptyParts))
                names.append(part.trimmed());
        }
    }
    return names;
}

} // namespace

class TstLeaveByNotifier : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // Seam 1 - the pure trigger list
    void fourTriggersAtTheShipMinutesTheBriefNames();
    void theFourBodiesAreLockedByteForByte();
    void noBodyNamesAPlaceAPersonOrAnAgent();
    void anEmptyNumeralYieldsNoTriggers();
    void aDayWithNoLeaveByYieldsNoTriggers();
    void aTriggerMinuteConvertsWithTheOffsetItWasMeasuredIn();

    // Seam 2 - scheduling
    void aStaleSlackSchedulesNothingAndCancels();
    void noLeaveByCancelsEveryPendingTrigger();
    void anEmptyNumeralSchedulesNothing();
    void pastTriggersAreDroppedRatherThanBurst();
    void aTriggerExactlyAtNowIsDropped();
    void futureTriggersCarryTheSnapshotOffset();
    void aFiredTriggerIsNotScheduledTwice();
    void aMovedLeaveByCancelsAndSchedulesAgain();
    void anEmptyRootPersistsNothing();
    void anUnreadableRecordIsAMissNotACrash();
    void alarmStateIsOnOnlyAfterThePlatformConfirms();
    void aDeniedPermissionSchedulesNothingAndSaysSo();
    void aRevokedPermissionMovesOnToOffNoPermission();
    void anUnsupportedPlatformNeverTouchesTheSeam();

    // Seam 3 - the production desktop platform (R4, K19)
    void theDesktopPlatformSchedulesNothing();
    void theDesktopPathMakesZeroScheduleCalls();

    // Seam 4 - the painted state
    void alarmStateIsNotScheduledUnderLookLockAndDemo();
    void aDeniedPermissionStillPaintsTheCountdown();
};

void TstLeaveByNotifier::init()
{
    SkinController::setLookLock(false);
}

void TstLeaveByNotifier::cleanup()
{
    SkinController::setLookLock(false);
}

// ------------------------------------------------- Seam 1: trigger list -----

void TstLeaveByNotifier::fourTriggersAtTheShipMinutesTheBriefNames()
{
    const LeaveBySnapshot snapshot = snapshotAt(14 * 60 + 47);
    QCOMPARE(snapshot.leaveByMin, 957);

    const QVector<LeaveByTrigger> triggers = LeaveByNotifier::triggersFor(snapshot);
    QCOMPARE(triggers.size(), 4);
    QCOMPARE(triggers.at(0).id, QStringLiteral("120"));
    QCOMPARE(triggers.at(0).shipMin, 837);
    QCOMPARE(triggers.at(1).id, QStringLiteral("30"));
    QCOMPARE(triggers.at(1).shipMin, 927);
    QCOMPARE(triggers.at(2).id, QStringLiteral("0"));
    QCOMPARE(triggers.at(2).shipMin, 957);
    // The past marker: the first minute the slack is below zero, so "Behind."
    // lands once the leave-by has actually gone by rather than on it.
    QCOMPARE(triggers.at(3).id, QStringLiteral("neg"));
    QCOMPARE(triggers.at(3).shipMin, 958);
}

void TstLeaveByNotifier::theFourBodiesAreLockedByteForByte()
{
    const LeaveBySnapshot snapshot = snapshotAt(14 * 60 + 47);
    QCOMPARE(snapshot.leaveByText, QStringLiteral("3:57"));

    const QVector<LeaveByTrigger> triggers = LeaveByNotifier::triggersFor(snapshot);
    QCOMPARE(triggers.at(0).body, QStringLiteral("Start back in 2 hours."));
    QCOMPARE(triggers.at(1).body, QStringLiteral("Start back in 30 minutes."));
    // K26. {h12} is the snapshot's own numeral: the notifier formats no clock,
    // which is why Guard A's formatShip12 list does not move in this PR.
    QCOMPARE(triggers.at(2).body, QStringLiteral("Start back. Leave-by 3:57."));
    QCOMPARE(triggers.at(3).body, QStringLiteral("Behind. Leave-by was 3:57."));
}

void TstLeaveByNotifier::noBodyNamesAPlaceAPersonOrAnAgent()
{
    // K18, asserted over every generated body rather than read by eye. The
    // places come from the curated pack and the names from the fixture, so
    // this file keeps no second copy of either list.
    QStringList banned = packPlaces() + fixtureTravellers();
    QVERIFY(banned.size() > 9);
    banned << QStringLiteral("Citadel") << QStringLiteral("agent")
           << QStringLiteral("port") << QStringLiteral("the ship")
           << QStringLiteral("all aboard") << QStringLiteral("All aboard");

    for (const int shipMin : {8 * 60, 14 * 60 + 47, 16 * 60}) {
        const QVector<LeaveByTrigger> triggers =
            LeaveByNotifier::triggersFor(snapshotAt(shipMin));
        QCOMPARE(triggers.size(), 4);
        for (const LeaveByTrigger &trigger : triggers) {
            QVERIFY(!trigger.body.isEmpty());
            QVERIFY(trigger.body.endsWith(QLatin1Char('.')));
            for (const QString &token : banned) {
                QVERIFY2(!token.isEmpty(), "an empty ban would pass on everything");
                QVERIFY2(!trigger.body.contains(token, Qt::CaseInsensitive),
                         qPrintable(trigger.body + QStringLiteral(" names ") + token));
            }
        }
    }
}

void TstLeaveByNotifier::anEmptyNumeralYieldsNoTriggers()
{
    // The two live bodies read {h12} off the snapshot. A snapshot with no
    // numeral would compose "Start back. Leave-by ." - a sentence with a hole
    // in it - so it yields nothing at all instead.
    LeaveBySnapshot snapshot = snapshotAt(14 * 60 + 47);
    QVERIFY(snapshot.hasLeaveBy);
    snapshot.leaveByText.clear();
    QCOMPARE(LeaveByNotifier::triggersFor(snapshot).size(), 0);
}

void TstLeaveByNotifier::aDayWithNoLeaveByYieldsNoTriggers()
{
    LeaveByInputs sea = halifax();
    sea.dayKind = QStringLiteral("sea");
    const LeaveBySnapshot snapshot = snapshotAt(14 * 60 + 47, sea);
    QVERIFY(!snapshot.hasLeaveBy);
    QCOMPARE(LeaveByNotifier::triggersFor(snapshot).size(), 0);
}

void TstLeaveByNotifier::aTriggerMinuteConvertsWithTheOffsetItWasMeasuredIn()
{
    // 15:57 ship time at -180 is 18:57Z. The conversion is the offset the
    // snapshot was computed with, never the device zone (K7).
    QCOMPARE(triggerUtc(kDay, 957, kOffsetMin),
             QDateTime(kDay, QTime(18, 57), QTimeZone::UTC));
    QCOMPARE(triggerUtc(kDay, 0, 0), QDateTime(kDay, QTime(0, 0), QTimeZone::UTC));
    // A ship minute before midnight belongs to the previous UTC day, and says
    // so rather than clamping into a day it did not happen on.
    QCOMPARE(triggerUtc(kDay, -60, 0),
             QDateTime(QDate(2026, 9, 27), QTime(23, 0), QTimeZone::UTC));
    QVERIFY(!triggerUtc(QDate(), 957, kOffsetMin).isValid());
}

// -------------------------------------------------- Seam 2: scheduling ------

void TstLeaveByNotifier::aStaleSlackSchedulesNothingAndCancels()
{
    // K30. The ship's calendar day is not the snapshot's day, so the slack is
    // not live and nothing may be scheduled against it - this is the August
    // desktop, and it must not fire "Behind." on launch.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    const LeaveBySnapshot snapshot =
        computeLeaveBy(halifax(), shipClockAt(14 * 60 + 47, QDate(2026, 8, 24)),
                       deviceClock());
    QVERIFY(snapshot.hasLeaveBy);
    QVERIFY(!snapshot.slackLive);

    QCOMPARE(notifier.sync(snapshot, halifax(), shipClockAt(14 * 60 + 47, QDate(2026, 8, 24))),
             QStringLiteral("not-scheduled"));
    QCOMPARE(platform.calls.size(), 0);
    QCOMPARE(platform.cancels, 1);
}

void TstLeaveByNotifier::noLeaveByCancelsEveryPendingTrigger()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    // A live day first, so there is something standing to cancel.
    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);

    LeaveByInputs sea = halifax();
    sea.dayKind = QStringLiteral("sea");
    QCOMPARE(notifier.sync(snapshotAt(8 * 60, sea), sea, shipClockAt(8 * 60)),
             QStringLiteral("not-scheduled"));
    QCOMPARE(platform.calls.size(), 4);
    QCOMPARE(platform.cancels, 1);
}

void TstLeaveByNotifier::anEmptyNumeralSchedulesNothing()
{
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setPlatform(&platform);

    LeaveBySnapshot snapshot = snapshotAt(8 * 60);
    snapshot.leaveByText.clear();
    QCOMPARE(notifier.sync(snapshot, halifax(), shipClockAt(8 * 60)),
             QStringLiteral("not-scheduled"));
    QCOMPARE(platform.calls.size(), 0);
    QCOMPARE(platform.cancels, 1);
}

void TstLeaveByNotifier::pastTriggersAreDroppedRatherThanBurst()
{
    // The app opens at 15:40 ship time. 837 and 927 are already behind, and
    // neither may fire: a catch-up burst on launch is the defect K30 names.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(15 * 60 + 40), halifax(), shipClockAt(15 * 60 + 40)),
             QStringLiteral("on"));
    QCOMPARE(platform.scheduledIds(),
             (QStringList{QStringLiteral("0"), QStringLiteral("neg")}));
}

void TstLeaveByNotifier::aTriggerExactlyAtNowIsDropped()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    // Exactly 15:57 ship time. The 0 trigger is now, not later, so it is gone;
    // an alarm set for the instant it is being set is an alarm that never rings.
    QCOMPARE(notifier.sync(snapshotAt(957), halifax(), shipClockAt(957)),
             QStringLiteral("on"));
    QCOMPARE(platform.scheduledIds(), QStringList{QStringLiteral("neg")});
}

void TstLeaveByNotifier::futureTriggersCarryTheSnapshotOffset()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);
    QCOMPARE(platform.calls.at(0).whenUtc,
             QDateTime(kDay, QTime(16, 57), QTimeZone::UTC));
    QCOMPARE(platform.calls.at(1).whenUtc,
             QDateTime(kDay, QTime(18, 27), QTimeZone::UTC));
    QCOMPARE(platform.calls.at(2).whenUtc,
             QDateTime(kDay, QTime(18, 57), QTimeZone::UTC));
    QCOMPARE(platform.calls.at(3).whenUtc,
             QDateTime(kDay, QTime(18, 58), QTimeZone::UTC));
    for (const ScheduleCall &call : platform.calls)
        QCOMPARE(call.whenUtc.timeSpec(), Qt::UTC);
}

void TstLeaveByNotifier::aFiredTriggerIsNotScheduledTwice()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);

    // The record survives the object, which is the point of writing it: a
    // relaunch a minute later must not set the same four alarms again.
    const QString path = notifier.filePath(kDay);
    QVERIFY(QFile::exists(path));
    const QJsonObject body = QJsonDocument::fromJson(readFile(path)).object();
    QCOMPARE(body.value(QStringLiteral("date")).toString(),
             kDay.toString(Qt::ISODate));
    QCOMPARE(body.value(QStringLiteral("leave_by_min")).toInt(-1), 957);
    QStringList fired;
    for (const QJsonValue &value : body.value(QStringLiteral("fired")).toArray())
        fired.append(value.toString());
    fired.sort();
    QCOMPARE(fired, (QStringList{QStringLiteral("0"), QStringLiteral("120"),
                                 QStringLiteral("30"), QStringLiteral("neg")}));

    LeaveByNotifier relaunched;
    relaunched.setRoot(tmp.path());
    relaunched.setPlatform(&platform);
    QCOMPARE(relaunched.sync(snapshotAt(8 * 60 + 1), halifax(), shipClockAt(8 * 60 + 1)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);
    QCOMPARE(platform.cancels, 0);
}

void TstLeaveByNotifier::aMovedLeaveByCancelsAndSchedulesAgain()
{
    // A changed buffer moves every trigger. The four alarms already standing
    // are for an answer this build no longer gives, so they are cancelled
    // rather than left to ring at the old time beside the new ones.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);

    LeaveByInputs later = halifax();
    later.bufferMin = 45;
    const LeaveBySnapshot moved = snapshotAt(8 * 60, later);
    QCOMPARE(moved.leaveByMin, 927);
    QCOMPARE(notifier.sync(moved, later, shipClockAt(8 * 60)), QStringLiteral("on"));
    QCOMPARE(platform.cancels, 1);
    QCOMPARE(platform.calls.size(), 8);
}

void TstLeaveByNotifier::anEmptyRootPersistsNothing()
{
    // A notifier with no root does no file I/O at all, rather than dropping a
    // record beside the working directory.
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setPlatform(&platform);
    QVERIFY(notifier.filePath(kDay).isEmpty());

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);

    // With nothing remembered, a second run sets them again. That is the cost
    // of no root, and it is stated here rather than discovered later.
    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 8);
}

void TstLeaveByNotifier::anUnreadableRecordIsAMissNotACrash()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    const QString path = notifier.filePath(kDay);
    QVERIFY(!path.isEmpty());
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(file.write("{ not json") > 0);
    file.close();

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    QCOMPARE(platform.calls.size(), 4);

    // An unusable date names no file, so a snapshot for one persists nothing.
    QVERIFY(notifier.filePath(QDate()).isEmpty());
}

void TstLeaveByNotifier::alarmStateIsOnOnlyAfterThePlatformConfirms()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    platform.setAccepts(false);
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    // The platform was asked and refused. Nothing is standing, so the page
    // must not tell the traveller an alarm will ring.
    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("not-scheduled"));
    QCOMPARE(platform.calls.size(), 4);
    QVERIFY(!QFile::exists(notifier.filePath(kDay)));

    platform.setAccepts(true);
    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
}

void TstLeaveByNotifier::aDeniedPermissionSchedulesNothingAndSaysSo()
{
    FakePlatform platform;
    platform.setPermitted(false);
    LeaveByNotifier notifier;
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("off-no-permission"));
    QCOMPARE(platform.calls.size(), 0);
}

void TstLeaveByNotifier::aRevokedPermissionMovesOnToOffNoPermission()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatform platform;
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("on"));
    platform.setPermitted(false);
    QCOMPARE(notifier.sync(snapshotAt(8 * 60 + 1), halifax(), shipClockAt(8 * 60 + 1)),
             QStringLiteral("off-no-permission"));
    QCOMPARE(platform.calls.size(), 4);
}

void TstLeaveByNotifier::anUnsupportedPlatformNeverTouchesTheSeam()
{
    // K19. A build with no alarm surface is not a build whose permission was
    // denied: the traveller can do nothing about the first and something about
    // the second, so they are different painted states.
    FakePlatform platform;
    platform.setSupported(false);
    platform.setPermitted(false);
    LeaveByNotifier notifier;
    notifier.setPlatform(&platform);

    QCOMPARE(notifier.sync(snapshotAt(8 * 60), halifax(), shipClockAt(8 * 60)),
             QStringLiteral("not-scheduled"));
    QCOMPARE(platform.calls.size(), 0);
    QCOMPARE(platform.cancels, 0);
}

// ------------------------------------- Seam 3: the desktop platform (R4) ----

void TstLeaveByNotifier::theDesktopPlatformSchedulesNothing()
{
    // The production object, not the double. A no-op that only its fake stands
    // in for is untested production code sitting in a shipped file.
    INotifierPlatform *desktop = desktopNotifierPlatform();
    QVERIFY(desktop != nullptr);
    QCOMPARE(desktop->supported(), false);
    QCOMPARE(desktop->permitted(), false);
    QCOMPARE(desktop->schedule(QStringLiteral("0"),
                               QDateTime(kDay, QTime(18, 57), QTimeZone::UTC),
                               QStringLiteral("Start back. Leave-by 3:57.")),
             false);
    desktop->cancelAll();
    // Same object every call: one no-op for the process, not one per caller.
    QCOMPARE(desktopNotifierPlatform(), desktop);
}

void TstLeaveByNotifier::theDesktopPathMakesZeroScheduleCalls()
{
    // K19 end to end: the default platform is the desktop no-op, so a full run
    // over a live ship-today snapshot still schedules nothing and paints.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    LeaveByNotifier notifier;
    notifier.setRoot(tmp.path());

    const LeaveBySnapshot snapshot = snapshotAt(8 * 60);
    QVERIFY(snapshot.slackLive);
    QCOMPARE(notifier.sync(snapshot, halifax(), shipClockAt(8 * 60)),
             QStringLiteral("not-scheduled"));
    QCOMPARE(QDir(tmp.path()).entryList(QDir::Files), QStringList{});

    // A null platform is the desktop one too, so no call site can null the seam.
    notifier.setPlatform(nullptr);
    QCOMPARE(notifier.sync(snapshot, halifax(), shipClockAt(8 * 60)),
             QStringLiteral("not-scheduled"));
}

// ----------------------------------------- Seam 4: the painted alarm state --

void TstLeaveByNotifier::alarmStateIsNotScheduledUnderLookLockAndDemo()
{
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    FakePlatform platform;
    LeaveByViewModel vm(nullptr);
    vm.setNotifierPlatform(&platform);
    vm.setClocksForTest(shipClockAt(8 * 60), deviceClock());
    vm.setTripRepository(&live);
    QCOMPARE(vm.alarmState(), QStringLiteral("on"));
    const int scheduled = platform.calls.size();
    QVERIFY(scheduled > 0);

    // K21. A demo offset is a lever, not an observation, so it schedules
    // nothing and says nothing is scheduled. The lever goes on before the
    // repository, exactly as tst_leave_by_cache drives it: every compute that
    // follows is then a demo paint.
    FakePlatform demoPlatform;
    LeaveByViewModel demo(nullptr);
    demo.setNotifierPlatform(&demoPlatform);
    demo.setClocksForTest(shipClockAt(8 * 60), deviceClock());
    demo.setDemoOffsetMinutes(600);
    demo.setTripRepository(&live);
    QCOMPARE(demo.borderState(), QStringLiteral("alert"));
    QCOMPARE(demo.alarmState(), QStringLiteral("not-scheduled"));
    QCOMPARE(demoPlatform.calls.size(), 0);
    QCOMPARE(platform.calls.size(), scheduled);

    // K29. A look-locked frame is a mockup.
    FakePlatform lookLockPlatform;
    SkinController::setLookLock(true);
    LeaveByViewModel locked(nullptr);
    locked.setNotifierPlatform(&lookLockPlatform);
    locked.setClocksForTest(shipClockAt(8 * 60), deviceClock());
    locked.setTripRepository(&live);
    QCOMPARE(locked.alarmState(), QStringLiteral("not-scheduled"));
    QCOMPARE(lookLockPlatform.calls.size(), 0);
    SkinController::setLookLock(false);

    // And a stale slack, on the same painter.
    FakePlatform augustPlatform;
    LeaveByViewModel august(nullptr);
    august.setNotifierPlatform(&augustPlatform);
    august.setClocksForTest(shipClockAt(8 * 60, QDate(2026, 8, 24)), deviceClock());
    august.setTripRepository(&live);
    QCOMPARE(august.alarmState(), QStringLiteral("not-scheduled"));
    QCOMPARE(augustPlatform.calls.size(), 0);

    // The desktop platform, through the painter this time.
    LeaveByViewModel desktop(nullptr);
    desktop.setClocksForTest(shipClockAt(8 * 60), deviceClock());
    desktop.setTripRepository(&live);
    QCOMPARE(desktop.alarmState(), QStringLiteral("not-scheduled"));
}

void TstLeaveByNotifier::aDeniedPermissionStillPaintsTheCountdown()
{
    // Both halves in one case, because the brief's pin is that they happen in
    // the same frame: a traveller who is told nothing, and who believes an
    // alarm is coming, is worse off than one who never expected it.
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    FakePlatform platform;
    platform.setPermitted(false);
    LeaveByViewModel vm(nullptr);
    vm.setNotifierPlatform(&platform);
    vm.setClocksForTest(shipClockAt(14 * 60 + 47), deviceClock());
    vm.setTripRepository(&live);

    QCOMPARE(vm.alarmState(), QStringLiteral("off-no-permission"));
    QCOMPARE(platform.calls.size(), 0);
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:57"));
    QCOMPARE(vm.slackMinutes(), 70);
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));

    // Granted between two frames, the same painter says so.
    platform.setPermitted(true);
    vm.setClocksForTest(shipClockAt(14 * 60 + 48), deviceClock());
    QCOMPARE(vm.alarmState(), QStringLiteral("on"));
}

QTEST_MAIN(TstLeaveByNotifier)
#include "tst_leave_by_notifier.moc"
