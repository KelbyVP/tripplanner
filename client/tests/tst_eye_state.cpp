// Brief 15 PR 9. Eye stage (K41). Fake model only; ctest never loads the ONNX.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTimeZone>

#include "capture/EyeState.h"
#include "capture/FrameScore.h"
#include "fake/FakeEyeClassifier.h"
#include "fake/FakeFaceBackend.h"

namespace {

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
    void noPathRemovesHidesOrTrashes();
    void ctestNeverLoadsOcec();
    void coverageEdges();
};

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

void TstEyeState::ctestNeverLoadsOcec()
{
    const QByteArray model = QByteArrayLiteral("ocec") + QByteArrayLiteral(".onnx");
    const QByteArray test = readRepo(QStringLiteral("client/tests/tst_eye_state.cpp"));
    QVERIFY2(!test.contains(model), "ctest never loads the eye model");
    const QByteArray fake = readRepo(QStringLiteral("client/tests/fake/FakeEyeClassifier.h"));
    QVERIFY2(!fake.contains(model), "fake eye model must not load the eye model");
    const QByteArray prod = readRepo(QStringLiteral("client/capture/EyeState.cpp"));
    QVERIFY2(prod.contains(model), "PR 9 consumes the shipped eye model");
    QVERIFY2(!prod.contains("Ort::Session") && !prod.contains("OrtSession"),
             "Client EyeState must not load ONNX in ctest");
}

void TstEyeState::coverageEdges()
{
    EyeState state;
    QVERIFY(!state.hasFace({}));
    QVERIFY(!state.hasClosedEye({}));
    OcecEyeClassifier ocec{QString()};
    QVERIFY(!ocec.isClosed(QByteArrayLiteral("x")));
    QCOMPARE(ocec.modelFileName(), QString::fromLatin1(QByteArrayLiteral("ocec") + QByteArrayLiteral(".onnx")));
    FakeEyeClassifier eyes;
    eyes.closedCrops.insert(QStringLiteral("x"));
    EyeState noDet;
    noDet.setClassifier(&eyes);
    QVERIFY(noDet.hasClosedEye(QByteArrayLiteral("x")));
    QVERIFY(!noDet.hasFace(QByteArrayLiteral("x")));
}

QTEST_MAIN(TstEyeState)
#include "tst_eye_state.moc"
