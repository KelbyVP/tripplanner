#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDateTime>
#include <QFile>
#include <QTimeZone>

#include "fake/FakeCaptureIndex.h"
#include "memories/MemoriesViewModel.h"

class TstMemoriesReview : public QObject
{
    Q_OBJECT

private slots:
    void confirmTrashThenRestore();
    void refreshPurgesExpired();
    void fileUrlRejectsNonFile();
    void trashOpenBindsTrashItems();
    void restoreActsOnATrashRow();
    void detailPaintsSelectedSourceOrPoster();
    void voiceTileBindsAudioOutputAndGuardsNonVoiceSource();
    void memoriesPageRoutesCaptureThroughSingleton();
    void kindFilterNarrowsVisibleRows();
};

void TstMemoriesReview::confirmTrashThenRestore()
{
    FakeCaptureIndex fake;
    CaptureRecord row;
    row.id = QStringLiteral("a");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.dayDate = QStringLiteral("2026-10-01");
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    vm.confirmTrashSelected();
    QCOMPARE(vm.count(), 0);
    QCOMPARE(vm.trashCount(), 1);
    vm.openTrash();
    QVERIFY(vm.trashOpen());
    vm.select(QStringLiteral("a"));
    vm.restoreSelected();
    QCOMPARE(vm.count(), 1);
}

void TstMemoriesReview::refreshPurgesExpired()
{
    FakeCaptureIndex fake;
    CaptureRecord row;
    row.id = QStringLiteral("a");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.dayDate = QStringLiteral("2026-10-01");
    fake.append(row);
    const QDateTime now(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::UTC);
    fake.setClock(FixedClock(now));
    fake.confirmTrash(QStringLiteral("a"));
    fake.setClock(FixedClock(now.addDays(8)));
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.refresh();
    QCOMPARE(vm.count(), 0);
    QCOMPARE(vm.trashCount(), 0);
    QCOMPARE(fake.tombstones().size(), 1);
}

void TstMemoriesReview::fileUrlRejectsNonFile()
{
    FakeCaptureIndex fake;
    fake.root = QStringLiteral("/tmp");
    CaptureRecord row;
    row.id = QStringLiteral("a");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.path = QStringLiteral("2026-10-01/a.jpg");
    row.dayDate = QStringLiteral("2026-10-01");
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    QVERIFY(vm.selectedSource().startsWith(QLatin1String("file:"))
            || vm.selectedSource().isEmpty());
    QVERIFY(!vm.selectedSource().startsWith(QLatin1String("http")));
}

void TstMemoriesReview::trashOpenBindsTrashItems()
{
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QByteArray screenQml = screen.readAll();
    QFile detail(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesDetailRegion.qml"));
    QVERIFY(detail.open(QIODevice::ReadOnly));
    const QByteArray qml = detail.readAll();
    QVERIFY2(qml.contains("Memories.trashItems"),
             "when trashOpen the list must bind trashItems, not items");
    QVERIFY2(screenQml.contains("Memories.closeTrash()"),
             "closeTrash must be reachable from QML");
}

void TstMemoriesReview::restoreActsOnATrashRow()
{
    QFile detail(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoryDetail.qml"));
    QVERIFY(detail.open(QIODevice::ReadOnly));
    const QByteArray qml = detail.readAll();
    const int at = qml.indexOf("Memories.restoreLabel");
    QVERIFY(at >= 0);
    const int clicked = qml.indexOf("restoreSelected()", at);
    QVERIFY(clicked > at);
    const QByteArray block = qml.mid(at - 120, clicked - (at - 120));
    QVERIFY2(!block.contains("visible: Memories.trashOpen"),
             "restore on trashOpen shows on a visible row, not a trash row");
    QVERIFY2(block.contains("Memories.trashLeaveLine"),
             "restore must follow a trash row");
}

void TstMemoriesReview::detailPaintsSelectedSourceOrPoster()
{
    // TP-21 §5.4 with the 2026-06-27 K17 supersede note: the photo path still
    // paints with Image from selectedPoster/selectedSource, and playback lives
    // on the detail's own Video surface - a video file is never loaded into
    // the photo Image.
    QFile detail(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoryDetail.qml"));
    QVERIFY(detail.open(QIODevice::ReadOnly));
    const QByteArray qml = detail.readAll();
    QVERIFY2(qml.contains("Image"), "MemoryDetail must paint media with Image");
    QVERIFY2(qml.contains("Memories.selectedSource")
                 || qml.contains("Memories.selectedPoster"),
             "Image must bind selectedSource and/or selectedPoster");
    QVERIFY2(!qml.contains("MediaPlayer"),
             "playback stays the declarative Video surface, not MediaPlayer");
    QVERIFY2(qml.contains("detailVideo"),
             "K17 superseded: the detail plays the selected memory from its own Video surface");
    const int still = qml.indexOf("id: memoryStill");
    QVERIFY2(still >= 0, "the photo Image stays");
    const int pinch = qml.indexOf("PinchHandler", still);
    const QByteArray stillBlock = qml.mid(
        still, pinch > still ? pinch - still : qml.size() - still);
    QVERIFY2(stillBlock.contains("Memories.selectedPoster"),
             "the photo Image paints the poster");
    const int sourceBinding = stillBlock.indexOf("source:");
    QVERIFY2(sourceBinding >= 0, "the photo Image binds a source");
    const int sourceFallback = stillBlock.indexOf("Memories.selectedSource", sourceBinding);
    const int photoGuard = stillBlock.indexOf("Memories.photoLabel", sourceBinding);
    QVERIFY2(sourceFallback < 0 || (photoGuard >= 0 && photoGuard < sourceFallback),
             "selectedSource is only the photo-kind fallback inside the photo Image");
    QVERIFY2(stillBlock.lastIndexOf("return Memories.selectedPoster")
                 > qMax(sourceFallback, 0),
             "the non-photo leg of the photo Image returns the poster only");
}

void TstMemoriesReview::voiceTileBindsAudioOutputAndGuardsNonVoiceSource()
{
    QFile region(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesListRegion.qml"));
    QVERIFY(region.open(QIODevice::ReadOnly));
    const QByteArray qml = region.readAll();
    const int playerAt = qml.indexOf("MediaPlayer");
    QVERIFY2(playerAt >= 0, "MemoriesListRegion must carry the voice MediaPlayer");
    const int afterPlayer = qml.indexOf("// Voice tiles", playerAt);
    const QByteArray playerBlock = qml.mid(
        playerAt, (afterPlayer > playerAt ? afterPlayer : qml.size()) - playerAt);
    QVERIFY2(playerBlock.contains("objectName: \"memoriesRowVoice\""),
             "voice MediaPlayer must keep objectName memoriesRowVoice");
    QVERIFY2(playerBlock.contains("audioOutput: AudioOutput"),
             "Qt 6 MediaPlayer requires an explicit AudioOutput binding");
    QVERIFY2(playerBlock.contains("row.kind === \"voice\" ? row.fileUrl : \"\""),
             "voice MediaPlayer must not bind photo or video URLs");
}

void TstMemoriesReview::memoriesPageRoutesCaptureThroughSingleton()
{
    // TP-21 §5.1: Memories reaches Brief 15 Capture via Capture.openCamera /
    // startVideo / startVoice on MemoriesScreen — never a second CameraView.
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QByteArray screenQml = screen.readAll();
    QFile region(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesListRegion.qml"));
    QVERIFY(region.open(QIODevice::ReadOnly));
    const QByteArray listRegionQml = region.readAll();
    QVERIFY2(screenQml.contains("Capture.openCamera()"),
             "Photo must call Capture.openCamera");
    QVERIFY2(screenQml.contains("Capture.mode = \"video\""),
             "Video must set Capture.mode before openCamera");
    QVERIFY2(screenQml.contains("Capture.startVoice()"),
             "Voice must call Capture.startVoice");
    // Take video opens the viewfinder in video mode; shutter starts the clip.
    // Auto-startVideo from Memories left Close dead (closeCamera no-op while
    // recording) and is rejected by v2 §6.1.
    const int takeVideoTap = screenQml.indexOf("memoriesTakeVideoTap");
    QVERIFY(takeVideoTap >= 0);
    const int nextTap = screenQml.indexOf("objectName:", takeVideoTap + 1);
    const QByteArray videoTapBlock = screenQml.mid(
        takeVideoTap, (nextTap > takeVideoTap ? nextTap : screenQml.size()) - takeVideoTap);
    QVERIFY2(videoTapBlock.contains("Capture.mode = \"video\""),
             "Video tap must set mode=video");
    QVERIFY2(videoTapBlock.contains("Capture.openCamera()"),
             "Video tap must openCamera");
    QVERIFY2(!videoTapBlock.contains("Capture.startVideo()"),
             "Video tap must not auto-startVideo");
    QVERIFY2(screenQml.contains("objectName: \"memoriesTakeRow\""),
             "Memories must show a labeled take row, not enroll-empty alone");
    QVERIFY2(screenQml.contains("objectName: \"memoriesEmptyAdd\""),
             "Add photos is one control on its own row below the take row");
    QVERIFY2(screenQml.contains("Capture.importPhotos()"),
             "Add photos opens the system picker");
    QVERIFY2(!screenQml.contains("importPhotosToDay"),
             "a day header does not file the photo on that day");
    QVERIFY2(!screenQml.contains("memoriesDayAdd"),
             "Add photos is not repeated on every day");
    QVERIFY2(!screenQml.contains("memoriesLocalOnly"),
             "memories-layout-1002: the upper local-only sentence is gone from the page");
    QVERIFY2(screenQml.contains("Memories.setKindFilter"),
             "kind filter must live on the Memories page");
    QVERIFY2(screenQml.contains("Memories.takePhotoLabel"),
             "the take row must not reuse the Photo filter word");
    QVERIFY2(screenQml.contains("Memories.libraryLabel"),
             "the filter row is named with the libraryLabel bind");
    QVERIFY2(!screenQml.contains("shareDayBlockedLine"),
             "the grid does not say screening is not ready");
    QVERIFY2(listRegionQml.contains("Memories.shareDay("),
             "day-header share must live on the Memories list");
    QVERIFY2(!screenQml.contains("CameraView"),
             "CameraView stays the shell overlay, not a Memories-owned stack");

    QFile frame(QStringLiteral(TP_REPO_ROOT)
                + QStringLiteral("/app/qml/AppFrame.qml"));
    QVERIFY(frame.open(QIODevice::ReadOnly));
    const QByteArray qml = frame.readAll();
    QVERIFY2(qml.contains("MemoriesHost.qml"),
             "the memories tab loads its document by URL");
    QVERIFY2(!qml.contains("MemoriesScreen {"),
             "the memories document stays out of the first-frame compile");
    QVERIFY2(!qml.contains("import TripPlanner.Memories"),
             "the shell must not import Memories on the first frame");
    QVERIFY2(!qml.contains("LeaveByScreen {"),
             "Leave-by screen stays out of the first-frame compile");
    QVERIFY2(qml.contains("LeaveByUi/qml/LeaveByScreen.qml"),
             "Leave-by loads its screen by URL");
    QVERIFY2(qml.contains("Plan/qml/PortsTab.qml"),
             "Ports loads by its module resource path");

    QFile host(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/MemoriesHost.qml"));
    QVERIFY(host.open(QIODevice::ReadOnly));
    const QByteArray hostQml = host.readAll();
    QVERIFY2(!hostQml.contains("CameraView"),
             "CameraView stays the shell overlay, not a Memories-owned stack");
    QVERIFY2(hostQml.contains("Memories.refresh()"),
             "a take from Memories must refresh the list when Capture changes");
    QVERIFY2(hostQml.contains("cameraWasOpen"),
             "closing the camera must know it had been open");
    QVERIFY2(hostQml.contains("Memories.clearSelection()"),
             "closing the camera returns to the library, not a photo left open underneath");
}

void TstMemoriesReview::kindFilterNarrowsVisibleRows()
{
    FakeCaptureIndex fake;
    CaptureRecord photo;
    photo.id = QStringLiteral("p");
    photo.kind = QStringLiteral("photo");
    photo.source = QStringLiteral("app_capture");
    photo.dayDate = QStringLiteral("2026-10-01");
    fake.append(photo);
    CaptureRecord voice;
    voice.id = QStringLiteral("v");
    voice.kind = QStringLiteral("voice");
    voice.source = QStringLiteral("app_capture");
    voice.dayDate = QStringLiteral("2026-10-01");
    fake.append(voice);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    QCOMPARE(vm.count(), 2);
    vm.setKindFilter(QStringLiteral("photo"));
    QCOMPARE(vm.kindFilter(), QStringLiteral("photo"));
    QCOMPARE(vm.count(), 1);
    vm.setKindFilter(QString());
    QCOMPARE(vm.count(), 2);
}

QTEST_MAIN(TstMemoriesReview)
#include "tst_memories_review.moc"
