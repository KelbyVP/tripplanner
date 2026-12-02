// Brief 15 PR 9. Access gate, watermark, relevance, approval, Windows identity.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QHash>
#include <QFileInfo>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimeZone>

#include "JsonFileStore.h"
#include "capture/AndroidLibraryScanner.h"
#include "capture/CaptureController.h"
#include "capture/CaptureSources.h"
#include "support/FakeCaptureSources.h"
#include "capture/EyeState.h"
#include "capture/FolderLibraryScanner.h"
#include "capture/LibraryScanner.h"
#include "capture/ThumbnailSpec.h"
#include "capture/MediaInstant.h"
#include "capture/MediaImport.h"
#include "capture/ScanState.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeEyeClassifier.h"
#include "fake/FakeFaceBackend.h"
#include "fake/FakeLibraryScanner.h"
#include "fake/FakePlatformServices.h"

namespace {

QByteArray jpegFill(const QColor &color, int w, int h, const QByteArray &salt = {})
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(color);
    if (!salt.isEmpty())
        img.setPixel(0, 0, uint(qHash(salt)));
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);
    return bytes;
}

void put16le(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
}

void put32le(QByteArray &out, quint32 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 24) & 0xFF));
}

void put16be(QByteArray &out, quint16 v)
{
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

void put32be(QByteArray &out, quint32 v)
{
    out.append(char((v >> 24) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

QByteArray box(const char *type, const QByteArray &payload)
{
    QByteArray out;
    put32be(out, quint32(8 + payload.size()));
    out.append(type, 4);
    out.append(payload);
    return out;
}

QByteArray mvhd(quint32 creation1904)
{
    QByteArray body;
    body.append(char(0));
    body.append(char(0));
    body.append(char(0));
    body.append(char(0));
    put32be(body, creation1904);
    put32be(body, creation1904);
    put32be(body, 1000);
    put32be(body, 1000);
    return box("mvhd", body);
}

const quint32 kUnixTo1904 = 2082844800u;

QByteArray mp4WithMvhd(const QDateTime &utc)
{
    const quint32 creation = quint32(utc.toSecsSinceEpoch() + kUnixTo1904);
    return box("ftyp", QByteArray("isomisom")) + box("moov", mvhd(creation));
}

QByteArray jpegExif(const QString &dateTimeOriginal, const QString &offset)
{
    QByteArray dtBytes = dateTimeOriginal.toUtf8();
    if (!dtBytes.isEmpty() && dtBytes.size() < 20)
        dtBytes.append('\0');
    QByteArray offBytes = offset.toUtf8();
    if (!offBytes.isEmpty())
        offBytes.append('\0');
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 12 + 4;
    const quint32 exifIfd = ifd0 + ifd0Size;
    int exifCount = 0;
    if (!dtBytes.isEmpty())
        ++exifCount;
    if (!offBytes.isEmpty())
        ++exifCount;
    const quint32 exifIfdSize = 2 + quint32(exifCount) * 12 + 4;
    const quint32 dtOff = exifIfd + exifIfdSize;
    const quint32 offOff = dtOff + quint32(dtBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 1);
    put16le(tiff, 0x8769);
    put16le(tiff, 4);
    put32le(tiff, 1);
    put32le(tiff, exifIfd);
    put32le(tiff, 0);
    put16le(tiff, quint16(exifCount));
    if (!dtBytes.isEmpty()) {
        put16le(tiff, 0x9003);
        put16le(tiff, 2);
        put32le(tiff, quint32(dtBytes.size()));
        put32le(tiff, dtOff);
    }
    if (!offBytes.isEmpty()) {
        put16le(tiff, 0x9011);
        put16le(tiff, 2);
        put32le(tiff, quint32(offBytes.size()));
        put32le(tiff, offOff);
    }
    put32le(tiff, 0);
    tiff.append(dtBytes);
    tiff.append(offBytes);

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);

    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    put16be(jpeg, quint16(payload.size() + 2));
    jpeg.append(payload);
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

LibraryItem photoItem(const QString &key, qint64 generation, const QDateTime &mtime,
                      const QByteArray &bytes)
{
    LibraryItem item;
    item.key = key;
    item.filename = key + QStringLiteral(".jpg");
    item.mime = QStringLiteral("image/jpeg");
    item.kind = QStringLiteral("photo");
    item.bytes = bytes;
    item.thumbnail = bytes;
    item.bytesSize = bytes.size();
    item.generationAdded = generation;
    item.dateAddedMs = mtime.toMSecsSinceEpoch();
    item.mtime = mtime;
    item.relativePath = item.filename;
    return item;
}

TripWindow trip()
{
    TripWindow w;
    w.start = QDate(2026, 9, 26);
    w.end = QDate(2026, 10, 12);
    for (QDate d = w.start.addDays(-1); d <= w.end.addDays(2); d = d.addDays(1)) {
        BinderDay day;
        day.date = d;
        day.id = d.toString(Qt::ISODate);
        day.shipOffsetMin = 0;
        w.days.append(day);
    }
    return w;
}

QDateTime utc(int month, int day, int h = 15)
{
    return QDateTime(QDate(2026, month, day), QTime(h, 0, 0), QTimeZone::UTC);
}

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeClockSource clock;
    FakeStorageSource storage;
    FakeLibraryScanner scanner;
    ScanState state;
    LibraryScan scan;
    CaptureController cap{nullptr};

    Harness()
        : state(QDir(tmp.path()).filePath(QStringLiteral("captures")))
    {
        const QString root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        index.root = root;
        scan.setScanner(&scanner);
        scan.setState(&state);
        scan.setIndex(&index);
        scan.setMediaRoot(root);
        scan.setPlatform(&platform);
        scan.setStorage(&storage);
        scan.setClock(&clock);
        scan.setTrip(trip());

        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(root);
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
    }
    FakeMediaSource media;
    FakeLocationSource location;
};

bool stampFile(const QString &path, const QDateTime &when)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite))
        return false;
    const bool ok = file.setFileTime(when, QFileDevice::FileModificationTime);
    file.close();
    return ok;
}

} // namespace

class TstLibraryScan : public QObject
{
    Q_OBJECT

private slots:
    void fourAccessRows();
    void partialYieldsNoScanAndOneLine();
    void secondOpenAfterRefusalPromptsZero();
    void watermarkAboveOfferedBelowNot();
    void versionChangeFullPass();
    void versionChangePersistsWithoutApprove();
    void backdatedNewGenerationOffered();
    void purgedRowBelowTheHighWaterForcesAFullPass();
    void monotonicAppendKeepsTheCursor();
    void theHighWaterMarkPersistsAcrossRuns();
    void anEmptyLibraryDoesNotVoidTheCursor();
    void theSecondPassAfterAPurgeStillSeesTheLibrary();
    void aZeroLiveMaximumDoesNotRetireTheGuard();
    void api29VersionChangeLeavesTheGenerationMarkAlone();
    void theBriefStatesBothGuards();
    void api29MarginReoffersAbsorbedBySha();
    void api29DateAddedMarkAdvancesOnApprove();
    void folderThumbnailNotFullDecode();
    void folderEnumerateMetadataNotFullBytes();
    void folderExifDateTakenBeatsLyingMtime();
    void folderMvhdDateTakenBeatsLyingMtime();
    void folderVideoWithoutBoxesBindsV5Mtime();
    void folderMimeNotHardcodedJpeg();
    void approveHollowFolderItemLoadsBytes();
    void approveHollowFakeStillEmpty();
    void hollowEnumerateDoesNotLoadBytesUntilApprove();
    void folderLoadBytesErrorsAndHits();
    void defaultLoadBytesReadsEnumerate();
    void emptyShaWatermarkComparesSizeOnly();
    void approvedVideoIsKindVideo();
    void needsADayDoesNotStoreOffsetZero();
    void grepFailsGroupId();
    void relevanceWindow();
    void noLocationKept();
    void outOfTripLocationKept();
    void approveCopiesWholeAndPinsDimensions();
    void duplicateSha256Refused();
    void crashBeforeIndexReoffers();
    void watermarkAdvancesOnlyAfterCommit();
    void windowsUnseenTupleIsNew();
    void windowsUnchangedNotNew();
    void windowsEditedHashIsNew();
    void windowsRenamedIsNew();
    void deletedScanStateFullPassNoDoubleImport();
    void importedRowIsUnscreenedAndPersonal();
    void scanDoesNotScreenOrOfferSecondScope();
    void scanDoesNotInvokeTransport();
    void folderAndAndroidScannersExist();
    void androidScannerDeniedOnDesktopAndEnumeratesMediaStore();
    void scanOnOpenToastsOnCapture();
    void androidDeniedFallsBackToPicker();
    void rankFillsShortlistOnEveryNeedsDayOffer();
    void theEyeStageReadsTheFrameNotTheThumbnail();
    void aLoneFrameNeverPaysForTheEyeStage();
    void theEyeStageOpensTheFrameEnumerateLeftEmpty();
    void coverageEdges();
    void promptRefusalStampsTheClockNotEpoch();
};

void TstLibraryScan::fourAccessRows()
{
    QCOMPARE(resolveLibraryAccess(true, true, false, false), LibraryAccess::Full);
    QCOMPARE(resolveLibraryAccess(false, false, true, false), LibraryAccess::Partial);
    QCOMPARE(resolveLibraryAccess(false, false, false, true), LibraryAccess::Legacy);
    QCOMPARE(resolveLibraryAccess(false, false, false, false), LibraryAccess::Denied);
    QCOMPARE(resolveLibraryAccess(true, true, true, true), LibraryAccess::Full);
}

void TstLibraryScan::partialYieldsNoScanAndOneLine()
{
    Harness h;
    h.scanner.live = LibraryAccess::Partial;
    h.scanner.all.append(photoItem(QStringLiteral("p"), 10, utc(9, 28), jpegFill(Qt::red, 16, 16)));
    const ScanGateResult gate = h.scan.open();
    QCOMPARE(gate.access, LibraryAccess::Partial);
    QCOMPARE(gate.outcome, ScanOutcome::FallbackPicker);
    QVERIFY(gate.toast);
    QCOMPARE(h.scan.toast(), QStringLiteral("Pick photos yourself."));
    QVERIFY(h.scan.offers().isEmpty());
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstLibraryScan::secondOpenAfterRefusalPromptsZero()
{
    Harness h;
    h.scanner.live = LibraryAccess::Denied;
    h.scan.open();
    QCOMPARE(h.scanner.promptCount(), 1);
    h.scanner.resetPrompts();
    const ScanGateResult again = h.scan.open();
    QCOMPARE(h.scanner.promptCount(), 0);
    QCOMPARE(again.outcome, ScanOutcome::FallbackPicker);
    QVERIFY(!again.toast);
}

void TstLibraryScan::watermarkAboveOfferedBelowNot()
{
    Harness h;
    h.state.setGenerationAdded(10);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.all.append(photoItem(QStringLiteral("old"), 9, utc(9, 28), jpegFill(Qt::red, 16, 16, "old")));
    h.scanner.all.append(photoItem(QStringLiteral("new"), 11, utc(9, 28), jpegFill(Qt::blue, 16, 16, "new")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(h.scan.offers().at(0).key, QStringLiteral("new"));
}

void TstLibraryScan::versionChangeFullPass()
{
    Harness h;
    h.state.setGenerationAdded(50);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v2");
    h.scanner.all.append(photoItem(QStringLiteral("old"), 1, utc(9, 28), jpegFill(Qt::red, 16, 16, "old")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
}

// The version is written at the end of the pass, so the void fires once. That is only a repair if
// the mark it voided goes with it: generation numbers are meaningful inside one version, so a mark
// carried across a version change is a number about a counter that no longer exists, and the pass
// after the change would hide the library behind it. Re-baselining is not advancing -- K38's rule
// that only an approval advances this watermark is pinned by monotonicAppendKeepsTheCursor.
void TstLibraryScan::versionChangePersistsWithoutApprove()
{
    Harness h;
    h.state.setGenerationAdded(50);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v2");
    h.scanner.all.append(photoItem(QStringLiteral("old"), 1, utc(9, 28), jpegFill(Qt::red, 16, 16, "old")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(h.state.generationAdded(), 0);
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.mediaStoreVersion(), QStringLiteral("v2"));
    QCOMPARE(disk.generationAdded(), 0);
    // The second pass is the one that used to go silent: the row is still below the old mark.
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
}

void TstLibraryScan::backdatedNewGenerationOffered()
{
    Harness h;
    h.state.setGenerationAdded(10);
    QVERIFY(h.state.save());
    LibraryItem item = photoItem(QStringLiteral("back"), 12, utc(9, 26), jpegFill(Qt::red, 16, 16, "back"));
    item.dateTakenMs = utc(9, 26).toMSecsSinceEpoch();
    h.scanner.all.append(item);
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
}

// W3, decided 2026-09-06 without a device. A Google Photos purge deletes and re-inserts
// library rows. If that reset the generation counter without moving MediaStore.getVersion(),
// every re-inserted row would sit below the import watermark and be skipped in silence.
void TstLibraryScan::purgedRowBelowTheHighWaterForcesAFullPass()
{
    Harness h;
    h.state.setGenerationAdded(50);
    h.state.setGenerationSeen(100);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v1");
    h.scanner.all.append(photoItem(QStringLiteral("reinserted"), 7, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "re")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(h.scan.offers().at(0).key, QStringLiteral("reinserted"));
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.generationSeen(), qint64(7));
}

// The other half of the same guard: an ordinary append leaves the cursor alone, so a row the
// traveler declined at gen 20 stays declined instead of coming back on every open.
void TstLibraryScan::monotonicAppendKeepsTheCursor()
{
    Harness h;
    h.state.setGenerationAdded(50);
    h.state.setGenerationSeen(100);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v1");
    h.scanner.all.append(photoItem(QStringLiteral("declined"), 20, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "declined")));
    h.scanner.all.append(photoItem(QStringLiteral("fresh"), 101, utc(9, 28),
                                   jpegFill(Qt::blue, 16, 16, "fresh")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(h.scan.offers().at(0).key, QStringLiteral("fresh"));
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.generationSeen(), qint64(101));
    // K38, and the guard against the re-baseline over-firing: a pass that does not void the
    // cursor leaves the import watermark exactly where the last approval put it.
    QCOMPARE(disk.generationAdded(), qint64(50));
}

void TstLibraryScan::theHighWaterMarkPersistsAcrossRuns()
{
    Harness h;
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.all.append(photoItem(QStringLiteral("a"), 12, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "a")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.state.generationSeen(), qint64(12));
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.generationSeen(), qint64(12));
    // K38: a scan approves nothing, so the import watermark stays where it was.
    QCOMPARE(disk.generationAdded(), qint64(0));
}

void TstLibraryScan::anEmptyLibraryDoesNotVoidTheCursor()
{
    GenerationCursorInput in;
    in.liveVersion = QStringLiteral("v1");
    in.storedVersion = QStringLiteral("v1");
    in.generationPlatform = true;
    in.seenHighWater = 100;
    in.liveMax = 0;
    in.sawRows = false;
    QVERIFY(!generationCursorVoid(in));
    in.sawRows = true;
    QVERIFY(generationCursorVoid(in));
    in.liveMax = 100;
    QVERIFY(!generationCursorVoid(in));
    in.liveMax = 0;
    in.generationPlatform = false;
    QVERIFY(!generationCursorVoid(in));
    in.seenHighWater = 0;
    in.generationPlatform = true;
    QVERIFY(!generationCursorVoid(in));
    in.storedVersion.clear();
    in.liveVersion = QStringLiteral("v2");
    QVERIFY(!generationCursorVoid(in));
    in.storedVersion = QStringLiteral("v1");
    QVERIFY(generationCursorVoid(in));

    Harness h;
    h.state.setGenerationSeen(100);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 0);
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.generationSeen(), qint64(100));
}

// The guard closes the hole only if it closes it for good. `generation_added` counts on the very
// counter the purge reset, so a void pass that re-baselines only `generation_seen` leaves the
// import watermark standing at a number the new counter will not reach for as many inserts as the
// old one took. The pass after the purge then hides the whole library again, in silence -- which
// is the failure W3 named, deferred by exactly one pass.
void TstLibraryScan::theSecondPassAfterAPurgeStillSeesTheLibrary()
{
    Harness h;
    h.state.setGenerationAdded(50);
    h.state.setGenerationSeen(100);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v1");
    h.scanner.all.append(photoItem(QStringLiteral("reinserted"), 7, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "re")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    // Second open on the same device store. The purge is over, the counter is running again from
    // its new base, and the traveler has taken one more photograph.
    h.scanner.all.append(photoItem(QStringLiteral("after"), 8, utc(9, 29),
                                   jpegFill(Qt::blue, 16, 16, "after")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QStringList keys;
    for (const ScanOffer &offer : h.scan.offers())
        keys.append(offer.key);
    QVERIFY2(keys.contains(QStringLiteral("after")),
             qPrintable(QStringLiteral("second pass offered: ") + keys.join(QLatin1Char(','))));
    ScanState afterVoid(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(afterVoid.load());
    // A mark on a counter that no longer exists is not a mark. K38 is untouched: an approval is
    // still the only thing that *advances* this watermark, and neither pass approved anything.
    QCOMPARE(afterVoid.generationAdded(), qint64(0));
}

// A library whose highest generation reads zero is a counter that says nothing, not a counter that
// fell. Lowering the mark to zero would leave `seenHighWater <= 0`, which disarms guard two
// permanently -- the silent retirement the rule says cannot happen.
void TstLibraryScan::aZeroLiveMaximumDoesNotRetireTheGuard()
{
    Harness h;
    h.state.setGenerationSeen(100);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v1");
    h.scanner.all.append(photoItem(QStringLiteral("nogen"), 0, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "nogen")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.generationSeen(), qint64(100));
}

// Below API 30 the cursor is `date_added_mark`; `generation_added` belongs to a cursor this
// platform does not run. Zeroing it there would destroy a mark that becomes meaningful again the
// moment the device is upgraded past API 30 -- and the void it would be answering said nothing
// about a counter this pass never read.
void TstLibraryScan::api29VersionChangeLeavesTheGenerationMarkAlone()
{
    Harness h;
    h.scanner.api = 29;
    h.state.setGenerationAdded(50);
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    QVERIFY(h.state.save());
    h.scanner.version = QStringLiteral("v2");
    h.scanner.all.append(photoItem(QStringLiteral("legacy"), 1, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "legacy")));
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.generationAdded(), qint64(50));
}

// The lesson of the artwork/caption twinning and of the model-tier table: a rule that lives only
// in prose drifts out of the code in silence. Section 2 states two guards, so it must keep
// stating two.
void TstLibraryScan::theBriefStatesBothGuards()
{
    const QByteArray brief = readRepo(QStringLiteral("docs/design-brief-15-capture.md"));
    QVERIFY(!brief.isEmpty());
    QVERIFY(brief.contains("Two guards void the cursor, and either alone is sufficient."));
    QVERIFY(brief.contains("non-monotonic `GENERATION_ADDED`"));
    QVERIFY(brief.contains("\"generation_seen\""));
    // The void has to reach both marks. A brief that states the guard without stating the
    // re-base states a repair that lasts one open.
    QVERIFY(brief.contains("A void cursor re-bases `generation_added` to zero."));
    QVERIFY(brief.contains("that is a counter saying nothing, not a counter that fell"));
    // W3 asked the question this guard answers, so it may no longer read as open.
    QVERIFY(!brief.contains("`getVersion()` is the **only** stated guard"));
}

void TstLibraryScan::api29MarginReoffersAbsorbedBySha()
{
    Harness h;
    h.scanner.api = 29;
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "same");
    LibraryItem item = photoItem(QStringLiteral("m"), 1, utc(9, 28), bytes);
    item.dateAddedMs = utc(9, 27).toMSecsSinceEpoch();
    h.state.setWatermarkKind(QStringLiteral("date_added"));
    h.state.setDateAddedMark(utc(9, 28).toMSecsSinceEpoch());
    QVERIFY(h.state.save());
    h.scanner.all.append(item);
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(h.scan.approve(QStringLiteral("m")).added, 1);
    h.scanner.resetPrompts();
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 0);
    QCOMPARE(h.scan.approve(QStringLiteral("m")).duplicates, 1);
}

void TstLibraryScan::api29DateAddedMarkAdvancesOnApprove()
{
    Harness h;
    h.scanner.api = 29;
    h.scanner.version = QStringLiteral("v1");
    h.state.setMediaStoreVersion(QStringLiteral("v1"));
    h.state.setDateAddedMark(0);
    QVERIFY(h.state.save());
    const qint64 added = utc(9, 28).toMSecsSinceEpoch();
    LibraryItem item = photoItem(QStringLiteral("m"), 1, utc(9, 28), jpegFill(Qt::red, 16, 16, "mark"));
    item.dateAddedMs = added;
    h.scanner.all.append(item);
    h.scan.open();
    QCOMPARE(h.scan.approve(QStringLiteral("m")).added, 1);
    QCOMPARE(h.state.dateAddedMark(), added);
    QCOMPARE(h.state.watermarkKind(), QStringLiteral("date_added"));
    ScanState disk(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(disk.load());
    QCOMPARE(disk.dateAddedMark(), added);

    const qint64 k48hMs = 48LL * 3600LL * 1000LL;
    LibraryItem older = photoItem(QStringLiteral("old"), 2, utc(9, 28), jpegFill(Qt::blue, 16, 16, "old"));
    older.dateAddedMs = added - k48hMs - 1;
    h.scanner.all = {older};
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 0);

    LibraryItem inside = photoItem(QStringLiteral("in"), 3, utc(9, 28), jpegFill(Qt::green, 16, 16, "in"));
    inside.dateAddedMs = added - k48hMs + 1000;
    h.scanner.all = {inside};
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);

    LibraryItem sameMark = photoItem(QStringLiteral("same"), 4, utc(9, 28), jpegFill(Qt::yellow, 16, 16, "same2"));
    sameMark.dateAddedMs = added;
    h.scanner.all = {sameMark};
    h.scan.open();
    QCOMPARE(h.scan.approve(QStringLiteral("same")).added, 1);
    QCOMPARE(h.state.dateAddedMark(), added);
}

void TstLibraryScan::folderThumbnailNotFullDecode()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = jpegFill(Qt::red, 400, 400, "big");
    const QString path = QDir(dir.path()).filePath(QStringLiteral("big.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, utc(9, 28)));
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    const QVector<LibraryItem> items = folder.enumerate();
    QCOMPARE(items.size(), 1);
    QVERIFY(items.at(0).bytes.isEmpty());
    QVERIFY(!items.at(0).thumbnail.isEmpty());
    QCOMPARE(items.at(0).bytesSize, qint64(bytes.size()));
    const QImage thumb = QImage::fromData(items.at(0).thumbnail);
    QVERIFY(!thumb.isNull());
    QVERIFY(thumb.width() < 400 || thumb.height() < 400);
    HashFrame frame;
    frame.id = QStringLiteral("big");
    frame.filename = QStringLiteral("big.jpg");
    frame.instant = utc(9, 28);
    frame.thumbnail = items.at(0).thumbnail;
    frame.fullBytes = bytes;
    GroupDecodeStats stats;
    QCOMPARE(groupDuplicates({frame}, &stats).size(), 1);
    QCOMPARE(stats.fullDecodes, 0);
    QCOMPARE(stats.fullBytesReads, 0);
}

void TstLibraryScan::folderEnumerateMetadataNotFullBytes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = jpegFill(Qt::blue, 64, 64, "meta");
    const QString path = QDir(dir.path()).filePath(QStringLiteral("shot.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, utc(9, 28)));
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    const QVector<LibraryItem> items = folder.enumerate();
    QCOMPARE(items.size(), 1);
    QVERIFY(items.at(0).bytes.isEmpty());
    QVERIFY(!items.at(0).thumbnail.isEmpty());
    QCOMPARE(items.at(0).bytesSize, qint64(QFileInfo(path).size()));
    QCOMPARE(items.at(0).mime, QStringLiteral("image/jpeg"));
    QCOMPARE(items.at(0).kind, QStringLiteral("photo"));
    QVERIFY(items.at(0).mtime.isValid());
    const QByteArray src = readRepo(QStringLiteral("client/capture/FolderLibraryScanner.cpp"));
    const int enumAt = src.indexOf("FolderLibraryScanner::enumerate");
    QVERIFY(enumAt >= 0);
    const int loadAt = src.indexOf("FolderLibraryScanner::loadBytes");
    QVERIFY(loadAt > enumAt);
    const QByteArray body = src.mid(enumAt, loadAt - enumAt);
    QVERIFY2(!body.contains("readAll"),
             "enumerate must not readAll every matching file");
}

void TstLibraryScan::folderExifDateTakenBeatsLyingMtime()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = jpegExif(QStringLiteral("2026:09:28 15:00:00"),
                                      QStringLiteral("+00:00"));
    const JpegExif exif = parseJpegExif(bytes);
    QVERIFY(exif.hasA1);
    QCOMPARE(exif.utc, utc(9, 28));
    const QString path = QDir(dir.path()).filePath(QStringLiteral("lying.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, QDateTime(QDate(2020, 1, 1), QTime(0, 0, 0), QTimeZone::UTC)));
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    const QVector<LibraryItem> listed = folder.enumerate();
    QCOMPARE(listed.size(), 1);
    QVERIFY(listed.at(0).bytes.isEmpty());
    QVERIFY(listed.at(0).dateTakenMs > 0);
    QCOMPARE(QDateTime::fromMSecsSinceEpoch(listed.at(0).dateTakenMs, QTimeZone::UTC).date(),
             QDate(2026, 9, 28));
    Harness h;
    h.scan.setScanner(&folder);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scan.offers().at(0).bind.dayDate, QStringLiteral("2026-09-28"));
    QVERIFY(h.scan.offers().at(0).item.bytes.isEmpty());
}

void TstLibraryScan::folderMvhdDateTakenBeatsLyingMtime()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = mp4WithMvhd(utc(9, 28));
    MediaInstantInput parsed;
    parsed.kind = QStringLiteral("video");
    parsed.bytes = bytes;
    const MediaInstant instant = resolveMediaInstant(parsed);
    QCOMPARE(instant.rung, QStringLiteral("V3"));
    QCOMPARE(instant.utc.date(), QDate(2026, 9, 28));
    const QString path = QDir(dir.path()).filePath(QStringLiteral("lying.mp4"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, QDateTime(QDate(2020, 1, 1), QTime(0, 0, 0), QTimeZone::UTC)));
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    const QVector<LibraryItem> listed = folder.enumerate();
    QCOMPARE(listed.size(), 1);
    QVERIFY(listed.at(0).bytes.isEmpty());
    QVERIFY(listed.at(0).isVideo);
    QVERIFY(listed.at(0).dateTakenMs > 0);
    QCOMPARE(QDateTime::fromMSecsSinceEpoch(listed.at(0).dateTakenMs, QTimeZone::UTC).date(),
             QDate(2026, 9, 28));
    Harness h;
    h.scan.setScanner(&folder);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scan.offers().at(0).instant.rung, QStringLiteral("V3"));
    QVERIFY(!h.scan.offers().at(0).instant.forceNeedsDay);
    QVERIFY(!h.scan.offers().at(0).bind.needsDay);
    QCOMPARE(h.scan.offers().at(0).bind.dayDate, QStringLiteral("2026-09-28"));
    QVERIFY(h.scan.offers().at(0).item.bytes.isEmpty());
}

void TstLibraryScan::folderVideoWithoutBoxesBindsV5Mtime()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = box("ftyp", QByteArray("isomisom"));
    MediaInstantInput parsed;
    parsed.kind = QStringLiteral("video");
    parsed.bytes = bytes;
    parsed.mtime = utc(9, 28);
    const MediaInstant fromPrefix = resolveMediaInstant(parsed);
    QCOMPARE(fromPrefix.rung, QStringLiteral("V5"));
    const QString path = QDir(dir.path()).filePath(QStringLiteral("plain.mp4"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, utc(9, 28)));
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    const QVector<LibraryItem> listed = folder.enumerate();
    QCOMPARE(listed.size(), 1);
    QVERIFY(listed.at(0).bytes.isEmpty());
    QVERIFY(listed.at(0).isVideo);
    QCOMPARE(listed.at(0).dateTakenMs, qint64(0));
    Harness h;
    h.scan.setScanner(&folder);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scan.offers().at(0).instant.rung, QStringLiteral("V5"));
    QVERIFY(!h.scan.offers().at(0).instant.forceNeedsDay);
    QVERIFY(!h.scan.offers().at(0).bind.needsDay);
    QCOMPARE(h.scan.offers().at(0).bind.dayDate, QStringLiteral("2026-09-28"));
    QVERIFY(h.scan.offers().at(0).item.bytes.isEmpty());
}

void TstLibraryScan::folderMimeNotHardcodedJpeg()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage img(16, 16, QImage::Format_RGB32);
    img.fill(Qt::green);
    const QString png = QDir(dir.path()).filePath(QStringLiteral("a.png"));
    QVERIFY(img.save(png, "PNG"));
    QVERIFY(stampFile(png, utc(9, 28)));
    QVERIFY(JsonFileStore::writeBytes(QDir(dir.path()).filePath(QStringLiteral("b.heic")),
                                      QByteArrayLiteral("heic-bytes")));
    QVERIFY(JsonFileStore::writeBytes(QDir(dir.path()).filePath(QStringLiteral("c.webp")),
                                      QByteArrayLiteral("RIFF....WEBP")));
    QVERIFY(JsonFileStore::writeBytes(QDir(dir.path()).filePath(QStringLiteral("d.jpg")),
                                      jpegFill(Qt::red, 16, 16, "jpg")));
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    const QVector<LibraryItem> items = folder.enumerate();
    QHash<QString, QString> mimeByName;
    for (const LibraryItem &item : items) {
        QVERIFY(item.bytes.isEmpty());
        mimeByName.insert(item.filename.toLower(), item.mime);
    }
    QCOMPARE(mimeByName.value(QStringLiteral("a.png")), QStringLiteral("image/png"));
    QCOMPARE(mimeByName.value(QStringLiteral("b.heic")), QStringLiteral("image/heic"));
    QCOMPARE(mimeByName.value(QStringLiteral("c.webp")), QStringLiteral("image/webp"));
    QCOMPARE(mimeByName.value(QStringLiteral("d.jpg")), QStringLiteral("image/jpeg"));
}

void TstLibraryScan::approveHollowFolderItemLoadsBytes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = jpegFill(Qt::red, 24, 24, "approve-me");
    const QString path = QDir(dir.path()).filePath(QStringLiteral("port.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, utc(9, 28)));
    Harness h;
    FolderLibraryScanner folder;
    folder.setFolder(dir.path());
    h.scan.setScanner(&folder);
    const QVector<LibraryItem> listed = folder.enumerate();
    QCOMPARE(listed.size(), 1);
    QVERIFY(listed.at(0).bytes.isEmpty());
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QVERIFY(h.scan.offers().at(0).item.bytes.isEmpty());
    const ImportResult result = h.scan.approve(h.scan.offers().at(0).key);
    QCOMPARE(result.added, 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.bytes, bytes.size());
    const QString stored = QDir(h.scan.mediaRoot()).filePath(row.path);
    QCOMPARE(readRaw(stored), bytes);
}

void TstLibraryScan::approveHollowFakeStillEmpty()
{
    Harness h;
    LibraryItem hollow = photoItem(QStringLiteral("hollow"), 3, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "hollow"));
    hollow.bytes = QByteArray();
    hollow.thumbnail = jpegFill(Qt::red, 16, 16, "hollow-t");
    hollow.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    h.scanner.all.append(hollow);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scan.approve(QStringLiteral("hollow")).added, 0);
    QVERIFY(h.scanner.loadCount >= 1);
    QCOMPARE(h.scanner.lastLoadKey, QStringLiteral("hollow"));
}

void TstLibraryScan::hollowEnumerateDoesNotLoadBytesUntilApprove()
{
    Harness h;
    LibraryItem hollow = photoItem(QStringLiteral("hollow"), 3, utc(9, 28),
                                   jpegFill(Qt::red, 16, 16, "count"));
    hollow.bytes = QByteArray();
    hollow.thumbnail = jpegFill(Qt::red, 16, 16, "count-t");
    hollow.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    h.scanner.all.append(hollow);
    QCOMPARE(h.scanner.enumerate().size(), 1);
    QCOMPARE(h.scanner.loadCount, 0);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scanner.loadCount, 0);
    QCOMPARE(h.scan.approve(QStringLiteral("hollow")).added, 0);
    QCOMPARE(h.scanner.loadCount, 1);
    QCOMPARE(h.scanner.lastLoadKey, QStringLiteral("hollow"));
}


void TstLibraryScan::folderLoadBytesErrorsAndHits()
{
    FolderLibraryScanner empty;
    QVERIFY(empty.loadBytes(QStringLiteral("x")).isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    empty.setFolder(dir.path());
    QVERIFY(empty.loadBytes(QString()).isEmpty());
    QVERIFY(empty.loadBytes(QStringLiteral("missing.jpg")).isEmpty());
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "load");
    QVERIFY(JsonFileStore::writeBytes(QDir(dir.path()).filePath(QStringLiteral("hit.jpg")), bytes));
    QCOMPARE(empty.loadBytes(QStringLiteral("hit.jpg")), bytes);
}

void TstLibraryScan::defaultLoadBytesReadsEnumerate()
{
    FakeLibraryScanner scanner;
    scanner.all.append(photoItem(QStringLiteral("p"), 1, utc(9, 28), jpegFill(Qt::red, 8, 8, "d")));
    QCOMPARE(static_cast<LibraryScanner *>(&scanner)->LibraryScanner::loadBytes(
                 QStringLiteral("p")).size(),
             scanner.all.at(0).bytes.size());
    QVERIFY(static_cast<LibraryScanner *>(&scanner)->LibraryScanner::loadBytes(
                QStringLiteral("nope")).isEmpty());
}

void TstLibraryScan::emptyShaWatermarkComparesSizeOnly()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ScanState state(QDir(tmp.path()).filePath(QStringLiteral("captures")));
    state.markWindowsSeen(QString(), QStringLiteral("a.jpg"), 10, 1, QStringLiteral("realsha"));
    QVERIFY(!state.windowsIsNew(QString(), QStringLiteral("a.jpg"), 10, 1, QString()));
    QVERIFY(state.windowsIsNew(QString(), QStringLiteral("a.jpg"), 11, 1, QString()));
}

void TstLibraryScan::approvedVideoIsKindVideo()
{
    Harness h;
    LibraryItem vid;
    vid.key = QStringLiteral("clip");
    vid.filename = QStringLiteral("clip.mp4");
    vid.mime = QStringLiteral("video/mp4");
    vid.kind = QStringLiteral("video");
    vid.isVideo = true;
    vid.bytes = QByteArrayLiteral("ftypisom");
    vid.thumbnail = jpegFill(Qt::red, 16, 16, "clip");
    vid.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    vid.generationAdded = 4;
    vid.mtime = utc(9, 28);
    h.scanner.all.append(vid);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scan.approve(QStringLiteral("clip")).added, 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("video"));
}

void TstLibraryScan::needsADayDoesNotStoreOffsetZero()
{
    Harness h;
    LibraryItem vid;
    vid.key = QStringLiteral("v4");
    vid.filename = QStringLiteral("v4.mp4");
    vid.mime = QStringLiteral("video/mp4");
    vid.kind = QStringLiteral("video");
    vid.isVideo = true;
    vid.bytes = QByteArrayLiteral("notmp4");
    vid.thumbnail = jpegFill(Qt::red, 16, 16, "v4");
    vid.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    vid.generationAdded = 4;
    h.scanner.all.append(vid);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QVERIFY(h.scan.offers().at(0).bind.needsDay);
    QCOMPARE(h.scan.approve(QStringLiteral("v4")).added, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY2(!row.shipOffsetMin.has_value(), "Needs-a-day must not store ship_offset_min 0");
}

void TstLibraryScan::grepFailsGroupId()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/AndroidLibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/FolderLibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/LibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/ScanState.cpp"));
    QVERIFY(!blob.contains("GROUP_ID"));
}

void TstLibraryScan::relevanceWindow()
{
    Harness h;
    h.scanner.all.append(photoItem(QStringLiteral("in"), 1, utc(9, 28), jpegFill(Qt::red, 16, 16, "in")));
    h.scanner.all.append(photoItem(QStringLiteral("before"), 2, utc(9, 25), jpegFill(Qt::blue, 16, 16, "b")));
    h.scanner.all.append(photoItem(QStringLiteral("after"), 3, utc(10, 13), jpegFill(Qt::green, 16, 16, "a")));
    h.scanner.all.append(photoItem(QStringLiteral("early"), 4, utc(9, 24), jpegFill(Qt::yellow, 16, 16, "e")));
    h.scanner.all.append(photoItem(QStringLiteral("late"), 5, utc(10, 14), jpegFill(Qt::black, 16, 16, "l")));
    h.scan.open();
    QStringList keys;
    for (const ScanOffer &o : h.scan.offers())
        keys.append(o.key);
    QVERIFY(keys.contains(QStringLiteral("in")));
    QVERIFY(keys.contains(QStringLiteral("before")));
    QVERIFY(keys.contains(QStringLiteral("after")));
    QVERIFY(!keys.contains(QStringLiteral("early")));
    QVERIFY(!keys.contains(QStringLiteral("late")));
}

void TstLibraryScan::noLocationKept()
{
    Harness h;
    h.scanner.all.append(photoItem(QStringLiteral("cabin"), 1, utc(9, 28), jpegFill(Qt::red, 16, 16, "c")));
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
}

void TstLibraryScan::outOfTripLocationKept()
{
    Harness h;
    LibraryItem item = photoItem(QStringLiteral("home"), 1, utc(9, 28), jpegFill(Qt::red, 16, 16, "h"));
    item.coords = CaptureCoords{40.7, -74.0};
    h.scanner.all.append(item);
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
}

void TstLibraryScan::approveCopiesWholeAndPinsDimensions()
{
    Harness h;
    const QByteArray bytes = jpegFill(Qt::red, 48, 32, "dim");
    h.scanner.all.append(photoItem(QStringLiteral("p"), 3, utc(9, 28), bytes));
    h.scan.open();
    const ImportResult result = h.scan.approve(QStringLiteral("p"));
    QCOMPARE(result.added, 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.source, QStringLiteral("imported"));
    QCOMPARE(row.importRoute, QStringLiteral("scan"));
    QCOMPARE(row.bytes, bytes.size());
    const QByteArray copy =
        readRaw(QDir(h.scan.mediaRoot()).filePath(row.path));
    QCOMPARE(copy.size(), bytes.size());
    QCOMPARE(copy, bytes);
    const QImage src = QImage::fromData(bytes);
    const QImage dst = QImage::fromData(copy);
    QCOMPARE(dst.size(), src.size());
    QCOMPARE(dst.width(), 48);
    QCOMPARE(dst.height(), 32);
}

void TstLibraryScan::duplicateSha256Refused()
{
    Harness h;
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "dup");
    CaptureRecord existing;
    existing.id = QStringLiteral("have");
    existing.sha256 = shaHex(bytes);
    existing.kind = QStringLiteral("photo");
    existing.source = QStringLiteral("imported");
    existing.reviewState = QStringLiteral("kept");
    h.index.append(existing);
    h.scanner.all.append(photoItem(QStringLiteral("p"), 3, utc(9, 28), bytes));
    h.scan.open();
    const ImportResult result = h.scan.approve(QStringLiteral("p"));
    QCOMPARE(result.duplicates, 1);
    QCOMPARE(result.added, 0);
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstLibraryScan::crashBeforeIndexReoffers()
{
    Harness h;
    h.index.failNextAppend = true;
    h.scanner.all.append(photoItem(QStringLiteral("p"), 8, utc(9, 28), jpegFill(Qt::red, 16, 16, "crash")));
    h.scan.open();
    QCOMPARE(h.scan.approve(QStringLiteral("p")).added, 0);
    QCOMPARE(h.state.generationAdded(), 0);
    h.index.failNextAppend = false;
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
}

void TstLibraryScan::watermarkAdvancesOnlyAfterCommit()
{
    Harness h;
    h.scanner.all.append(photoItem(QStringLiteral("p"), 22, utc(9, 28), jpegFill(Qt::red, 16, 16, "w")));
    h.scan.open();
    QCOMPARE(h.state.generationAdded(), 0);
    QCOMPARE(h.scan.approve(QStringLiteral("p")).added, 1);
    QCOMPARE(h.state.generationAdded(), 22);
}

TripWindow identityTrip()
{
    TripWindow w = trip();
    w.start = QDate(2020, 1, 1);
    BinderDay a;
    a.date = QDate(2020, 1, 1);
    a.id = QStringLiteral("y2020");
    a.shipOffsetMin = 0;
    BinderDay b;
    b.date = QDate(2020, 1, 2);
    b.id = QStringLiteral("y2020b");
    b.shipOffsetMin = 0;
    w.days.append(a);
    w.days.append(b);
    return w;
}

void TstLibraryScan::windowsUnseenTupleIsNew()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString folder = dir.path();
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "copyin");
    const QString path = QDir(folder).filePath(QStringLiteral("old.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    const QDateTime old = QDateTime(QDate(2020, 1, 1), QTime(12, 0, 0), QTimeZone::UTC);
    QVERIFY(stampFile(path, old));

    Harness h;
    FolderLibraryScanner folderScanner;
    folderScanner.setFolder(folder);
    h.scan.setScanner(&folderScanner);
    h.scan.setTrip(identityTrip());
    h.state.setWindowsFolders({});
    h.scan.open();
    QVERIFY(h.scan.offers().size() >= 1);
}

void TstLibraryScan::windowsUnchangedNotNew()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "same");
    const QString path = QDir(dir.path()).filePath(QStringLiteral("keep.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, bytes));
    QVERIFY(stampFile(path, utc(9, 28)));
    Harness h;
    FolderLibraryScanner folderScanner;
    folderScanner.setFolder(dir.path());
    h.scan.setScanner(&folderScanner);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    QCOMPARE(h.scan.approve(h.scan.offers().at(0).key).added, 1);
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 0);
}

void TstLibraryScan::windowsEditedHashIsNew()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = QDir(dir.path()).filePath(QStringLiteral("edit.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, jpegFill(Qt::red, 16, 16, "v1")));
    QVERIFY(stampFile(path, utc(9, 28)));
    Harness h;
    FolderLibraryScanner folderScanner;
    folderScanner.setFolder(dir.path());
    h.scan.setScanner(&folderScanner);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    h.scan.approve(h.scan.offers().at(0).key);
    QVERIFY(JsonFileStore::writeBytes(path, jpegFill(Qt::blue, 16, 16, "v2")));
    QVERIFY(stampFile(path, utc(9, 28)));
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
}

void TstLibraryScan::windowsRenamedIsNew()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "ren");
    const QString a = QDir(dir.path()).filePath(QStringLiteral("a.jpg"));
    QVERIFY(JsonFileStore::writeBytes(a, bytes));
    QVERIFY(stampFile(a, utc(9, 28)));
    Harness h;
    FolderLibraryScanner folderScanner;
    folderScanner.setFolder(dir.path());
    h.scan.setScanner(&folderScanner);
    h.scan.open();
    QVERIFY(!h.scan.offers().isEmpty());
    h.scan.approve(h.scan.offers().at(0).key);
    QVERIFY(QFile::rename(a, QDir(dir.path()).filePath(QStringLiteral("b.jpg"))));
    QVERIFY(stampFile(QDir(dir.path()).filePath(QStringLiteral("b.jpg")), utc(9, 28)));
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
}

void TstLibraryScan::deletedScanStateFullPassNoDoubleImport()
{
    Harness h;
    const QByteArray bytes = jpegFill(Qt::red, 16, 16, "once");
    h.scanner.all.append(photoItem(QStringLiteral("p"), 5, utc(9, 28), bytes));
    h.scan.open();
    QCOMPARE(h.scan.approve(QStringLiteral("p")).added, 1);
    QVERIFY(QFile::remove(h.state.path()));
    ScanState fresh(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    h.scan.setState(&fresh);
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 0);
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstLibraryScan::importedRowIsUnscreenedAndPersonal()
{
    Harness h;
    h.scanner.all.append(photoItem(QStringLiteral("p"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "sc")));
    h.scan.open();
    h.scan.approve(QStringLiteral("p"));
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.screenState, QStringLiteral("unscreened"));
    QCOMPARE(row.screened, false);
    QCOMPARE(row.scopeKind, QStringLiteral("personal"));
    QCOMPARE(row.importRoute, QStringLiteral("scan"));
    QVERIFY(!h.index.canPromote(row.id));
}

void TstLibraryScan::scanDoesNotScreenOrOfferSecondScope()
{
    const QByteArray src = readRepo(QStringLiteral("client/capture/LibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureController.cpp"))
        + readRepo(QStringLiteral("client/capture/ScanSession.cpp"));
    QVERIFY(!src.contains("screen_state = \"screened\""));
    QVERIFY(!src.contains("scopeKind = QStringLiteral(\"trip\")"));
    QVERIFY(!src.contains("second scope"));
}

void TstLibraryScan::scanDoesNotInvokeTransport()
{
    Harness h;
    h.scanner.all.append(photoItem(QStringLiteral("p"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "k29")));
    h.scan.open();
    h.scan.approve(QStringLiteral("p"));
    const QByteArray blob = readRepo(QStringLiteral("client/capture/LibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/LibraryScanner.h"))
        + readRepo(QStringLiteral("client/capture/ScanState.cpp"))
        + readRepo(QStringLiteral("client/capture/MediaImport.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureController.cpp"))
        + readRepo(QStringLiteral("client/capture/ScanSession.cpp"));
    QVERIFY(!blob.contains("ArtworkSession"));
    QVERIFY(!blob.contains("QNetwork"));
    QVERIFY(!blob.contains(":8091"));
}

void TstLibraryScan::folderAndAndroidScannersExist()
{
    AndroidLibraryScanner android;
    QCOMPARE(android.access(), LibraryAccess::Denied);
    QVERIFY(!android.requestAccess());
    QCOMPARE(android.promptCount(), 0);
    QVERIFY(android.mediaStoreVersion().isEmpty());
    QCOMPARE(android.apiLevel(), 0);
    QVERIFY(android.enumerate().isEmpty());
    QVERIFY(android.loadBytes(QStringLiteral("content://media/1")).isEmpty());
    QVERIFY(android.loadThumbnail(QStringLiteral("content://media/1")).isEmpty());
    FolderLibraryScanner folder;
    QCOMPARE(folder.access(), LibraryAccess::Full);
    QVERIFY(folder.requestAccess());
    QCOMPARE(folder.promptCount(), 0);
    QVERIFY(folder.mediaStoreVersion().isEmpty());
    QCOMPARE(folder.apiLevel(), 0);
    QVERIFY(folder.enumerate().isEmpty());
    QVERIFY(android.isFolderMode());
    QVERIFY(folder.isFolderMode());
    FakeLibraryScanner media;
    media.api = 33;
    media.version = QStringLiteral("v9");
    QVERIFY(!media.isFolderMode());
    media.version.clear();
    QVERIFY(media.isFolderMode());
    media.api = 0;
    media.version = QStringLiteral("v9");
    QVERIFY(media.isFolderMode());
    QCOMPARE(kThumbnailEdgePx, 64);
    QCOMPARE(kThumbnailFloorPx, 16);
    QCOMPARE(kThumbnailJpegQuality, 70);
}

void TstLibraryScan::androidScannerDeniedOnDesktopAndEnumeratesMediaStore()
{
#ifndef Q_OS_ANDROID
    AndroidLibraryScanner android;
    QCOMPARE(android.access(), LibraryAccess::Denied);
    QVERIFY(android.enumerate().isEmpty());
#endif
    const QByteArray src = readRepo(QStringLiteral("client/capture/AndroidLibraryScanner.cpp"));
    const int elseAt = src.lastIndexOf("#else");
    const int endifAt = src.lastIndexOf("#endif");
    const int ifAt = src.lastIndexOf("#ifdef Q_OS_ANDROID", elseAt);
    QVERIFY2(ifAt >= 0 && elseAt > ifAt && endifAt > elseAt,
             "AndroidLibraryScanner splits enumerate on Q_OS_ANDROID");
    const QByteArray androidBody = src.mid(ifAt, elseAt - ifAt);
    const QByteArray desktopBody = src.mid(elseAt, endifAt - elseAt);
    QVERIFY2(androidBody.contains("android/provider/MediaStore"),
             "MediaStore query sits inside Q_OS_ANDROID");
    QVERIFY2(!desktopBody.contains("MediaStore"),
             "desktop enumerate must not compile a MediaStore query");
    const int appendAt = androidBody.indexOf("appendCollection");
    QVERIFY(appendAt >= 0);
    const int loadAt = androidBody.indexOf("::loadBytes");
    QVERIFY2(loadAt > appendAt, "Android loadBytes opens one URI on approve");
    QVERIFY2(!androidBody.mid(appendAt, loadAt - appendAt).contains("readAll"),
             "Q_OS_ANDROID enumerate must not readAll the whole file");
    const QByteArray scan = readRepo(QStringLiteral("client/capture/LibraryScanner.cpp"));
    QVERIFY2(scan.contains("Pick photos yourself."),
             "picker remains fallback on Partial/Denied");
    QVERIFY2(scan.contains("FallbackPicker"),
             "picker remains fallback on Partial/Denied");
}

void TstLibraryScan::scanOnOpenToastsOnCapture()
{
    Harness h;
    h.scanner.live = LibraryAccess::Partial;
    h.cap.setScanner(&h.scanner);
    h.cap.setScanState(&h.state);
    h.cap.setTripWindow(trip());
    h.cap.scanOnOpen();
    QCOMPARE(h.cap.toast(), QStringLiteral("Pick photos yourself."));
    h.cap.scanOnOpen();
    QCOMPARE(h.scanner.promptCount(), 0);
}

void TstLibraryScan::androidDeniedFallsBackToPicker()
{
    Harness h;
    AndroidLibraryScanner android;
    h.cap.setScanner(&android);
    h.cap.setScanState(&h.state);
    h.cap.scanOnOpen();
    QCOMPARE(h.cap.toast(), QStringLiteral("Pick photos yourself."));
    QVERIFY(h.cap.rankedOffers().isEmpty());
}

void TstLibraryScan::rankFillsShortlistOnEveryNeedsDayOffer()
{
    Harness h;
    h.scanner.live = LibraryAccess::Full;
    LibraryItem a;
    a.key = QStringLiteral("v4a");
    a.filename = QStringLiteral("v4a.mp4");
    a.mime = QStringLiteral("video/mp4");
    a.kind = QStringLiteral("video");
    a.isVideo = true;
    a.bytes = QByteArrayLiteral("notmp4a");
    a.thumbnail = jpegFill(Qt::red, 16, 16, "v4a");
    a.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    a.generationAdded = 4;
    LibraryItem b = a;
    b.key = QStringLiteral("v4b");
    b.filename = QStringLiteral("v4b.mp4");
    b.bytes = QByteArrayLiteral("notmp4b");
    b.thumbnail = jpegFill(Qt::blue, 16, 16, "v4b");
    b.dateTakenMs = utc(10, 8).toMSecsSinceEpoch();
    b.generationAdded = 5;
    h.scanner.all << a << b;
    h.cap.setScanner(&h.scanner);
    h.cap.setScanState(&h.state);
    h.cap.setTripWindow(trip());
    h.cap.scanOnOpen();
    int needs = 0;
    for (const ScanOffer &o : h.cap.rankedOffers()) {
        if (!o.bind.needsDay)
            continue;
        QVERIFY(!o.shortlist.rung.isEmpty());
        ++needs;
    }
    QCOMPARE(needs, 2);
    QVERIFY(!h.cap.property("shortlistChips").isValid());
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/CaptureController.h"));
    QVERIFY(!hdr.contains("shortlistChips"));
    QVERIFY(!hdr.contains("applyShortlist"));
}


namespace {

/// Two frames three seconds apart off one solid ground: the block hash puts them in one
/// group, so the eye stage has a winner it can actually move.
struct EyeRig {
    FakeFaceDetector detector;
    FakeEyeClassifier eyes;
    EyeState eye;

    EyeRig()
    {
        DetectedFace face;
        face.w = 10;
        face.h = 10;
        detector.next = {face};
        eye.setDetector(&detector);
        eye.setClassifier(&eyes);
    }
};

} // namespace

// D-19. `LibraryScan::open()` scored the eye stage on `offer.item.thumbnail`, 64 px on the
// long edge and JPEG 70. The detector letterboxes to 320, so that thumbnail reached YuNet as
// a 5x upscale, and W1 measured a face found on it in 33 of 413 frames (8.0%) against 248 of
// 413 (60.0%) on the frame. Stage 1 reads the frame now, decoded at the detector's own edge.
void TstLibraryScan::theEyeStageReadsTheFrameNotTheThumbnail()
{
    Harness h;
    LibraryItem a = photoItem(QStringLiteral("a"), 3, utc(9, 28),
                              jpegFill(Qt::red, 900, 675, "a"));
    LibraryItem b = photoItem(QStringLiteral("b"), 4, utc(9, 28),
                              jpegFill(Qt::red, 900, 675, "b"));
    a.thumbnail = jpegFill(Qt::red, 64, 48, "a");
    b.thumbnail = jpegFill(Qt::red, 64, 48, "b");
    h.scanner.all = {a, b};

    EyeRig rig;
    h.scan.setEye(&rig.eye);
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);

    QCOMPARE(rig.detector.calls, 2);
    for (const QByteArray &seen : rig.detector.seen) {
        const QImage img = QImage::fromData(seen);
        QVERIFY2(!img.isNull(), "the eye stage was handed bytes it could not decode");
        QCOMPARE(qMax(img.width(), img.height()), eyeStageMinLongEdge());
    }
}

// The stage only ever moves a winner inside a set that has a rival, and it costs a decode of
// the frame per member. A group of one is charged nothing.
void TstLibraryScan::aLoneFrameNeverPaysForTheEyeStage()
{
    Harness h;
    LibraryItem solo = photoItem(QStringLiteral("solo"), 3, utc(9, 28),
                                 jpegFill(Qt::green, 900, 675, "solo"));
    solo.thumbnail = jpegFill(Qt::green, 64, 48, "solo");
    h.scanner.all = {solo};

    EyeRig rig;
    h.scan.setEye(&rig.eye);
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(rig.detector.calls, 0);
    QCOMPARE(h.scanner.loadCount, 0);
}

// K38: enumerate is allowed to hand back metadata with no bytes at all. The eye stage opens
// the frame through the same seam approve uses rather than falling back to the thumbnail.
void TstLibraryScan::theEyeStageOpensTheFrameEnumerateLeftEmpty()
{
    Harness h;
    LibraryItem a = photoItem(QStringLiteral("a"), 3, utc(9, 28),
                              jpegFill(Qt::red, 900, 675, "a"));
    LibraryItem b = photoItem(QStringLiteral("b"), 4, utc(9, 28),
                              jpegFill(Qt::red, 900, 675, "b"));
    h.scanner.fullBytes.insert(a.key, a.bytes);
    h.scanner.fullBytes.insert(b.key, b.bytes);
    a.thumbnail = jpegFill(Qt::red, 64, 48, "a");
    b.thumbnail = jpegFill(Qt::red, 64, 48, "b");
    a.bytes.clear();
    b.bytes.clear();
    h.scanner.all = {a, b};

    EyeRig rig;
    h.scan.setEye(&rig.eye);
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(h.scan.offers().size(), 1);

    QCOMPARE(rig.detector.calls, 2);
    QCOMPARE(h.scanner.loadCount, 2);
    for (const QByteArray &seen : rig.detector.seen) {
        const QImage img = QImage::fromData(seen);
        QVERIFY2(!img.isNull(), "the eye stage was handed bytes it could not decode");
        QCOMPARE(qMax(img.width(), img.height()), eyeStageMinLongEdge());
    }
}

void TstLibraryScan::coverageEdges()
{
    Harness h;
    h.scanner.live = LibraryAccess::Full;
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    QVERIFY(h.scan.offers().isEmpty());
    QCOMPARE(h.scan.approve(QStringLiteral("missing")).added, 0);
    h.scanner.live = LibraryAccess::Legacy;
    QCOMPARE(h.scan.open().outcome, ScanOutcome::Scanned);
    ScanState empty{QString()};
    QVERIFY(!empty.save());
    CaptureController idle{nullptr};
    idle.scanOnOpen();
    h.cap.setScanner(&h.scanner);
    h.cap.setScanState(&h.state);
    h.cap.setTripWindow(trip());
    h.scanner.live = LibraryAccess::Full;
    h.cap.scanOnOpen();

    Harness granted;
    granted.scanner.live = LibraryAccess::Denied;
    granted.scanner.grantOnPrompt = true;
    granted.scanner.all.append(
        photoItem(QStringLiteral("g"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "g")));
    QCOMPARE(granted.scan.open().outcome, ScanOutcome::Scanned);
    QCOMPARE(granted.scan.offers().size(), 1);

    FakeFaceDetector detector;
    DetectedFace face;
    face.w = 10;
    face.h = 10;
    detector.next = {face};
    FakeEyeClassifier eyes;
    EyeState eye;
    eye.setDetector(&detector);
    eye.setClassifier(&eyes);
    granted.scan.setEye(&eye);
    granted.scan.open();
    QVERIFY(!granted.scan.offers().isEmpty());

    QTemporaryDir emptyDir;
    QVERIFY(emptyDir.isValid());
    QFile emptyFile(QDir(emptyDir.path()).filePath(QStringLiteral("empty.jpg")));
    QVERIFY(emptyFile.open(QIODevice::WriteOnly));
    emptyFile.close();
    FolderLibraryScanner skipEmpty;
    skipEmpty.setFolder(emptyDir.path());
    QVERIFY(skipEmpty.enumerate().isEmpty());
    QVERIFY(JsonFileStore::writeBytes(
        QDir(emptyDir.path()).filePath(QStringLiteral("clip.mp4")), QByteArray("ftyp")));
    QVERIFY(!skipEmpty.enumerate().isEmpty());

    ScanState emptyLoad{QString()};
    QVERIFY(!emptyLoad.load());
    QCOMPARE(emptyLoad.accessLevel(), QStringLiteral("denied"));
    QVERIFY(emptyLoad.promptRefusedAt().isEmpty());
    QCOMPARE(emptyLoad.watermarkKind(), QStringLiteral("generation"));
    QCOMPARE(emptyLoad.dateAddedMark(), 0);
    QCOMPARE(emptyLoad.generationSeen(), 0);
    QVERIFY(emptyLoad.windowsFolders().isEmpty());
    emptyLoad.setWatermarkKind(QStringLiteral("identity"));
    QCOMPARE(emptyLoad.watermarkKind(), QStringLiteral("identity"));
    emptyLoad.markWindowsSeen(QStringLiteral("r"), QStringLiteral("a.jpg"), 10, 1,
                              QStringLiteral("aa"));
    emptyLoad.markWindowsSeen(QStringLiteral("r"), QStringLiteral("b.jpg"), 11, 2,
                              QStringLiteral("bb"));
    QVERIFY(!emptyLoad.windowsIsNew(QStringLiteral("r"), QStringLiteral("a.jpg"), 10, 1,
                                    QStringLiteral("aa")));
    QVERIFY(emptyLoad.windowsIsNew(QStringLiteral("r"), QStringLiteral("a.jpg"), 11, 1,
                                   QStringLiteral("zz")));
    QVERIFY(!emptyLoad.windowsIsNew(QStringLiteral("r"), QStringLiteral("a.jpg"), 10, 99,
                                    QStringLiteral("aa")));
    QVERIFY(emptyLoad.windowsIsNew(QStringLiteral("other"), QStringLiteral("a.jpg"), 10, 1,
                                   QStringLiteral("aa")));
    QCOMPARE(emptyLoad.windowsFolders().size(), 1);

    Harness trashSha;
    CaptureRecord dumped;
    dumped.id = QStringLiteral("trashed");
    dumped.sha256 = shaHex(jpegFill(Qt::red, 16, 16, "tr"));
    dumped.kind = QStringLiteral("photo");
    dumped.reviewState = QStringLiteral("trash");
    trashSha.index.append(dumped);
    trashSha.scanner.all.append(
        photoItem(QStringLiteral("tr"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "tr")));
    trashSha.scan.open();
    QCOMPARE(trashSha.scan.offers().size(), 0);

    Harness v4;
    LibraryItem vid;
    vid.key = QStringLiteral("v");
    vid.filename = QStringLiteral("v.mp4");
    vid.mime = QStringLiteral("video/mp4");
    vid.kind = QStringLiteral("video");
    vid.isVideo = true;
    vid.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    vid.generationAdded = 4;
    vid.bytes = QByteArray("notmp4");
    vid.thumbnail = jpegFill(Qt::red, 16, 16, "v");
    v4.scanner.all.append(vid);
    v4.scan.open();
    QVERIFY(!v4.scan.offers().isEmpty());
    QVERIFY(v4.scan.offers().at(0).bind.needsDay);

    Harness grp;
    const QByteArray same = jpegFill(Qt::red, 16, 16, "grp");
    LibraryItem ga = photoItem(QStringLiteral("ga"), 3, utc(9, 28), same);
    LibraryItem gb = photoItem(QStringLiteral("gb"), 3, utc(9, 28).addSecs(1), same);
    grp.scanner.all << ga << gb;
    grp.scan.open();
    QCOMPARE(grp.scan.offers().size(), 1);
    const QString other = grp.scan.offers().at(0).group.ids.size() > 1
        ? (grp.scan.offers().at(0).group.ids.at(0) == grp.scan.offers().at(0).key
               ? grp.scan.offers().at(0).group.ids.at(1)
               : grp.scan.offers().at(0).group.ids.at(0))
        : grp.scan.offers().at(0).key;
    QCOMPARE(grp.scan.approve(other).added, 1);

    Harness noMt;
    LibraryItem raw = photoItem(QStringLiteral("raw"), 3, utc(9, 28), jpegFill(Qt::blue, 16, 16, "raw"));
    raw.mtime = QDateTime();
    raw.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    noMt.scanner.all.append(raw);
    noMt.scan.open();
    QVERIFY(!noMt.scan.offers().isEmpty());

    QTemporaryDir persisted;
    QVERIFY(persisted.isValid());
    const QString cap = QDir(persisted.path()).filePath(QStringLiteral("captures"));
    ScanState wrote(cap);
    wrote.setAccessLevel(QStringLiteral("full"));
    wrote.setPromptRefusedAt(QStringLiteral("2026-01-01T00:00:00Z"));
    wrote.setWatermarkKind(QStringLiteral("identity"));
    wrote.setMediaStoreVersion(QStringLiteral("v9"));
    wrote.setGenerationAdded(3);
    wrote.setGenerationSeen(9);
    wrote.setDateAddedMark(4);
    wrote.markWindowsSeen(QStringLiteral("r"), QStringLiteral("a.jpg"), 1, 2, QStringLiteral("aa"));
    QVERIFY(wrote.save());
    ScanState readBack(cap);
    QVERIFY(readBack.load());
    QCOMPARE(readBack.accessLevel(), QStringLiteral("full"));
    QCOMPARE(readBack.promptRefusedAt(), QStringLiteral("2026-01-01T00:00:00Z"));
    QCOMPARE(readBack.watermarkKind(), QStringLiteral("identity"));
    QCOMPARE(readBack.mediaStoreVersion(), QStringLiteral("v9"));
    QCOMPARE(readBack.generationAdded(), qint64(3));
    QCOMPARE(readBack.generationSeen(), qint64(9));
    QCOMPARE(readBack.dateAddedMark(), qint64(4));
    QCOMPARE(readBack.windowsFolders().size(), 1);

    QJsonObject bare;
    bare.insert(QStringLiteral("version"), 1);
    QVERIFY(JsonFileStore::write(QDir(cap).filePath(QStringLiteral("scan_state.json")), bare));
    ScanState bareState(cap);
    QVERIFY(bareState.load());

    Harness noIdx;
    noIdx.scan.setIndex(nullptr);
    noIdx.scanner.all.append(
        photoItem(QStringLiteral("ni"), 3, utc(9, 28), jpegFill(Qt::green, 16, 16, "ni")));
    noIdx.scan.open();
    QVERIFY(!noIdx.scan.offers().isEmpty());

    QTemporaryDir mix;
    QVERIFY(mix.isValid());
    QVERIFY(JsonFileStore::writeBytes(QDir(mix.path()).filePath(QStringLiteral("tiny.jpg")),
                                      jpegFill(Qt::red, 8, 8, "tiny")));
    QVERIFY(JsonFileStore::writeBytes(QDir(mix.path()).filePath(QStringLiteral("junk.jpg")),
                                      QByteArrayLiteral("not-a-jpeg-payload-xxxx")));
    QFile locked(QDir(mix.path()).filePath(QStringLiteral("lock.jpg")));
    QVERIFY(locked.open(QIODevice::WriteOnly));
    locked.write(jpegFill(Qt::blue, 16, 16, "lock"));
    locked.close();
    FolderLibraryScanner mixScan;
    mixScan.setFolder(mix.path());
    QVERIFY(mixScan.enumerate().size() >= 2);

    LibraryScan bareScan;
    QCOMPARE(bareScan.open().outcome, ScanOutcome::FallbackPicker);

    Harness invalidInstant;
    LibraryItem blank = photoItem(QStringLiteral("blank"), 3, utc(9, 28), QByteArrayLiteral("xxxx"));
    blank.mtime = QDateTime();
    blank.dateTakenMs = 0;
    invalidInstant.scanner.all.append(blank);
    invalidInstant.scan.open();
    QCOMPARE(invalidInstant.scan.offers().size(), 0);

    Harness fallback;
    LibraryItem hollow = photoItem(QStringLiteral("hollow"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "hollow"));
    hollow.bytes = QByteArray();
    hollow.thumbnail = jpegFill(Qt::red, 16, 16, "hollow-t");
    hollow.dateTakenMs = utc(9, 28).toMSecsSinceEpoch();
    fallback.scanner.all.append(hollow);
    fallback.scan.open();
    if (!fallback.scan.offers().isEmpty())
        QCOMPARE(fallback.scan.approve(QStringLiteral("hollow")).added, 0);

    emptyLoad.markWindowsSeen(QStringLiteral("r"), QStringLiteral("c.jpg"), 12, 3,
                              QStringLiteral("cc"));
    QVERIFY(!emptyLoad.windowsIsNew(QStringLiteral("r"), QStringLiteral("c.jpg"), 12, 3,
                                    QStringLiteral("cc")));
}

void TstLibraryScan::promptRefusalStampsTheClockNotEpoch()
{
    const QString epoch =
        QDateTime::fromMSecsSinceEpoch(0, QTimeZone::UTC).toString(Qt::ISODate);

    Harness h;
    h.scanner.live = LibraryAccess::Denied;
    QCOMPARE(h.scan.open().outcome, ScanOutcome::FallbackPicker);
    const QString expected = h.clock.utc.toString(Qt::ISODate);
    QCOMPARE(h.state.promptRefusedAt(), expected);
    QVERIFY(expected != epoch);
    ScanState readBack(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(readBack.load());
    QCOMPARE(readBack.promptRefusedAt(), expected);

    Harness noClock;
    noClock.scan.setClock(nullptr);
    noClock.scanner.live = LibraryAccess::Denied;
    const QDateTime before = QDateTime::currentDateTimeUtc().addSecs(-2);
    QCOMPARE(noClock.scan.open().outcome, ScanOutcome::FallbackPicker);
    const QDateTime stamped =
        QDateTime::fromString(noClock.state.promptRefusedAt(), Qt::ISODate);
    QVERIFY(stamped.isValid());
    QVERIFY(stamped >= before);
    QVERIFY(stamped <= QDateTime::currentDateTimeUtc().addSecs(2));
    QVERIFY(noClock.state.promptRefusedAt() != epoch);
}

QTEST_MAIN(TstLibraryScan)
#include "tst_library_scan.moc"
