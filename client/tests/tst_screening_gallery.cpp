// Brief 19 PR 5. The proposed-share gallery: two groups, a reason line per
// held-back item, and the override path (product-spec 10.7). The ViewModel is
// the whole rule; QML reads properties and computes nothing.
//
// The state this ships in is the state K3 and K7 describe: the null backend is
// installed, ready() is false, every item is held back and Proposed is empty.
// That case is not an afterthought here - it is the first thing tested.
#include "TpNoModalDialogs.h"
#include "SessionInstall.h"

#include <QtTest>
#include <QAbstractItemModel>
#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QHash>
#include <QImage>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "fake/FakeCaptureIndex.h"
#include "fake/FakeScreenBackend.h"
#include "screening/FileScreenMedia.h"
#include "screening/IScreenMediaSource.h"
#include "screening/NullScreenBackend.h"
#include "screening/ScreeningService.h"
#include "screening/ScreeningViewModel.h"
#include "screening/Tier0Screen.h"
#include "screening/VideoSampler.h"

class TstScreeningGallery : public QObject
{
    Q_OBJECT

private slots:
    void createCallsAttachOnce();
    void createWithoutAttachStaysEmpty();
    void noIndexPaintsBothGroupsEmpty();
    void noServicePaintsBothGroupsEmpty();
    void nullBackendHoldsEveryItemBackAndProposesNothing();
    void anUnreadyAppStatesItsReasonOnceForTheWholePage();
    void tier0NamesScreenshotWhileTheAppStaysUnready();
    void aReadyBackendWithNothingDetectedProposes();
    void aReadyBackendThatFiredNamesTheWorstCategory();
    void everyCategoryHasItsOwnReasonLine();
    void aReadyBackendThatCannotReadAnItemSaysSo();
    void aClipIsSampledAtTheTimesVideoSamplerNames();
    void aClipWithNoDecodedFrameIsHeldBack();
    void aRowWithNoPathIsHeldBackAndReadsNothing();
    void aStillTheSourceCouldNotReadIsHeldBack();
    void screenDayNarrowsTheSetToOneDay();
    void anUnkeyedBackendWritesNoVerdict();
    void aKeyedVerdictIsWrittenToTheIndexRow();
    void theWholePassIsOneWriteAndACachedPassIsNone();
    void aStoredVerdictTakenUnderTheLiveModelIsReused();
    void aStoredVerdictFromAnotherModelIsScreenedAgain();
    void aStoredVerdictIsNeverTrustedWhileTheBackendIsUnready();
    void aBackendThatNamesAModelItCannotRunIsStillNotTrusted();
    void overridingMovesTheItemIntoProposed();
    void theReasonIsStatedOnceAndNotAgainAfterAnOverride();
    void overridingTwiceChangesNothingAndSaysNothing();
    void reopeningTheGalleryDoesNotArgueTwice();
    void undoingAnOverridePutsTheReasonBack();
    void overridingAProposedOrUnknownItemIsANoOp();
    void clearEmptiesTheGalleryAndForgetsTheOverrides();
    void everyRoleIsPaintedAndEveryKindIsNamed();
    void reinstallingTheSameSeamChangesNothing();
    void modelGuardsHold();
    void oneFakeBackendServesEverySuite();
    void fileScreenMediaReadsAFileAndRefusesAMissingOne();
    void fileScreenMediaDecodesNoFrameAndSeesNoSceneChange();
    void lateProductionPartsUpdateExistingSingleton();
};

namespace {

/// The decode seam. The real one that ships reads a file and decodes no video;
/// this one hands back whatever the test staged and records what was asked for.
class FakeScreenMedia : public IScreenMediaSource
{
public:
    QHash<QString, QByteArray> files;
    QHash<QString, QVector<QByteArray>> clips;
    QHash<QString, QVector<int>> scenes;
    mutable QStringList byteReads;
    mutable QHash<QString, QVector<int>> askedTimes;

    QByteArray bytes(const QString &path) const override
    {
        byteReads.append(path);
        return files.value(path);
    }

    QVector<QByteArray> frames(const QString &path, const QVector<int> &timesMs) const override
    {
        askedTimes.insert(path, timesMs);
        return clips.value(path);
    }

    QVector<int> sceneChangesMs(const QString &path) const override
    {
        return scenes.value(path);
    }
};

ScreenReading classified(const QVector<ScreenCategory> &fired)
{
    ScreenReading reading;
    reading.state = ScreenReadingState::Classified;
    for (ScreenCategory category : fired)
        reading.findings.append(ScreenFinding{category, 0.9f});
    return reading;
}

CaptureRecord photoRow(const QString &id, const QString &day)
{
    CaptureRecord row;
    row.id = id;
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.mime = QStringLiteral("image/jpeg");
    row.path = QStringLiteral("media/") + id + QStringLiteral(".jpg");
    row.dayDate = day;
    row.caption = QStringLiteral("A caption for ") + id;
    return row;
}

CaptureRecord videoRow(const QString &id, int durationMs)
{
    CaptureRecord row;
    row.id = id;
    row.kind = QStringLiteral("video");
    row.source = QStringLiteral("app_capture");
    row.mime = QStringLiteral("video/mp4");
    row.path = QStringLiteral("media/") + id + QStringLiteral(".mp4");
    row.dayDate = QStringLiteral("2026-10-01");
    row.durationMs = durationMs;
    return row;
}

QString abs(const QString &root, const QString &relative)
{
    return QDir(root).filePath(relative);
}

/// A real PNG of exactly one panel's size, with no camera stamp - the shape the
/// PR 3 metadata rule reads as a screen grab.
QByteArray panelPng(int width, int height)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::darkGray);
    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return out;
}

QString reasonAt(QAbstractItemModel *model, int row)
{
    const QHash<int, QByteArray> names = model->roleNames();
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
        if (it.value() == QByteArray("reasonLine"))
            return model->data(model->index(row, 0), it.key()).toString();
    }
    return QStringLiteral("<no reasonLine role>");
}

QVariant roleAt(QAbstractItemModel *model, int row, const QByteArray &role)
{
    const QHash<int, QByteArray> names = model->roleNames();
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
        if (it.value() == role)
            return model->data(model->index(row, 0), it.key());
    }
    return {};
}

int g_attachCalls = 0;

void markAttach(QObject *object)
{
    if (qobject_cast<ScreeningViewModel *>(object))
        ++g_attachCalls;
}

/// The whole rig a gallery test needs, so no case has to build it by hand.
struct Rig {
    FakeCaptureIndex index;
    FakeScreenBackend backend;
    Tier0Screen tier0;
    ScreeningService service{backend};
    FakeScreenMedia media;
    ScreeningViewModel vm{nullptr};
    QTemporaryDir dir;

    Rig()
    {
        index.root = dir.path();
        service.setTier0(&tier0);
        vm.setService(&service);
        vm.setMedia(&media);
        vm.setIndex(&index);
    }

    void stage(const CaptureRecord &row, const QByteArray &bytes)
    {
        index.append(row);
        media.files.insert(abs(dir.path(), row.path), bytes);
    }
};

} // namespace

void TstScreeningGallery::createCallsAttachOnce()
{
    g_attachCalls = 0;
    SessionInstall::arm(&markAttach);
    ScreeningViewModel *first = ScreeningViewModel::create(nullptr, nullptr);
    ScreeningViewModel *second = ScreeningViewModel::create(nullptr, nullptr);
    QVERIFY(first);
    QCOMPARE(first, second);
    QCOMPARE(g_attachCalls, 1);
    SessionInstall::clear();
}

void TstScreeningGallery::createWithoutAttachStaysEmpty()
{
    SessionInstall::clear();
    ScreeningViewModel *vm = ScreeningViewModel::create(nullptr, nullptr);
    QVERIFY(vm);
    vm->screenAll();
    QCOMPARE(vm->proposedCount(), 0);
    QCOMPARE(vm->heldBackCount(), 0);
    QCOMPARE(vm->ready(), false);
}

void TstScreeningGallery::noIndexPaintsBothGroupsEmpty()
{
    FakeScreenBackend backend;
    ScreeningService service(backend);
    FakeScreenMedia media;
    ScreeningViewModel vm(nullptr);
    vm.setService(&service);
    vm.setMedia(&media);

    vm.screenAll();

    QCOMPARE(vm.proposedCount(), 0);
    QCOMPARE(vm.heldBackCount(), 0);
    QCOMPARE(vm.hasItems(), false);
    QVERIFY(vm.proposed());
    QVERIFY(vm.heldBack());
}

void TstScreeningGallery::noServicePaintsBothGroupsEmpty()
{
    FakeCaptureIndex index;
    QTemporaryDir dir;
    index.root = dir.path();
    index.append(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")));
    FakeScreenMedia media;
    ScreeningViewModel vm(nullptr);
    vm.setIndex(&index);
    vm.setMedia(&media);

    // No service means nothing has been screened, and nothing screened is not
    // clean: the gallery paints nothing rather than a Proposed column (K3).
    vm.screenAll();

    QCOMPARE(vm.proposedCount(), 0);
    QCOMPARE(vm.heldBackCount(), 0);
    QCOMPARE(vm.ready(), false);
}

void TstScreeningGallery::nullBackendHoldsEveryItemBackAndProposesNothing()
{
    // K3 and K7, the state this brief ships in. There is no fake here on
    // purpose: this is the production backend until PR 2 lands a model.
    FakeCaptureIndex index;
    QTemporaryDir dir;
    index.root = dir.path();
    NullScreenBackend backend;
    ScreeningService service(backend);
    FakeScreenMedia media;
    ScreeningViewModel vm(nullptr);
    vm.setService(&service);
    vm.setMedia(&media);
    vm.setIndex(&index);
    for (const char *id : {"a", "b", "c"}) {
        const CaptureRecord row = photoRow(QLatin1String(id), QStringLiteral("2026-10-01"));
        index.append(row);
        media.files.insert(abs(dir.path(), row.path), QByteArray("bytes"));
    }

    vm.screenAll();

    QCOMPARE(vm.ready(), false);
    QCOMPARE(vm.proposedCount(), 0);
    QCOMPARE(vm.heldBackCount(), 3);
    QCOMPARE(vm.hasItems(), true);
}

void TstScreeningGallery::anUnreadyAppStatesItsReasonOnceForTheWholePage()
{
    Rig rig;
    rig.backend.isReady = false;
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.heldBackCount(), 1);
    QVERIFY(!rig.vm.notReadyLine().isEmpty());
    // Stated once, at the top of the page. Repeating it on every row would be
    // the app arguing, and 10.7 gives it one turn.
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), QString());
}

void TstScreeningGallery::tier0NamesScreenshotWhileTheAppStaysUnready()
{
    Rig rig;
    rig.backend.isReady = false;
    CaptureRecord row = photoRow(QStringLiteral("grab"), QStringLiteral("2026-10-01"));
    row.mime = QStringLiteral("image/png");
    row.source = QStringLiteral("imported");
    row.path = QStringLiteral("media/grab.png");
    rig.stage(row, panelPng(1170, 2532));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(rig.vm.ready(), false);
    // K6 and K7 together: Tier 0 names a real reason and still cannot make the
    // app ready or fill the Proposed column.
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.reasonLineFor(ScreenCategory::Screenshot));
    QCOMPARE(rig.vm.proposedCount(), 0);
}

void TstScreeningGallery::aReadyBackendWithNothingDetectedProposes()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.ready(), true);
    QCOMPARE(rig.vm.proposedCount(), 1);
    QCOMPARE(rig.vm.heldBackCount(), 0);
    QCOMPARE(rig.vm.notReadyLine(), QString());
}

void TstScreeningGallery::aReadyBackendThatFiredNamesTheWorstCategory()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::Unflattering, ScreenCategory::Document});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.heldBackCount(), 1);
    // Worst wins, so the line the traveler reads is the document one.
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.reasonLineFor(ScreenCategory::Document));
}

void TstScreeningGallery::everyCategoryHasItsOwnReasonLine()
{
    ScreeningViewModel vm(nullptr);
    QSet<QString> lines;
    for (int i = 0; i < kScreenCategoryCount; ++i) {
        const QString line = vm.reasonLineFor(static_cast<ScreenCategory>(i));
        QVERIFY2(!line.isEmpty(), qPrintable(QString::number(i)));
        QVERIFY(!line.contains(QLatin1Char('%')));
        lines.insert(line);
    }
    QCOMPARE(lines.size(), kScreenCategoryCount);
}

void TstScreeningGallery::aReadyBackendThatCannotReadAnItemSaysSo()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = ScreenReading{}; // CannotClassify, nothing fired.
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.heldBackCount(), 1);
    // The page banner is silent because the app IS ready, so this one item has
    // to say why it is here.
    QCOMPARE(rig.vm.notReadyLine(), QString());
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.unreadableLine());
    QVERIFY(!rig.vm.unreadableLine().isEmpty());
}

void TstScreeningGallery::aClipIsSampledAtTheTimesVideoSamplerNames()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({});
    const CaptureRecord row = videoRow(QStringLiteral("clip"), 3400);
    const QString path = abs(rig.dir.path(), row.path);
    rig.index.append(row);
    rig.media.files.insert(path, QByteArray("mp4 bytes"));
    rig.media.scenes.insert(path, QVector<int>{1500});
    const QVector<QByteArray> frames{QByteArray("f0"), QByteArray("f1"), QByteArray("bad")};
    rig.media.clips.insert(path, frames);
    // One dirty frame decides the clip (K9).
    rig.backend.perImage.insert(QByteArray("bad"), classified({ScreenCategory::Nudity}));

    rig.vm.screenAll();

    QCOMPARE(rig.media.askedTimes.value(path), VideoSampler::sampleTimesMs(3400, {1500}));
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.reasonLineFor(ScreenCategory::Nudity));
}

void TstScreeningGallery::aClipWithNoDecodedFrameIsHeldBack()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({});
    const CaptureRecord row = videoRow(QStringLiteral("clip"), 3400);
    rig.index.append(row);
    rig.media.files.insert(abs(rig.dir.path(), row.path), QByteArray("mp4 bytes"));
    // No decoder staged: frames() answers nothing.

    rig.vm.screenAll();

    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.unreadableLine());
}

void TstScreeningGallery::aRowWithNoPathIsHeldBackAndReadsNothing()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({});
    CaptureRecord row = photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01"));
    row.path.clear();
    rig.index.append(row);

    rig.vm.screenAll();

    QCOMPARE(rig.media.byteReads.size(), 0);
    // A ready backend that would have said "nothing detected" about an empty
    // QByteArray does not get to. Nothing was read, so nothing was screened.
    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.unreadableLine());
}

void TstScreeningGallery::aStillTheSourceCouldNotReadIsHeldBack()
{
    // The production case: the row names a file and the file is gone. The path
    // is read, the read fails, and the item must not fall through to Proposed.
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({});
    const CaptureRecord row = photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01"));
    rig.index.append(row); // staged in the index, absent from the media source.

    rig.vm.screenAll();

    QCOMPARE(rig.media.byteReads.size(), 1);
    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.unreadableLine());
}

void TstScreeningGallery::screenDayNarrowsTheSetToOneDay()
{
    Rig rig;
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("a"));
    rig.stage(photoRow(QStringLiteral("b"), QStringLiteral("2026-10-02")), QByteArray("b"));

    rig.vm.screenDay(QStringLiteral("2026-10-02"));

    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(roleAt(rig.vm.heldBack(), 0, "id").toString(), QStringLiteral("b"));

    rig.vm.screenDay(QStringLiteral("2026-10-09"));
    QCOMPARE(rig.vm.heldBackCount(), 0);
}

ScreenModelKey liveKey()
{
    ScreenModelKey key;
    key.modelId = QStringLiteral("clip_vision_int8");
    key.modelSha256 = QString(64, QLatin1Char('a'));
    key.promptsVersion = QStringLiteral("2026.09.1");
    return key;
}

void TstScreeningGallery::anUnkeyedBackendWritesNoVerdict()
{
    // K10 with teeth. A backend that names no model has nothing to invalidate a
    // stored verdict against, so nothing is stored: re-screening every time is
    // the honest cost of not knowing what took the decision.
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::Document});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.heldBackCount(), 1);
    const QVector<CaptureRecord> after = rig.index.listVisible();
    QCOMPARE(after.size(), 1);
    QCOMPARE(after.first().screen.has_value(), false);
    QCOMPARE(after.first().screened, false);
    QCOMPARE(after.first().screenState, QString());
}

void TstScreeningGallery::aKeyedVerdictIsWrittenToTheIndexRow()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.key = liveKey();
    rig.backend.reading = classified({ScreenCategory::Document});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();

    const CaptureRecord row = rig.index.get(QStringLiteral("a"));
    QVERIFY(row.screen.has_value());
    QCOMPARE(row.screen->outcome, ScreenOutcome::HeldBack);
    QCOMPARE(row.screen->model.modelSha256, liveKey().modelSha256);
    QCOMPARE(row.screen->model.promptsVersion, liveKey().promptsVersion);
}

void TstScreeningGallery::theWholePassIsOneWriteAndACachedPassIsNone()
{
    // The ledger is one file. Writing it once per item is quadratic in the size
    // of the library for a result that is a single pass, and the gallery opens
    // on the highest-consequence screen in the product.
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.key = liveKey();
    rig.backend.reading = classified({ScreenCategory::Document});
    for (int i = 0; i < 4; ++i) {
        rig.stage(photoRow(QStringLiteral("id%1").arg(i), QStringLiteral("2026-10-01")),
                  QByteArray("bytes") + QByteArray::number(i));
    }

    rig.vm.screenAll();

    QCOMPARE(rig.index.verdictPasses, 1);
    QCOMPARE(rig.vm.heldBackCount(), 4);

    // A second open has nothing new to say, so it says nothing at all.
    rig.vm.clear();
    rig.vm.screenAll();
    QCOMPARE(rig.index.verdictPasses, 1);
    QCOMPARE(rig.vm.heldBackCount(), 4);
}

void TstScreeningGallery::aStoredVerdictTakenUnderTheLiveModelIsReused()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.key = liveKey();
    rig.backend.reading = classified({ScreenCategory::Document});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));

    rig.vm.screenAll();
    QCOMPARE(rig.vm.heldBackCount(), 1);
    const int firstPass = rig.backend.classifyCalls;
    QVERIFY(firstPass > 0);

    // Second open of the same gallery, same model. The verdict on disk is the
    // answer this model already gave, so the classifier is not asked again.
    rig.vm.clear();
    rig.vm.screenAll();
    QCOMPARE(rig.backend.classifyCalls, firstPass);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0),
             rig.vm.reasonLineFor(ScreenCategory::Document));
}

void TstScreeningGallery::aStoredVerdictFromAnotherModelIsScreenedAgain()
{
    // The whole reason the key exists. A verdict taken by a different model - or
    // by the same weights against a different prompt table - is discarded, not
    // trusted, so a pass a previous model gave cannot outlive it.
    Rig rig;
    CaptureRecord row = photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01"));
    ScreenVerdict stale;
    stale.outcome = ScreenOutcome::Proposed;
    stale.classified = true;
    stale.model = liveKey();
    stale.model.modelSha256 = QString(64, QLatin1Char('b'));
    row.screen = stale;
    rig.stage(row, QByteArray("bytes"));

    rig.backend.isReady = true;
    rig.backend.key = liveKey();
    rig.backend.reading = classified({ScreenCategory::Nudity});

    rig.vm.screenAll();

    QCOMPARE(rig.backend.classifyCalls, 1);
    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    // The row on disk now carries the live model's answer, not the old one.
    const CaptureRecord after = rig.index.get(QStringLiteral("a"));
    QVERIFY(after.screen.has_value());
    QCOMPARE(after.screen->outcome, ScreenOutcome::HeldBack);
    QCOMPARE(after.screen->model.modelSha256, liveKey().modelSha256);
}

void TstScreeningGallery::aStoredVerdictIsNeverTrustedWhileTheBackendIsUnready()
{
    // K3 and K7. An unready backend names no model, so a Proposed verdict lying
    // on disk - hand-edited, or left by a build whose model has since been
    // removed - cannot read back as clean.
    Rig rig;
    CaptureRecord row = photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01"));
    ScreenVerdict clean;
    clean.outcome = ScreenOutcome::Proposed;
    clean.classified = true;
    clean.model = liveKey();
    row.screen = clean;
    rig.stage(row, QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    // Nothing was written either: an unready backend has no key to stamp.
    QCOMPARE(rig.index.get(QStringLiteral("a")).screen->outcome, ScreenOutcome::Proposed);
}

void TstScreeningGallery::aBackendThatNamesAModelItCannotRunIsStillNotTrusted()
{
    // Review round 1. The cache asks the key, never readiness, and the argument
    // that this is safe was "an unready backend names no model" - a convention
    // OnnxScreenBackend keeps and that nothing in the seam required. A backend
    // that goes on naming its model after its runtime is gone would have handed
    // a stored Proposed verdict straight back to the gallery, which is the one
    // direction K3 exists to close. The service is the K7 mirror, so it is the
    // service that empties the key.
    Rig rig;
    rig.backend.isReady = false;
    rig.backend.key = liveKey();
    CaptureRecord row = photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01"));
    ScreenVerdict clean;
    clean.outcome = ScreenOutcome::Proposed;
    clean.classified = true;
    clean.model = liveKey();
    row.screen = clean;
    rig.stage(row, QByteArray("bytes"));

    rig.vm.screenAll();

    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    // And nothing was written back over it: an unready app stamps no verdict.
    QCOMPARE(rig.index.verdictPasses, 0);
    QCOMPARE(rig.index.get(QStringLiteral("a")).screen->outcome, ScreenOutcome::Proposed);
}

void TstScreeningGallery::overridingMovesTheItemIntoProposed()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::Screenshot});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    QCOMPARE(rig.vm.heldBackCount(), 1);

    rig.vm.overrideHeldBack(QStringLiteral("a"));

    QCOMPARE(rig.vm.heldBackCount(), 0);
    QCOMPARE(rig.vm.proposedCount(), 1);
    QCOMPARE(roleAt(rig.vm.proposed(), 0, "overridden").toBool(), true);
}

void TstScreeningGallery::theReasonIsStatedOnceAndNotAgainAfterAnOverride()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::Medical});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.reasonLineFor(ScreenCategory::Medical));

    rig.vm.overrideHeldBack(QStringLiteral("a"));

    // 10.7: the app states its reason and does not argue twice. It said it
    // once, in the held-back group, and the overridden row does not repeat it.
    QCOMPARE(reasonAt(rig.vm.proposed(), 0), QString());
}

void TstScreeningGallery::overridingTwiceChangesNothingAndSaysNothing()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::OtherChildren});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    rig.vm.overrideHeldBack(QStringLiteral("a"));

    QSignalSpy spy(&rig.vm, &ScreeningViewModel::groupsChanged);
    rig.vm.overrideHeldBack(QStringLiteral("a"));

    QCOMPARE(spy.count(), 0);
    QCOMPARE(rig.vm.proposedCount(), 1);
}

void TstScreeningGallery::reopeningTheGalleryDoesNotArgueTwice()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::IntimateContext});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    rig.vm.overrideHeldBack(QStringLiteral("a"));

    // K11 re-screens the set every time the gallery opens. The traveler's
    // decision survives that, or the second open is the second argument.
    rig.vm.screenAll();

    QCOMPARE(rig.vm.heldBackCount(), 0);
    QCOMPARE(rig.vm.proposedCount(), 1);
    QCOMPARE(reasonAt(rig.vm.proposed(), 0), QString());
}

void TstScreeningGallery::undoingAnOverridePutsTheReasonBack()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::Document});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    rig.vm.overrideHeldBack(QStringLiteral("a"));

    // The traveler asking again is not the app arguing again.
    rig.vm.undoOverride(QStringLiteral("a"));

    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(reasonAt(rig.vm.heldBack(), 0), rig.vm.reasonLineFor(ScreenCategory::Document));

    QSignalSpy spy(&rig.vm, &ScreeningViewModel::groupsChanged);
    rig.vm.undoOverride(QStringLiteral("a"));
    QCOMPARE(spy.count(), 0);
}

void TstScreeningGallery::overridingAProposedOrUnknownItemIsANoOp()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    QCOMPARE(rig.vm.proposedCount(), 1);

    QSignalSpy spy(&rig.vm, &ScreeningViewModel::groupsChanged);
    rig.vm.overrideHeldBack(QStringLiteral("a"));
    rig.vm.overrideHeldBack(QStringLiteral("nobody"));
    rig.vm.overrideHeldBack(QString());
    rig.vm.undoOverride(QStringLiteral("nobody"));

    QCOMPARE(spy.count(), 0);
    QCOMPARE(rig.vm.proposedCount(), 1);
    QCOMPARE(roleAt(rig.vm.proposed(), 0, "overridden").toBool(), false);
}

void TstScreeningGallery::clearEmptiesTheGalleryAndForgetsTheOverrides()
{
    Rig rig;
    rig.backend.isReady = true;
    rig.backend.reading = classified({ScreenCategory::Document});
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    rig.vm.overrideHeldBack(QStringLiteral("a"));

    rig.vm.clear();

    QCOMPARE(rig.vm.proposedCount(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 0);
    QCOMPARE(rig.vm.hasItems(), false);

    // The gallery was left, so the next open is a first ask, not a second.
    rig.vm.screenAll();
    QCOMPARE(rig.vm.heldBackCount(), 1);
    QCOMPARE(rig.vm.proposedCount(), 0);
}

void TstScreeningGallery::everyRoleIsPaintedAndEveryKindIsNamed()
{
    Rig rig;
    CaptureRecord voice = photoRow(QStringLiteral("v"), QStringLiteral("2026-10-01"));
    voice.kind = QStringLiteral("voice");
    voice.caption.clear(); // No caption, so the row falls back to its kind.
    voice.poster = QStringLiteral("media/v.jpg");
    rig.stage(voice, QByteArray("bytes"));
    CaptureRecord note = photoRow(QStringLiteral("n"), QStringLiteral("2026-10-01"));
    note.kind = QStringLiteral("note");
    note.caption.clear();
    rig.stage(note, QByteArray("bytes"));

    rig.vm.screenAll();

    QAbstractItemModel *held = rig.vm.heldBack();
    QCOMPARE(held->rowCount(), 2);
    QCOMPARE(roleAt(held, 0, "id").toString(), QStringLiteral("v"));
    QCOMPARE(roleAt(held, 0, "kindLabel").toString(), QStringLiteral("Voice note"));
    QCOMPARE(roleAt(held, 0, "caption").toString(), QStringLiteral("Voice note"));
    QVERIFY(roleAt(held, 0, "poster").toString().endsWith(QStringLiteral("media/v.jpg")));
    QCOMPARE(roleAt(held, 0, "dayDate").toString(), QStringLiteral("2026-10-01"));
    QCOMPARE(roleAt(held, 0, "overridden").toBool(), false);
    QCOMPARE(roleAt(held, 1, "kindLabel").toString(), QStringLiteral("Note"));
    // No poster row of its own, so the item's own file stands in as the plate.
    QVERIFY(roleAt(held, 1, "poster").toString().endsWith(QStringLiteral("media/n.jpg")));
}

void TstScreeningGallery::reinstallingTheSameSeamChangesNothing()
{
    Rig rig;
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();
    QCOMPARE(rig.vm.heldBackCount(), 1);

    QSignalSpy spy(&rig.vm, &ScreeningViewModel::groupsChanged);
    rig.vm.setIndex(&rig.index);
    rig.vm.setService(&rig.service);

    // Handing back the same index must not throw the screened set away.
    QCOMPARE(spy.count(), 0);
    QCOMPARE(rig.vm.heldBackCount(), 1);
}

void TstScreeningGallery::modelGuardsHold()
{
    Rig rig;
    rig.stage(photoRow(QStringLiteral("a"), QStringLiteral("2026-10-01")), QByteArray("bytes"));
    rig.vm.screenAll();

    QAbstractItemModel *model = rig.vm.heldBack();
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
    QVERIFY(!model->data(QModelIndex(), Qt::UserRole + 1).isValid());
    QVERIFY(!model->data(model->index(9, 0), Qt::UserRole + 1).isValid());
    QVERIFY(!model->data(model->index(0, 0), Qt::UserRole + 99).isValid());
    QVERIFY(!model->roleNames().isEmpty());
}

void TstScreeningGallery::oneFakeBackendServesEverySuite()
{
    // Review round 1. client/tests/fake/FakeScreenBackend.h was written with
    // the reason on it - "a second copy of a fake is how two suites start
    // disagreeing about what a backend does" - and shipped beside three copies
    // of the same class that were left standing. None of the three answered
    // modelKey(), so three suites were measuring a backend shape the shipped
    // fake does not have. A reason in a comment is not a guard; this is.
    const QDir tests(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("client/tests")));
    QVERIFY(tests.exists());
    const QStringList files = tests.entryList({QStringLiteral("*.cpp")}, QDir::Files);
    QVERIFY(files.size() > 10);
    QStringList offenders;
    for (const QString &name : files) {
        QFile file(tests.filePath(name));
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(name));
        // Built in two pieces so the sweep does not report the file it lives in.
        const QString needle = QStringLiteral("class ") + QStringLiteral("FakeScreenBackend");
        if (QString::fromUtf8(file.readAll()).contains(needle))
            offenders.append(name);
    }
    QVERIFY2(offenders.isEmpty(),
             qPrintable(QStringLiteral("a second FakeScreenBackend lives in: ")
                        + offenders.join(QStringLiteral(", "))));
    QVERIFY(QFileInfo(QDir(QStringLiteral(TP_REPO_ROOT))
                          .filePath(QStringLiteral("client/tests/fake/FakeScreenBackend.h")))
                .isFile());
}

void TstScreeningGallery::fileScreenMediaReadsAFileAndRefusesAMissingOne()
{
    QTemporaryDir dir;
    const QString path = QDir(dir.path()).filePath(QStringLiteral("a.jpg"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray("hello"));
    file.close();

    FileScreenMedia media;
    QCOMPARE(media.bytes(path), QByteArray("hello"));
    QCOMPARE(media.bytes(QDir(dir.path()).filePath(QStringLiteral("gone.jpg"))), QByteArray());
    QCOMPARE(media.bytes(QString()), QByteArray());
}

void TstScreeningGallery::fileScreenMediaDecodesNoFrameAndSeesNoSceneChange()
{
    // No video decoder ships yet, and a source that decodes nothing hands back
    // nothing rather than a poster frame it would then have to claim was
    // sampled at a time it never had. An empty frame set holds the clip back.
    FileScreenMedia media;
    QCOMPARE(media.frames(QStringLiteral("a.mp4"), QVector<int>{0, 1000}), QVector<QByteArray>());
    QCOMPARE(media.sceneChangesMs(QStringLiteral("a.mp4")), QVector<int>());
}

void TstScreeningGallery::lateProductionPartsUpdateExistingSingleton()
{
    SessionInstall::clear();
    ScreeningViewModel::setProductionParts(nullptr, nullptr);
    ScreeningViewModel *vm = ScreeningViewModel::create(nullptr, nullptr);
    QVERIFY(vm != nullptr);
    QVERIFY(!vm->ready());

    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);
    FakeScreenMedia media;

    QSignalSpy spy(vm, &ScreeningViewModel::groupsChanged);
    ScreeningViewModel::setProductionParts(&service, &media);
    QVERIFY(vm->ready());
    QVERIFY(spy.count() >= 1);

    ScreeningViewModel::setProductionParts(nullptr, nullptr);
    QVERIFY(!vm->ready());
}

QTEST_MAIN(TstScreeningGallery)
#include "tst_screening_gallery.moc"
