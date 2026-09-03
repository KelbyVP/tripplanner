// Brief 19 PR 4. The K9 sampling cadence, quoted from Brief 15 K10 - every 1 s
// up to 60 s, every 2 s after, plus the first frame, the last frame, and each
// scene change - and the worst-frame rule that turns those frames into one
// clip verdict. Expected, edge and error cases for both seams (K12), and the
// K7 gate asserted through the clip path: sampling a video can no more make the
// app ready than Tier 0 could.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QHash>
#include <QVector>

#include "capture/EyeState.h"
#include "fake/FakeEyeClassifier.h"
#include "fake/FakeFaceBackend.h"
#include "screening/NullScreenBackend.h"
#include "screening/ScreeningService.h"
#include "screening/Tier0Screen.h"
#include "screening/VideoSampler.h"

namespace {

/// Answers per image when the test says so, and the same thing otherwise.
class FakeScreenBackend : public IScreenBackend
{
public:
    bool isReady{false};
    ScreenReading reading;
    QHash<QByteArray, ScreenReading> perImage;
    int calls{0};
    QVector<QByteArray> seen;

    bool ready() const override { return isReady; }

    ScreenReading classify(const QByteArray &image) override
    {
        ++calls;
        seen.append(image);
        return perImage.contains(image) ? perImage.value(image) : reading;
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

ScreenVerdict verdict(const QVector<ScreenCategory> &fired, bool ready)
{
    return ScreeningService::verdictFrom(classified(fired), ready);
}

/// A screen grab's metadata: PNG off the camera roll at a panel size, with no
/// camera stamp. The clip carries one of these, not one per frame.
ScreenMetadata screenGrab()
{
    ScreenMetadata meta;
    meta.mime = QStringLiteral("image/png");
    meta.source = QStringLiteral("imported");
    meta.widthPx = 1170;
    meta.heightPx = 2532;
    return meta;
}

QVector<QByteArray> framesNamed(int count)
{
    QVector<QByteArray> frames;
    for (int i = 0; i < count; ++i)
        frames.append(QByteArray("frame") + QByteArray::number(i));
    return frames;
}

} // namespace

class TstVideoSampler : public QObject
{
    Q_OBJECT

private slots:
    // K9, the cadence.
    void aZeroLengthClipSamplesItsOneFrame();
    void anImpossibleDurationSamplesNothing();
    void aClipShorterThanASecondStillGetsFirstAndLast();
    void everySecondUpToSixtySeconds();
    void theCadenceTurnsOverAtSixtySeconds();
    void theSecondAfterSixtyIsSampledOnlyAsTheLastFrame();
    void aLongClipKeepsTheTwoSecondCadenceToTheEnd();

    // K9, the scene-change list.
    void sceneChangesAreAddedSortedAndDeduped();
    void aSceneChangeOutsideTheClipIsDropped();

    // K9, the worst-frame rule.
    void worstIsTheSameSeverityOrderOnEveryPairInBothOrders();
    void worstOfAnEmptyFrameSetHoldsBack();
    void worstOfOneFrameIsThatFrame();
    void oneUnclassifiedFrameLeavesTheWholeClipUnclassified();
    void worstNeverProposesAVerdictThatCarriesACategory();

    // The clip path.
    void everySampledFrameReachesTheBackendOnce();
    void oneDirtyFrameHoldsTheWholeClipBack();
    void aReadyBackendProposesAClipWhoseFramesAreAllClean();
    void theEyeRuleRunsPerFrameAndTheScreenshotRuleOnTheClip();
    void anEmptyFrameSetStillNamesTheClipsOwnReason();
    void aClipWithNoTier0Installed();
    void anUnreadyBackendNeverProposesAClip();
    void readyStaysFalseThroughTheWholeClipPath();
};

// Edge. First frame and last frame coincide, so one sample is the whole clip.
void TstVideoSampler::aZeroLengthClipSamplesItsOneFrame()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(0);
    QCOMPARE(times.size(), 1);
    QCOMPARE(times.first(), 0);
}

// Error. A negative duration is not a clip, and a duration longer than any clip
// this app records is not one either. Both sample nothing, and an empty frame
// set holds back (K3), so the refusal fails closed.
void TstVideoSampler::anImpossibleDurationSamplesNothing()
{
    QVERIFY(VideoSampler::sampleTimesMs(-1).isEmpty());
    QVERIFY(VideoSampler::sampleTimesMs(-60000).isEmpty());
    QVERIFY(VideoSampler::sampleTimesMs(VideoSampler::kMaxDurationMs + 1).isEmpty());
    // The bound itself is a clip, not a refusal.
    QVERIFY(!VideoSampler::sampleTimesMs(VideoSampler::kMaxDurationMs).isEmpty());
}

// Edge. Under one second the cadence contributes only t=0, so the last frame is
// the only thing that keeps the tail of the clip from going unseen.
void TstVideoSampler::aClipShorterThanASecondStillGetsFirstAndLast()
{
    const QVector<int> shortClip = VideoSampler::sampleTimesMs(400);
    QCOMPARE(shortClip, QVector<int>({0, 400}));

    const QVector<int> justUnder = VideoSampler::sampleTimesMs(999);
    QCOMPARE(justUnder, QVector<int>({0, 999}));

    // At exactly one second the cadence reaches the end on its own.
    QCOMPARE(VideoSampler::sampleTimesMs(1000), QVector<int>({0, 1000}));
}

// Expected. Sixty-one samples: 0 through 60000 inclusive, one per second.
void TstVideoSampler::everySecondUpToSixtySeconds()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(60000);
    QCOMPARE(times.size(), 61);
    QCOMPARE(times.first(), 0);
    QCOMPARE(times.last(), 60000);
    for (int i = 0; i < times.size(); ++i)
        QCOMPARE(times.at(i), i * 1000);
}

// Expected. Past 60 s the step doubles, so 61 s and 63 s are never sampled.
void TstVideoSampler::theCadenceTurnsOverAtSixtySeconds()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(65000);
    QCOMPARE(times.size(), 64); // 61 early + 62000 + 64000 + the last frame
    QVERIFY(times.contains(60000));
    QVERIFY(times.contains(62000));
    QVERIFY(times.contains(64000));
    QVERIFY(!times.contains(61000));
    QVERIFY(!times.contains(63000));
    QCOMPARE(times.last(), 65000);
}

// Edge. A 61 s clip: the two-second cadence would land past the end, so 61 s
// appears only because the last frame is always sampled.
void TstVideoSampler::theSecondAfterSixtyIsSampledOnlyAsTheLastFrame()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(61000);
    QCOMPARE(times.size(), 62);
    QCOMPARE(times.at(60), 60000);
    QCOMPARE(times.at(61), 61000);
}

void TstVideoSampler::aLongClipKeepsTheTwoSecondCadenceToTheEnd()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(120000);
    QCOMPARE(times.size(), 91); // 61 early + 30 late, the last landing on 120000
    QCOMPARE(times.last(), 120000);
    for (int i = 61; i < times.size(); ++i)
        QCOMPARE(times.at(i) - times.at(i - 1), 2000);
}

// Expected plus edge. A scene change on a cadence sample, on the first frame or
// on the last frame is already sampled, and a repeated one is one sample. The
// result is sorted whatever order the detector reported them in.
void TstVideoSampler::sceneChangesAreAddedSortedAndDeduped()
{
    const QVector<int> times =
        VideoSampler::sampleTimesMs(10000, {3500, 0, 10000, 3000, 3500});
    QCOMPARE(times.size(), 12); // eleven cadence samples plus 3500
    QCOMPARE(times.at(3), 3000);
    QCOMPARE(times.at(4), 3500);
    QCOMPARE(times.at(5), 4000);
    QCOMPARE(times.first(), 0);
    QCOMPARE(times.last(), 10000);
    for (int i = 1; i < times.size(); ++i)
        QVERIFY(times.at(i) > times.at(i - 1));
}

// Error. A detector that reports a change past the end, or before the start,
// names a frame that does not exist. It is dropped, not clamped: clamping would
// sample one frame twice and claim the clip was read at a time it never had.
void TstVideoSampler::aSceneChangeOutsideTheClipIsDropped()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(5000, {5001, 9999, -1});
    QCOMPARE(times, QVector<int>({0, 1000, 2000, 3000, 4000, 5000}));

    // A change exactly on the end is inside the clip and dedupes with the last
    // frame.
    QCOMPARE(VideoSampler::sampleTimesMs(5000, {5000}).size(), 6);
}

// K5/K9. The worst frame decides the clip, over the one severity order
// screenApplyWorstWins already owns. No second comparison exists to disagree.
void TstVideoSampler::worstIsTheSameSeverityOrderOnEveryPairInBothOrders()
{
    for (int i = 0; i < kScreenCategoryCount; ++i) {
        for (int j = 0; j < kScreenCategoryCount; ++j) {
            if (i == j)
                continue;
            const auto a = static_cast<ScreenCategory>(i);
            const auto b = static_cast<ScreenCategory>(j);
            const ScreenCategory worse = screenSeverity(a) > screenSeverity(b) ? a : b;
            const ScreenVerdict combined =
                ScreeningService::worst(verdict({a}, true), verdict({b}, true));
            const QString label =
                screenCategoryToken(a) + QStringLiteral("+") + screenCategoryToken(b);
            QVERIFY2(combined.reason.has_value(), qPrintable(label));
            QVERIFY2(*combined.reason == worse, qPrintable(label));
            QCOMPARE(combined.categories.size(), 2);
            QVERIFY2(combined.categories.first() == worse, qPrintable(label));
            QVERIFY(combined.outcome == ScreenOutcome::HeldBack);
            QVERIFY(combined.classified);
        }
    }
}

// K3. No frames is no evidence, and no evidence has never meant clean.
void TstVideoSampler::worstOfAnEmptyFrameSetHoldsBack()
{
    const ScreenVerdict combined = ScreeningService::worstOf({});
    QVERIFY(combined.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!combined.classified);
    QVERIFY(!combined.reason.has_value());
    QVERIFY(combined.categories.isEmpty());
}

void TstVideoSampler::worstOfOneFrameIsThatFrame()
{
    const ScreenVerdict clean = ScreeningService::worstOf({verdict({}, true)});
    QVERIFY(clean.outcome == ScreenOutcome::Proposed);
    QVERIFY(clean.classified);

    const ScreenVerdict dirty =
        ScreeningService::worstOf({verdict({ScreenCategory::Document}, true)});
    QVERIFY(dirty.outcome == ScreenOutcome::HeldBack);
    QVERIFY(*dirty.reason == ScreenCategory::Document);
}

// One frame the backend could not read leaves the clip unread. A clip is
// classified only when every sampled frame was.
void TstVideoSampler::oneUnclassifiedFrameLeavesTheWholeClipUnclassified()
{
    const ScreenVerdict unread = ScreeningService::verdictFrom(ScreenReading{}, true);
    QVERIFY(!unread.classified);

    const ScreenVerdict combined =
        ScreeningService::worstOf({verdict({}, true), unread, verdict({}, true)});
    QVERIFY(!combined.classified);
    QVERIFY(combined.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!combined.reason.has_value());
}

// Error. A verdict that says Proposed and also carries a category disagrees
// with itself - the same shape PR 1's row loader refuses off disk. The combiner
// refuses it too rather than carrying the pass forward.
void TstVideoSampler::worstNeverProposesAVerdictThatCarriesACategory()
{
    ScreenVerdict bogus;
    bogus.outcome = ScreenOutcome::Proposed;
    bogus.classified = true;
    bogus.categories = {ScreenCategory::Nudity};

    const ScreenVerdict combined = ScreeningService::worst(bogus, verdict({}, true));
    QVERIFY(combined.outcome == ScreenOutcome::HeldBack);
    QVERIFY(combined.reason.has_value());
    QVERIFY(*combined.reason == ScreenCategory::Nudity);

    // And a lone Proposed frame that was never classified stays held back too.
    ScreenVerdict unclassifiedPass;
    unclassifiedPass.outcome = ScreenOutcome::Proposed;
    const ScreenVerdict pair =
        ScreeningService::worst(unclassifiedPass, verdict({}, true));
    QVERIFY(pair.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!pair.classified);
}

// The wiring K9 asks for: the frames the sampler named are the frames screened,
// one backend call each, in order.
void TstVideoSampler::everySampledFrameReachesTheBackendOnce()
{
    const QVector<int> times = VideoSampler::sampleTimesMs(3500);
    QCOMPARE(times.size(), 5); // 0, 1000, 2000, 3000, 3500

    QVector<QByteArray> frames;
    for (int t : times)
        frames.append(QByteArray("t") + QByteArray::number(t));

    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);

    const ScreenVerdict clip = service.screenClip(frames, ScreenMetadata{});
    QCOMPARE(backend.calls, times.size());
    QCOMPARE(backend.seen, frames);
    QVERIFY(clip.outcome == ScreenOutcome::Proposed);
}

void TstVideoSampler::oneDirtyFrameHoldsTheWholeClipBack()
{
    const QVector<QByteArray> frames = framesNamed(5);

    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    backend.perImage.insert(frames.at(3), classified({ScreenCategory::Nudity}));
    ScreeningService service(backend);

    const ScreenVerdict clip = service.screenClip(frames, ScreenMetadata{});
    QVERIFY(clip.outcome == ScreenOutcome::HeldBack);
    QVERIFY(clip.classified);
    QVERIFY(clip.reason.has_value());
    QVERIFY(*clip.reason == ScreenCategory::Nudity);
    QCOMPARE(clip.categories.size(), 1);

    // Worst, not first: a milder finding on an earlier frame does not win.
    backend.perImage.insert(frames.at(0), classified({ScreenCategory::Unflattering}));
    const ScreenVerdict again = service.screenClip(frames, ScreenMetadata{});
    QVERIFY(*again.reason == ScreenCategory::Nudity);
    QCOMPARE(again.categories.size(), 2);
    QVERIFY(again.categories.first() == ScreenCategory::Nudity);
}

void TstVideoSampler::aReadyBackendProposesAClipWhoseFramesAreAllClean()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);

    const ScreenVerdict clip = service.screenClip(framesNamed(40), ScreenMetadata{});
    QVERIFY(clip.outcome == ScreenOutcome::Proposed);
    QVERIFY(clip.classified);
    QVERIFY(!clip.reason.has_value());
}

// The split PR 3 handed forward: the eye rule is a question about a frame and
// runs once per frame; the screenshot rule is a question about the clip's own
// metadata and takes no frame at all, so it is asked once. The eye count is the
// observable half; the metadata half is structural - metadataFindings has no
// image parameter to hand a frame to.
void TstVideoSampler::theEyeRuleRunsPerFrameAndTheScreenshotRuleOnTheClip()
{
    FakeFaceDetector detector;
    DetectedFace face;
    face.w = 10;
    face.h = 10;
    detector.next = {face};
    FakeEyeClassifier eyes;
    eyes.closedCrops.insert(QStringLiteral("frame2"));

    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);
    Tier0Screen tier0;
    tier0.setEyeState(&state);

    // The two halves compose back into the still-image rule PR 3 shipped.
    const QVector<ScreenFinding> whole =
        tier0.findings(QByteArrayLiteral("frame2"), screenGrab());
    QVector<ScreenFinding> split = tier0.metadataFindings(screenGrab());
    split += tier0.frameFindings(QByteArrayLiteral("frame2"));
    QCOMPARE(split.size(), whole.size());
    for (int i = 0; i < whole.size(); ++i)
        QVERIFY(split.at(i).category == whole.at(i).category);

    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);
    service.setTier0(&tier0);

    const QVector<QByteArray> frames = framesNamed(4);
    eyes.calls = 0; // the two composition calls above are not part of the count
    const ScreenVerdict clip = service.screenClip(frames, screenGrab());
    QCOMPARE(eyes.calls, frames.size()); // one eye question per frame
    QVERIFY(clip.outcome == ScreenOutcome::HeldBack);
    QCOMPARE(clip.categories.size(), 2);
    QVERIFY(clip.categories.first() == ScreenCategory::Screenshot);
    QVERIFY(clip.categories.last() == ScreenCategory::Unflattering);
    QVERIFY(*clip.reason == ScreenCategory::Screenshot);
}

// Edge. Nobody could decode a frame, so the clip was not screened - but the one
// thing that was read still names a reason, exactly as PR 1 and PR 3 have it:
// readiness gates Proposed, never detection.
void TstVideoSampler::anEmptyFrameSetStillNamesTheClipsOwnReason()
{
    Tier0Screen tier0;
    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);
    service.setTier0(&tier0);

    const ScreenVerdict grab = service.screenClip({}, screenGrab());
    QVERIFY(grab.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!grab.classified);
    QCOMPARE(backend.calls, 0);
    QVERIFY(grab.reason.has_value());
    QVERIFY(*grab.reason == ScreenCategory::Screenshot);

    // With nothing to read and nothing to say, it is still held back.
    const ScreenVerdict silent = service.screenClip({}, ScreenMetadata{});
    QVERIFY(silent.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!silent.classified);
    QVERIFY(!silent.reason.has_value());
}

void TstVideoSampler::aClipWithNoTier0Installed()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);

    // Screen-grab metadata with no Tier 0 to read it fires nothing, and the
    // clip is judged on its frames alone.
    const ScreenVerdict clip = service.screenClip(framesNamed(3), screenGrab());
    QVERIFY(clip.outcome == ScreenOutcome::Proposed);
    QVERIFY(service.screenClip({}, screenGrab()).outcome == ScreenOutcome::HeldBack);
}

// K7, pinned on its own. The null backend cannot classify at all, so it would
// hold a clip back even if the readiness argument were dropped; this is the
// case that fails when it is - a backend that reads every frame clean and is
// still not ready, which is exactly what PR 2 replaces.
void TstVideoSampler::anUnreadyBackendNeverProposesAClip()
{
    FakeScreenBackend backend;
    backend.isReady = false;
    backend.reading = classified({});
    ScreeningService service(backend);
    QVERIFY(!service.ready());

    const ScreenVerdict clip = service.screenClip(framesNamed(6), ScreenMetadata{});
    QVERIFY(clip.outcome == ScreenOutcome::HeldBack);
    QVERIFY(clip.classified);
    QVERIFY(clip.categories.isEmpty());
    QCOMPARE(backend.calls, 6);
    QVERIFY(!service.ready());
}

// K7/K3, through the clip path. Sampling a video can no more make the app ready
// than Tier 0 could. Every frame of every clip is held back while the null
// backend is installed, and the Proposed column stays empty.
void TstVideoSampler::readyStaysFalseThroughTheWholeClipPath()
{
    NullScreenBackend backend;
    Tier0Screen tier0;
    ScreeningService service(backend);
    service.setTier0(&tier0);
    QVERIFY(!service.ready());

    const QVector<int> times = VideoSampler::sampleTimesMs(90000, {12345});
    QVector<QByteArray> frames;
    for (int t : times)
        frames.append(QByteArray("t") + QByteArray::number(t));
    QCOMPARE(frames.size(), 77); // 61 early + 15 late + the scene change

    const ScreenVerdict clip = service.screenClip(frames, screenGrab());
    QVERIFY(!service.ready());
    QVERIFY(clip.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!clip.classified);
    // The reason still lands while ready() is false.
    QVERIFY(clip.reason.has_value());
    QVERIFY(*clip.reason == ScreenCategory::Screenshot);

    // A clean clip through the null backend is held back too.
    const ScreenVerdict plain = service.screenClip(frames, ScreenMetadata{});
    QVERIFY(plain.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!plain.classified);
    QVERIFY(!plain.reason.has_value());
}

QTEST_MAIN(TstVideoSampler)
#include "tst_video_sampler.moc"
