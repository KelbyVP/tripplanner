// Brief 15 PR 9. Eye stage (K41). Fake model only; ctest never loads the ONNX.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QTimeZone>

#include "faces/EyeState.h"
#include "capture/FrameScore.h"
#include "fake/FakeEyeClassifier.h"
#include "fake/FakeFaceBackend.h"
#include "support/RepoBytes.h"

namespace {

using tptest::readRepo;

// Named plainly, in one place. The file name is not a secret this source keeps from its own
// guard: ctest is kept off the model structurally, by TP_HAS_ORT, which only TripPlannerApp
// defines. Building the name by concatenation only hid the read from ctestNeverLoadsOcec.
const char kOcecModel[] = "ocec.onnx";
const char kOcecModelPath[] = "app/assets/models/ocec.onnx";

QDateTime utcAt(int s)
{
    return QDateTime(QDate(2026, 9, 28), QTime(14, 3, s), QTimeZone::UTC);
}

QByteArray encoded(const QImage &img, const char *format, int quality = -1)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, format, quality);
    return bytes;
}

QByteArray jpegOf(int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    for (int y = 0; y < h; y += 3)
        img.setPixel(0, y, 0xFFFFFF);
    return encoded(img, "JPEG", 92);
}

QByteArray pngOf(int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::blue);
    return encoded(img, "PNG");
}

} // namespace

class TstEyeState : public QObject
{
    Q_OBJECT

private slots:
    void closedEyeLosesToOpenEvenIfLessSharp();
    void allClosedStillSuggestsUnchangedCount();
    void noFaceFallsToStage2();
    void closedEyeCropsDetectedFace();
    void noPathRemovesHidesOrTrashes();
    void ctestNeverLoadsOcec();
    void ocecBackendIsAppOnly();
    void theModelAnswersOpenNotClosed();
    void theEyeStageDecodesAtTheDetectorEdge();
    void theDetectorEdgeIsTheModelInputEdge();
    void coverageEdges();
    void landmarksCropEyePatchesAndClampToBounds();
};

// The vendored model's single output tensor is named prob_open, and W1 confirmed the
// reading against it: eye crops off the shipped probe face, whose eyes are open, answer
// 0.82 and 0.98. A high number therefore means OPEN, so isClosed() is the complement.
// The backend shipped `data[0] > 0.5f` from a method named isClosed, which demoted every
// open-eyed frame and promoted the blinks -- the exact inverse of K41.
void TstEyeState::theModelAnswersOpenNotClosed()
{
    QFile model(QDir(QStringLiteral(TP_REPO_ROOT))
                    .filePath(QString::fromLatin1(kOcecModelPath)));
    QVERIFY2(model.open(QIODevice::ReadOnly), "the vendored eye model is missing");
    const QByteArray bytes = model.readAll();
    QVERIFY2(bytes.contains("prob_open"), "the model output is named prob_open");
    QVERIFY2(!bytes.contains("prob_closed"), "the model has no closed-probability output");

    const QByteArray backend = readRepo(QStringLiteral("client/vision-onnx/OcecEyeBackend.cpp"));
    QVERIFY2(backend.contains("prob_open"),
             "the backend must name the tensor it is interpreting");
    QVERIFY2(backend.contains("data[0] <= 0.5f"),
             "closed is the complement of prob_open");
    QVERIFY2(!backend.contains("data[0] > 0.5f"),
             "returning prob_open from isClosed() inverts the eye stage");
}

// D-19. The scan handed this stage `offer.item.thumbnail` -- 64 px on the long edge, JPEG 70,
// a replica built for the block hash and the chip. The detector letterboxes to 320, so that is
// a 5x upscale of a thumbnail by the time YuNet sees it, and W1 measured what it costs over 413
// photographs on 2026-09-03: a face found on the thumbnail in 33 frames (8.0%) against 248
// (60.0%) on the frame itself. Stage 1 gets the detector's whole input now.
void TstEyeState::theEyeStageDecodesAtTheDetectorEdge()
{
    const QByteArray big = jpegOf(1024, 768);
    const QImage staged = QImage::fromData(eyeStageImage(big));
    QVERIFY2(!staged.isNull(), "the eye stage handed the detector bytes it cannot decode");
    QCOMPARE(qMax(staged.width(), staged.height()), eyeStageMinLongEdge());
    QCOMPARE(staged.width(), 320);
    QCOMPARE(staged.height(), 240);

    // Never an upscale. A frame already at or under the edge is its own input, and
    // re-encoding it would spend a JPEG generation on pixels the letterbox pads anyway.
    const QByteArray small = jpegOf(64, 48);
    QCOMPARE(eyeStageImage(small), small);
    const QByteArray exact = jpegOf(320, 320);
    QCOMPARE(eyeStageImage(exact), exact);

    QVERIFY(eyeStageImage({}).isEmpty());

    // A resizer, not a validator: bytes no reader can size pass through untouched and the
    // detector answers on them exactly as it does today.
    const QByteArray junk = QByteArrayLiteral("not an image");
    QCOMPARE(eyeStageImage(junk), junk);

    // A header that sizes over a body that will not fully decode. A JPEG carries its
    // dimensions in SOF0, so the reader sizes it before it ever touches the entropy-coded
    // scan; cutting the file just inside SOS leaves exactly that split. Whatever libjpeg
    // recovers is handed over at the edge -- the oversized original never passes through.
    QByteArray sosMarker;
    sosMarker.append(char(0xFF));
    sosMarker.append(char(0xDA));
    const int sos = big.indexOf(sosMarker);
    QVERIFY2(sos > 0, "the fixture JPEG has no start-of-scan marker");
    QByteArray broken = big.left(sos + 16);
    QBuffer brokenBuf(&broken);
    QVERIFY(brokenBuf.open(QIODevice::ReadOnly));
    QCOMPARE(QImageReader(&brokenBuf).size(), QSize(1024, 768));
    const QByteArray staged2 = eyeStageImage(broken);
    QVERIFY2(staged2 != broken, "a damaged frame must not pass through at its own size");
    const QImage recovered = QImage::fromData(staged2);
    QVERIFY2(!recovered.isNull(), "the reader recovered nothing from the truncated scan");
    QCOMPARE(qMax(recovered.width(), recovered.height()), eyeStageMinLongEdge());
}

// The edge is the detector's, not a number of this file's own choosing. A model swap that
// moves the letterbox has to move this with it, and the gate says so.
void TstEyeState::theDetectorEdgeIsTheModelInputEdge()
{
    const QByteArray spec = readRepo(QStringLiteral("client/faces/FaceModelSpec.h"));
    const QByteArray backend = readRepo(QStringLiteral("client/vision-onnx/OnnxFaceBackend.cpp"));
    QVERIFY2(!spec.isEmpty(), "the model spec is missing");
    QVERIFY2(!backend.isEmpty(), "the detector source is missing");
    QVERIFY2(spec.contains("constexpr int kYunetInput = 320;"),
             "the detector letterbox edge moved; eyeStageMinLongEdge() must follow it");
    QVERIFY2(backend.contains("int inH = kYunetInput;") && backend.contains("int inW = kYunetInput;"),
             "the detector must letterbox to the shared edge");
    QCOMPARE(eyeStageMinLongEdge(), 320);

    const QByteArray source = readRepo(QStringLiteral("client/faces/EyeState.cpp"));
    QVERIFY2(source.contains("return kYunetInput;"),
             "the stage edge is the detector edge, not a second literal");
    QVERIFY2(source.contains("8.0%") && source.contains("60.0%"),
             "the measurement that set the edge must be cited where the edge lives");
}

void TstEyeState::closedEyeLosesToOpenEvenIfLessSharp()
{
    FakeFaceDetector detector;
    DetectedFace face;
    face.w = 10;
    face.h = 10;
    detector.next = {face};
    FakeEyeClassifier eyes;
    eyes.closedCrops.insert(QStringLiteral("closed"));

    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);

    QVERIFY(state.hasClosedEye(QByteArrayLiteral("closed")));
    QVERIFY(!state.hasClosedEye(QByteArrayLiteral("open")));

    FrameScoreInput closed;
    closed.id = QStringLiteral("closed");
    closed.laplacian = 90.0;
    closed.bytes = 9000;
    closed.instant = utcAt(10);
    closed.closedEye = true;
    FrameScoreInput open;
    open.id = QStringLiteral("open");
    open.laplacian = 10.0;
    open.bytes = 100;
    open.instant = utcAt(9);
    open.closedEye = false;
    const FrameSuggestion s = suggestFrames({closed, open});
    QCOMPARE(s.suggestedId, QStringLiteral("open"));
    QCOMPARE(s.listedIds.size(), 2);
}

void TstEyeState::allClosedStillSuggestsUnchangedCount()
{
    FrameScoreInput a;
    a.id = QStringLiteral("a");
    a.laplacian = 5.0;
    a.bytes = 10;
    a.instant = utcAt(10);
    a.closedEye = true;
    FrameScoreInput b = a;
    b.id = QStringLiteral("b");
    b.laplacian = 6.0;
    b.closedEye = true;
    const int count = 2;
    const FrameSuggestion s = suggestFrames({a, b});
    QVERIFY(!s.suggestedId.isEmpty());
    QCOMPARE(s.listedIds.size(), count);
}

void TstEyeState::noFaceFallsToStage2()
{
    FakeFaceDetector detector;
    FakeEyeClassifier eyes;
    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);
    QVERIFY(!state.hasFace(QByteArrayLiteral("nobody")));
    QVERIFY(!state.hasClosedEye(QByteArrayLiteral("nobody")));
    QCOMPARE(eyes.calls, 0);

    FrameScoreInput dull;
    dull.id = QStringLiteral("dull");
    dull.laplacian = 1.0;
    dull.bytes = 10;
    dull.instant = utcAt(10);
    FrameScoreInput sharp = dull;
    sharp.id = QStringLiteral("sharp");
    sharp.laplacian = 50.0;
    QCOMPARE(suggestFrames({dull, sharp}).suggestedId, QStringLiteral("sharp"));
}

void TstEyeState::closedEyeCropsDetectedFace()
{
    QImage img(32, 32, QImage::Format_RGB32);
    img.fill(Qt::gray);
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);

    FakeFaceDetector detector;
    DetectedFace face;
    face.x = 2;
    face.y = 2;
    face.w = 8;
    face.h = 8;
    detector.next = {face};
    FakeEyeClassifier eyes;
    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);
    QVERIFY(!state.hasClosedEye(jpeg));
    QCOMPARE(eyes.calls, 1);
    QVERIFY(!eyes.lastCrop.isEmpty());
    QVERIFY2(eyes.lastCrop != jpeg, "classifier must receive a face crop, not the whole image");
}

void TstEyeState::noPathRemovesHidesOrTrashes()
{
    const QByteArray src = readRepo(QStringLiteral("client/faces/EyeState.cpp"))
        + readRepo(QStringLiteral("client/faces/EyeState.h"))
        + readRepo(QStringLiteral("client/capture/FrameScore.cpp"))
        + readRepo(QStringLiteral("client/capture/FrameScore.h"));
    QVERIFY2(!src.contains("QFile::remove"), "eye stage must not remove a frame");
    QVERIFY2(!src.contains("confirmTrash"), "eye stage must not trash a frame");
    QVERIFY2(!src.contains("setVisible(false)"), "eye stage must not hide a frame");
    QVERIFY2(!src.contains("listedIds.remove"), "eye stage must not drop a frame");
}

// This file reads the vendored model's bytes to pin its output tensor name, so it names the
// file. The invariant is that ctest never RUNS the model, and that is structural, not textual:
// TP_HAS_ORT is defined on TripPlannerApp alone, so the ORT branch of OcecEyeBackend cannot
// compile into a ctest binary. A guard that only forbade the file name in this source was
// satisfied by splitting the literal, which hides the read rather than preventing the load.
void TstEyeState::ctestNeverLoadsOcec()
{
    const QByteArray model(kOcecModel);
    const QByteArray test = readRepo(QStringLiteral("client/tests/tst_eye_state.cpp"));
    QVERIFY2(test.contains(model),
             "the model read must name the file it opens, never hide it from this guard");
    const QByteArray clientCmake = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!clientCmake.contains("TP_HAS_ORT"),
             "the ctest build must not define TP_HAS_ORT, so no ORT branch compiles into it");
    const QByteArray fake = readRepo(QStringLiteral("client/tests/fake/FakeEyeClassifier.h"));
    QVERIFY2(!fake.contains(model), "fake eye model must not load the eye model");
    const QByteArray eye = readRepo(QStringLiteral("client/faces/EyeState.cpp"));
    QVERIFY2(!eye.contains("Ort::Session") && !eye.contains("OrtSession"),
             "Client EyeState must not load ONNX in ctest");
    QVERIFY2(!eye.contains(model), "EyeState.cpp is not the hardware load path");
}

void TstEyeState::ocecBackendIsAppOnly()
{
    const QByteArray model(kOcecModel);
    const QByteArray backend = readRepo(QStringLiteral("client/vision-onnx/OcecEyeBackend.cpp"));
    QVERIFY2(!backend.isEmpty(), "OcecEyeBackend.cpp is missing");
    QVERIFY2(backend.contains(model), "PR 9 consumes the shipped eye model");
    QVERIFY2(backend.contains("Ort::Session"), "must construct Ort::Session for OCEC");
    QVERIFY2(backend.contains("TP_HAS_ORT"), "real load path compiles where ORT is linked");
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.contains("OcecEyeBackend.cpp"),
             "TripPlannerClient must not compile OcecEyeBackend.cpp");
    const QByteArray onnx = readRepo(QStringLiteral("client/vision-onnx/CMakeLists.txt"));
    QVERIFY2(onnx.contains("OcecEyeBackend.cpp"),
             "OcecEyeBackend.cpp compiles into TripPlannerOnnx");
    QVERIFY2(onnx.contains("OrtSession.cpp"),
             "OrtSession.cpp compiles into TripPlannerOnnx");
    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(app.contains("TripPlannerOnnx"), "TripPlannerApp links TripPlannerOnnx");
    QVERIFY2(!backend.contains("dlopen(\"libonnxruntime.so\""),
             "OcecEyeBackend must not dlopen ORT");
    const QByteArray verify = readRepo(QStringLiteral("tools/coverage.ps1"));
    QVERIFY2(verify.contains("-ieq \"OcecEyeBackend.cpp\"")
                 || verify.contains("-eq \"OcecEyeBackend.cpp\""),
             "exemption is not an exact file name compare");
}

void TstEyeState::coverageEdges()
{
    EyeState state;
    QVERIFY(!state.hasFace({}));
    QVERIFY(!state.hasClosedEye({}));
    FakeEyeClassifier eyes;
    eyes.closedCrops.insert(QStringLiteral("x"));
    EyeState noDet;
    noDet.setClassifier(&eyes);
    QVERIFY(noDet.hasClosedEye(QByteArrayLiteral("x")));
    QVERIFY(!noDet.hasFace(QByteArrayLiteral("x")));

    QImage img(16, 16, QImage::Format_RGB32);
    img.fill(Qt::gray);
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);
    FakeFaceDetector detector;
    DetectedFace neg;
    neg.x = -2;
    neg.y = -2;
    neg.w = 4;
    neg.h = 4;
    DetectedFace second;
    second.x = 1;
    second.y = 1;
    second.w = 6;
    second.h = 6;
    detector.next = {neg, second};
    EyeState cropped;
    cropped.setDetector(&detector);
    cropped.setClassifier(&eyes);
    QVERIFY(!cropped.hasClosedEye(jpeg));
    QCOMPARE(eyes.calls, 3);
    eyes.closeAny = true;
    QVERIFY(cropped.hasClosedEye(jpeg));
}


namespace {
class RecordingEyeClassifier : public EyeClassifier
{
public:
    mutable QVector<QSize> cropSizes;
    int closedOnCall = -1;
    bool isClosed(const QByteArray &eyeCrop) const override
    {
        const QImage decoded = QImage::fromData(eyeCrop);
        cropSizes.append(decoded.size());
        return (cropSizes.size() - 1) == closedOnCall;
    }
};
} // namespace

void TstEyeState::landmarksCropEyePatchesAndClampToBounds()
{
    const QByteArray frame = jpegOf(120, 120);
    FakeFaceDetector detector;
    DetectedFace face;
    face.x = 20;
    face.y = 20;
    face.w = 50;
    face.h = 60;
    face.hasLandmarks = true;
    face.rightEyeX = 35;
    face.rightEyeY = 42;
    // Left eye near right border to exercise image bounds clamping
    face.leftEyeX = 117;
    face.leftEyeY = 42;
    detector.next = {face};

    RecordingEyeClassifier bothOpen;
    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&bothOpen);
    QVERIFY(!state.hasClosedEye(frame));
    QCOMPARE(bothOpen.cropSizes.size(), 2);
    // Right eye patch is 16x16 (round(50 * 0.32)); left eye patch is clamped in width at x=120
    QCOMPARE(bothOpen.cropSizes[0], QSize(16, 16));
    QVERIFY(bothOpen.cropSizes[1].width() > 0 && bothOpen.cropSizes[1].width() < 16);
    QCOMPARE(bothOpen.cropSizes[1].height(), 16);

    RecordingEyeClassifier leftClosed;
    leftClosed.closedOnCall = 1;
    state.setClassifier(&leftClosed);
    QVERIFY(state.hasClosedEye(frame));
    QCOMPARE(leftClosed.cropSizes.size(), 2);
}

QTEST_MAIN(TstEyeState)
#include "tst_eye_state.moc"
