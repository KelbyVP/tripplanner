#include "TpNoModalDialogs.h"
#include "ui/SessionInstall.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QAbstractItemModel>
#include <QVariantMap>
#include <QVector>

#include "capture/CaptureController.h"
#include "capture/CaptureSources.h"
#include "support/FakeCaptureSources.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeFaceBackend.h"
#include "fake/FakeFaceIndex.h"
#include "fake/FakePlatformServices.h"
#include "fake/FakeScreenBackend.h"
#include "memories/MemoriesViewModel.h"
#include "screening/NullScreenBackend.h"
#include "screening/ScreeningService.h"

class TstMemoriesViewModel : public QObject
{
    Q_OBJECT

private slots:
    void createCallsAttachOnce();
    void nullIndexIsEmptyTwoWords();
    void mixedSourcesAreOneList();
    void commitThenRefreshShowsRowWithoutTabSwitch();
    void sourceHasNoForbiddenIncludes();
    void noApproveAllOrTagFace();
    void shareDayStaysShutWithNoScreeningService();
    void anUnreadyScreeningServiceLeavesShareShut();
    void aReadyScreeningServiceOpensShareAndDropsTheLine();
    void shareDayAsksForTheGalleryOnlyWhenTheGateIsOpen();
    void captionCapAndKeep();
    void editingCaptionDoesNotRebuildTheList();
    void protectedTrashIsNoOp();
    void noteKindPaints();
    void modelsRejectInvalidIndexes();
    void remainingSlotsCoverChromeAndTray();
    void enrollFindAndTrashChrome();
    void coversPaintApproveAndPoster();
    void coversRolesApproveFindAndToggle();
    void kindFilterNarrowsAndRejectsJunk();
    void rowsCarryPosterWhenAndPlace();
    void rowsCarryFileUrlAndTranscript();
    void dayTitleTapOpensTheFirstPictureOfThatDay();
    void selectionCarriesWhenAndWhere();
    void placeWithNoNameAndNoDayIsUnknown();
    void selectionCarriesPlayableFileAndStoredTranscript();
    void selectNeighborWalksVisiblePhotos();
    void neighborOfVideoIsItsPosterNotTheFile();
    void memoriesScreenPaintsThumbnailsNotKindWords();
    void stopControlHasItsOwnWordAwayFromTheFilterNouns();
    void coldChromeAndDriveEdgesStayQuiet();
};

namespace {

int g_attachCalls = 0;

void markAttach(QObject *object)
{
    if (qobject_cast<MemoriesViewModel *>(object))
        ++g_attachCalls;
}

CaptureRecord photo(const QString &id, const QString &source, const QString &day)
{
    CaptureRecord row;
    row.id = id;
    row.kind = QStringLiteral("photo");
    row.source = source;
    row.dayDate = day;
    row.shipAt = day + QStringLiteral("T12:00:00Z");
    row.reviewState = QStringLiteral("kept");
    return row;
}

} // namespace

void TstMemoriesViewModel::createCallsAttachOnce()
{
    SessionInstall::arm(&markAttach);
    QQmlEngine engine;
    MemoriesViewModel *vm = MemoriesViewModel::create(&engine, nullptr);
    QVERIFY(vm);
    QCOMPARE(g_attachCalls, 1);
    MemoriesViewModel::create(&engine, nullptr);
    QCOMPARE(g_attachCalls, 1);
    SessionInstall::clear();
}

void TstMemoriesViewModel::nullIndexIsEmptyTwoWords()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.hasItems());
    QCOMPARE(vm.count(), 0);
    QCOMPARE(vm.emptyLine(), QStringLiteral("Nothing captured."));
    QCOMPARE(vm.emptyLine().split(QLatin1Char(' ')).size(), 2);
}

void TstMemoriesViewModel::mixedSourcesAreOneList()
{
    FakeCaptureIndex fake;
    fake.append(photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-01")));
    fake.append(photo(QStringLiteral("b"), QStringLiteral("imported"),
                      QStringLiteral("2026-10-01")));
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    QCOMPARE(vm.count(), 2);
    QVERIFY(vm.emptyLine().isEmpty());
    QCOMPARE(vm.items()->rowCount(), 3); // header + two
}

void TstMemoriesViewModel::commitThenRefreshShowsRowWithoutTabSwitch()
{
    // The binding repro's classification seam: if the write lands, the same
    // index instance Memories reads must hand the row back on the
    // AppFrame-equivalent refresh - no restart, no tab switch, empty plate
    // clears. (A committed row that still paints "Nothing captured." would be
    // a reload bug; this pins that there is no such bug.)
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(QDir(tmp.path()).filePath(QStringLiteral("captures")),
                         platform);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&idx);
    QVERIFY(!vm.hasItems());
    QCOMPARE(vm.emptyLine(), QStringLiteral("Nothing captured."));

    CaptureRecord row;
    row.id = QStringLiteral("11111111-2222-4333-8444-555555555555");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.mime = QStringLiteral("image/jpeg");
    row.path = QStringLiteral("2026-09-28/11111111-2222-4333-8444-555555555555.jpg");
    row.wallAt = QStringLiteral("2026-09-28T17:03:11Z");
    row.dayDate = QStringLiteral("2026-09-28");
    ClockObservation obs;
    obs.id = QStringLiteral("obs-1");
    obs.entryId = row.id;
    QVERIFY(idx.commitFile(row, QByteArrayLiteral("PHOTO"), {}, {}, obs));

    vm.refresh();
    QVERIFY(vm.hasItems());
    QCOMPARE(vm.count(), 1);
    QVERIFY(vm.emptyLine().isEmpty());
    QCOMPARE(vm.items()->rowCount(), 2); // day header + the photo
}

void TstMemoriesViewModel::sourceHasNoForbiddenIncludes()
{
    QFile header(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/memories/MemoriesViewModel.h"));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY(!text.contains("QNetwork"));
    QVERIFY(!text.contains("MemoriesChannel"));
    QVERIFY(!text.contains("AssetChannel"));
    QVERIFY(!text.contains("QMultimedia"));
}

void TstMemoriesViewModel::noApproveAllOrTagFace()
{
    QFile header(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/memories/MemoriesViewModel.h"));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY(!text.contains("approveAll"));
    QVERIFY(!text.contains("approveItem"));
    QVERIFY(!text.contains("tagFace"));
}

void TstMemoriesViewModel::shareDayStaysShutWithNoScreeningService()
{
    // The state a build with no composition root is in. Brief 19 K4: the
    // control reads readiness, and nothing installed cannot be ready.
    FakeCaptureIndex fake;
    fake.append(photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-01")));
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    const int before = vm.count();
    QSignalSpy spy(&vm, &MemoriesViewModel::shareDayRequested);
    vm.shareDay(QStringLiteral("2026-10-01"));
    QCOMPARE(vm.count(), before);
    QCOMPARE(spy.count(), 0);
    QVERIFY(!vm.shareDayEnabled());
    QCOMPARE(vm.shareDayBlockedLine(), QStringLiteral("Screening is not ready."));
}

void TstMemoriesViewModel::anUnreadyScreeningServiceLeavesShareShut()
{
    // The state that ships on a clone with no model file: a real service over a
    // backend that answers false. The control stays disabled and keeps its
    // sentence - the same four words, unchanged by this brief.
    NullScreenBackend backend;
    ScreeningService service(backend);
    MemoriesViewModel vm(nullptr);
    vm.setScreening(&service);
    QVERIFY(!vm.shareDayEnabled());
    QCOMPARE(vm.shareDayBlockedLine(), QStringLiteral("Screening is not ready."));
}

void TstMemoriesViewModel::aReadyScreeningServiceOpensShareAndDropsTheLine()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    ScreeningService service(backend);
    MemoriesViewModel vm(nullptr);
    QSignalSpy changed(&vm, &MemoriesViewModel::screeningChanged);
    vm.setScreening(&service);
    QCOMPARE(changed.count(), 1);
    QVERIFY(vm.shareDayEnabled());
    // Nothing to say once the control works. A blocked line beside a live
    // control is the app arguing with itself.
    QCOMPARE(vm.shareDayBlockedLine(), QString());

    // Installing the same service twice says nothing a second time.
    vm.setScreening(&service);
    QCOMPARE(changed.count(), 1);
}

void TstMemoriesViewModel::shareDayAsksForTheGalleryOnlyWhenTheGateIsOpen()
{
    FakeScreenBackend backend;
    ScreeningService service(backend);
    MemoriesViewModel vm(nullptr);
    vm.setScreening(&service);

    // The refusal lives with the rule. A caller that ignores shareDayEnabled -
    // a second QML control, a shortcut, a test - still gets nothing.
    QSignalSpy spy(&vm, &MemoriesViewModel::shareDayRequested);
    vm.shareDay(QStringLiteral("2026-10-01"));
    QCOMPARE(spy.count(), 0);

    backend.isReady = true;
    vm.shareDay(QStringLiteral("2026-10-01"));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toString(), QStringLiteral("2026-10-01"));

    // A day nobody named opens nothing: screenDay("") would screen no row and
    // paint an empty gallery, which reads as "everything is fine".
    vm.shareDay(QString());
    QCOMPARE(spy.count(), 1);
}

void TstMemoriesViewModel::captionCapAndKeep()
{
    FakeCaptureIndex fake;
    fake.append(photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-01")));
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    QVERIFY(vm.setSelectedCaption(QStringLiteral("x")));
    QCOMPARE(vm.selectedCaption(), QStringLiteral("x"));
    QVERIFY(!vm.setSelectedCaption(QString(501, QLatin1Char('a'))));
}

void TstMemoriesViewModel::editingCaptionDoesNotRebuildTheList()
{
    // Each letter in the caption field must not rebuild the whole library model
    // (scroll, focus, grid) under the open picture.
    FakeCaptureIndex fake;
    fake.append(photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-01")));
    fake.append(photo(QStringLiteral("b"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-02")));
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    QSignalSpy rebuildSpy(&vm, &MemoriesViewModel::itemsChanged);
    QSignalSpy selectionSpy(&vm, &MemoriesViewModel::selectionChanged);
    QVERIFY(vm.setSelectedCaption(QStringLiteral("now")));
    QCOMPARE(selectionSpy.count(), 1);
    QCOMPARE(rebuildSpy.count(), 0);
}

void TstMemoriesViewModel::protectedTrashIsNoOp()
{
    FakeCaptureIndex fake;
    fake.append(photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-01")));
    fake.setProtected(QStringLiteral("a"), true);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    vm.confirmTrashSelected();
    QCOMPARE(vm.count(), 1);
}

void TstMemoriesViewModel::noteKindPaints()
{
    FakeCaptureIndex fake;
    CaptureRecord row = photo(QStringLiteral("n"), QStringLiteral("app_capture"),
                              QStringLiteral("2026-10-01"));
    row.kind = QStringLiteral("note");
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("n"));
    QCOMPARE(vm.selectedKind(), vm.noteLabel());
}

void TstMemoriesViewModel::modelsRejectInvalidIndexes()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.items()->data(QModelIndex(), Qt::DisplayRole).isValid());
    QVERIFY(!vm.trashItems()->data(QModelIndex(), Qt::DisplayRole).isValid());
    QVERIFY(!vm.matches()->data(QModelIndex(), Qt::DisplayRole).isValid());
    QVERIFY(!vm.tray()->data(QModelIndex(), Qt::DisplayRole).isValid());
    QCOMPARE(vm.items()->rowCount(vm.items()->index(0, 0)), 0);
}

void TstMemoriesViewModel::remainingSlotsCoverChromeAndTray()
{
    FakeCaptureIndex fake;
    CaptureRecord video = photo(QStringLiteral("v"), QStringLiteral("app_capture"),
                                 QStringLiteral("2026-10-02"));
    video.kind = QStringLiteral("video");
    video.durationMs = 125000;
    video.poster = QStringLiteral("2026-10-02/v.poster.jpg");
    fake.append(video);
    CaptureRecord voice = photo(QStringLiteral("w"), QStringLiteral("imported"),
                                QStringLiteral("2026-10-01"));
    voice.kind = QStringLiteral("voice");
    voice.durationMs = 4000;
    fake.append(voice);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.setToday(QDate(2026, 10, 1));
    vm.setLibraryAccess(LibraryAccess::Partial);
    QCOMPARE(vm.photoLabel(), QStringLiteral("Photo"));
    QCOMPARE(vm.addPhotosLabel(), QStringLiteral("Add photos"));
    QCOMPARE(vm.videoLabel(), QStringLiteral("Video"));
    QCOMPARE(vm.voiceLabel(), QStringLiteral("Voice"));
    QCOMPARE(vm.takePhotoLabel(), QStringLiteral("Take photo"));
    QCOMPARE(vm.takeVideoLabel(), QStringLiteral("Take video"));
    QCOMPARE(vm.takeVoiceLabel(), QStringLiteral("Talk"));
    QCOMPARE(vm.libraryLabel(), QStringLiteral("Library"));
    QCOMPARE(vm.backLabel(), QStringLiteral("Back"));
    QCOMPARE(vm.resetLabel(), QStringLiteral("Reset"));
    QVERIFY(vm.takePhotoLabel() != vm.photoLabel());
    QVERIFY(vm.takeVideoLabel() != vm.videoLabel());
    QVERIFY(vm.takeVoiceLabel() != vm.voiceLabel());
    vm.select(QStringLiteral("v"));
    QVERIFY(vm.durationLine().contains(QLatin1Char('m')));
    vm.select(QStringLiteral("w"));
    QCOMPARE(vm.durationLine(), QStringLiteral("4s"));
    vm.openConfirm();
    QVERIFY(vm.confirmOpen());
    vm.closeConfirm();
    QVERIFY(!vm.confirmOpen());
    vm.openTrash();
    vm.closeTrash();
    vm.openTray();
    QVERIFY(vm.trayOpen());
    QCOMPARE(vm.pickerFallbackLine(), QStringLiteral("Pick photos yourself."));
    vm.closeTray();
    QVERIFY(!vm.trayOpen());
    vm.closeTray();
    QVERIFY(!vm.trayOpen());
    vm.dismissBanner();
    QVERIFY(!vm.bannerVisible());
    vm.setScope(QStringLiteral("s1"));
    QCOMPARE(vm.scopeName(), QStringLiteral("s1"));
    QVariantMap photo;
    photo.insert(QStringLiteral("model"), QStringLiteral("sface"));
    QVariantList embedding;
    for (int i = 0; i < 128; ++i)
        embedding.append(0.01);
    photo.insert(QStringLiteral("embedding"), embedding);
    vm.enrollPerson(QStringLiteral("u1"), QVariantList{photo});
    vm.confirmMatch(QStringLiteral("f1"), QStringLiteral("u1"));
    vm.refresh();
}

void TstMemoriesViewModel::stopControlHasItsOwnWordAwayFromTheFilterNouns()
{
    // Step 2: Talk becomes a visible Stop control while recording. "Stop" is
    // a take verb too, so it must stay a different word from the filter nouns
    // ("Voice") and from the at-rest take verb ("Talk").
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.stopLabel(), QStringLiteral("Stop"));
    QVERIFY(vm.stopLabel() != vm.takeVoiceLabel());
    QVERIFY(vm.stopLabel() != vm.voiceLabel());
    QVERIFY(vm.stopLabel() != vm.photoLabel());
    QVERIFY(vm.stopLabel() != vm.videoLabel());
    QVERIFY(vm.stopLabel() != vm.allLabel());
    vm.clearSelection();
    QVERIFY(vm.selectedKind().isEmpty());
    QVERIFY(!vm.setSelectedCaption(QStringLiteral("x")));
    vm.confirmTrashSelected();
    vm.restoreSelected();
    ScanOffer offer;
    offer.key = QStringLiteral("g1");
    offer.bind.dayDate = QStringLiteral("2026-10-01");
    offer.group.ids = QStringList{QStringLiteral("g1"), QStringLiteral("g2")};
    offer.group.suggestedId = QStringLiteral("g1");
    vm.setOffers({offer});
    vm.togglePreselect(QStringLiteral("g1"));
    vm.expandGroup(offer.group.ids.join(QLatin1Char(',')));
    vm.chooseDay(QStringLiteral("g1"), QStringLiteral("2026-10-04"));
    vm.approveDay(QStringLiteral("2026-10-01"));
    vm.setIndex(nullptr);
    vm.refresh();
    QCOMPARE(vm.emptyLine(), QStringLiteral("Nothing captured."));
}

void TstMemoriesViewModel::enrollFindAndTrashChrome()
{
    FakeCaptureIndex fake;
    CaptureRecord row = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                               QStringLiteral("2026-10-01"));
    row.kind = QStringLiteral("odd");
    row.caption.clear();
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.setIndex(&fake);
    QCOMPARE(vm.trashLabel(), QString());
    vm.select(QStringLiteral("a"));
    QCOMPARE(vm.selectedKind(), QString());
    QCOMPARE(vm.durationLine(), QString());
    vm.confirmTrashSelected();
    QCOMPARE(vm.trashLabel(), QStringLiteral("Trash"));
    vm.openTrash();
    vm.select(QStringLiteral("a"));
    // Step 6: the deletion day uses the same US weekday form as the photo and
    // says the picture is removed that day, not the old "Until <MMM d>".
    QVERIFY(vm.trashLeaveLine().startsWith(QLatin1String("Removed ")));
    QVERIFY(vm.trashLeaveLine().contains(QLatin1Char(',')));
    vm.restoreSelected();

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceIndex faces(tmp.path());
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 8;
    box.h = 8;
    det.next = {box};
    FakeFaceEmbedder emb;
    emb.next = QVector<float>(128, 0.05f);
    faces.setDetector(&det);
    faces.setEmbedder(&emb);
    QVERIFY(faces.indexIdle(QByteArrayLiteral("img"), QStringLiteral("a")) > 0);
    vm.setFaceIndex(&faces);
    vm.setFaceIndex(&faces);
    QVector<EnrollmentPhoto> photos;
    for (int i = 0; i < 6; ++i) {
        EnrollmentPhoto p;
        p.model = QStringLiteral("sface");
        p.embedding = QVector<float>(128, 0.05f);
        photos.append(p);
    }
    vm.enrollPerson(QStringLiteral("u1"), photos);
    vm.enrollPerson(QStringLiteral("u1"), QVector<EnrollmentPhoto>{});
    EnrollmentPhoto empty;
    vm.enrollPerson(QStringLiteral("u1"), QVector<EnrollmentPhoto>{empty});
    const QString faceId = faces.faces().at(0).id;
    vm.confirmMatch(faceId, QStringLiteral("u1"));
    vm.confirmMatch(QString(), QStringLiteral("u1"));
    vm.findPerson(QStringLiteral("u1"));
    QVERIFY(vm.matches()->rowCount() >= 1);
    vm.setScope(QStringLiteral("s1"));
    QCOMPARE(vm.noMatchLine(), QString());
    QCOMPARE(vm.enrollLabel(), QStringLiteral("Enroll"));
    QCOMPARE(vm.enrollPromptLine(), QStringLiteral("Pick five photos."));
    QCOMPARE(vm.confirmMatchLabel(), QStringLiteral("Correct"));
    QCOMPARE(vm.useForNextLabel(), QStringLiteral("Use for the next 7 items"));
    QCOMPARE(vm.scopeLabel(), QStringLiteral("Scope"));
    QCOMPARE(vm.restoreLabel(), QStringLiteral("Restore"));
    QCOMPARE(vm.captionLabel(), QStringLiteral("Add a label"));
    QCOMPARE(vm.approveDayLabel(), QStringLiteral("Approve day"));
    QCOMPARE(vm.chooseDayLabel(), QStringLiteral("Choose a day"));
    QCOMPARE(vm.needsDayLabel(), QStringLiteral("Needs a day"));

    ScanOffer extra;
    extra.key = QStringLiteral("g2");
    extra.bind.dayDate = QStringLiteral("2026-10-01");
    extra.group.ids = QStringList{QStringLiteral("g1"), QStringLiteral("g2")};
    extra.group.suggestedId = QStringLiteral("g1");
    ScanOffer suggested;
    extra.suggestion.suggestedId = QStringLiteral("g1");
    suggested.key = QStringLiteral("g1");
    suggested.bind.dayDate = QStringLiteral("2026-10-01");
    suggested.group.ids = extra.group.ids;
    suggested.group.suggestedId = QStringLiteral("g1");
    vm.setOffers({suggested, extra});
    vm.expandGroup(suggested.group.ids.join(QLatin1Char(',')));
    vm.useForNext(QStringLiteral("g1"), QStringLiteral("2026-10-04"));
    ScanOffer need;
    need.key = QStringLiteral("n1");
    need.bind.needsDay = true;
    vm.setOffers({need});
    vm.chooseDay(QStringLiteral("n1"), QStringLiteral("2026-10-04"));
    CaptureController cap(nullptr);
    vm.setCapture(&cap);
    vm.refresh();
    vm.setLibraryAccess(LibraryAccess::Full);
    vm.openTray();
    QVERIFY(vm.pickerFallbackLine().isEmpty());
    QVERIFY(vm.tray()->roleNames().contains(MemoryListModel::IdRole));
    QCOMPARE(vm.selectedReasonLine(), QString());
    CaptureRecord junk = photo(QStringLiteral("j"), QStringLiteral("app_capture"),
                                QStringLiteral("2026-10-01"));
    junk.reviewState = QStringLiteral("trash");
    junk.trashAfter = QStringLiteral("nope");
    fake.append(junk);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("j"));
    QVERIFY(vm.trashLeaveLine().isEmpty());
    if (vm.tray()->rowCount() > 0) {
        for (int role = MemoryListModel::IdRole; role <= MemoryListModel::PlainDaysRole; ++role)
            (void)vm.tray()->data(vm.tray()->index(0, 0), role);
    }
}

void TstMemoriesViewModel::coversPaintApproveAndPoster()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex fake;
    fake.root = tmp.path();
    CaptureRecord first = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                                 QStringLiteral("2026-10-01"));
    first.shipAt = QStringLiteral("2026-10-01T10:00:00Z");
    first.path = QStringLiteral("2026-10-01/a.jpg");
    first.poster = QStringLiteral("2026-10-01/a.poster.jpg");
    CaptureRecord later = photo(QStringLiteral("b"), QStringLiteral("imported"),
                                QStringLiteral("2026-10-01"));
    later.shipAt = QStringLiteral("2026-10-01T18:00:00Z");
    fake.append(first);
    fake.append(later);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.setToday(QDate(2026, 10, 1));
    vm.select(QStringLiteral("a"));
    QVERIFY(vm.selectedPoster().startsWith(QLatin1String("file:"))
            || vm.selectedPoster().isEmpty());
    QCOMPARE(vm.selectedDay(), QStringLiteral("2026-10-01"));
    QVERIFY(vm.hasItems());
    QCOMPARE(vm.faceIndex(), nullptr);
    QCOMPARE(vm.groupExtraCount(), 0);
    QCOMPARE(vm.keepLabel(), QStringLiteral("Keep"));
    QCOMPARE(vm.trashAction(), QStringLiteral("Trash"));
    QCOMPARE(vm.confirmLabel(), QStringLiteral("Confirm"));
    QCOMPARE(vm.bannerLine(), QStringLiteral("New photos to review."));
    ScanOffer singleton;
    singleton.key = QStringLiteral("s1");
    singleton.bind.dayDate = QStringLiteral("2026-10-01");
    ScanOffer member;
    member.key = QStringLiteral("s2");
    member.bind.dayDate = QStringLiteral("2026-10-01");
    member.group.ids = QStringList{QStringLiteral("s1"), QStringLiteral("s2")};
    member.suggestion.suggestedId = QStringLiteral("s1");
    singleton.group.ids = member.group.ids;
    singleton.suggestion.suggestedId = QStringLiteral("s1");
    vm.setOffers({singleton, member});
    QVERIFY(vm.bannerVisible());
    QVERIFY(vm.pendingBadge() == QStringLiteral("2"));
    CaptureController cap(nullptr);
    vm.setCapture(&cap);
    vm.approveDay(QStringLiteral("2026-10-01"));
    vm.approveDay(QString());
    vm.enrollPerson(QString(), QVector<EnrollmentPhoto>{});
    vm.findPerson(QString());
    vm.clearFind();
    QVERIFY(vm.noMatchLine().isEmpty());
    QVERIFY(!vm.tray()->data(vm.tray()->index(0, 0), Qt::DisplayRole).isValid());
    ScanOffer dated;
    dated.key = QStringLiteral("d1");
    dated.bind.dayDate = QStringLiteral("2026-10-01");
    ScanOffer needs;
    needs.key = QStringLiteral("n2");
    needs.bind.needsDay = true;
    vm.setOffers({dated, needs});
    vm.useForNext(QStringLiteral("n2"), QStringLiteral("2026-10-04"));
    vm.dismissBanner();
    QVERIFY(!vm.bannerVisible());
    vm.setOffers({dated});
    QVERIFY(!vm.bannerVisible());
}

void TstMemoriesViewModel::coversRolesApproveFindAndToggle()
{
    FakeCaptureIndex fake;
    CaptureRecord row = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                               QStringLiteral("2026-10-01"));
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.setLibraryAccess(LibraryAccess::Partial);
    QVERIFY(vm.pickerFallbackLine().isEmpty());
    QAbstractItemModel *items = vm.items();
    QVERIFY(items->rowCount() >= 2);
    for (int r = 0; r < items->rowCount(); ++r) {
        const QModelIndex idx = items->index(r, 0);
        for (int role = MemoryListModel::IdRole; role <= MemoryListModel::PlainDaysRole; ++role)
            (void)items->data(idx, role);
        QVERIFY(!items->data(idx, Qt::DisplayRole).isValid());
    }
    vm.select(QStringLiteral("a"));
    vm.confirmTrashSelected();
    QAbstractItemModel *trash = vm.trashItems();
    QVERIFY(trash->rowCount() >= 1);
    for (int role = MemoryListModel::IdRole; role <= MemoryListModel::PlainDaysRole; ++role)
        (void)trash->data(trash->index(0, 0), role);
    vm.select(QStringLiteral("a"));
    vm.restoreSelected();
    vm.chooseDay(QStringLiteral("missing"), QStringLiteral("2026-10-01"));

    CaptureController cap(nullptr);
    vm.setCapture(&cap);
    ScanOffer dated;
    dated.key = QStringLiteral("s1");
    dated.bind.dayDate = QStringLiteral("2026-10-01");
    dated.group.ids = QStringList{QStringLiteral("s1")};
    dated.shortlist.confidenceWord = QStringLiteral("Likely");
    ShortlistChip chip;
    chip.dayDate = QStringLiteral("2026-10-01");
    dated.shortlist.chips.append(chip);
    ScanOffer need;
    need.key = QStringLiteral("n1");
    need.bind.needsDay = true;
    ScanOffer extra;
    extra.key = QStringLiteral("g2");
    extra.bind.dayDate = QStringLiteral("2026-10-01");
    extra.group.ids = QStringList{QStringLiteral("g1"), QStringLiteral("g2")};
    extra.group.suggestedId = QStringLiteral("g1");
    ScanOffer suggested;
    suggested.key = QStringLiteral("g1");
    suggested.bind.dayDate = QStringLiteral("2026-10-01");
    suggested.group.ids = extra.group.ids;
    suggested.group.suggestedId = QStringLiteral("g1");
    vm.setOffers({dated, need, suggested, extra});
    vm.select(QStringLiteral("s1"));
    QCOMPARE(vm.dayChips().size(), 1);
    vm.togglePreselect(QStringLiteral("never"));
    vm.chooseDay(QStringLiteral("missing"), QStringLiteral("2026-10-01"));
    vm.approveDay(QStringLiteral("2026-10-01"));
    vm.approveDay(QString());

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceIndex faces(tmp.path());
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 8;
    box.h = 8;
    det.next = {box};
    FakeFaceEmbedder emb;
    emb.next = QVector<float>(128, 0.05f);
    faces.setDetector(&det);
    faces.setEmbedder(&emb);
    QVERIFY(faces.indexIdle(QByteArrayLiteral("img"), QStringLiteral("a")) > 0);
    vm.setFaceIndex(&faces);
    faces.addMatch(QStringLiteral("other-face"), QStringLiteral("other"));
    vm.confirmMatch(QStringLiteral("missing-face"), QStringLiteral("u1"));
    vm.findPerson(QStringLiteral("u1"));
    QCOMPARE(vm.matches()->rowCount(), 0);
}

void TstMemoriesViewModel::kindFilterNarrowsAndRejectsJunk()
{
    FakeCaptureIndex fake;
    CaptureRecord photo;
    photo.id = QStringLiteral("p");
    photo.kind = QStringLiteral("photo");
    photo.source = QStringLiteral("app_capture");
    photo.dayDate = QStringLiteral("2026-10-01");
    fake.append(photo);
    CaptureRecord note;
    note.id = QStringLiteral("n");
    note.kind = QStringLiteral("note");
    note.source = QStringLiteral("imported");
    note.dayDate = QStringLiteral("2026-10-01");
    fake.append(note);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    QCOMPARE(vm.count(), 2);
    QCOMPARE(vm.allLabel(), QStringLiteral("All"));
    QCOMPARE(vm.kindFilter(), QString());

    vm.setKindFilter(QStringLiteral("photo"));
    QCOMPARE(vm.kindFilter(), QStringLiteral("photo"));
    QCOMPARE(vm.count(), 1);
    vm.setKindFilter(QStringLiteral("photo")); // no-op same filter
    QCOMPARE(vm.kindFilter(), QStringLiteral("photo"));

    vm.setKindFilter(QStringLiteral("bogus"));
    QCOMPARE(vm.kindFilter(), QStringLiteral("photo"));

    vm.setKindFilter(QStringLiteral("video"));
    QCOMPARE(vm.count(), 0);
    QCOMPARE(vm.capturedCount(), 2);
    QCOMPARE(vm.emptyLine(), QString());
    QCOMPARE(vm.filterEmptyLine(), QStringLiteral("Nothing in this view."));
    vm.setKindFilter(QStringLiteral("note"));
    QCOMPARE(vm.kindFilter(), QStringLiteral("note"));
    QCOMPARE(vm.count(), 1);

    vm.setKindFilter(QStringLiteral("  "));
    QCOMPARE(vm.kindFilter(), QString());
    QCOMPARE(vm.count(), 2);
}

void TstMemoriesViewModel::rowsCarryPosterWhenAndPlace()
{
    // K "not Photo, Photo, Photo": every row carries a thumbnail url, the
    // time it was taken, and where - so the list paints pictures, not words.
    FakeCaptureIndex fake;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    fake.root = tmp.path();
    CaptureRecord here = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                               QStringLiteral("2026-10-01"));
    here.wallAt = QStringLiteral("2026-10-01T10:00:00Z");
    here.placeName = QStringLiteral("Halifax");
    here.path = QStringLiteral("2026-10-01/a.jpg");
    here.poster = QStringLiteral("2026-10-01/a.poster.jpg");
    fake.append(here);
    CaptureRecord bare = photo(QStringLiteral("b"), QStringLiteral("imported"),
                               QStringLiteral("2026-10-01"));
    bare.shipAt = QStringLiteral("2026-10-01T18:30:00Z");
    bare.coords = CaptureCoords{44.65, -63.57};
    fake.append(bare);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.setToday(QDate(2026, 10, 1));
    QAbstractItemModel *model = vm.items();
    QCOMPARE(model->rowCount(), 3); // header + two photos
    const QHash<int, QByteArray> names = model->roleNames();
    QVERIFY2(names.values().contains("whenLine"), "rows must carry a when line");
    QVERIFY2(names.values().contains("placeLine"), "rows must carry a place line");

    bool sawA = false;
    bool sawB = false;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QModelIndex idx = model->index(i, 0);
        if (model->data(idx, MemoryListModel::IsHeaderRole).toBool())
            continue;
        const QString id = model->data(idx, MemoryListModel::IdRole).toString();
        if (id == QLatin1String("a")) {
            sawA = true;
            const QDateTime at = QDateTime::fromString(
                QStringLiteral("2026-10-01T10:00:00Z"), Qt::ISODate);
            QCOMPARE(model->data(idx, names.key("whenLine")).toString(),
                     QLocale::system().toString(at.toLocalTime(),
                                                QStringLiteral("h:mm AP")));
            QCOMPARE(model->data(idx, names.key("placeLine")).toString(),
                     QStringLiteral("Halifax"));
            QVERIFY(model->data(idx, names.key("poster")).toString()
                        .startsWith(QLatin1String("file:")));
        } else if (id == QLatin1String("b")) {
            sawB = true;
            const QDateTime at = QDateTime::fromString(
                QStringLiteral("2026-10-01T18:30:00Z"), Qt::ISODate);
            QCOMPARE(model->data(idx, names.key("whenLine")).toString(),
                     QLocale::system().toString(at.toLocalTime(),
                                                QStringLiteral("h:mm AP")));
            QCOMPARE(model->data(idx, names.key("placeLine")).toString(),
                     vm.dayHeading(QStringLiteral("2026-10-01")));
            QCOMPARE(model->data(idx, names.key("poster")).toString(), QString());
        }
    }
    QVERIFY(sawA);
    QVERIFY(sawB);
}

void TstMemoriesViewModel::rowsCarryFileUrlAndTranscript()
{
    // A video row carries the media file URL (so a tile can play it) and a
    // voice row carries the stored transcript. Neither is invented in QML.
    FakeCaptureIndex fake;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    fake.root = tmp.path();

    CaptureRecord video;
    video.id = QStringLiteral("v");
    video.kind = QStringLiteral("video");
    video.source = QStringLiteral("app_capture");
    video.dayDate = QStringLiteral("2026-10-01");
    video.path = QStringLiteral("2026-10-01/clip.mp4");
    video.poster = QStringLiteral("2026-10-01/clip.poster.jpg");
    video.durationMs = 8400;
    fake.append(video);

    CaptureRecord voice;
    voice.id = QStringLiteral("m");
    voice.kind = QStringLiteral("voice");
    voice.source = QStringLiteral("app_capture");
    voice.dayDate = QStringLiteral("2026-10-01");
    voice.path = QStringLiteral("2026-10-01/note.m4a");
    voice.transcript = QStringLiteral("harbour tour");
    fake.append(voice);

    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    QAbstractItemModel *model = vm.items();
    QCOMPARE(model->rowCount(), 3); // header + two tiles

    const QHash<int, QByteArray> names = model->roleNames();
    QVERIFY2(names.values().contains("fileUrl"), "rows must carry a playable file url");
    QVERIFY2(names.values().contains("transcript"), "voice rows must carry the stored transcript");

    bool sawVideo = false;
    bool sawVoice = false;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QModelIndex idx = model->index(i, 0);
        if (model->data(idx, MemoryListModel::IsHeaderRole).toBool())
            continue;
        const QString id = model->data(idx, MemoryListModel::IdRole).toString();
        if (id == QLatin1String("v")) {
            sawVideo = true;
            const QString url = model->data(idx, names.key("fileUrl")).toString();
            QVERIFY2(url.startsWith(QLatin1String("file:")), qPrintable(url));
            QVERIFY2(url.endsWith(QLatin1String("clip.mp4")), qPrintable(url));
            // A video tile keeps its poster: it is not previewed as a photo.
            QVERIFY(model->data(idx, names.key("poster")).toString()
                        .endsWith(QLatin1String("clip.poster.jpg")));
        } else if (id == QLatin1String("m")) {
            sawVoice = true;
            QCOMPARE(model->data(idx, names.key("transcript")).toString(),
                     QStringLiteral("harbour tour"));
            QVERIFY2(model->data(idx, names.key("fileUrl")).toString()
                         .endsWith(QLatin1String("note.m4a")), "voice row carries its file url");
        }
    }
    QVERIFY(sawVideo);
    QVERIFY(sawVoice);
}

void TstMemoriesViewModel::dayTitleTapOpensTheFirstPictureOfThatDay()
{
    // Finding 16: the day title is a real tap target. Tapping it opens the
    // first picture of that day (the header is a control, not decoration).
    FakeCaptureIndex fake;
    CaptureRecord first = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                                QStringLiteral("2026-10-01"));
    first.shipAt = QStringLiteral("2026-10-01T09:00:00Z");
    first.caption = QStringLiteral("first");
    fake.append(first);
    CaptureRecord second = photo(QStringLiteral("b"), QStringLiteral("app_capture"),
                                 QStringLiteral("2026-10-01"));
    second.shipAt = QStringLiteral("2026-10-01T10:00:00Z");
    second.caption = QStringLiteral("second");
    fake.append(second);
    CaptureRecord otherDay = photo(QStringLiteral("c"), QStringLiteral("imported"),
                                   QStringLiteral("2026-10-02"));
    otherDay.caption = QStringLiteral("other");
    fake.append(otherDay);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);

    QCOMPARE(vm.selectedCaption(), QString());
    vm.openDay(QStringLiteral("2026-10-01"));
    // Newest first: within a day the first shown picture is b (10:00).
    QCOMPARE(vm.selectedCaption(), QStringLiteral("second"));

    vm.clearSelection();
    vm.openDay(QStringLiteral("1999-01-01"));
    QCOMPARE(vm.selectedCaption(), QString());
}

void TstMemoriesViewModel::selectionCarriesWhenAndWhere()
{
    // The opened photo must say where and when it was taken.
    FakeCaptureIndex fake;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    fake.root = tmp.path();
    CaptureRecord here = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                               QStringLiteral("2026-09-28"));
    here.wallAt = QStringLiteral("2026-09-28T17:03:11Z");
    here.placeName = QStringLiteral("Sydney");
    fake.append(here);
    CaptureRecord bare = photo(QStringLiteral("b"), QStringLiteral("imported"),
                               QStringLiteral("2026-09-28"));
    bare.shipAt = QStringLiteral("2026-09-28T09:15:00Z");
    bare.coords = CaptureCoords{44.65, -63.57};
    fake.append(bare);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);

    vm.select(QStringLiteral("a"));
    const QDateTime at = QDateTime::fromString(
        QStringLiteral("2026-09-28T17:03:11Z"), Qt::ISODate);
    QCOMPARE(vm.selectedWhen(),
             QLocale(QLocale::English, QLocale::UnitedStates).toString(
                 at.toLocalTime(), QStringLiteral("dddd, MMMM d, yyyy, h:mm AP")));
    QCOMPARE(vm.selectedWhere(), QStringLiteral("Sydney"));

    vm.select(QStringLiteral("b"));
    const QDateTime ship = QDateTime::fromString(
        QStringLiteral("2026-09-28T09:15:00Z"), Qt::ISODate);
    QCOMPARE(vm.selectedWhen(),
             QLocale(QLocale::English, QLocale::UnitedStates).toString(
                 ship.toLocalTime(), QStringLiteral("dddd, MMMM d, yyyy, h:mm AP")));
    // No place name, but a port day: the where line is that day, not coords.
    QCOMPARE(vm.selectedWhere(), vm.dayHeading(QStringLiteral("2026-09-28")));
}

void TstMemoriesViewModel::placeWithNoNameAndNoDayIsUnknown()
{
    // A record with neither a place name nor a day it is filed under says the
    // place is unknown - and never prints coordinates.
    FakeCaptureIndex fake;
    CaptureRecord stray = photo(QStringLiteral("z"), QStringLiteral("imported"),
                                QStringLiteral(""));
    stray.dayDate.clear();
    stray.coords = CaptureCoords{10.0, -20.0};
    fake.append(stray);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("z"));
    QCOMPARE(vm.selectedWhere(), vm.placeUnknownLine());
    QCOMPARE(vm.placeUnknownLine(), QStringLiteral("Place unknown"));
}

void TstMemoriesViewModel::selectionCarriesPlayableFileAndStoredTranscript()
{
    FakeCaptureIndex fake;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    fake.root = tmp.path();

    CaptureRecord video;
    video.id = QStringLiteral("v");
    video.kind = QStringLiteral("video");
    video.source = QStringLiteral("app_capture");
    video.dayDate = QStringLiteral("2026-10-01");
    video.path = QStringLiteral("2026-10-01/clip.mp4");
    video.poster = QStringLiteral("2026-10-01/clip.poster.jpg");
    fake.append(video);

    CaptureRecord voice;
    voice.id = QStringLiteral("m");
    voice.kind = QStringLiteral("voice");
    voice.source = QStringLiteral("app_capture");
    voice.dayDate = QStringLiteral("2026-10-01");
    voice.path = QStringLiteral("2026-10-01/note.m4a");
    voice.transcript = QStringLiteral("harbour tour");
    fake.append(voice);

    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);

    vm.select(QStringLiteral("v"));
    QCOMPARE(vm.selectedKind(), QStringLiteral("Video"));
    QVERIFY2(vm.selectedSource().startsWith(QLatin1String("file:")),
             qPrintable(vm.selectedSource()));
    QVERIFY2(vm.selectedSource().endsWith(QLatin1String("clip.mp4")), qPrintable(vm.selectedSource()));

    vm.select(QStringLiteral("m"));
    QCOMPARE(vm.selectedKind(), QStringLiteral("Voice"));
    QCOMPARE(vm.selectedTranscript(), QStringLiteral("harbour tour"));
    QVERIFY2(vm.selectedSource().endsWith(QLatin1String("note.m4a")), qPrintable(vm.selectedSource()));
}

void TstMemoriesViewModel::selectNeighborWalksVisiblePhotos()
{
    FakeCaptureIndex fake;
    CaptureRecord first = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                                QStringLiteral("2026-10-02"));
    first.caption = QStringLiteral("one");
    CaptureRecord second = photo(QStringLiteral("b"), QStringLiteral("app_capture"),
                                 QStringLiteral("2026-10-02"));
    second.caption = QStringLiteral("two");
    CaptureRecord third = photo(QStringLiteral("c"), QStringLiteral("app_capture"),
                                QStringLiteral("2026-10-01"));
    third.caption = QStringLiteral("three");
    fake.append(first);
    fake.append(second);
    fake.append(third);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    // Same day sorts by id descending, then the older day. Order is b, a, c.
    vm.select(QStringLiteral("b"));
    vm.selectNeighbor(-1);
    QCOMPARE(vm.selectedCaption(), QStringLiteral("two"));
    vm.selectNeighbor(1);
    QCOMPARE(vm.selectedCaption(), QStringLiteral("one"));
    vm.selectNeighbor(1);
    QCOMPARE(vm.selectedCaption(), QStringLiteral("three"));
    vm.selectNeighbor(1);
    QCOMPARE(vm.selectedCaption(), QStringLiteral("three"));
}

void TstMemoriesViewModel::neighborOfVideoIsItsPosterNotTheFile()
{
    // A swipe preview must never show a video file through the photo Image
    // widget; the neighbor of a video is its poster, like the still itself.
    FakeCaptureIndex fake;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    fake.root = tmp.path();
    CaptureRecord photoRow = photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                                   QStringLiteral("2026-10-01"));
    photoRow.path = QStringLiteral("2026-10-01/a.jpg");
    photoRow.poster = QStringLiteral("2026-10-01/a.poster.jpg");
    fake.append(photoRow);
    CaptureRecord videoRow = photo(QStringLiteral("v"), QStringLiteral("app_capture"),
                                   QStringLiteral("2026-10-01"));
    videoRow.kind = QStringLiteral("video");
    videoRow.path = QStringLiteral("2026-10-01/clip.mp4");
    videoRow.poster = QStringLiteral("2026-10-01/clip.poster.jpg");
    fake.append(videoRow);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    // Order within a day is id descending: v first, then a. Select a, whose
    // only neighbor (-1) is the video v, and its neighbor must be the poster.
    vm.select(QStringLiteral("v"));
    QVERIFY2(vm.neighborSource(1).endsWith(QLatin1String("a.jpg")),
             qPrintable(vm.neighborSource(1)));
    vm.select(QStringLiteral("a"));
    QVERIFY2(vm.neighborSource(-1).endsWith(QLatin1String("clip.poster.jpg")),
             qPrintable(vm.neighborSource(-1)));
    QVERIFY2(!vm.neighborSource(-1).endsWith(QLatin1String("clip.mp4")),
             "a swipe must not preview the video file as a photo");
}

void TstMemoriesViewModel::coldChromeAndDriveEdgesStayQuiet()
{
    QCOMPARE(MemoriesViewModel(nullptr).localOnlyLine(),
             QStringLiteral("Pictures live only in this app"));
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.libraryLabel(), QStringLiteral("Library"));
    QCOMPARE(vm.backLabel(), QStringLiteral("Back"));
    MemoriesViewModel::setProductionScreening(nullptr);
    vm.connectDrive();
    vm.notNow();
    vm.setScope(QStringLiteral("scope_d"));
    vm.connectDrive();
    vm.notNow();
    QVERIFY(!vm.selectNeighbor(0));
    QVERIFY(vm.neighborSource(0).isEmpty());
    vm.openDay(QString());
    QVERIFY(vm.selectedCaption().isEmpty());

    FakeCaptureIndex fake;
    fake.append(photo(QStringLiteral("a"), QStringLiteral("app_capture"),
                      QStringLiteral("2026-10-01")));
    vm.setIndex(&fake);
    vm.select(QString());
    QVERIFY(vm.neighborSource(1).isEmpty());
    vm.select(QStringLiteral("a"));
    QVERIFY(vm.neighborSource(1).isEmpty());

    FakeLocationSource location;
    CaptureCoords fix;
    fix.lat = 44.65;
    fix.lon = -63.57;
    location.setCoords(fix);
    location.setPlaceName(QStringLiteral("Halifax"));
    vm.setLocation(&location);
    vm.refresh();
    QCOMPARE(vm.capturedCount(), 1);
}

void TstMemoriesViewModel::memoriesScreenPaintsThumbnailsNotKindWords()
{
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QByteArray qml = screen.readAll();
    QFile listFile(QStringLiteral(TP_REPO_ROOT)
                   + QStringLiteral("/client/qml/MemoriesListRegion.qml"));
    QVERIFY(listFile.open(QIODevice::ReadOnly));
    const QByteArray listQml = listFile.readAll();
    QVERIFY2(listQml.contains("objectName: \"memoriesRowThumb\""),
             "every list row needs a thumbnail, not the word Photo");
    const int tapAt = listQml.indexOf("objectName: \"memoriesThumbTap\"");
    QVERIFY2(tapAt >= 0, "the thumbnail must be a named, tappable control");
    QVERIFY2(listQml.mid(tapAt, 800).contains("Memories.select(row.id)"),
             "tapping the photo thumbnail must open that photo");
    // The video tile opens the detail exactly like a photo: its branch must
    // select the row, and the grid keeps no inline player to play into.
    const QString tapBody = QString::fromUtf8(listQml.mid(tapAt, 800));
    const int videoBranchAt = tapBody.indexOf("if (row.kind === \"video\")");
    QVERIFY2(videoBranchAt >= 0,
             "the thumbnail tap must still branch on the video kind");
    QVERIFY2(tapBody.mid(videoBranchAt, 120).contains("Memories.select(row.id)"),
             "tapping a video thumbnail must open that video in the detail");
    QVERIFY2(!listQml.contains("tileVideo.play"),
             "a video tile must not play inside the grid");
    QVERIFY2(listQml.contains("objectName: \"memoriesGrid\""),
             "the library is a grid of tiles");
    QVERIFY2(!listQml.contains("row.whenLine"),
             "a tile does not spend a line on the time");
    QVERIFY2(!listQml.contains("row.placeLine"),
             "a tile does not spend a line on the place");
    QVERIFY2(qml.contains("Memories.takePhotoLabel"),
             "take photo must not reuse the filter word");
    QVERIFY2(qml.contains("Memories.libraryLabel"),
             "the filter row is named with the libraryLabel bind");
    QVERIFY2(!listQml.contains("shareDayBlockedLine"),
             "the grid must not explain screening");
}

QTEST_MAIN(TstMemoriesViewModel)
#include "tst_memories_view_model.moc"
