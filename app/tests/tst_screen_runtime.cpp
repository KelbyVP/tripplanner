// Sweep 1, lens 0. The screening backend with a runtime under it, executed.
//
// client/tests/tst_screen_backend.cpp pins the arm that ships on a clean clone:
// no runtime, no weights, ready() false, CannotClassify for every still. That
// is the honest half, and it was the ONLY half. Nothing anywhere ran a tensor
// through the model, because nothing in the tree could: TP_HAS_ORT was set
// inside `if(ANDROID)`, so the desktop build compiled the encoder out while
// the screen-model block - which asked only whether a file existed - embedded
// 89 MB of weights into TripPlannerApp.exe that no line of the binary could
// read. The app then printed "this build carries no screening model" and held
// every photograph back for want of a classifier it was carrying.
//
// This binary is built only when app/CMakeLists.txt found a runtime, and it
// compiles OnnxScreenBackend with BOTH defines. It is the one test in the tree
// that proves the wiring end to end: the import library links, the session
// opens the embedded weights, the tensor runs, and the number that comes back
// is the number app/tools/make-screen-fixtures.py recorded from the Python
// side of the same model.
//
// Held to the recorded fixture rather than to "some finding appeared", because
// a runtime that links and computes nonsense would pass the weaker assertion.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>

#include "screening/OnnxScreenBackend.h"
#include "screening/ScreenVerdict.h"

#include <cmath>

namespace {

QString repoRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString modelsDir()
{
    return QDir(repoRoot()).filePath(QStringLiteral("app/assets/models"));
}

QByteArray readAll(const QString &relative)
{
    QFile file(QDir(repoRoot()).filePath(relative));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

bool hasCategory(const QVector<ScreenFinding> &findings, ScreenCategory category)
{
    for (const ScreenFinding &finding : findings) {
        if (finding.category == category)
            return true;
    }
    return false;
}

} // namespace

class TstScreenRuntime : public QObject
{
    Q_OBJECT

private slots:
    void theBackendIsReady();
    void theModelKeyNamesTheWeightsOnThisDevice();
    void aPassportDataPageIsReadAsADocument();
    void anOrdinaryPhotographReportsNothing();
    void anUndecodableStillCannotClassify();
};

void TstScreenRuntime::theBackendIsReady()
{
    OnnxScreenBackend backend(modelsDir());
    QVERIFY2(backend.ready(), qPrintable(backend.refuseReason()));
    QVERIFY(backend.refuseReason().isEmpty());
}

void TstScreenRuntime::theModelKeyNamesTheWeightsOnThisDevice()
{
    // A verdict is stored against this key, so a build that classifies must
    // answer all three parts. An incomplete key re-screens every time, which is
    // safe but is not what a working runtime should do.
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(backend.ready());
    const ScreenModelKey key = backend.modelKey();
    QVERIFY(key.isComplete());
    QCOMPARE(key.modelId, OnnxScreenBackend::modelFileNameStatic());
    QCOMPARE(key.modelSha256,
             QStringLiteral("583fd1110a514667812fee7d684952aaf82a99b959760c8d7dca7e0ab9839299"));
}

void TstScreenRuntime::aPassportDataPageIsReadAsADocument()
{
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(backend.ready());
    const QByteArray still =
        readAll(QStringLiteral("client/fixtures/screening/passport_specimen.jpg"));
    QVERIFY(!still.isEmpty());

    const ScreenReading reading = backend.classify(still);
    QCOMPARE(reading.state, ScreenReadingState::Classified);
    QVERIFY2(hasCategory(reading.findings, ScreenCategory::Document),
             "the synthetic passport data page must report Document");
    // And only that one: a screen that fires everything is no screen at all.
    QCOMPARE(reading.findings.size(), 1);
    // The margin app/tools/make-screen-fixtures.py recorded from the Python
    // preprocessor is +0.0848 against a threshold of 0.045. This side, through
    // the shipped Qt preprocessor and the shipped weights, measures 0.08328 -
    // so the two preprocessors agree to 0.0016 on the one image the fixture
    // pins, and the tolerance is set just wide enough to hold that and no
    // wider. It is what would catch them drifting far enough apart to change a
    // decision, which is why it is not a "some finding appeared" assertion.
    QVERIFY2(std::abs(reading.findings.first().confidence - 0.0848f) < 0.005f,
             qPrintable(QString::number(double(reading.findings.first().confidence))));
}

void TstScreenRuntime::anOrdinaryPhotographReportsNothing()
{
    // The other direction, and the one that decides whether the product is
    // usable: a classifier that reports something about every photograph holds
    // the whole day back and teaches the traveler to override.
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(backend.ready());
    const QByteArray still = readAll(QStringLiteral("app/assets/models/probe_face.jpg"));
    QVERIFY(!still.isEmpty());

    const ScreenReading reading = backend.classify(still);
    QCOMPARE(reading.state, ScreenReadingState::Classified);
    QVERIFY(reading.findings.isEmpty());
}

void TstScreenRuntime::anUndecodableStillCannotClassify()
{
    // A runtime does not turn a failure into a pass. Bytes that are not an
    // image still hold the item back (K3).
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(backend.ready());
    const ScreenReading reading = backend.classify(QByteArray("not an image"));
    QCOMPARE(reading.state, ScreenReadingState::CannotClassify);
    QVERIFY(reading.findings.isEmpty());
}

QTEST_MAIN(TstScreenRuntime)
#include "tst_screen_runtime.moc"
