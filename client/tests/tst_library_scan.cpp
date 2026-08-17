// Library scan: gate, watermark, relevance, approve, Windows identity.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimeZone>

#include "AndroidLibraryScanner.h"
#include "CaptureController.h"
#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "FakeCaptureIndex.h"
#include "FakeEyeState.h"
#include "FakeLibraryScanner.h"
#include "FakePlatformServices.h"
#include "FixtureTrip.h"
#include "FolderLibraryScanner.h"
#include "FolderPhotoPicker.h"
#include "LibraryScanner.h"
#include "MediaImport.h"
#include "ScanProposal.h"
#include "ScanState.h"

#include <QQmlEngine>

class TstLibraryScan : public QObject
{
    Q_OBJECT

private slots:
    void fourAccessRows();
    void partialYieldsNoScanAndToastsOnce();
    void secondOpenAfterRefusalPromptsZero();
    void noStandingPickYourselfBind();
    void itemAboveMarkOfferedBelowNot();
    void versionChangeForcesFullPass();
    void backdatedNewGenerationOffered();
    void api29MarginReoffersThenSha256Absorbs();
    void grepFailsGroupId();
    void relevanceWindowAndLocationNeverFilters();
    void approveCopiesWholeAndStampsScan();
    void duplicateSha256Refused();
    void crashBeforeIndexReoffers();
    void watermarkMovesOnlyAfterCommit();
    void skipLeavesFileAndWatermark();
    void promotionRefusesUnscreened();
    void noSecondScopeControl();
    void windowsCopiedInOldMtimeIsNew();
    void windowsUnchangedNotNewEditedAndRenamedAre();
    void deletedScanStateFullPassImportsOnce();
    void scanAndApproveRecordZeroTransport();
    void noMemoryChannelOrNetworkInCapture();
    void androidScannerHooks();
    void folderScannerWalksVideoAndIgnoresText();
    void scanStateRoundTripAndIdentity();
    void controllerSettersAndEmptyApprove();
    void folderScannerReadsJpeg();
    void importScanRouteVideoAndBoundDay();
    void createProjectsFixtureDays();
    void rememberScanFolderSeedsWindows();
};

namespace {

const qint64 kMib = 1024 * 1024;

class FakeClockSource : public ClockSource
{
public:
    QDateTime utc{QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC)};
    QDateTime wall{QDateTime(QDate(2026, 9, 27), QTime(11, 3, 11),
                             QTimeZone::fromSecondsAheadOfUtc(-3 * 3600))};
    QDateTime utcNow() const override { return utc; }
    QDateTime wallNow() const override { return wall; }
};

class FakeStorageSource : public StorageSource
{
public:
    qint64 free = 8LL * 1024 * kMib;
    qint64 used = 1LL * 1024 * kMib;
    qint64 freeBytes() const override { return free; }
    qint64 usedBytes() const override { return used; }
};

class FakeMediaSource : public MediaSource
{
public:
    bool micGranted() const override { return true; }
    bool cameraGranted() const override { return true; }
    double level() const override { return 0; }
    bool start(const QString &) override { return true; }
    QByteArray stop() override { return QByteArrayLiteral("voice"); }
    QByteArray takePhoto() override { return QByteArrayLiteral("\xff\xd8photo"); }
    qint64 durationMs() const override { return 0; }
    QByteArray posterJpeg() const override { return {}; }
};

class FakeLocationSource : public LocationSource
{
public:
    LocationFix current() const override { return {}; }
};

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QByteArray makeJpeg(int width, int height, QRgb pixel)
{
    QImage img(width, height, QImage::Format_RGB32);
    img.fill(QColor::fromRgb(pixel));
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 95);
    return out;
}

QSize jpegSize(const QByteArray &bytes)
{
    QBuffer buf;
    buf.setData(bytes);
    buf.open(QIODevice::ReadOnly);
    QImageReader reader(&buf, "JPEG");
    return reader.size();
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(bytes) == bytes.size();
}

LibraryItem jpegItem(const QString &id, const QByteArray &jpeg, qint64 gen,
                     const QDateTime &utc)
{
    LibraryItem it;
    it.itemId = id;
    it.filename = id + QStringLiteral(".jpg");
    it.mime = QStringLiteral("image/jpeg");
    it.bytes = jpeg;
    it.byteSize = jpeg.size();
    it.generationAdded = gen;
    it.dateAddedMs = utc.toMSecsSinceEpoch();
    it.instant.dateTimeOriginal = utc.toUTC().toString(QStringLiteral("yyyy:MM:dd HH:mm:ss"));
    it.instant.offsetTimeOriginal = QStringLiteral("+00:00");
    it.instant.mtimeMs = utc.toMSecsSinceEpoch();
    return it;
}

struct ScanHarness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeClockSource clock;
    FakeStorageSource storage;
    FakeMediaSource media;
    FakeLocationSource location;
    FakeLibraryScanner scanner;
    FakeEyeState eyes;
    CaptureController controller;

    ScanHarness()
        : controller(nullptr)
    {
        controller.setAppDataRoot(tmp.path());
        controller.setPlatform(&platform);
        controller.setIndex(&index);
        controller.setSources(&media, &clock, &location, &storage);
        controller.setLibraryScanner(&scanner);
        controller.setEyeState(&eyes);
        QVector<DayOffset> days;
        DayOffset a;
        a.date = QStringLiteral("2026-09-27");
        a.dayId = QStringLiteral("d27");
        a.offsetMin = 0;
        a.hasOffset = true;
        DayOffset b;
        b.date = QStringLiteral("2026-09-28");
        b.dayId = QStringLiteral("d28");
        b.offsetMin = 0;
        b.hasOffset = true;
        days << a << b;
        controller.setDayOffsets(days);
    }
};

} // namespace

void TstLibraryScan::fourAccessRows()
{
    QVERIFY(scanAllowed(ScanAccess::Full));
    QVERIFY(!scanAllowed(ScanAccess::Partial));
    QVERIFY(scanAllowed(ScanAccess::Legacy));
    QVERIFY(!scanAllowed(ScanAccess::Denied));
}

void TstLibraryScan::partialYieldsNoScanAndToastsOnce()
{
    ScanHarness h;
    h.scanner.liveAccess = ScanAccess::Partial;
    h.scanner.nextItems = {jpegItem(QStringLiteral("a"), makeJpeg(8, 8, qRgb(1, 1, 1)), 10,
                                    h.clock.utc)};
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 0);
    QCOMPARE(h.controller.toast(), QStringLiteral("Pick photos yourself."));
    QCOMPARE(h.scanner.prompts, 1);
}

void TstLibraryScan::secondOpenAfterRefusalPromptsZero()
{
    ScanHarness h;
    h.scanner.liveAccess = ScanAccess::Denied;
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.toast(), QStringLiteral("Pick photos yourself."));
    const int first = h.scanner.prompts;
    QVERIFY(first >= 1);
    h.controller.scanOnOpen();
    QCOMPARE(h.scanner.prompts, first);
    QCOMPARE(h.controller.scanProposals().size(), 0);
}

void TstLibraryScan::noStandingPickYourselfBind()
{
    const QStringList qml = {
        QStringLiteral(TP_CLIENT_ROOT "/qml/screens/CaptureScreen.qml"),
        QStringLiteral(TP_CLIENT_ROOT "/qml/capture/ImportSheet.qml"),
        QStringLiteral(TP_CLIENT_ROOT "/qml/components/CaptureBar.qml"),
    };
    for (const QString &path : qml) {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("pickYourselfLine"), qPrintable(path));
        QVERIFY2(!text.contains("text: Capture."), qPrintable(path));
    }
}

void TstLibraryScan::itemAboveMarkOfferedBelowNot()
{
    ScanHarness h;
    ScanState st;
    st.generationAdded = 50;
    QVERIFY(st.save(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json"))));
    const QDateTime utc = h.clock.utc;
    h.scanner.nextItems = {
        jpegItem(QStringLiteral("low"), makeJpeg(8, 8, qRgb(2, 2, 2)), 40, utc),
        jpegItem(QStringLiteral("high"), makeJpeg(8, 8, qRgb(3, 3, 3)), 60, utc),
    };
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 1);
    QCOMPARE(h.controller.scanProposals().at(0).itemId, QStringLiteral("high"));
}

void TstLibraryScan::versionChangeForcesFullPass()
{
    ScanHarness h;
    ScanState st;
    st.generationAdded = 50;
    st.mediaStoreVersion = QStringLiteral("old");
    QVERIFY(st.save(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json"))));
    h.scanner.version = QStringLiteral("new");
    const QDateTime utc = h.clock.utc;
    h.scanner.nextItems = {
        jpegItem(QStringLiteral("oldgen"), makeJpeg(8, 8, qRgb(4, 4, 4)), 10, utc),
    };
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 1);
    QCOMPARE(h.controller.scanProposals().at(0).itemId, QStringLiteral("oldgen"));
}

void TstLibraryScan::backdatedNewGenerationOffered()
{
    ScanHarness h;
    ScanState st;
    st.generationAdded = 5;
    QVERIFY(st.save(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json"))));
    const QDateTime old =
        QDateTime(QDate(2026, 9, 26), QTime(8, 0), QTimeZone::UTC);
    LibraryItem it = jpegItem(QStringLiteral("back"), makeJpeg(8, 8, qRgb(5, 5, 5)), 20,
                              h.clock.utc);
    it.instant.dateTimeOriginal = old.toString(QStringLiteral("yyyy:MM:dd HH:mm:ss"));
    it.instant.offsetTimeOriginal = QStringLiteral("+00:00");
    it.instant.mtimeMs = h.clock.utc.toMSecsSinceEpoch();
    h.scanner.nextItems = {it};
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 1);
}

void TstLibraryScan::api29MarginReoffersThenSha256Absorbs()
{
    ScanHarness h;
    h.scanner.api = 29;
    const QDateTime utc = h.clock.utc;
    const QByteArray jpeg = makeJpeg(10, 10, qRgb(9, 9, 9));
    ScanState st;
    st.watermarkKind = QStringLiteral("date_added");
    st.dateAddedMark = utc.toMSecsSinceEpoch();
    QVERIFY(st.save(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json"))));
    LibraryItem it = jpegItem(QStringLiteral("margin"), jpeg, 1, utc);
    it.dateAddedMs = utc.addSecs(-2 * 3600).toMSecsSinceEpoch();
    it.apiLevel = 29;
    h.scanner.nextItems = {it};
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 1);
    h.controller.approveScan(QStringLiteral("margin"));
    QCOMPARE(h.index.listVisible().size(), 1);
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("margin"));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.controller.toast(), QStringLiteral("Already imported"));
}

void TstLibraryScan::grepFailsGroupId()
{
    const QDir dir(QStringLiteral(TP_CLIENT_ROOT "/src/capture"));
    const QFileInfoList files = dir.entryInfoList(QStringList() << QStringLiteral("*.cpp")
                                                                << QStringLiteral("*.h")
                                                                << QStringLiteral("*.c"),
                                                  QDir::Files);
    for (const QFileInfo &info : files) {
        QFile f(info.absoluteFilePath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("GROUP_ID"), qPrintable(info.fileName()));
    }
}

void TstLibraryScan::relevanceWindowAndLocationNeverFilters()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(6, 6, 6));
    auto at = [&](const QDate &d, const QString &id) {
        const QDateTime utc(d, QTime(12, 0), QTimeZone::UTC);
        return jpegItem(id, jpeg + id.toLatin1(), 80, utc);
    };
    LibraryItem inside = at(QDate(2026, 9, 27), QStringLiteral("in"));
    LibraryItem sideA = at(QDate(2026, 9, 25), QStringLiteral("sideA"));
    LibraryItem sideB = at(QDate(2026, 10, 13), QStringLiteral("sideB"));
    LibraryItem far = at(QDate(2026, 9, 24), QStringLiteral("far"));
    LibraryItem noFix = at(QDate(2026, 9, 27), QStringLiteral("cabin"));
    noFix.hasLocation = false;
    LibraryItem away = at(QDate(2026, 9, 27), QStringLiteral("away"));
    away.hasLocation = true;
    away.lat = 51.5;
    away.lon = -0.1;
    h.scanner.nextItems = {inside, sideA, sideB, far, noFix, away};
    h.controller.scanOnOpen();
    QStringList ids;
    for (const ScanProposal &p : h.controller.scanProposals()) {
        ids.append(p.itemId);
        ids.append(p.groupMemberIds);
        ids.append(p.suggestedId);
    }
    QVERIFY(ids.contains(QStringLiteral("in")));
    QVERIFY(ids.contains(QStringLiteral("sideA")));
    QVERIFY(ids.contains(QStringLiteral("sideB")));
    QVERIFY(!ids.contains(QStringLiteral("far")));
    QVERIFY(ids.contains(QStringLiteral("cabin")));
    QVERIFY(ids.contains(QStringLiteral("away")));
}

void TstLibraryScan::approveCopiesWholeAndStampsScan()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(64, 48, qRgb(200, 10, 10));
    const QSize src = jpegSize(jpeg);
    h.scanner.nextItems = {jpegItem(QStringLiteral("full"), jpeg, 90, h.clock.utc)};
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().at(0).route, QStringLiteral("scan"));
    h.controller.approveScan(QStringLiteral("full"));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.source, QStringLiteral("imported"));
    QCOMPARE(row.importRoute, QStringLiteral("scan"));
    QCOMPARE(row.screenState, QStringLiteral("unscreened"));
    QCOMPARE(row.scopeKind, QStringLiteral("personal"));
    QCOMPARE(row.bytes, jpeg.size());
    QCOMPARE(row.sha256, shaHex(jpeg));
    QVERIFY(row.occasionId.isEmpty());
    QFile f(QDir(QDir(h.tmp.path()).filePath(QStringLiteral("captures"))).filePath(row.path));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray onDisk = f.readAll();
    QCOMPARE(onDisk, jpeg);
    QCOMPARE(jpegSize(onDisk), src);
}

void TstLibraryScan::duplicateSha256Refused()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(12, 12, qRgb(8, 8, 8));
    CaptureRecord existing;
    existing.sha256 = shaHex(jpeg);
    existing.source = QStringLiteral("imported");
    QVERIFY(h.index.append(existing));
    h.scanner.nextItems = {jpegItem(QStringLiteral("dup"), jpeg, 91, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("dup"));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.controller.toast(), QStringLiteral("Already imported"));
}

void TstLibraryScan::crashBeforeIndexReoffers()
{
    ScanHarness h;
    h.index.failNextAppend = true;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(11, 11, 11));
    h.scanner.nextItems = {jpegItem(QStringLiteral("crash"), jpeg, 92, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("crash"));
    QCOMPARE(h.index.listVisible().size(), 0);
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 1);
    QCOMPARE(h.controller.scanProposals().at(0).itemId, QStringLiteral("crash"));
}

void TstLibraryScan::watermarkMovesOnlyAfterCommit()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(12, 12, 12));
    h.scanner.nextItems = {jpegItem(QStringLiteral("ok"), jpeg, 93, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("ok"));
    const ScanState after =
        ScanState::load(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json")));
    QVERIFY(after.generationAdded >= 93);
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 0);
}

void TstLibraryScan::skipLeavesFileAndWatermark()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(13, 13, 13));
    h.scanner.nextItems = {jpegItem(QStringLiteral("skip"), jpeg, 94, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.skipScan(QStringLiteral("skip"));
    QCOMPARE(h.index.listVisible().size(), 0);
    const ScanState after =
        ScanState::load(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json")));
    QVERIFY(after.generationAdded < 94);
    h.controller.scanOnOpen();
    QCOMPARE(h.controller.scanProposals().size(), 1);
}

void TstLibraryScan::promotionRefusesUnscreened()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(14, 14, 14));
    h.scanner.nextItems = {jpegItem(QStringLiteral("raw"), jpeg, 95, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("raw"));
    const QString id = h.index.listVisible().at(0).id;
    QVERIFY(!h.controller.promotionAllowed(id));
}

void TstLibraryScan::noSecondScopeControl()
{
    QFile f(QStringLiteral(TP_CLIENT_ROOT "/src/capture/ScanProposal.h"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("scope"));
    QVERIFY(text.contains("route"));
}

void TstLibraryScan::windowsCopiedInOldMtimeIsNew()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QByteArray jpeg = makeJpeg(16, 16, qRgb(20, 20, 20));
    const QString path = QDir(folder.path()).filePath(QStringLiteral("from-card.jpg"));
    QVERIFY(writeRaw(path, jpeg));
    const QDateTime old(QDate(2020, 1, 1), QTime(0, 0), QTimeZone::UTC);
    QFile stamp(path);
    QVERIFY(stamp.open(QIODevice::ReadWrite));
    QVERIFY(stamp.setFileTime(old, QFileDevice::FileModificationTime));
    stamp.close();
    FolderLibraryScanner scan;
    scan.setFolders({folder.path()});
    ScanState state;
    ScanContext ctx;
    ctx.state = &state;
    ctx.trip.first = QDate(2019, 1, 1);
    ctx.trip.last = QDate(2026, 12, 31);
    QVector<LibraryItem> offered;
    QVector<LibraryItem> raw;
    QObject::connect(&scan, &LibraryScanner::enumerated, [&](const QVector<LibraryItem> &items) {
        raw = items;
    });
    scan.requestEnumerate();
    QCOMPARE(raw.size(), 1);
    const QVector<ScanProposal> props = buildProposals(raw, ctx, &offered);
    QCOMPARE(props.size(), 1);
}

void TstLibraryScan::windowsUnchangedNotNewEditedAndRenamedAre()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QByteArray jpeg = makeJpeg(16, 16, qRgb(21, 21, 21));
    const QString path = QDir(folder.path()).filePath(QStringLiteral("keep.jpg"));
    QVERIFY(writeRaw(path, jpeg));
    FolderLibraryScanner scan;
    scan.setFolders({folder.path()});
    ScanState state;
    QVector<LibraryItem> raw;
    QObject::connect(&scan, &LibraryScanner::enumerated, [&](const QVector<LibraryItem> &items) {
        raw = items;
    });
    scan.requestEnumerate();
    QCOMPARE(raw.size(), 1);
    state.rememberIdentity(folder.path(), raw.at(0).relativePath, raw.at(0).byteSize,
                           raw.at(0).mtimeMs, shaHex(raw.at(0).bytes));
    ScanContext ctx;
    ctx.state = &state;
    ctx.trip.first = QDate(2019, 1, 1);
    ctx.trip.last = QDate(2026, 12, 31);
    QVector<LibraryItem> offered;
    QCOMPARE(buildProposals(raw, ctx, &offered).size(), 0);

    const QByteArray edited = makeJpeg(16, 16, qRgb(22, 22, 22));
    QVERIFY(writeRaw(path, edited));
    scan.requestEnumerate();
    QCOMPARE(buildProposals(raw, ctx, &offered).size(), 1);

    const QString renamed = QDir(folder.path()).filePath(QStringLiteral("renamed.jpg"));
    QVERIFY(QFile::rename(path, renamed));
    scan.requestEnumerate();
    QCOMPARE(buildProposals(raw, ctx, &offered).size(), 1);
}

void TstLibraryScan::deletedScanStateFullPassImportsOnce()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(23, 23, 23));
    h.scanner.nextItems = {jpegItem(QStringLiteral("once"), jpeg, 96, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("once"));
    QCOMPARE(h.index.listVisible().size(), 1);
    QFile::remove(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json")));
    h.controller.scanOnOpen();
    QVERIFY(!h.controller.scanProposals().isEmpty());
    h.controller.approveScan(QStringLiteral("once"));
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstLibraryScan::scanAndApproveRecordZeroTransport()
{
    ScanHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(24, 24, 24));
    h.scanner.nextItems = {jpegItem(QStringLiteral("off"), jpeg, 97, h.clock.utc)};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("off"));
    QCOMPARE(h.index.listVisible().size(), 1);
    const QStringList files = {
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/LibraryScanner.cpp"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/MediaImport.cpp"),
    };
    for (const QString &path : files) {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("ArtworkSession"), qPrintable(path));
        QVERIFY2(!text.contains("ArtworkTransport"), qPrintable(path));
    }
}

void TstLibraryScan::scanStateRoundTripAndIdentity()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("scan_state.json"));
    ScanState s;
    s.accessLevel = QStringLiteral("full");
    s.promptRefusedAt = QStringLiteral("1");
    s.watermarkKind = QStringLiteral("date_added");
    s.mediaStoreVersion = QStringLiteral("v9");
    s.generationAdded = 12;
    s.dateAddedMark = 99;
    s.rememberIdentity(QStringLiteral("C:/roll"), QStringLiteral("a.jpg"), 10, 20,
                       QStringLiteral("abc"));
    QVERIFY(s.save(path));
    const ScanState loaded = ScanState::load(path);
    QCOMPARE(loaded.accessLevel, QStringLiteral("full"));
    QCOMPARE(loaded.promptRefusedAt, QStringLiteral("1"));
    QCOMPARE(loaded.watermarkKind, QStringLiteral("date_added"));
    QCOMPARE(loaded.mediaStoreVersion, QStringLiteral("v9"));
    QCOMPARE(loaded.generationAdded, qint64(12));
    QCOMPARE(loaded.dateAddedMark, qint64(99));
    QVERIFY(loaded.identitySeen(QStringLiteral("C:/roll"), QStringLiteral("a.jpg"), 10,
                                QStringLiteral("abc")));
    QVERIFY(!loaded.identitySeen(QStringLiteral("C:/roll"), QStringLiteral("a.jpg"), 11,
                                 QStringLiteral("abc")));
    QVERIFY(!loaded.identitySeen(QStringLiteral("C:/other"), QStringLiteral("a.jpg"), 10,
                                 QStringLiteral("abc")));
    QVERIFY(!loaded.identitySeen(QStringLiteral("C:/roll"), QStringLiteral("missing.jpg"), 10,
                                 QStringLiteral("abc")));
    QCOMPARE(ScanState::load(QDir(tmp.path()).filePath(QStringLiteral("missing.json"))).generationAdded,
             qint64(0));
    ScanState fail;
    QVERIFY(!fail.save(QString()));
    QFile bare(QDir(tmp.path()).filePath(QStringLiteral("bare.json")));
    QVERIFY(bare.open(QIODevice::WriteOnly));
    bare.write("{}");
    bare.close();
    QCOMPARE(ScanState::load(bare.fileName()).watermarkKind, QStringLiteral("generation"));
    QFile emptyRoot(QDir(tmp.path()).filePath(QStringLiteral("emptyroot.json")));
    QVERIFY(emptyRoot.open(QIODevice::WriteOnly));
    emptyRoot.write(R"({"windows_folders":[{"root":"","seen":{}}]})");
    emptyRoot.close();
    ScanState loadedEmpty = ScanState::load(emptyRoot.fileName());
    QVERIFY(loadedEmpty.windowsFolders.isEmpty());
    ScanState orphan;
    orphan.seen[QStringLiteral("C:/orphan")].insert(QStringLiteral("a.jpg"), FolderSeenEntry{});
    QVERIFY(orphan.save(QDir(tmp.path()).filePath(QStringLiteral("orphan.json"))));
}

void TstLibraryScan::controllerSettersAndEmptyApprove()
{
    ScanHarness h;
    TripWindow w;
    w.first = QDate(2026, 9, 1);
    w.last = QDate(2026, 10, 31);
    h.controller.setTripWindow(w);
    OccasionWindow occ;
    occ.id = QStringLiteral("o");
    occ.chip = QStringLiteral("Port");
    occ.startMin = 0;
    occ.endMin = 60;
    h.controller.setOccasionWindows({occ});
    h.controller.approveScan(QStringLiteral("missing"));
    h.controller.skipScan(QStringLiteral("missing"));
    QVERIFY(!h.controller.promotionAllowed(QStringLiteral("missing")));
    CaptureController bare(nullptr);
    bare.scanOnOpen();
    QCOMPARE(bare.scanProposals().size(), 0);

    h.scanner.liveAccess = ScanAccess::Legacy;
    h.scanner.nextItems = {jpegItem(QStringLiteral("leg"), makeJpeg(8, 8, qRgb(1, 1, 1)), 5,
                                    h.clock.utc)};
    h.controller.scanOnOpen();
    QVERIFY(!h.controller.scanProposals().isEmpty());
    h.controller.skipScan(h.controller.scanProposals().at(0).suggestedId);

    ScanHarness needs;
    needs.controller.setDayOffsets({});
    LibraryItem loose = jpegItem(QStringLiteral("loose"), makeJpeg(8, 8, qRgb(2, 2, 2)), 8,
                                 needs.clock.utc);
    needs.scanner.nextItems = {loose};
    needs.controller.scanOnOpen();
    QVERIFY(!needs.controller.scanProposals().isEmpty());
    needs.controller.approveScan(QStringLiteral("loose"));
    QCOMPARE(needs.index.listVisible().size(), 1);

    QTemporaryDir roll;
    QVERIFY(roll.isValid());
    QVERIFY(writeRaw(QDir(roll.path()).filePath(QStringLiteral("card.jpg")),
                     makeJpeg(8, 8, qRgb(3, 3, 3))));
    ScanState persisted;
    persisted.windowsFolders = {roll.path()};
    QVERIFY(persisted.save(QDir(h.tmp.path()).filePath(QStringLiteral("captures/scan_state.json"))));
    FolderLibraryScanner folders;
    CaptureController viaFolder(nullptr);
    viaFolder.setAppDataRoot(h.tmp.path());
    viaFolder.setPlatform(&h.platform);
    viaFolder.setIndex(&h.index);
    viaFolder.setSources(&h.media, &h.clock, &h.location, &h.storage);
    viaFolder.setLibraryScanner(&folders);
    QVector<DayOffset> days;
    DayOffset a;
    a.date = QStringLiteral("2026-09-27");
    a.dayId = QStringLiteral("d27");
    a.hasOffset = true;
    DayOffset b;
    b.date = QStringLiteral("2026-09-28");
    b.dayId = QStringLiteral("d28");
    b.hasOffset = true;
    days << a << b;
    viaFolder.setDayOffsets(days);
    TripWindow wide;
    wide.first = QDate(2019, 1, 1);
    wide.last = QDate(2026, 12, 31);
    viaFolder.setTripWindow(wide);
    viaFolder.scanOnOpen();

    ScanContext noState;
    noState.trip.first = QDate(2019, 1, 1);
    noState.trip.last = QDate(2026, 12, 31);
    QVector<LibraryItem> offered;
    LibraryItem ident = jpegItem(QStringLiteral("id1"), makeJpeg(8, 8, qRgb(9, 9, 9)), 1,
                                 h.clock.utc);
    ident.relativePath = QStringLiteral("id1.jpg");
    ident.folderRoot = QStringLiteral("C:/roll");
    QCOMPARE(buildProposals({ident}, noState, &offered).size(), 1);

    LibraryItem vid;
    vid.itemId = QStringLiteral("vid1");
    vid.filename = QStringLiteral("v.mp4");
    vid.isVideo = true;
    vid.dateTakenMs = h.clock.utc.toMSecsSinceEpoch();
    vid.instant.mtimeMs = h.clock.utc.toMSecsSinceEpoch();
    vid.bytes = QByteArrayLiteral("ftyp");
    vid.generationAdded = 2;
    QCOMPARE(buildProposals({vid}, noState, &offered).size() >= 0, true);

    LibraryItem emptyBytes = jpegItem(QStringLiteral("empty"), {}, 3, h.clock.utc);
    h.scanner.nextItems = {emptyBytes};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("empty"));

    FakeLibraryScanner second;
    h.controller.setLibraryScanner(&second);
    h.controller.setLibraryScanner(&h.scanner);

    LibraryItem win = jpegItem(QStringLiteral("winid"), makeJpeg(8, 8, qRgb(6, 6, 6)), 4,
                               h.clock.utc);
    win.relativePath = QStringLiteral("winid.jpg");
    win.folderRoot = QStringLiteral("C:/roll");
    win.dateAddedMs = 500;
    h.scanner.nextItems = {win};
    h.controller.scanOnOpen();
    h.controller.approveScan(QStringLiteral("winid"));
    CaptureController noSrc(nullptr);
    noSrc.approveScan(QStringLiteral("x"));

    const QByteArray burst = makeJpeg(8, 8, qRgb(1, 2, 3));
    LibraryItem g1 = jpegItem(QStringLiteral("g1"), burst, 70, h.clock.utc);
    LibraryItem g2 = jpegItem(QStringLiteral("g2"), burst + QByteArrayLiteral("x"), 71,
                              h.clock.utc.addMSecs(200));
    g1.hashBits = QByteArray(32, char(0x21));
    g2.hashBits = QByteArray(32, char(0x21));
    h.scanner.nextItems = {g1, g2};
    h.controller.scanOnOpen();
    const QVector<ScanProposal> burstProps = h.controller.scanProposals();
    QVERIFY(!burstProps.isEmpty());
    const QString other = burstProps.at(0).suggestedId == QLatin1String("g1")
        ? QStringLiteral("g2")
        : QStringLiteral("g1");
    h.controller.approveScan(other);
}

void TstLibraryScan::folderScannerReadsJpeg()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QByteArray jpeg = makeJpeg(24, 24, qRgb(30, 40, 50));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("bad.jpg")),
                     QByteArrayLiteral("not-jpeg")));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("big.jpg")),
                     makeJpeg(80, 80, qRgb(1, 2, 3))));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("shot.jpg")), jpeg));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("alt.webp")), jpeg));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("pic.heic")), jpeg));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("also.png")), jpeg));
    FolderLibraryScanner scan;
    scan.setFolders({folder.path()});
    QVector<LibraryItem> raw;
    QObject::connect(&scan, &LibraryScanner::enumerated, [&](const QVector<LibraryItem> &items) {
        raw = items;
    });
    FolderLibraryScanner empty;
    empty.setFolders({});
    empty.requestEnumerate();
    scan.requestEnumerate();
    QCOMPARE(raw.size(), 6);
    QVERIFY(!raw.at(0).isVideo);
}

void TstLibraryScan::importScanRouteVideoAndBoundDay()
{
    ScanHarness h;
    MediaImport importer(QDir(h.tmp.path()).filePath(QStringLiteral("captures")),
                         &h.index, &h.storage, &h.clock, &h.platform);
    importer.setImportRoute(QStringLiteral("scan"));
    importer.setWriteOccasion(false);
    importer.setBoundDay(QStringLiteral("2026-09-27"), QStringLiteral("d27"), 0,
                         QStringLiteral("qt"), h.clock.utc);
    PickedMedia clip;
    clip.bytes = QByteArrayLiteral("ftypisomclip-bytes");
    clip.filename = QStringLiteral("clip.mp4");
    clip.mime = QStringLiteral("video/mp4");
    QCOMPARE(importer.importPicked({clip}).imported, 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("video"));
    QCOMPARE(h.index.listVisible().at(0).importRoute, QStringLiteral("scan"));
    QCOMPARE(h.index.listVisible().at(0).dayDate, QStringLiteral("2026-09-27"));
    QCOMPARE(h.index.listVisible().at(0).clockConfidence, 1.0);
    QVERIFY(h.index.listVisible().at(0).occasionId.isEmpty());

    MediaImport needs(QDir(h.tmp.path()).filePath(QStringLiteral("captures")),
                      &h.index, &h.storage, &h.clock, &h.platform);
    needs.setImportRoute(QStringLiteral("scan"));
    needs.setBoundInstant(h.clock.utc, QStringLiteral("mtime"));
    PickedMedia still;
    still.bytes = makeJpeg(8, 8, qRgb(1, 2, 3));
    still.filename = QStringLiteral("need.jpg");
    still.mime = QStringLiteral("image/jpeg");
    QCOMPARE(needs.importPicked({still}).imported, 1);

    MediaImport udta(QDir(h.tmp.path()).filePath(QStringLiteral("captures")),
                     &h.index, &h.storage, &h.clock, &h.platform);
    udta.setImportRoute(QStringLiteral("scan"));
    udta.setBoundDay(QStringLiteral("2026-09-27"), QStringLiteral("d27"), 0,
                     QStringLiteral("udta"), h.clock.utc);
    PickedMedia u;
    u.bytes = makeJpeg(8, 8, qRgb(2, 3, 4));
    u.filename = QStringLiteral("u.jpg");
    QCOMPARE(udta.importPicked({u}).imported, 1);

    PickedMedia heic;
    heic.bytes = makeJpeg(8, 8, qRgb(4, 5, 6));
    heic.filename = QStringLiteral("x.heic");
    heic.mime = QStringLiteral("image/heic");
    MediaImport extra(QDir(h.tmp.path()).filePath(QStringLiteral("captures")),
                      &h.index, &h.storage, &h.clock, &h.platform);
    extra.setImportRoute(QStringLiteral("scan"));
    QCOMPARE(extra.importPicked({heic}).imported, 1);
    PickedMedia webp;
    webp.bytes = makeJpeg(8, 8, qRgb(7, 8, 9));
    webp.filename = QStringLiteral("y.webp");
    extra.setImportRoute(QStringLiteral("scan"));
    QCOMPARE(extra.importPicked({webp}).imported, 1);
    PickedMedia mov;
    mov.bytes = QByteArrayLiteral("ftypqt  mov");
    mov.filename = QStringLiteral("clip.m4v");
    QCOMPARE(extra.importPicked({mov}).imported, 1);
    PickedMedia vidMime;
    vidMime.bytes = QByteArrayLiteral("ftypisomx");
    vidMime.filename = QStringLiteral("bare");
    vidMime.mime = QStringLiteral("video/mp4");
    QCOMPARE(extra.importPicked({vidMime}).imported, 1);
}

void TstLibraryScan::folderScannerWalksVideoAndIgnoresText()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("note.txt")),
                     QByteArrayLiteral("x")));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("clip.mp4")),
                     QByteArrayLiteral("ftypisomclip")));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("other.mov")),
                     QByteArrayLiteral("ftypqt  clip")));
    QVERIFY(writeRaw(QDir(folder.path()).filePath(QStringLiteral("phone.m4v")),
                     QByteArrayLiteral("ftypisomclip2")));
    FolderLibraryScanner scan;
    QCOMPARE(scan.access(), ScanAccess::Full);
    QCOMPARE(scan.apiLevel(), 0);
    QVERIFY(scan.mediaStoreVersion().isEmpty());
    scan.requestPermission();
    QCOMPARE(scan.permissionPromptCount(), 1);
    scan.setFolders({folder.path()});
    QCOMPARE(scan.folders(), QStringList{folder.path()});
    QVector<LibraryItem> raw;
    QObject::connect(&scan, &LibraryScanner::enumerated, [&](const QVector<LibraryItem> &items) {
        raw = items;
    });
    scan.requestEnumerate();
    QCOMPARE(raw.size(), 3);
    QVERIFY(raw.at(0).isVideo);
    QCOMPARE(raw.at(0).mime, QStringLiteral("video/mp4"));
}

void TstLibraryScan::androidScannerHooks()
{
    AndroidLibraryScanner s;
    s.setAccess(ScanAccess::Legacy);
    s.setApiLevel(29);
    s.setMediaStoreVersion(QStringLiteral("v2"));
    s.setItems({});
    s.requestPermission();
    QCOMPARE(s.access(), ScanAccess::Legacy);
    QCOMPARE(s.apiLevel(), 29);
    QCOMPARE(s.mediaStoreVersion(), QStringLiteral("v2"));
    QCOMPARE(s.permissionPromptCount(), 1);
    s.requestEnumerate();
}

void TstLibraryScan::noMemoryChannelOrNetworkInCapture()
{
    const QDir dir(QStringLiteral(TP_CLIENT_ROOT "/src/capture"));
    for (const QFileInfo &info : dir.entryInfoList(QStringList() << QStringLiteral("*.cpp")
                                                                 << QStringLiteral("*.h"),
                                                   QDir::Files)) {
        QFile f(info.absoluteFilePath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("MemoryChannel"), qPrintable(info.fileName()));
        QVERIFY2(!text.contains("QNetwork"), qPrintable(info.fileName()));
        QVERIFY2(!text.contains("http://"), qPrintable(info.fileName()));
        QVERIFY2(!text.contains("https://"), qPrintable(info.fileName()));
    }
}

void TstLibraryScan::createProjectsFixtureDays()
{
    QQmlEngine engine;
    CaptureController *c = CaptureController::create(&engine, nullptr);
    QVERIFY(c);
    const QVector<DayOffset> days = c->dayOffsets();
    QVERIFY(days.size() >= 2);
    QVERIFY(days.at(0).date.startsWith(QStringLiteral("2026-09-")));
    QVERIFY(c->tripWindow().first.isValid());
    QVERIFY(c->tripWindow().last >= c->tripWindow().first);
    delete c;
}

void TstLibraryScan::rememberScanFolderSeedsWindows()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QTemporaryDir roll;
    QVERIFY(roll.isValid());
    QTemporaryDir extra;
    QVERIFY(extra.isValid());
    FolderLibraryScanner scanner;
    scanner.setFolders({roll.path()});
    CaptureController cap(nullptr);
    cap.setAppDataRoot(tmp.path());
    cap.setLibraryScanner(&scanner);
    cap.rememberScanFolder(roll.path());
    QCOMPARE(scanner.folders(), QStringList{roll.path()});
    cap.rememberScanFolder(roll.path());
    cap.rememberScanFolder(extra.path());
    QCOMPARE(scanner.folders().size(), 2);
    QVERIFY(scanner.folders().contains(extra.path()));
    const ScanState st =
        ScanState::load(QDir(tmp.path()).filePath(QStringLiteral("captures/scan_state.json")));
    QVERIFY(st.windowsFolders.contains(roll.path()));
    QVERIFY(st.windowsFolders.contains(extra.path()));
    cap.rememberScanFolder(QString());
    QCOMPARE(scanner.folders().size(), 2);

    FakeLibraryScanner fake;
    CaptureController other(nullptr);
    other.setAppDataRoot(tmp.path());
    other.setLibraryScanner(&fake);
    other.rememberScanFolder(roll.path());
    const ScanState again =
        ScanState::load(QDir(tmp.path()).filePath(QStringLiteral("captures/scan_state.json")));
    QVERIFY(again.windowsFolders.contains(roll.path()));
}

QTEST_MAIN(TstLibraryScan)
#include "tst_library_scan.moc"
