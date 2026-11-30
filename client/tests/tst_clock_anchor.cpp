// Brief 15 PR 10. Clock anchors on clocks[], sleep-counting mono_ms, GNSS echo.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimeZone>

#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/ClockAnchor.h"
#include "capture/LibraryScanner.h"
#include "platform/IPlatformServices.h"
#include "capture/ScanState.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeLibraryScanner.h"
#include "fake/FakeMonotonicClock.h"

#include <QBuffer>
#include <QImage>

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

/// Every `.cpp` / `.h` under one or more repo-relative roots, read once. A file
/// it cannot open is RECORDED, never skipped: a source guard that shrugs at an
/// unreadable file is a guard with a door in it, and every assertion below is a
/// negative one that an empty read satisfies. Two skips, each carrying its
/// reason: a path segment named `tests`, because a test builds the legacy
/// `gnss` row on purpose (fileIndexRoundTripsAnchor is exactly that), and any
/// segment starting with `_`, which is build scratch (`_work/`,
/// `client/_work/`) holding generated copies of the tree.
struct TreeScan {
    QVector<QPair<QString, QByteArray>> files;
    QStringList unreadable;

    int countUnder(const QString &root) const
    {
        int n = 0;
        for (const auto &f : files) {
            if (f.first == root || f.first.startsWith(root + QLatin1Char('/')))
                ++n;
        }
        return n;
    }

    QByteArray blob() const
    {
        QByteArray out;
        for (const auto &f : files)
            out += f.second;
        return out;
    }
};

TreeScan scanTree(const QStringList &roots)
{
    TreeScan out;
    const QDir repo(QStringLiteral(TP_REPO_ROOT));
    for (const QString &root : roots) {
        QDirIterator it(repo.filePath(root),
                        QStringList() << QStringLiteral("*.cpp") << QStringLiteral("*.h"),
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            const QString rel = QDir::fromNativeSeparators(repo.relativeFilePath(path));
            bool skip = false;
            for (const QString &part : rel.split(QLatin1Char('/'))) {
                if (part == QLatin1String("tests") || part.startsWith(QLatin1Char('_')))
                    skip = true;
            }
            if (skip)
                continue;
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                out.unreadable << rel;
                continue;
            }
            out.files.append({rel, file.readAll()});
        }
    }
    return out;
}

/// The unique homes and both Feature folders. Narrower is not enough: a
/// ClockAnchor carries public fields and ICaptureIndex::appendClock is public,
/// so any translation unit that links Client can write a row. A sweep of the
/// capture folder alone passes a producer planted one directory away, which is
/// how this list was arrived at (mutation, `_work/logs/2026-09-04/I-7-review-1.md`).
const QStringList kSweepRoots{QStringLiteral("client"), QStringLiteral("kit"),
                              QStringLiteral("features"), QStringLiteral("app"),
                              QStringLiteral("host")};

TreeScan captureTree()
{
    return scanTree(QStringList() << QStringLiteral("client/capture"));
}

int anchorCount(const FakeCaptureIndex &index)
{
    int n = 0;
    for (const ClockObservation &obs : index.listClocks()) {
        if (obs.rowKind == QLatin1String("anchor"))
            ++n;
    }
    return n;
}

struct Harness {
    QTemporaryDir tmp;
    FakeMonotonicClock platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureController cap{nullptr};

    Harness()
    {
        platform.setBootId(QStringLiteral("boot-a"));
        platform.setMonotonicMs(51240000);
        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
        DayIdentityRow day;
        day.date = QDate(2026, 9, 28);
        day.id = QStringLiteral("day_02");
        day.portName = QStringLiteral("Halifax");
        day.segmentTimeOffsetMin = 0;
        cap.setDayStamp(dayStampFrom(&day));
    }
};

} // namespace

class TstClockAnchor : public QObject
{
    Q_OBJECT

private slots:
    void grepFailsSleepStoppingClocks();
    void grepFailsPositioningStart();
    void sleepAwareProducesZeroJump();
    void sleepStoppingProducesPhantomJump();
    void productionPathIsSleepAware();
    void escapeWorkedExampleIsPlusOneHour();
    void constantBootWallAcrossTenAnchors();
    void oneRowPerOpenCaptureAndFix();
    void noCapturePathCanSetGnssTrust();
    void windowsJumpRungsUnavailable();
    void unbiasedCallIsForbiddenEverywhere();
    void stubMonotonicUsesInterruptTime();
    void fileIndexRoundTripsAnchor();
    void coverageControllerAndIndex();
    void processRestartKeepsOsBootId();
    void failedOsBootQueryIsNotZeroGuid();
};

void TstClockAnchor::grepFailsSleepStoppingClocks()
{
    const TreeScan tree = captureTree();
    QVERIFY2(tree.unreadable.isEmpty(),
             qPrintable(QStringLiteral("unread, so ungated: ")
                        + tree.unreadable.join(QStringLiteral(", "))));
    const QByteArray blob = tree.blob();
    QVERIFY2(!blob.isEmpty(), "a root that reads nothing passes every ban below");
    QVERIFY2(!blob.contains("QElapsedTimer"), "stops during sleep");
    QVERIFY2(!blob.contains("uptimeMillis"), "stops during sleep");
    QVERIFY2(!blob.contains("GetTickCount64"), "stops during sleep");
}

void TstClockAnchor::grepFailsPositioningStart()
{
    const TreeScan tree = captureTree();
    QVERIFY2(tree.unreadable.isEmpty(),
             qPrintable(QStringLiteral("unread, so ungated: ")
                        + tree.unreadable.join(QStringLiteral(", "))));
    const QByteArray blob = tree.blob();
    QVERIFY2(!blob.isEmpty(), "a root that reads nothing passes every ban below");
    QVERIFY2(!blob.contains("startUpdates"), "anchors never start a radio");
    QVERIFY2(!blob.contains("requestUpdate"), "anchors never start a radio");
    QVERIFY2(!blob.contains("QGeoPosition"), "anchors never start a radio");
}

void TstClockAnchor::sleepAwareProducesZeroJump()
{
    FakeMonotonicClock clock;
    clock.setBootId(QStringLiteral("boot-a"));
    clock.setMonotonicMs(1'000'000);
    const qint64 wall0 = 1'791'668'400'000;
    const ClockAnchor a = sampleAnchor(clock, wall0, -180, -180);
    clock.sleepMs(8 * 3600 * 1000);
    const ClockAnchor b =
        sampleAnchor(clock, wall0 + 8 * 3600 * 1000, -180, -180);
    QCOMPARE(jumpMs(a, b), qint64(0));
}

void TstClockAnchor::sleepStoppingProducesPhantomJump()
{
    FakePlatformServices stopping;
    stopping.setBootId(QStringLiteral("boot-a"));
    stopping.setMonotonicMs(1'000'000);
    const qint64 wall0 = 1'791'668'400'000;
    const ClockAnchor a = sampleAnchor(stopping, wall0, -180, -180);
    // Sleep-stopping: wall advances 8h, mono does not.
    const ClockAnchor b =
        sampleAnchor(stopping, wall0 + 8 * 3600 * 1000, -180, -180);
    QCOMPARE(jumpMs(a, b), qint64(8 * 3600 * 1000));
}

void TstClockAnchor::productionPathIsSleepAware()
{
    const QByteArray body = readRepo(QStringLiteral("client/capture/ClockAnchor.cpp"));
    QVERIFY(body.contains("monotonicMs"));
    QVERIFY(!body.contains("GetTickCount64"));
    QVERIFY(!body.contains("QElapsedTimer"));
    const QByteArray plat = readRepo(QStringLiteral("client/platform/PlatformServices.cpp"));
    QVERIFY(plat.contains("QueryInterruptTime"));
}

void TstClockAnchor::escapeWorkedExampleIsPlusOneHour()
{
    ClockAnchor a;
    a.bootId = QStringLiteral("boot-a");
    a.monoMs = 51'240'000;
    a.wallMs = 1'791'668'400'000;
    ClockAnchor b;
    b.bootId = QStringLiteral("boot-a");
    b.monoMs = 96'840'000;
    b.wallMs = 1'791'717'600'000;
    QCOMPARE(bootWallMs(a), qint64(1'791'617'160'000));
    QCOMPARE(bootWallMs(b), qint64(1'791'620'760'000));
    QCOMPARE(jumpMs(a, b), qint64(3'600'000));
}

void TstClockAnchor::constantBootWallAcrossTenAnchors()
{
    FakeMonotonicClock clock;
    clock.setBootId(QStringLiteral("boot-a"));
    clock.setMonotonicMs(1'000);
    qint64 wall = 1'791'668'400'000;
    qint64 first = 0;
    for (int i = 0; i < 10; ++i) {
        const ClockAnchor a = sampleAnchor(clock, wall, -180, 0);
        if (i == 0)
            first = bootWallMs(a);
        else
            QCOMPARE(bootWallMs(a), first);
        clock.setMonotonicMs(clock.monotonicMs() + 60'000);
        wall += 60'000;
    }
}

void TstClockAnchor::oneRowPerOpenCaptureAndFix()
{
    Harness h;
    h.cap.scanOnOpen();
    QCOMPARE(anchorCount(h.index), 1);

    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(anchorCount(h.index), 2);

    CaptureCoords c{44.65, -63.57};
    h.location.setCoords(c);
    h.cap.notePositionFix();
    QCOMPARE(anchorCount(h.index), 3);
}

// W5, struck on 2026-09-06 rather than measured. A position fix reaches this
// app through QGeoPositionInfo::timestamp(), which on Android carries the
// Location object's getTime() -- a field the platform fills from the system
// clock. Qt Positioning exposes no raw GNSS clock, so that stamp confirms the
// wall clock against itself and can never corroborate it. No capture path may
// stamp `gnss` on an anchor, and the API surface that carried the value is
// gone, so there is nothing left to pass. Rung A2 (EXIF GPSDateStamp with
// GPSTimeStamp, GPS time by definition) stays the GPS route, and evidence 5b
// rides on A2, never on Qt Positioning.
//
// The old echo guard -- reject a fix whose stamp equals wall_ms to the
// millisecond -- went with it. It was a millisecond-exact equality against a
// field that is a SNAPSHOT of the system clock taken at fix time, so it read
// as corroboration precisely when the copy was a few seconds stale, which is
// the ordinary case. A guard that passes the case it exists to catch is worse
// than no rung at all.
void TstClockAnchor::noCapturePathCanSetGnssTrust()
{
    Harness h;
    CaptureCoords c{44.65, -63.57};
    h.location.setCoords(c);
    h.cap.notePositionFix();
    QCOMPARE(anchorCount(h.index), 1);
    const ClockObservation row = h.index.listClocks().at(0);
    QCOMPARE(row.trustedSource, QStringLiteral("none"));
    QCOMPARE(row.trustedMs, qint64(0));
    QCOMPARE(row.uncertaintyMs, qint64(0));

    // Asserted off the source, not off the comment above. One reader keeps the
    // value, because a row an earlier build already wrote must still rank; a
    // producer ANYWHERE the app links is a regression, so the sweep is the
    // unique homes and both Feature folders, not the capture folder alone.
    const QString allowed = QStringLiteral("client/capture/DayShortlist.cpp");
    QVERIFY2(readRepo(allowed).contains("\"gnss\""),
             "the cited reader must still name the value it is cited for");

    const TreeScan tree = scanTree(kSweepRoots);
    QVERIFY2(tree.unreadable.isEmpty(),
             qPrintable(QStringLiteral("unread, so ungated: ")
                        + tree.unreadable.join(QStringLiteral(", "))));
    for (const QString &root : kSweepRoots) {
        QVERIFY2(tree.countUnder(root) > 0,
                 qPrintable(root + QStringLiteral(" read no file: a root that")
                            + QStringLiteral(" matches nothing passes everything")));
    }
    bool sawAllowed = false;
    for (const auto &file : tree.files) {
        if (file.first == allowed) {
            sawAllowed = true;
            continue;
        }
        QVERIFY2(!file.second.contains("\"gnss\""),
                 qPrintable(file.first + QStringLiteral(" names the struck trusted source")));
        QVERIFY2(!file.second.contains("fixTimestampMs"),
                 qPrintable(file.first + QStringLiteral(" carries a position timestamp seam")));
    }
    QVERIFY2(sawAllowed,
             "the sweep never reached the allowlisted file, so it proved nothing");

    // The two cited seams, by name. An empty read is a MISSING file, and a
    // missing file would satisfy both bans silently, so existence is asserted
    // first: renaming either one has to fail here, not pass quietly.
    const QByteArray seam = readRepo(QStringLiteral("client/capture/CaptureSources.h"));
    QVERIFY2(!seam.isEmpty(), "client/capture/CaptureSources.h is cited and must exist");
    QVERIFY2(!seam.contains("fixTimestampMs"),
             "no seam may carry a position timestamp into the ledger");
    const QByteArray android = readRepo(QStringLiteral("client/capture/QtLocationSource.cpp"));
    QVERIFY2(!android.isEmpty(),
             "client/capture/QtLocationSource.cpp is cited and must exist");
    QVERIFY2(!android.contains("getTime"),
             "the Android build must not read the system-filled fix time");
}

// The SHIPPED state: a build that has recorded no sleep runs R0, R3, R4, R6.
// W4 closed on 2026-09-06 by making the app take the reading itself, so this
// no longer pins a constant - it pins what the recording says on a machine that
// has not slept, which is what a clean install looks like. The reading, the
// floor, and the enabling direction live in tst_sleep_probe.
void TstClockAnchor::windowsJumpRungsUnavailable()
{
#ifdef Q_OS_WIN
    QCOMPARE(clockJumpRungsAvailable(), false);
    const QByteArray body = readRepo(QStringLiteral("client/capture/ClockAnchor.cpp"));
    QVERIFY(body.contains("W4"));
    // And it is an answer, not a constant. A build that went back to a hard
    // false would pass every assertion above and could never open the rungs.
    QVERIFY2(body.contains("sleepObserved(installedSleepEvidence())"),
             "the gate must read the recording, not a literal");
#endif
}

// W4, measured 2026-09-03. Microsoft documents QueryUnbiasedInterruptTime as
// counting "only time that the system is in the working state", so it is the
// one call that would break K39 -- and it is one word away from the correct
// one. It was banned nowhere, and the verify-ui sweep stopped at
// client/capture, which is not where the clock is actually read.
void TstClockAnchor::unbiasedCallIsForbiddenEverywhere()
{
    const QByteArray plat =
        readRepo(QStringLiteral("client/platform/PlatformServices.cpp"));
    QVERIFY(!plat.isEmpty());
    QVERIFY2(!plat.contains("QueryUnbiasedInterruptTime"),
             "unbiased excludes sleep; K39 needs the biased counter");
    QVERIFY2(!plat.contains("QElapsedTimer"), "K39 forbids it for this reading");

    const QByteArray gate = readRepo(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY(!gate.isEmpty());
    QVERIFY2(gate.contains("QueryUnbiasedInterruptTime"),
             "the gate must ban the unbiased call by name");
    QVERIFY2(gate.contains("$monoDirs"),
             "the gate must sweep more than client/capture");
    QVERIFY2(gate.contains("\"platform\""),
             "the gate must reach client/platform, where the clock is read");
}

void TstClockAnchor::stubMonotonicUsesInterruptTime()
{
    IPlatformServices *stub = stubPlatformServices();
    QVERIFY(stub->monotonicMs() >= 0);
    QVERIFY(!stub->bootId().isEmpty());
    QCOMPARE(stub->deviceId(), stubPlatformServices()->deviceId());
}

void TstClockAnchor::fileIndexRoundTripsAnchor()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeMonotonicClock platform;
    platform.setBootId(QStringLiteral("boot-a"));
    platform.setMonotonicMs(51'240'000);
    FileCaptureIndex idx(tmp.path(), platform);
    // A row an earlier build wrote, carrying the struck source. The ledger must
    // still read it back exactly: W5 stops the app producing `gnss`, it does
    // not license rewriting rows that already say it.
    ClockAnchor a = sampleAnchor(platform, 1'791'668'400'000, -180, -180);
    a.trustedMs = 1'791'668'399'750;
    a.trustedSource = QStringLiteral("gnss");
    a.uncertaintyMs = 250;
    QVERIFY(idx.appendClock(clockFromAnchor(a)));
    FileCaptureIndex loaded(tmp.path(), platform);
    const QVector<ClockAnchor> back = anchorsFromClocks(loaded.listClocks());
    QCOMPARE(back.size(), 1);
    QCOMPARE(back.at(0).bootId, QStringLiteral("boot-a"));
    QCOMPARE(back.at(0).monoMs, qint64(51'240'000));
    QCOMPARE(back.at(0).wallMs, qint64(1'791'668'400'000));
    QCOMPARE(back.at(0).trustedSource, QStringLiteral("gnss"));
    QCOMPARE(back.at(0).tzOffsetMin, -180);
    QCOMPARE(back.at(0).shipOffsetMin, std::optional<int>{-180});
}

void TstClockAnchor::coverageControllerAndIndex()
{
    Harness h;
    ClockAnchor bare = sampleAnchor(h.platform, 1'791'668'400'000, -180, std::nullopt);
    QVERIFY(h.index.appendClock(clockFromAnchor(bare)));
    QCOMPARE(anchorsFromClocks(h.index.listClocks()).at(0).shipOffsetMin.has_value(), false);

    h.cap.setSources(&h.media, nullptr, nullptr, &h.storage);
    h.cap.setPlatform(nullptr);
    h.cap.scanOnOpen();
    QVERIFY(anchorCount(h.index) >= 1);
    h.cap.notePositionFix();

    CaptureCoords c{44.65, -63.57};
    h.location.setCoords(c);
    h.cap.setSources(&h.media, nullptr, &h.location, &h.storage);
    h.cap.setPlatform(&h.platform);
    h.cap.notePositionFix();
    h.cap.setSources(&h.media, &h.clock, &h.location, &h.storage);

    QImage img(16, 16, QImage::Format_RGB32);
    img.fill(Qt::red);
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);
    FakeLibraryScanner scanner;
    scanner.live = LibraryAccess::Full;
    LibraryItem vid;
    vid.key = QStringLiteral("v4");
    vid.filename = QStringLiteral("v4.mp4");
    vid.mime = QStringLiteral("video/mp4");
    vid.kind = QStringLiteral("video");
    vid.isVideo = true;
    vid.bytes = QByteArrayLiteral("notmp4");
    vid.thumbnail = jpeg;
    vid.dateTakenMs = QDateTime(QDate(2026, 9, 28), QTime(15, 0), QTimeZone::UTC)
                          .toMSecsSinceEpoch();
    vid.generationAdded = 4;
    scanner.all.append(vid);
    LibraryItem placed;
    placed.key = QStringLiteral("ok");
    placed.filename = QStringLiteral("ok.jpg");
    placed.mime = QStringLiteral("image/jpeg");
    placed.kind = QStringLiteral("photo");
    placed.bytes = jpeg;
    placed.thumbnail = jpeg;
    placed.dateTakenMs = QDateTime(QDate(2026, 9, 28), QTime(15, 0), QTimeZone::UTC)
                             .toMSecsSinceEpoch();
    placed.mtime = QDateTime(QDate(2026, 9, 28), QTime(15, 0), QTimeZone::UTC);
    placed.generationAdded = 1;
    scanner.all.append(placed);
    LibraryItem placedLater = placed;
    placedLater.key = QStringLiteral("ok2");
    placedLater.filename = QStringLiteral("ok2.jpg");
    QImage img2(16, 16, QImage::Format_RGB32);
    img2.fill(Qt::blue);
    QByteArray jpeg2;
    QBuffer buf2(&jpeg2);
    buf2.open(QIODevice::WriteOnly);
    img2.save(&buf2, "JPEG", 92);
    placedLater.bytes = jpeg2;
    placedLater.thumbnail = jpeg2;
    placedLater.dateTakenMs = QDateTime(QDate(2026, 9, 28), QTime(16, 0), QTimeZone::UTC)
                                  .toMSecsSinceEpoch();
    placedLater.generationAdded = 90;
    scanner.all.append(placedLater);
    LibraryItem vid2 = vid;
    vid2.key = QStringLiteral("v5");
    vid2.filename = QStringLiteral("v5.mp4");
    vid2.bytes = QByteArrayLiteral("notmp4b");
    vid2.generationAdded = 5;
    scanner.all.append(vid2);
    ScanState state(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    h.cap.setScanner(&scanner);
    h.cap.setScanState(&state);
    TripWindow trip;
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    for (QDate d = trip.start.addDays(-1); d <= trip.end.addDays(2); d = d.addDays(1)) {
        BinderDay day;
        day.date = d;
        day.id = d.toString(Qt::ISODate);
        day.shipOffsetMin = 0;
        trip.days.append(day);
    }
    h.cap.setTripWindow(trip);
    h.cap.scanOnOpen();
    int needs = 0;
    bool sawChip = false;
    for (const ScanOffer &o : h.cap.rankedOffers()) {
        if (!o.bind.needsDay)
            continue;
        ++needs;
        QVERIFY(!o.shortlist.rung.isEmpty());
        QCOMPARE(o.shortlist.useForNext7, QStringLiteral("Use for the next 7 items"));
        if (!o.shortlist.chips.isEmpty()) {
            QCOMPARE(o.shortlist.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
            sawChip = true;
        }
    }
    QVERIFY(needs >= 1);
    QVERIFY(sawChip);

    CaptureController orphan(nullptr);
    FakeLibraryScanner sc;
    sc.live = LibraryAccess::Full;
    ScanState st(QDir(h.tmp.path()).filePath(QStringLiteral("orphan")));
    orphan.setScanner(&sc);
    orphan.setScanState(&st);
    orphan.scanOnOpen();
    QCOMPARE(orphan.rankedOffers().size(), 0);
}

void TstClockAnchor::processRestartKeepsOsBootId()
{
    const QByteArray plat = readRepo(QStringLiteral("client/platform/PlatformServices.cpp"));
    QVERIFY2(plat.contains("BootIdentifier") || plat.contains("boot_id"),
             "production boot_id is an OS boot session, not a process UUID");
    QVERIFY2(plat.contains("bootIdFromOsQuery"), "failed OS query is fail-closed, not a static UUID");
    IPlatformServices *p = stubPlatformServices();
    const ClockAnchor a = sampleAnchor(*p, 1'000, 0, 0);
    const ClockAnchor b = sampleAnchor(*p, 2'000, 0, 0);
    QCOMPARE(a.bootId, b.bootId);
    QVERIFY(!a.bootId.isEmpty());
}

void TstClockAnchor::failedOsBootQueryIsNotZeroGuid()
{
    const QByteArray plat = readRepo(QStringLiteral("client/platform/PlatformServices.cpp"));
    QVERIFY2(!plat.contains("android-boot"), "constant collides across reboots");
    QVERIFY2(plat.contains("bootIdFromOsQuery"), "NTSTATUS/null must go through fail-closed helper");
    const QString a = bootIdFromOsQuery(false, QUuid());
    const QString b = bootIdFromOsQuery(false, QUuid());
    QVERIFY(a != QStringLiteral("00000000-0000-0000-0000-000000000000"));
    QVERIFY(b != QStringLiteral("00000000-0000-0000-0000-000000000000"));
    QVERIFY(a != QStringLiteral("android-boot"));
    QCOMPARE(a, b);
    const QUuid known(QStringLiteral("12345678-1234-4234-8234-1234567890ab"));
    QCOMPARE(bootIdFromOsQuery(true, known),
             known.toString(QUuid::WithoutBraces));
}

QTEST_MAIN(TstClockAnchor)
#include "tst_clock_anchor.moc"
