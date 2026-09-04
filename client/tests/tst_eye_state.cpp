// Brief 15 PR 9. Eye stage (K41). Fake model only; ctest never loads the ONNX.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTimeZone>

#include "capture/EyeState.h"
#include "capture/FrameScore.h"
#include "fake/FakeEyeClassifier.h"
#include "fake/FakeFaceBackend.h"

namespace {

// Named plainly, in one place. The file name is not a secret this source keeps from its own
// guard: ctest is kept off the model structurally, by TP_HAS_ORT, which only TripPlannerApp
// defines. Building the name by concatenation only hid the read from ctestNeverLoadsOcec.
const char kOcecModel[] = "ocec.onnx";
const char kOcecModelPath[] = "app/assets/models/ocec.onnx";

QDateTime utcAt(int s)
{
    return QDateTime(QDate(2026, 9, 28), QTime(14, 3, s), QTimeZone::UTC);
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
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
    void coverageEdges();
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

    const QByteArray backend = readRepo(QStringLiteral("client/capture/OcecEyeBackend.cpp"));
    QVERIFY2(backend.contains("prob_open"),
             "the backend must name the tensor it is interpreting");
    QVERIFY2(backend.contains("data[0] <= 0.5f"),
             "closed is the complement of prob_open");
    QVERIFY2(!backend.contains("data[0] > 0.5f"),
             "returning prob_open from isClosed() inverts the eye stage");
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
    const QByteArray src = readRepo(QStringLiteral("client/capture/EyeState.cpp"))
        + readRepo(QStringLiteral("client/capture/EyeState.h"))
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
    const QByteArray eye = readRepo(QStringLiteral("client/capture/EyeState.cpp"));
    QVERIFY2(!eye.contains("Ort::Session") && !eye.contains("OrtSession"),
             "Client EyeState must not load ONNX in ctest");
    QVERIFY2(!eye.contains(model), "EyeState.cpp is not the hardware load path");
}

void TstEyeState::ocecBackendIsAppOnly()
{
    const QByteArray model(kOcecModel);
    const QByteArray backend = readRepo(QStringLiteral("client/capture/OcecEyeBackend.cpp"));
    QVERIFY2(!backend.isEmpty(), "OcecEyeBackend.cpp is missing");
    QVERIFY2(backend.contains(model), "PR 9 consumes the shipped eye model");
    QVERIFY2(backend.contains("Ort::Session"), "must construct Ort::Session for OCEC");
    QVERIFY2(backend.contains("TP_HAS_ORT"), "real load path compiles where ORT is linked");
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.contains("OcecEyeBackend.cpp"),
             "TripPlannerClient must not compile OcecEyeBackend.cpp");
    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(app.contains("OcecEyeBackend.cpp"),
             "OcecEyeBackend.cpp compiles into TripPlannerApp");
    QVERIFY2(app.contains("OrtSession.cpp"),
             "OrtSession.cpp compiles into TripPlannerApp");
    QVERIFY2(!backend.contains("dlopen(\"libonnxruntime.so\""),
             "OcecEyeBackend must not dlopen ORT");
    const QByteArray verify = readRepo(QStringLiteral("tools/verify-ui.ps1"));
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

QTEST_MAIN(TstEyeState)
#include "tst_eye_state.moc"
