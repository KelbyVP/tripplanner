// Brief 15 W4 (K-7). The app takes its own clock-jump measurement.
//
// W4 asked whether the counter K39 reads keeps running across a suspend. The
// documented half was settled in 5e5ab76 - QueryInterruptTime includes sleep,
// the unbiased pair excludes it - and the measured half returned a null on a
// machine that had never slept. This suite covers the replacement for waiting
// on a lab reading: the app samples both counters, records the difference, and
// clockJumpRungsAvailable() answers from the recording.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimeZone>

#include "capture/ClockAnchor.h"
#include "capture/DayShortlist.h"
#include "capture/SleepEvidence.h"
#include "capture/SleepProbe.h"
#include "platform/ISleepCounters.h"
#include "store/DeviceSchema.h"

#include "fake/FakeMonotonicClock.h"
#include "fake/FakeSleepCounters.h"

namespace {

const qint64 kEightHours = 8 * 3600 * 1000;
const qint64 kNow = 1'791'668'400'000;

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

SleepEvidence evidence(qint64 divergenceMs)
{
    SleepEvidence e;
    e.present = true;
    e.bootId = QStringLiteral("boot-a");
    e.workingOnlyMs = 4 * 3600 * 1000;
    e.sleepCountingMs = e.workingOnlyMs + divergenceMs;
    e.divergenceMs = divergenceMs;
    e.recordedAtMs = kNow;
    return e;
}

/// The R1 case tst_day_shortlist_rungs already proves under an explicit
/// override: one boot, a trusted GNSS stamp at each end, an hour apart. Here it
/// runs with NO override, so the rung it reaches is the recording's answer.
ClockAnchor anc(qint64 mono, qint64 wall)
{
    ClockAnchor a;
    a.bootId = QStringLiteral("boot-a");
    a.monoMs = mono;
    a.wallMs = wall;
    a.tzOffsetMin = -60;
    a.shipOffsetMin = -60;
    a.trustedSource = QStringLiteral("gnss");
    a.uncertaintyMs = 250;
    a.trustedMs = wall - 250;
    return a;
}

TripWindow escapeTrip()
{
    TripWindow trip;
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    const struct {
        int y;
        int m;
        int d;
        int off;
    } rows[] = {
        {2026, 9, 25, -240},  {2026, 9, 26, -240}, {2026, 9, 27, -180},
        {2026, 9, 28, -180},  {2026, 9, 29, -180}, {2026, 9, 30, -180},
        {2026, 10, 1, -120},  {2026, 10, 2, -60},  {2026, 10, 3, 0},
        {2026, 10, 4, 0},     {2026, 10, 5, 60},   {2026, 10, 6, 60},
        {2026, 10, 7, 120},   {2026, 10, 8, 120},  {2026, 10, 9, 120},
        {2026, 10, 10, 120},  {2026, 10, 11, 120}, {2026, 10, 12, 120},
        {2026, 10, 13, 120},  {2026, 10, 14, 120},
    };
    for (const auto &r : rows) {
        BinderDay day;
        day.date = QDate(r.y, r.m, r.d);
        day.id = QStringLiteral("day_") + day.date.toString(Qt::ISODate);
        day.shipOffsetMin = r.off;
        trip.days.append(day);
    }
    return trip;
}

NeedsDayItem itemAt(qint64 wallMs)
{
    NeedsDayItem item;
    item.id = QStringLiteral("need-1");
    item.wallMs = wallMs;
    item.utcMs = wallMs;
    item.deviceLocalId = QStringLiteral("dev-a");
    item.cameraWritten = true;
    item.generationAdded = 50;
    return item;
}

} // namespace

class TstSleepProbe : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The rule
    void aFloorIsStatedAndPositive();
    void noReadingIsNotAnObservedSleep();
    void aReadingOfNoughtIsNotAnObservedSleep();
    void aNegativeReadingIsNotAnObservedSleep();
    void justUnderTheFloorIsNotAnObservedSleep();
    void theFloorItselfIsAnObservedSleep();
    void anOvernightSleepIsAnObservedSleep();

    // The merge
    void theLargerDivergenceSurvives();
    void aFreshReadingFillsAnEmptyRecord();
    void anAbsentReadingLeavesTheRecordAlone();
    void aRebootDoesNotThrowTheObservationAway();
    void aTieKeepsTheInstantOfTheObservation();

    // The record
    void aRecordSurvivesTheRoundTrip();
    void aRecordMissingAKeyIsAbsent();
    void aRecordWithAWrongTypeIsAbsent();
    void anEmptyRecordIsAbsent();

    // The probe
    void theProbeWritesWhatItRead();
    void anEmptyRootDoesNoIo();
    void theRecordSurvivesTheProbeThatWroteIt();
    void aSecondRunKeepsTheLargerReading();
    void countersThatDoNotAnswerChangeNothing();
    void aSampleThatLearnsNothingRewritesNothing();
    void theProbeInstallsWhatItRecorded();

    // The gate
    void noRecordingLeavesTheRungsOff();
    void aRecordedNoughtLeavesTheRungsOff();
    void aRecordedSleepOpensTheRungs();
    void theThreeRungsFollowTheRecording();

    // The wiring
    void theOsCountersAnswerOnWindows();
    void theProbeIsSampledAtStartupAndOnResume();
    void theGateAllowsTheProbeFileAlone();
};

void TstSleepProbe::init()
{
    // Every test starts with no reading taken, which is the shipped state.
    installSleepEvidence(SleepEvidence{});
}

void TstSleepProbe::cleanup()
{
    installSleepEvidence(SleepEvidence{});
}

void TstSleepProbe::aFloorIsStatedAndPositive()
{
    QCOMPARE(sleepDivergenceFloorMs(), qint64(60'000));
}

void TstSleepProbe::noReadingIsNotAnObservedSleep()
{
    QCOMPARE(sleepObserved(SleepEvidence{}), false);
    // Absent evidence carrying a huge number is still absent: "no reading" is
    // not "a reading of eight hours" with a flag left off.
    SleepEvidence e = evidence(kEightHours);
    e.present = false;
    QCOMPARE(sleepObserved(e), false);
}

void TstSleepProbe::aReadingOfNoughtIsNotAnObservedSleep()
{
    QCOMPARE(sleepObserved(evidence(0)), false);
}

void TstSleepProbe::aNegativeReadingIsNotAnObservedSleep()
{
    // The null this project already recorded read -1 ms.
    QCOMPARE(sleepObserved(evidence(-1)), false);
}

void TstSleepProbe::justUnderTheFloorIsNotAnObservedSleep()
{
    QCOMPARE(sleepObserved(evidence(sleepDivergenceFloorMs() - 1)), false);
}

void TstSleepProbe::theFloorItselfIsAnObservedSleep()
{
    QCOMPARE(sleepObserved(evidence(sleepDivergenceFloorMs())), true);
}

void TstSleepProbe::anOvernightSleepIsAnObservedSleep()
{
    QCOMPARE(sleepObserved(evidence(kEightHours)), true);
}

void TstSleepProbe::theLargerDivergenceSurvives()
{
    const SleepEvidence kept = evidence(kEightHours);
    const SleepEvidence fresh = evidence(1000);
    QCOMPARE(mergeSleepEvidence(kept, fresh).divergenceMs, kEightHours);
    QCOMPARE(mergeSleepEvidence(fresh, kept).divergenceMs, kEightHours);
}

void TstSleepProbe::aFreshReadingFillsAnEmptyRecord()
{
    const SleepEvidence merged =
        mergeSleepEvidence(SleepEvidence{}, evidence(kEightHours));
    QCOMPARE(merged.present, true);
    QCOMPARE(merged.divergenceMs, kEightHours);
}

void TstSleepProbe::anAbsentReadingLeavesTheRecordAlone()
{
    const SleepEvidence kept = evidence(kEightHours);
    const SleepEvidence merged = mergeSleepEvidence(kept, SleepEvidence{});
    QCOMPARE(merged.present, true);
    QCOMPARE(merged.divergenceMs, kEightHours);
    QCOMPARE(merged.recordedAtMs, kept.recordedAtMs);
    // Two absent sides stay absent rather than becoming a reading of nought.
    QCOMPARE(mergeSleepEvidence(SleepEvidence{}, SleepEvidence{}).present, false);
}

void TstSleepProbe::aRebootDoesNotThrowTheObservationAway()
{
    SleepEvidence kept = evidence(kEightHours);
    SleepEvidence afterReboot = evidence(0);
    afterReboot.bootId = QStringLiteral("boot-b");
    afterReboot.recordedAtMs = kNow + kEightHours;
    const SleepEvidence merged = mergeSleepEvidence(kept, afterReboot);
    QCOMPARE(merged.divergenceMs, kEightHours);
    QCOMPARE(merged.bootId, QStringLiteral("boot-a"));
    QCOMPARE(sleepObserved(merged), true);
}

void TstSleepProbe::aTieKeepsTheInstantOfTheObservation()
{
    // Resuming again without sleeping again learns nothing, so the instant
    // stays at the reading that set the record.
    SleepEvidence kept = evidence(kEightHours);
    SleepEvidence fresh = evidence(kEightHours);
    fresh.recordedAtMs = kNow + 1000;
    QCOMPARE(mergeSleepEvidence(kept, fresh).recordedAtMs, kNow);
}

void TstSleepProbe::aRecordSurvivesTheRoundTrip()
{
    const SleepEvidence e = evidence(kEightHours);
    const SleepEvidence back = sleepEvidenceFromRecord(sleepEvidenceRecord(e));
    QCOMPARE(back.present, true);
    QCOMPARE(back.bootId, e.bootId);
    QCOMPARE(back.sleepCountingMs, e.sleepCountingMs);
    QCOMPARE(back.workingOnlyMs, e.workingOnlyMs);
    QCOMPARE(back.divergenceMs, e.divergenceMs);
    QCOMPARE(back.recordedAtMs, e.recordedAtMs);
}

void TstSleepProbe::aRecordMissingAKeyIsAbsent()
{
    const QJsonObject full = sleepEvidenceRecord(evidence(kEightHours));
    QVERIFY(!full.isEmpty());
    for (const QString &key : full.keys()) {
        QJsonObject partial = full;
        partial.remove(key);
        QVERIFY2(!sleepEvidenceFromRecord(partial).present, qPrintable(key));
    }
}

void TstSleepProbe::aRecordWithAWrongTypeIsAbsent()
{
    QJsonObject wrong = sleepEvidenceRecord(evidence(kEightHours));
    wrong.insert(QStringLiteral("divergence_ms"), QStringLiteral("eight hours"));
    QCOMPARE(sleepEvidenceFromRecord(wrong).present, false);
}

void TstSleepProbe::anEmptyRecordIsAbsent()
{
    QCOMPARE(sleepEvidenceFromRecord(QJsonObject()).present, false);
    // And absent evidence has no record at all, so a probe cannot write
    // "nothing was read" over a reading that was: the store refuses an empty
    // object rather than storing a row of noughts.
    QVERIFY(sleepEvidenceRecord(SleepEvidence{}).isEmpty());
}

void TstSleepProbe::theProbeWritesWhatItRead()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeSleepCounters counters;
    counters.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    platform.setBootId(QStringLiteral("boot-a"));
    SleepProbe probe(tmp.path(), counters, platform);

    const SleepEvidence took = probe.sample(kNow);
    QCOMPARE(took.present, true);
    QCOMPARE(took.divergenceMs, kEightHours);
    QCOMPARE(took.bootId, QStringLiteral("boot-a"));
    QCOMPARE(took.recordedAtMs, kNow);
    QCOMPARE(counters.reads(), 1);
    QVERIFY(probe.filePath().endsWith(DeviceSchema::sleepEvidence()
                                      + QStringLiteral(".json")));
    QVERIFY2(QFile::exists(probe.filePath()), qPrintable(probe.filePath()));
}

void TstSleepProbe::anEmptyRootDoesNoIo()
{
    const QString before = QDir::currentPath();
    FakeSleepCounters counters;
    counters.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    SleepProbe probe(QString(), counters, platform);

    QVERIFY(probe.filePath().isEmpty());
    // The reading still happened and is still the answer for this process; what
    // an empty root costs is only that it does not survive a restart.
    QCOMPARE(probe.sample(kNow).divergenceMs, kEightHours);
    QCOMPARE(probe.recorded().present, false);
    QVERIFY(!QFile::exists(QDir(before).filePath(
        DeviceSchema::sleepEvidence() + QStringLiteral(".json"))));
}

void TstSleepProbe::theRecordSurvivesTheProbeThatWroteIt()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeSleepCounters counters;
    counters.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    platform.setBootId(QStringLiteral("boot-a"));
    SleepProbe probe(tmp.path(), counters, platform);
    probe.sample(kNow);

    FakeSleepCounters idle;
    idle.setAnswers(false);
    FakeMonotonicClock other;
    SleepProbe reopened(tmp.path(), idle, other);
    const SleepEvidence back = reopened.recorded();
    QCOMPARE(back.present, true);
    QCOMPARE(back.divergenceMs, kEightHours);
    QCOMPARE(back.bootId, QStringLiteral("boot-a"));
}

void TstSleepProbe::aSecondRunKeepsTheLargerReading()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeSleepCounters slept;
    slept.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    platform.setBootId(QStringLiteral("boot-a"));
    SleepProbe first(tmp.path(), slept, platform);
    first.sample(kNow);

    FakeSleepCounters fresh;
    fresh.setReading(60'000, 0);
    FakeMonotonicClock rebooted;
    rebooted.setBootId(QStringLiteral("boot-b"));
    SleepProbe second(tmp.path(), fresh, rebooted);
    QCOMPARE(second.sample(kNow + kEightHours).divergenceMs, kEightHours);
    QCOMPARE(second.recorded().divergenceMs, kEightHours);
}

void TstSleepProbe::countersThatDoNotAnswerChangeNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeSleepCounters slept;
    slept.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    SleepProbe first(tmp.path(), slept, platform);
    first.sample(kNow);

    FakeSleepCounters mute;
    mute.setAnswers(false);
    SleepProbe second(tmp.path(), mute, platform);
    const SleepEvidence still = second.sample(kNow + 1000);
    QCOMPARE(still.divergenceMs, kEightHours);
    QCOMPARE(still.recordedAtMs, kNow);
    QCOMPARE(second.recorded().divergenceMs, kEightHours);

    // And on a device that never had a reading, silence records nothing.
    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    SleepProbe blank(empty.path(), mute, platform);
    QCOMPARE(blank.sample(kNow).present, false);
    QVERIFY(!QFile::exists(blank.filePath()));
}

void TstSleepProbe::aSampleThatLearnsNothingRewritesNothing()
{
    // The `learnt` guard in SleepProbe::sample exists so that resuming a
    // hundred times without sleeping in between does not put the app's
    // foregrounding history where an observation belongs. Nothing observed it:
    // a rewrite lays down the SAME bytes, so it is invisible in the record and
    // in every field read back. It is visible at the file, because the write is
    // a tmp-then-rename and that always moves the modification time.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeSleepCounters counters;
    counters.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    platform.setBootId(QStringLiteral("boot-a"));
    SleepProbe probe(tmp.path(), counters, platform);
    probe.sample(kNow);
    QVERIFY(QFile::exists(probe.filePath()));

    // Backdated so a rewrite cannot land on the same stamp by being quick.
    {
        QFile file(probe.filePath());
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTime().addDays(-2),
                                 QFileDevice::FileModificationTime));
    }
    const QDateTime stamped = QFileInfo(probe.filePath()).lastModified();
    QVERIFY(stamped < QDateTime::currentDateTime().addSecs(-3600));

    // Same reading, a later instant, a different boot: nothing new is known.
    FakeMonotonicClock rebooted;
    rebooted.setBootId(QStringLiteral("boot-b"));
    SleepProbe again(tmp.path(), counters, rebooted);
    QCOMPARE(again.sample(kNow + kEightHours).recordedAtMs, kNow);
    QCOMPARE(QFileInfo(probe.filePath()).lastModified(), stamped);
    QCOMPARE(again.recorded().bootId, QStringLiteral("boot-a"));

    // A reading that DOES move still rewrites it, so the guard is not a mute.
    FakeSleepCounters longer;
    longer.setReading(4 * 3600 * 1000, kEightHours + 1000);
    SleepProbe third(tmp.path(), longer, rebooted);
    QCOMPARE(third.sample(kNow + kEightHours).divergenceMs, kEightHours + 1000);
    QVERIFY(QFileInfo(probe.filePath()).lastModified() > stamped);
}

void TstSleepProbe::theProbeInstallsWhatItRecorded()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QCOMPARE(installedSleepEvidence().present, false);
    FakeSleepCounters counters;
    counters.setReading(4 * 3600 * 1000, kEightHours);
    FakeMonotonicClock platform;
    SleepProbe probe(tmp.path(), counters, platform);
    probe.sample(kNow);
    QCOMPARE(installedSleepEvidence().present, true);
    QCOMPARE(installedSleepEvidence().divergenceMs, kEightHours);
}

void TstSleepProbe::noRecordingLeavesTheRungsOff()
{
#ifdef Q_OS_WIN
    QCOMPARE(clockJumpRungsAvailable(), false);
#else
    QCOMPARE(clockJumpRungsAvailable(), true);
#endif
}

void TstSleepProbe::aRecordedNoughtLeavesTheRungsOff()
{
    installSleepEvidence(evidence(0));
#ifdef Q_OS_WIN
    QCOMPARE(clockJumpRungsAvailable(), false);
#else
    QCOMPARE(clockJumpRungsAvailable(), true);
#endif
}

void TstSleepProbe::aRecordedSleepOpensTheRungs()
{
    installSleepEvidence(evidence(kEightHours));
    QCOMPARE(clockJumpRungsAvailable(), true);
}

void TstSleepProbe::theThreeRungsFollowTheRecording()
{
    // The acceptance criterion, run through the ladder rather than asserted on
    // the gate alone: no override, so rankNeedsDay reads the recording.
    ShortlistInput in;
    in.item = itemAt(kNow + 3'600'000);
    in.anchors = {anc(51'240'000, kNow), anc(60'000'000, kNow + 8'760'000)};
    in.trip = escapeTrip();
    QVERIFY(!in.jumpRungsOverride.has_value());

#ifdef Q_OS_WIN
    const DayShortlist off = rankNeedsDay(in);
    QVERIFY2(off.rung != QStringLiteral("R1"), qPrintable(off.rung));
    QVERIFY2(off.rung != QStringLiteral("R2"), qPrintable(off.rung));
    QVERIFY2(off.rung != QStringLiteral("R5"), qPrintable(off.rung));
#endif

    installSleepEvidence(evidence(kEightHours));
    QCOMPARE(rankNeedsDay(in).rung, QStringLiteral("R1"));
}

void TstSleepProbe::theOsCountersAnswerOnWindows()
{
    qint64 counting = -1;
    qint64 working = -1;
    const bool answered = osSleepCounters().read(&counting, &working);
#ifdef Q_OS_WIN
    QVERIFY(answered);
    QVERIFY(counting > 0);
    QVERIFY(working > 0);
    // The sleep-counting counter can never run behind the one that stops. A
    // build that had the two calls the wrong way round would fail here on any
    // machine that had ever slept, and the pair are read a line apart, so the
    // slack is a second rather than nothing.
    QVERIFY2(counting >= working - 1000,
             qPrintable(QStringLiteral("%1 < %2").arg(counting).arg(working)));
#else
    QCOMPARE(answered, false);
    QCOMPARE(counting, qint64(-1));
    QCOMPARE(working, qint64(-1));
#endif
    // A null output is a false on every platform, never a crash.
    QCOMPARE(osSleepCounters().read(nullptr, &working), false);
    QCOMPARE(osSleepCounters().read(&counting, nullptr), false);
}

void TstSleepProbe::theProbeIsSampledAtStartupAndOnResume()
{
    // The composition root, pinned by a plain string search the way
    // tst_qt_capture_sources pins the production media source. A probe nothing
    // calls records nothing, and the gate would stay shut forever with every
    // test in this file green.
    const QByteArray main = readRepo(QStringLiteral("app/main.cpp"));
    QVERIFY(!main.isEmpty());
    QVERIFY2(main.contains("SleepProbe"), "startup must build the probe");
    QVERIFY2(main.contains("osSleepCounters"), "it must read the real counters");
    QVERIFY2(main.contains(".sample("), "and it must take a reading, not just hold one");
    QVERIFY2(main.contains("applicationStateChanged"),
             "and sample again on resume");
    QVERIFY2(main.contains("ApplicationActive"), "resume is becoming active");
}

void TstSleepProbe::theGateAllowsTheProbeFileAlone()
{
    const QByteArray gate = readRepo(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY(!gate.isEmpty());
    // The ban stands.
    QVERIFY2(gate.contains("QueryUnbiasedInterruptTime"),
             "the gate must still ban the unbiased call by name");
    // And it is narrowed by a cited allowlist, not deleted.
    QVERIFY2(gate.contains("$monoAllow"), "the exemption must be a named list");
    QVERIFY2(gate.contains("client/platform/SleepCounters.cpp"),
             "the probe is the one file the list may name");
    QVERIFY2(!gate.contains("client/platform/PlatformServices.cpp"),
             "the clock itself is never exempt");

    // One entry. The list is a citation, not a category: a second file would
    // pass every assertion above while widening the exemption silently.
    const int open = gate.indexOf("$monoAllow = @{");
    QVERIFY(open >= 0);
    const int close = gate.indexOf("}", open);
    QVERIFY(close > open);
    QCOMPARE(gate.mid(open, close - open).count(" = \""), 1);

    // The exemption is per TOKEN, not per line. Select-String without
    // -AllMatches fills Matches with the first hit on the line only, so
    // comparing Matches[0] exempted the whole line and a banned call riding
    // along on it - `QueryUnbiasedInterruptTime(&w); GetTickCount64();` -
    // passed the guard. Proven red, then green, on 2026-09-06.
    QVERIFY2(gate.contains("-Pattern $monoPattern -AllMatches"),
             "the sweep must see every match on the line");
    QVERIFY2(!gate.contains("$h.Matches[0]"),
             "an exemption that reads only the first match exempts the line");

    // The exempted file is the probe and nothing else: it reads both counters
    // and it does not implement the monotonic clock, which is the use the ban
    // is actually about.
    const QByteArray probe =
        readRepo(QStringLiteral("client/platform/SleepCounters.cpp"));
    QVERIFY(!probe.isEmpty());
    QVERIFY(probe.contains("QueryUnbiasedInterruptTime"));
    QVERIFY(probe.contains("QueryInterruptTime"));
    QVERIFY2(!probe.contains("monotonicMs"),
             "an exempt file must not be a monotonic clock");
}

QTEST_MAIN(TstSleepProbe)
#include "tst_sleep_probe.moc"
