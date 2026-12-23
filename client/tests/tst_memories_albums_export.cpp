#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QColor>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include "JsonFileStore.h"
#include "backup/DriveBackupController.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeTripRepository.h"
#include "memories/AlbumExportService.h"
#include "memories/JournalService.h"
#include "memories/MediaPurgeService.h"
#include "memories/MemoriesViewModel.h"
#include "memories/RetrospectiveService.h"
#include "store/FileKeyValueStore.h"

namespace {

QByteArray makeSolidJpeg(int width, int height, const QColor &bg, bool checkerDetail = false)
{
    QImage img(width, height, QImage::Format_RGB32);
    img.fill(bg);
    if (checkerDetail) {
        for (int y = 0; y < height; y += 8) {
            for (int x = 0; x < width; x += 8) {
                if (((x / 8) + (y / 8)) % 2 == 0) {
                    for (int dy = 0; dy < 4 && (y + dy) < height; ++dy) {
                        for (int dx = 0; dx < 4 && (x + dx) < width; ++dx)
                            img.setPixelColor(x + dx, y + dy, QColor(250, 250, 250));
                    }
                }
            }
        }
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPG", 92);
    return bytes;
}

CaptureRecord writeDiskPhoto(FakeCaptureIndex &idx,
                             const QString &id,
                             const QString &dayDate,
                             const QByteArray &jpegBytes,
                             const QString &screenState = QStringLiteral("clean"),
                             const QString &caption = {})
{
    const QString rel = dayDate + QLatin1Char('/') + id + QStringLiteral(".jpg");
    const QString abs = QDir(idx.root).filePath(rel);
    JsonFileStore::writeBytes(abs, jpegBytes);

    CaptureRecord rec;
    rec.id = id;
    rec.kind = QStringLiteral("photo");
    rec.source = QStringLiteral("app_capture");
    rec.path = rel;
    rec.dayDate = dayDate;
    rec.shipAt = dayDate + QStringLiteral("T12:00:00Z");
    rec.wallAt = rec.shipAt;
    rec.bytes = jpegBytes.size();
    rec.caption = caption;
    rec.placeName = QStringLiteral("Halifax");
    idx.append(rec);

    if (screenState == QLatin1String("clean") || screenState == QLatin1String("screened")) {
        ScreenVerdict v;
        v.outcome = ScreenOutcome::Proposed;
        v.classified = true;
        idx.setScreenVerdict(id, v);
    } else if (screenState == QLatin1String("held_back")) {
        ScreenVerdict v;
        v.outcome = ScreenOutcome::HeldBack;
        v.classified = true;
        v.categories = {ScreenCategory::Document};
        v.reason = ScreenCategory::Document;
        idx.setScreenVerdict(id, v);
    }
    return idx.get(id);
}

class FakeNullDriveTransport : public DriveTransport
{
public:
    bool putFile(const DriveBackupTarget &, const CaptureRecord &, const QByteArray &) override
    {
        return true;
    }
    qint64 freeBytes(const DriveBackupTarget &) override { return 10LL * 1024 * 1024 * 1024; }
};

} // namespace

class TstMemoriesAlbumsExport : public QObject
{
    Q_OBJECT

private slots:
    void journalAutoDraftOccasionLinksAndClockAdjustment();
    void mediaPurgeRule7GuardDuplicatesFailuresAndSummary();
    void albumAudiencePrivacyCurationReorderAndClipTrim();
    void printPdfVendorsAnd300DpiPreflightWarnings();
    void editorPackVendorsExcludeHeldBackAndWriteNumberedAssets();
    void webAlbumSlideshowExportAndRevocation();
    void oneYearResurfacingAndNextTripRetrospectiveDefaults();
    void viewModelChromeBindsContainNoPercentSign();
    void studioViewModelActiveExportsAndEdgeCases();
};

void TstMemoriesAlbumsExport::journalAutoDraftOccasionLinksAndClockAdjustment()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeTripRepository repo;
    TripData halifax;
    halifax.date = QDate(2026, 9, 28);
    halifax.dayKind = QStringLiteral("port");
    halifax.portTitle = QStringLiteral("Halifax, Canada");
    Occasion walk;
    walk.id = QStringLiteral("occ_boardwalk");
    walk.name = QStringLiteral("Harbour boardwalk");
    walk.time = QStringLiteral("9:30 AM");
    Occasion lunch;
    lunch.id = QStringLiteral("occ_chowder");
    lunch.name = QStringLiteral("Chowder lunch");
    lunch.time = QStringLiteral("12:30 PM");
    halifax.occasions = {walk, lunch};

    TripData seaDay;
    seaDay.date = QDate(2026, 9, 30);
    seaDay.dayKind = QStringLiteral("sea");
    seaDay.shipShortName = QStringLiteral("Norwegian Escape");

    TripData driveDay;
    driveDay.date = QDate(2027, 5, 13);
    driveDay.dayKind = QStringLiteral("drive");
    driveDay.portTitle = QStringLiteral("Highway 3, Canada");
    driveDay.segmentTimeOffsetMin = -360;

    repo.setDays({halifax, seaDay, driveDay});

    FakeCaptureIndex idx;
    idx.root = tmp.path();

    CaptureRecord p1;
    p1.id = QStringLiteral("cap_photo_1");
    p1.kind = QStringLiteral("photo");
    p1.dayDate = QStringLiteral("2026-09-28");
    p1.placeName = QStringLiteral("Halifax");
    idx.append(p1);

    CaptureRecord v1;
    v1.id = QStringLiteral("cap_voice_1");
    v1.kind = QStringLiteral("voice");
    v1.dayDate = QStringLiteral("2026-09-28");
    v1.transcript = QStringLiteral("Saw the lighthouse at Peggy's Cove");
    idx.append(v1);

    ClockObservation solvedObs;
    solvedObs.id = QStringLiteral("clk_1");
    solvedObs.dayDate = QStringLiteral("2026-09-28");
    solvedObs.detectedOffsetMin = -180;
    solvedObs.confidence = 0.92;
    solvedObs.source = QStringLiteral("gps");
    idx.appendClock(solvedObs);

    MemoriesViewModel vm(nullptr);
    vm.setStorageDir(tmp.path());
    vm.setTripRepository(&repo);
    vm.setIndex(&idx);

    QVERIFY(vm.journalDays().contains(QStringLiteral("2026-09-28")));
    vm.selectJournalDay(QStringLiteral("2026-09-28"));

    const QString draft = vm.draftJournalForDay(QStringLiteral("2026-09-28"));
    QVERIFY(draft.contains(QStringLiteral("Halifax")));
    QVERIFY(draft.contains(QStringLiteral("Harbour boardwalk")));
    QVERIFY(draft.contains(QStringLiteral("Chowder lunch")));
    QVERIFY(draft.contains(QStringLiteral("1 photo")));
    QVERIFY(draft.contains(QStringLiteral("1 voice note")));
    QVERIFY(draft.contains(QStringLiteral("Saw the lighthouse at Peggy's Cove.")));

    const QString seaDraft = vm.draftJournalForDay(QStringLiteral("2026-09-30"));
    QVERIFY(seaDraft.contains(QStringLiteral("Sea day")));

    const QString driveDraft = vm.draftJournalForDay(QStringLiteral("2027-05-13"));
    QVERIFY(driveDraft.contains(QStringLiteral("Drive day")));

    // Edit journal text and attach memory to occasion; verify persistence across reload.
    QVERIFY(vm.saveJournalForDay(QStringLiteral("2026-09-28"),
                                 QStringLiteral("Sunny walk along the Halifax pier.")));
    QVERIFY(vm.attachMemoryToOccasion(QStringLiteral("cap_photo_1"),
                                      QStringLiteral("occ_boardwalk")));
    QCOMPARE(vm.occasionForMemory(QStringLiteral("cap_photo_1")),
             QStringLiteral("occ_boardwalk"));

    vm.selectJournalDay(QStringLiteral("2026-09-28"));
    QVERIFY(vm.journalClockLine().contains(QStringLiteral("UTC-3")));
    QVERIFY(vm.journalClockLine().contains(QStringLiteral("High confidence")));

    const QString adjustedLine = vm.adjustDayClockOffset(QStringLiteral("2026-09-28"), 60);
    QVERIFY(adjustedLine.contains(QStringLiteral("UTC-2")));
    QVERIFY(adjustedLine.contains(QStringLiteral("Manual offset")));

    // Reload from journals.json into a fresh service instance.
    JournalService reloaded(tmp.path());
    QCOMPARE(reloaded.journalTextForDay(QStringLiteral("2026-09-28")),
             QStringLiteral("Sunny walk along the Halifax pier."));
    QCOMPARE(reloaded.occasionForMemory(QStringLiteral("cap_photo_1")),
             QStringLiteral("occ_boardwalk"));
    QCOMPARE(reloaded.memoriesForOccasion(QStringLiteral("occ_boardwalk")),
             QStringList{QStringLiteral("cap_photo_1")});
    QCOMPARE(reloaded.clockStatusForDay(QStringLiteral("2026-09-28"), &repo, &idx).offsetMinutes,
             -120);
}

void TstMemoriesAlbumsExport::mediaPurgeRule7GuardDuplicatesFailuresAndSummary()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
    QVERIFY(QDir().mkpath(idx.root));

    const QByteArray sharpBytes = makeSolidJpeg(1200, 900, QColor(40, 90, 150), true);
    const QByteArray softBytes = makeSolidJpeg(600, 450, QColor(80, 80, 80), false);

    // 1. Burst cluster within 3 seconds on same day: sharp keeper + softer burst extra.
    writeDiskPhoto(idx, QStringLiteral("burst_keep"), QStringLiteral("2026-10-01"), sharpBytes);
    CaptureRecord burstExtra =
        writeDiskPhoto(idx, QStringLiteral("burst_extra"), QStringLiteral("2026-10-01"), softBytes);
    Q_UNUSED(burstExtra);

    // 2. Exact sha256 duplicate on another day.
    CaptureRecord shaOrig =
        writeDiskPhoto(idx, QStringLiteral("sha_orig"), QStringLiteral("2026-10-01"), sharpBytes);
    Q_UNUSED(shaOrig);
    CaptureRecord shaDup;
    shaDup.id = QStringLiteral("sha_dup_1");
    shaDup.kind = QStringLiteral("photo");
    shaDup.dayDate = QStringLiteral("2026-10-02");
    shaDup.shipAt = QStringLiteral("2026-10-02T15:00:00Z");
    shaDup.sha256 = QStringLiteral("deadbeef1234");
    shaDup.bytes = 2 * 1024 * 1024;
    idx.append(shaDup);

    CaptureRecord shaAnchor = shaDup;
    shaAnchor.id = QStringLiteral("sha_dup_0");
    shaAnchor.dayDate = QStringLiteral("2026-10-01");
    shaAnchor.shipAt = QStringLiteral("2026-10-01T16:00:00Z");
    shaAnchor.bytes = 3 * 1024 * 1024;
    idx.append(shaAnchor);

    // 3. Technical failures: missing/0-byte file, closed-eye verdict, ultra-short <1500ms video.
    CaptureRecord brokenFile;
    brokenFile.id = QStringLiteral("broken_zero");
    brokenFile.kind = QStringLiteral("photo");
    brokenFile.dayDate = QStringLiteral("2026-10-02");
    brokenFile.path = QStringLiteral("2026-10-02/missing.jpg");
    brokenFile.bytes = 0;
    idx.append(brokenFile);

    CaptureRecord closedEyes;
    closedEyes.id = QStringLiteral("closed_eyes");
    closedEyes.kind = QStringLiteral("photo");
    closedEyes.dayDate = QStringLiteral("2026-10-02");
    closedEyes.shipAt = QStringLiteral("2026-10-02T18:00:00Z");
    closedEyes.bytes = 1024 * 1024;
    idx.append(closedEyes);
    ScreenVerdict blinkVerdict;
    blinkVerdict.outcome = ScreenOutcome::HeldBack;
    blinkVerdict.classified = true;
    blinkVerdict.categories = {ScreenCategory::Unflattering};
    blinkVerdict.reason = ScreenCategory::Unflattering;
    idx.setScreenVerdict(closedEyes.id, blinkVerdict);

    CaptureRecord shortClip;
    shortClip.id = QStringLiteral("short_video");
    shortClip.kind = QStringLiteral("video");
    shortClip.dayDate = QStringLiteral("2026-10-02");
    shortClip.durationMs = 900;
    shortClip.bytes = 1024 * 1024;
    idx.append(shortClip);

    // 4. Protected item and album-locked item: must NEVER be proposed even if short video!
    CaptureRecord protectedClip = shortClip;
    protectedClip.id = QStringLiteral("protected_short_video");
    idx.append(protectedClip);
    idx.setProtected(protectedClip.id, true);

    CaptureRecord albumLockedClip = shortClip;
    albumLockedClip.id = QStringLiteral("album_locked_video");
    idx.append(albumLockedClip);

    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    FakeNullDriveTransport transport;
    DriveBackupController drive(&idx, tmp.path(), secrets);
    drive.setTransport(&transport);

    MemoriesViewModel vm(nullptr);
    vm.setStorageDir(tmp.path());
    vm.setIndex(&idx);
    vm.setDriveBackup(&drive);
    vm.setScope(QStringLiteral("scope_kelby"));

    // Lock album_locked_video inside a couple album.
    const QString coupleAlbum = vm.createAlbum(QStringLiteral("Couple"), QStringLiteral("couple"));
    QVERIFY(!coupleAlbum.isEmpty());
    QVERIFY(vm.addAlbumItem(coupleAlbum, albumLockedClip.id));

    // Rule 7: Scope has NO Google Drive backup target -> withholds recommendations and warns!
    QCOMPARE(vm.unbackedScopeWarningLine(),
             QStringLiteral("No Google Drive backup for this scope"));
    vm.select(QStringLiteral("burst_keep"));
    vm.openConfirm();
    QVERIFY(vm.trashWarningLine().contains(
        QStringLiteral("No Google Drive backup for this scope")));
    vm.closeConfirm();

    vm.runPurgePass();
    QVERIFY(vm.purgeWithheld());
    QCOMPARE(vm.purgeCandidates()->rowCount(), 0);
    const QString withheldExec = vm.executePurge(false);
    QCOMPARE(withheldExec, QStringLiteral("No Google Drive backup for this scope"));
    QCOMPARE(idx.listTrash().size(), 0);

    // Connect Google Drive backup for scope_kelby -> warning clears and candidates surface!
    QVERIFY(drive.connectTarget(QStringLiteral("scope_kelby"),
                                QStringLiteral("google_drive"),
                                QStringLiteral("kelby@example.com"),
                                QStringLiteral("folder_1"),
                                QStringLiteral("tok_secret")));
    QVERIFY(vm.unbackedScopeWarningLine().isEmpty());
    QVERIFY(vm.trashWarningLine().isEmpty());

    vm.runPurgePass();
    QVERIFY(!vm.purgeWithheld());
    // Proposed: broken_zero, short_video, closed_eyes, sha_dup_1, and 2 of the 3 burst photos on 2026-10-01.
    // Protected & album-locked items must NOT appear in candidates!
    QStringList proposedIds;
    for (int r = 0; r < vm.purgeCandidates()->rowCount(); ++r) {
        const QModelIndex mi = vm.purgeCandidates()->index(r, 0);
        proposedIds.append(vm.purgeCandidates()->data(mi, MemoryListModel::IdRole).toString());
    }
    QVERIFY(proposedIds.contains(QStringLiteral("broken_zero")));
    QVERIFY(proposedIds.contains(QStringLiteral("short_video")));
    QVERIFY(proposedIds.contains(QStringLiteral("closed_eyes")));
    QVERIFY(proposedIds.contains(QStringLiteral("sha_dup_1")));
    QVERIFY(proposedIds.contains(QStringLiteral("burst_extra")));
    QVERIFY(!proposedIds.contains(QStringLiteral("sha_dup_0")));
    QVERIFY(!proposedIds.contains(QStringLiteral("protected_short_video")));
    QVERIFY(!proposedIds.contains(QStringLiteral("album_locked_video")));

    const int totalReviewed = 10;
    const int proposedCount = proposedIds.size();
    const QString summary = vm.executePurge(false);
    QVERIFY(summary.startsWith(QStringLiteral("Reviewed %1, proposed %2, kept %3, ")
                                   .arg(totalReviewed)
                                   .arg(proposedCount)
                                   .arg(totalReviewed - proposedCount)));
    QVERIFY(summary.endsWith(QStringLiteral(" MB recovered")));
    QCOMPARE(idx.listTrash().size(), proposedCount);
}

void TstMemoriesAlbumsExport::albumAudiencePrivacyCurationReorderAndClipTrim()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("media"));
    const QByteArray hiRes = makeSolidJpeg(3000, 2000, QColor(30, 80, 140), true);

    writeDiskPhoto(idx, QStringLiteral("clean_1"), QStringLiteral("2026-09-28"), hiRes, QStringLiteral("clean"), QStringLiteral("Harbour"));
    writeDiskPhoto(idx, QStringLiteral("clean_2"), QStringLiteral("2026-09-29"), hiRes, QStringLiteral("clean"), QStringLiteral("Citadel"));
    writeDiskPhoto(idx, QStringLiteral("unscreened_priv"), QStringLiteral("2026-09-28"), hiRes, QString(), QStringLiteral("Private cabin"));
    writeDiskPhoto(idx, QStringLiteral("held_doc"), QStringLiteral("2026-09-28"), hiRes, QStringLiteral("held_back"), QStringLiteral("Passport scan"));

    CaptureRecord clip;
    clip.id = QStringLiteral("clean_clip");
    clip.kind = QStringLiteral("video");
    clip.dayDate = QStringLiteral("2026-09-29");
    clip.durationMs = 20000;
    clip.screenState = QStringLiteral("clean");
    idx.append(clip);

    AlbumExportService svc(tmp.path());
    QVERIFY(svc.createAlbum(QStringLiteral("Bad"), QStringLiteral("strangers")).isEmpty());

    const QString groupAlb = svc.createAlbum(QStringLiteral("The Four of Us"),
                                             QStringLiteral("group"),
                                             QStringLiteral("Transatlantic 2026"));
    const QString pubAlb = svc.createAlbum(QStringLiteral("Family Highlights"),
                                           QStringLiteral("public_safe"));
    QVERIFY(!groupAlb.isEmpty());
    QVERIFY(!pubAlb.isEmpty());

    // Fail-closed privacy: unscreened and held_back items are strictly refused in group & public_safe!
    QVERIFY(!svc.addAlbumItem(groupAlb, QStringLiteral("unscreened_priv"), &idx));
    QVERIFY(!svc.addAlbumItem(groupAlb, QStringLiteral("held_doc"), &idx));
    QVERIFY(!svc.addAlbumItem(pubAlb, QStringLiteral("unscreened_priv"), &idx));
    QVERIFY(!svc.addAlbumItem(pubAlb, QStringLiteral("held_doc"), &idx));
    QVERIFY(!svc.setHeroPhoto(groupAlb, QStringLiteral("unscreened_priv"), &idx));

    // Auto-populate draws ONLY clean/promoted items and clamps target length 10..100.
    QVERIFY(svc.setTargetLength(groupAlb, 5));
    QCOMPARE(svc.getAlbum(groupAlb).targetLength, 10);
    QVERIFY(svc.setTargetLength(groupAlb, 250));
    QCOMPARE(svc.getAlbum(groupAlb).targetLength, 100);

    QCOMPARE(svc.autoPopulateAlbum(groupAlb, &idx), 3); // clean_1, clean_2, clean_clip
    const AlbumRecord populated = svc.getAlbum(groupAlb);
    QVERIFY(!populated.itemIds.contains(QStringLiteral("unscreened_priv")));
    QVERIFY(!populated.itemIds.contains(QStringLiteral("held_doc")));
    QCOMPARE(populated.chapters.size(), 2);

    // Reorder items, set hero photo, edit chapter narrative, and set non-destructive clip trim.
    const QString firstBefore = populated.itemIds.at(0);
    const QString secondBefore = populated.itemIds.at(1);
    QVERIFY(svc.moveAlbumItem(groupAlb, 0, 1));
    QCOMPARE(svc.getAlbum(groupAlb).itemIds.at(0), secondBefore);
    QCOMPARE(svc.getAlbum(groupAlb).itemIds.at(1), firstBefore);

    QVERIFY(svc.setHeroPhoto(groupAlb, QStringLiteral("clean_2"), &idx));
    QVERIFY(svc.updateChapter(groupAlb,
                              QStringLiteral("2026-09-28"),
                              QStringLiteral("Day 3 - Halifax"),
                              QStringLiteral("Clear autumn morning in Nova Scotia.")));
    QVERIFY(svc.setClipTrim(groupAlb, QStringLiteral("clean_clip"), 2000, 35000, &idx));
    QCOMPARE(svc.getAlbum(groupAlb).clipTrims.value(QStringLiteral("clean_clip")).endMs, 20000);

    // Persistence across reload of albums.json.
    AlbumExportService reloaded(tmp.path());
    const AlbumRecord loaded = reloaded.getAlbum(groupAlb);
    QCOMPARE(loaded.heroCaptureId, QStringLiteral("clean_2"));
    QCOMPARE(loaded.clipTrims.value(QStringLiteral("clean_clip")).startMs, 2000);
    QCOMPARE(loaded.clipTrims.value(QStringLiteral("clean_clip")).endMs, 20000);
}

void TstMemoriesAlbumsExport::printPdfVendorsAnd300DpiPreflightWarnings()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("media"));

    // 3200x2200 exceeds 300 DPI across 9.5x6.5 in (Lulu) and 9.0x6.0 in (Blurb & Printique).
    const QByteArray printReadyJpeg = makeSolidJpeg(3200, 2200, QColor(25, 65, 120), true);
    // 900x600 is ~100 DPI (< 300 DPI) and must trigger a low-DPI warning.
    const QByteArray softLowResJpeg = makeSolidJpeg(900, 600, QColor(140, 90, 50), false);

    writeDiskPhoto(idx, QStringLiteral("hi_1"), QStringLiteral("2026-10-01"),
                   printReadyJpeg, QStringLiteral("clean"), QStringLiteral("Ponta Delgada Harbour"));
    writeDiskPhoto(idx, QStringLiteral("hi_2"), QStringLiteral("2026-10-02"),
                   printReadyJpeg, QStringLiteral("clean"), QStringLiteral("Funchal Cable Car"));

    AlbumExportService svc(tmp.path());
    const QString albumId = svc.createAlbum(QStringLiteral("Atlantic Crossing"),
                                            QStringLiteral("group"),
                                            QStringLiteral("Autumn 2026"));
    QVERIFY(svc.addAlbumItem(albumId, QStringLiteral("hi_1"), &idx));
    QVERIFY(svc.addAlbumItem(albumId, QStringLiteral("hi_2"), &idx));
    QVERIFY(svc.updateChapter(albumId,
                              QStringLiteral("2026-10-01"),
                              QStringLiteral("Azores Landfall"),
                              QStringLiteral("Arrived in Ponta Delgada after four sea days.")));

    // Zero low-DPI warnings when every photo exceeds 300 DPI.
    QVERIFY(svc.lowDpiWarnings(albumId, QStringLiteral("blurb_10x8"), &idx).isEmpty());
    QVERIFY(svc.lowDpiWarnings(albumId, QStringLiteral("lulu_11x85"), &idx).isEmpty());
    QVERIFY(svc.lowDpiWarnings(albumId, QStringLiteral("printique_10x8"), &idx).isEmpty());

    // Add a low-res 900x600 photo and verify <300 DPI warning detection.
    writeDiskPhoto(idx, QStringLiteral("low_dpi_shot"), QStringLiteral("2026-10-02"),
                   softLowResJpeg, QStringLiteral("clean"), QStringLiteral("Digital zoom crop"));
    QVERIFY(svc.addAlbumItem(albumId, QStringLiteral("low_dpi_shot"), &idx));

    const QVector<LowDpiWarning> warnings =
        svc.lowDpiWarnings(albumId, QStringLiteral("blurb_10x8"), &idx);
    QCOMPARE(warnings.size(), 1);
    QCOMPARE(warnings.first().captureId, QStringLiteral("low_dpi_shot"));
    QVERIFY(warnings.first().effectiveDpi > 0 && warnings.first().effectiveDpi < 300);

    // Export real PDFs via QPdfWriter for all 3 print vendors and verify real %PDF- output!
    const QStringList vendors = {
        QStringLiteral("blurb_10x8"),
        QStringLiteral("lulu_11x85"),
        QStringLiteral("printique_10x8"),
    };
    for (const QString &vendor : vendors) {
        const QString pdfPath = QDir(tmp.path()).filePath(vendor + QStringLiteral(".pdf"));
        QVERIFY2(svc.exportPrintPdf(albumId, vendor, pdfPath, &idx), qPrintable(vendor));
        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        const QByteArray pdfBytes = pdfFile.readAll();
        QVERIFY2(pdfBytes.startsWith("%PDF-"), qPrintable(vendor));
        QVERIFY2(pdfBytes.size() > 2048, qPrintable(vendor));
        QVERIFY2(pdfBytes.contains("/Page"), qPrintable(vendor));
    }

    QVERIFY(!svc.exportPrintPdf(albumId, QStringLiteral("unknown_vendor"),
                                QDir(tmp.path()).filePath(QStringLiteral("bad.pdf")), &idx));
}

void TstMemoriesAlbumsExport::editorPackVendorsExcludeHeldBackAndWriteNumberedAssets()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("media"));
    const QByteArray heroJpeg = makeSolidJpeg(2400, 1600, QColor(20, 60, 100), true);
    const QByteArray secondJpeg = makeSolidJpeg(2400, 1600, QColor(40, 110, 70), true);
    const QByteArray secretDocJpeg = makeSolidJpeg(2400, 1600, QColor(200, 30, 30), false);

    writeDiskPhoto(idx, QStringLiteral("shot_hero"), QStringLiteral("2026-10-06"),
                   heroJpeg, QStringLiteral("clean"), QStringLiteral("Madeira cliffs"));
    writeDiskPhoto(idx, QStringLiteral("shot_two"), QStringLiteral("2026-10-07"),
                   secondJpeg, QStringLiteral("clean"), QStringLiteral("Gibraltar rock"));
    writeDiskPhoto(idx, QStringLiteral("shot_held_back"), QStringLiteral("2026-10-07"),
                   secretDocJpeg, QString(), QStringLiteral("Boarding pass"));

    AlbumExportService svc(tmp.path());
    // Use a couple album where shot_held_back was initially unscreened, then marked held_back before export!
    const QString albumId = svc.createAlbum(QStringLiteral("Couple Book"), QStringLiteral("couple"));
    QVERIFY(svc.setHeroPhoto(albumId, QStringLiteral("shot_hero"), &idx));
    QVERIFY(svc.addAlbumItem(albumId, QStringLiteral("shot_two"), &idx));
    QVERIFY(svc.addAlbumItem(albumId, QStringLiteral("shot_held_back"), &idx));

    ScreenVerdict hold;
    hold.outcome = ScreenOutcome::HeldBack;
    hold.classified = true;
    hold.categories = {ScreenCategory::Document};
    hold.reason = ScreenCategory::Document;
    idx.setScreenVerdict(QStringLiteral("shot_held_back"), hold);

    const QStringList packVendors = {
        QStringLiteral("shutterfly"),
        QStringLiteral("mixbook"),
        QStringLiteral("artifact_uprising"),
    };
    for (const QString &vendor : packVendors) {
        const QString outDir = QDir(tmp.path()).filePath(QStringLiteral("pack_") + vendor);
        QVERIFY2(svc.exportEditorPack(albumId, vendor, outDir, &idx), qPrintable(vendor));

        QFile heroOut(QDir(outDir).filePath(QStringLiteral("001_hero.jpg")));
        QVERIFY2(heroOut.open(QIODevice::ReadOnly), qPrintable(vendor));
        QCOMPARE(heroOut.readAll(), heroJpeg);

        QFile secondOut(QDir(outDir).filePath(QStringLiteral("002_shot_two.jpg")));
        QVERIFY2(secondOut.open(QIODevice::ReadOnly), qPrintable(vendor));
        QCOMPARE(secondOut.readAll(), secondJpeg);

        // Held-back media must NEVER be written into the editor pack directory or captions.txt!
        const QStringList exportedFiles = QDir(outDir).entryList(QDir::Files);
        for (const QString &fn : exportedFiles)
            QVERIFY2(!fn.contains(QStringLiteral("held_back")), qPrintable(fn));

        QFile layoutPdf(QDir(outDir).filePath(QStringLiteral("layout.pdf")));
        QVERIFY(layoutPdf.open(QIODevice::ReadOnly));
        QVERIFY(layoutPdf.read(5) == QByteArrayLiteral("%PDF-"));

        QFile captionsTxt(QDir(outDir).filePath(QStringLiteral("captions.txt")));
        QVERIFY(captionsTxt.open(QIODevice::ReadOnly));
        const QString captions = QString::fromUtf8(captionsTxt.readAll());
        QVERIFY(captions.contains(QStringLiteral("001_hero.jpg")));
        QVERIFY(captions.contains(QStringLiteral("002_shot_two.jpg")));
        QVERIFY(captions.contains(QStringLiteral("Madeira cliffs")));
        QVERIFY(!captions.contains(QStringLiteral("Boarding pass")));
    }
}

void TstMemoriesAlbumsExport::webAlbumSlideshowExportAndRevocation()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("media"));
    const QByteArray imgBytes = makeSolidJpeg(1600, 1200, QColor(50, 90, 140), true);
    writeDiskPhoto(idx, QStringLiteral("web_1"), QStringLiteral("2026-10-10"),
                   imgBytes, QStringLiteral("clean"), QStringLiteral("Ibiza sunset"));

    MemoriesViewModel vm(nullptr);
    vm.setStorageDir(tmp.path());
    vm.setIndex(&idx);

    const QString albumId = vm.createAlbum(QStringLiteral("Shared Family Web"),
                                           QStringLiteral("public_safe"),
                                           QStringLiteral("October 2026"));
    QVERIFY(vm.addAlbumItem(albumId, QStringLiteral("web_1")));

    const QString webDir = QDir(tmp.path()).filePath(QStringLiteral("web_share"));
    QVERIFY(vm.exportWebAlbum(albumId, webDir, 14));

    QJsonObject manifest;
    QVERIFY(JsonFileStore::read(QDir(webDir).filePath(QStringLiteral("manifest.json")), &manifest));
    QCOMPARE(manifest.value(QStringLiteral("revoked")).toBool(), false);
    QCOMPARE(manifest.value(QStringLiteral("slides")).toArray().size(), 1);

    QFile htmlFile(QDir(webDir).filePath(QStringLiteral("index.html")));
    QVERIFY(htmlFile.open(QIODevice::ReadOnly));
    const QString html = QString::fromUtf8(htmlFile.readAll());
    QVERIFY(html.contains(QStringLiteral("Shared Family Web")));
    QVERIFY(html.contains(QStringLiteral("Ibiza sunset")));
    QVERIFY(html.contains(QStringLiteral("./media/001_web_1.jpg")));
    QVERIFY(QFileInfo::exists(QDir(webDir).filePath(QStringLiteral("media/001_web_1.jpg"))));

    // Revoking flips manifest.json to revoked=true, clears slides, removes exported media, and replaces index.html.
    QVERIFY(vm.revokeWebAlbum(albumId));
    QJsonObject revokedManifest;
    QVERIFY(JsonFileStore::read(QDir(webDir).filePath(QStringLiteral("manifest.json")),
                                &revokedManifest));
    QCOMPARE(revokedManifest.value(QStringLiteral("revoked")).toBool(), true);
    QCOMPARE(revokedManifest.value(QStringLiteral("slides")).toArray().size(), 0);
    QVERIFY(!QFileInfo::exists(QDir(webDir).filePath(QStringLiteral("media/001_web_1.jpg"))));
}

void TstMemoriesAlbumsExport::oneYearResurfacingAndNextTripRetrospectiveDefaults()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("media"));
    const QByteArray imgBytes = makeSolidJpeg(1200, 800, QColor(70, 110, 160), false);
    writeDiskPhoto(idx, QStringLiteral("santorini_hero"), QStringLiteral("2025-10-08"),
                   imgBytes, QStringLiteral("clean"), QStringLiteral("Blue domes above the caldera."));
    CaptureRecord updated = idx.get(QStringLiteral("santorini_hero"));
    Q_UNUSED(updated);

    MemoriesViewModel vm(nullptr);
    vm.setStorageDir(tmp.path());
    vm.setIndex(&idx);
    QVERIFY(vm.saveJournalForDay(QStringLiteral("2025-10-08"),
                                 QStringLiteral("Walked from Fira to Oia before noon.")));

    // Exact 1-year anniversary hit on 2026-10-08 -> matches 2025-10-08!
    vm.setToday(QDate(2026, 10, 8));
    QVERIFY(vm.resurfacedAvailable());
    QCOMPARE(vm.resurfacedHeadline(), QStringLiteral("One year ago today, you were in Halifax."));
    QCOMPARE(vm.resurfacedSnippet(), QStringLiteral("Walked from Fira to Oia before noon."));
    QVERIFY(vm.resurfacedHeroUrl().startsWith(QStringLiteral("file:")));

    // Non-anniversary date is quiet unless anniversary preview toggle is enabled.
    vm.setToday(QDate(2025, 10, 9));
    QVERIFY(!vm.resurfacedAvailable());
    vm.setAnniversaryPreview(true);
    QVERIFY(vm.resurfacedAvailable());
    QVERIFY(vm.resurfacedPreview());

    // Save Trip Retrospective & "Use this next time" -> writes retrospective_defaults.json!
    QVERIFY(vm.useRetrospectiveNextTime(
        QStringLiteral("Under budget by 180 EUR"),
        QStringLiteral("Heavy wool sweater stayed in suitcase"),
        QStringLiteral("Kayak tour in Ponta Delgada 5/5"),
        QStringLiteral("Deck 12 midship balcony was quiet"),
        QStringLiteral("50 EUR cash was plenty for markets"),
        QStringLiteral("Fly into embarkation port one day early")));

    QCOMPARE(vm.retroUnwornText(), QStringLiteral("Heavy wool sweater stayed in suitcase"));
    QVERIFY(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("retrospective_defaults.json"))));

    RetrospectiveService fresh(tmp.path());
    QVERIFY(fresh.hasNextTripDefaults());
    const TripRetrospective seeded = fresh.retrospectiveForTrip(QStringLiteral("brand_new_trip_2028"));
    QCOMPARE(seeded.unwornItemsNote, QStringLiteral("Heavy wool sweater stayed in suitcase"));
    QCOMPARE(seeded.cabinVerdict, QStringLiteral("Deck 12 midship balcony was quiet"));
    QCOMPARE(seeded.lessonsLearned, QStringLiteral("Fly into embarkation port one day early"));
}

void TstMemoriesAlbumsExport::viewModelChromeBindsContainNoPercentSign()
{
    MemoriesViewModel vm(nullptr);
    const QStringList chromeStrings = {
        vm.journalTabLabel(),
        vm.albumsTabLabel(),
        vm.purgeTabLabel(),
        vm.retroTabLabel(),
        vm.peopleTabLabel(),
        vm.personalScopeLabel(),
        vm.coupleScopeLabel(),
        vm.tripScopeLabel(),
        vm.personNamePlaceholder(),
        vm.findPersonLabel(),
        vm.draftJournalLabel(),
        vm.saveJournalLabel(),
        vm.journalEmptyLine(),
        vm.clockMinusHourLabel(),
        vm.clockMinusQuarterLabel(),
        vm.clockPlusQuarterLabel(),
        vm.clockPlusHourLabel(),
        vm.occasionTagHeading(),
        vm.purgeDayPassLabel(),
        vm.purgeTripPassLabel(),
        vm.purgeExecuteLabel(),
        vm.purgeOverrideLabel(),
        vm.purgeEmptyLine(),
        vm.newAlbumLabel(),
        vm.groupAudienceLabel(),
        vm.publicAudienceLabel(),
        vm.curateAlbumLabel(),
        vm.targetMinusLabel(),
        vm.targetPlusLabel(),
        vm.moveUpLabel(),
        vm.moveDownLabel(),
        vm.setHeroLabel(),
        vm.exportPdfLabel(),
        vm.exportPackLabel(),
        vm.exportWebLabel(),
        vm.revokeWebLabel(),
        vm.albumsEmptyLine(),
        vm.blurbVendorLabel(),
        vm.luluVendorLabel(),
        vm.printiqueVendorLabel(),
        vm.shutterflyVendorLabel(),
        vm.mixbookVendorLabel(),
        vm.artifactVendorLabel(),
        vm.previewAnniversaryLabel(),
        vm.spendReflectionLabel(),
        vm.unwornItemsLabel(),
        vm.topExcursionsLabel(),
        vm.cabinVerdictLabel(),
        vm.cashNoteLabel(),
        vm.lessonsLearnedLabel(),
        vm.saveRetroLabel(),
        vm.useNextTimeLabel(),
        vm.unbackedScopeWarningLine(),
    };
    for (const QString &s : chromeStrings) {
        QVERIFY(!s.isEmpty());
        QVERIFY2(!s.contains(QLatin1Char('%')), qPrintable(s));
    }
}

void TstMemoriesAlbumsExport::studioViewModelActiveExportsAndEdgeCases()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeTripRepository repo;
    TripData embarkDay;
    embarkDay.date = QDate(2026, 9, 26);
    embarkDay.dayKind = QStringLiteral("embark");
    embarkDay.portTitle = QStringLiteral("New York, USA");
    TripData restDay;
    restDay.date = QDate(2026, 9, 27);
    restDay.dayKind = QStringLiteral("rest");
    restDay.portTitle = QStringLiteral("Bozeman, USA");
    TripData disembarkDay;
    disembarkDay.date = QDate(2026, 10, 12);
    disembarkDay.dayKind = QStringLiteral("disembark");
    disembarkDay.portTitle = QStringLiteral("Barcelona, Spain");
    repo.setDays({embarkDay, restDay, disembarkDay});

    FakeCaptureIndex idx;
    idx.root = QDir(tmp.path()).filePath(QStringLiteral("media"));
    const QByteArray lowJpeg = makeSolidJpeg(800, 600, QColor(90, 90, 120), false);
    writeDiskPhoto(idx, QStringLiteral("ny_1"), QStringLiteral("2026-09-26"),
                   lowJpeg, QStringLiteral("clean"), QStringLiteral("Pier 88"));
    writeDiskPhoto(idx, QStringLiteral("ny_2"), QStringLiteral("2026-09-26"),
                   lowJpeg, QStringLiteral("clean"), QStringLiteral("Skyline"));

    CaptureRecord noteRec;
    noteRec.id = QStringLiteral("ny_note");
    noteRec.kind = QStringLiteral("note");
    noteRec.dayDate = QStringLiteral("2026-09-26");
    noteRec.caption = QStringLiteral("Boarded at noon");
    idx.append(noteRec);

    CaptureRecord vidRec;
    vidRec.id = QStringLiteral("ny_vid");
    vidRec.kind = QStringLiteral("video");
    vidRec.dayDate = QStringLiteral("2026-09-26");
    vidRec.durationMs = 8000;
    vidRec.screenState = QStringLiteral("clean");
    idx.append(vidRec);

    MemoriesViewModel vm(nullptr);
    vm.setStorageDir(tmp.path());
    vm.setTripRepository(&repo);
    vm.setIndex(&idx);

    QVERIFY(vm.draftJournalForDay(QStringLiteral("2026-09-26")).contains(QStringLiteral("Embarkation day")));
    QVERIFY(vm.draftJournalForDay(QStringLiteral("2026-09-27")).contains(QStringLiteral("Rest day")));
    QVERIFY(vm.draftJournalForDay(QStringLiteral("2026-10-12")).contains(QStringLiteral("Disembarkation day")));
    QVERIFY(vm.attachMemoryToOccasion(QStringLiteral("ny_1"), QStringLiteral("occ_1")));
    QVERIFY(vm.attachMemoryToOccasion(QStringLiteral("ny_1"), QString()));
    QVERIFY(vm.occasionForMemory(QStringLiteral("ny_1")).isEmpty());

    // Unbacked override + togglePurgeCandidate on day pass.
    vm.runPurgePass(QStringLiteral("2026-09-26"), true);
    QVERIFY(!vm.purgeWithheld());
    QCOMPARE(vm.purgeCandidates()->rowCount(), 1);
    vm.togglePurgeCandidate(QStringLiteral("ny_2"));
    QVERIFY(vm.executePurge(true).contains(QStringLiteral("0 MB recovered")));

    // Active album VM helpers, vendors, DPI warnings, remove, delete.
    const QString alb1 = vm.createAlbum(QString(), QStringLiteral("group"));
    const QString alb2 = vm.createAlbum(QStringLiteral("Second"), QStringLiteral("couple"));
    QVERIFY(!alb1.isEmpty());
    QVERIFY(!alb2.isEmpty());
    QVERIFY(vm.selectAlbum(alb1));
    QCOMPARE(vm.activeAlbumId(), alb1);
    QVERIFY(vm.setAlbumTargetLength(alb1, 20));
    QVERIFY(vm.autoPopulateAlbum(alb1) >= 2);
    QVERIFY(vm.moveAlbumItem(alb1, 0, 1));
    QVERIFY(vm.setAlbumHero(alb1, QStringLiteral("ny_1")));
    QVERIFY(vm.updateAlbumChapter(alb1, QStringLiteral("2026-09-26"),
                                  QStringLiteral("Sailaway"), QStringLiteral("Left Hudson River.")));
    QVERIFY(vm.setClipTrim(alb1, QStringLiteral("ny_vid"), 1000, 5000));

    vm.setPrintVendor(QStringLiteral("lulu_11x85"));
    QCOMPARE(vm.selectedPrintVendor(), QStringLiteral("lulu_11x85"));
    vm.setPackVendor(QStringLiteral("mixbook"));
    QCOMPARE(vm.selectedPackVendor(), QStringLiteral("mixbook"));
    QVERIFY(!vm.lowDpiWarnings(alb1, QStringLiteral("lulu_11x85")).isEmpty());
    QVERIFY(!vm.albumDpiWarningLine().isEmpty());

    QVERIFY(vm.exportActivePrintPdf());
    QVERIFY(vm.exportActiveEditorPack());
    QVERIFY(vm.exportActiveWebAlbum());
    QVERIFY(vm.revokeActiveWebAlbum());

    QVERIFY(vm.removeAlbumItem(alb1, QStringLiteral("ny_2")));
    QVERIFY(vm.deleteAlbum(alb2));

    QVERIFY(vm.saveRetrospective(
        QStringLiteral("On budget"),
        QStringLiteral("Extra shoes"),
        QStringLiteral("Harbour ferry"),
        QStringLiteral("Quiet"),
        QStringLiteral("40 USD"),
        QStringLiteral("Pack lighter")));
    QCOMPARE(vm.retroLessonsText(), QStringLiteral("Pack lighter"));
}

QTEST_MAIN(TstMemoriesAlbumsExport)
#include "tst_memories_albums_export.moc"
