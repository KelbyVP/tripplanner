// Brief 19 PR 2, review round 1. The production screening backend, executed.
//
// Before this file existed, `OnnxScreenBackend` was compiled into exactly one
// target - TripPlannerApp - and constructed by exactly one line of main.cpp.
// No test built one, so nothing ran a single statement of it. What it is
// asserted to do (ready() false, CannotClassify for every still, a sentence
// saying why) was asserted only by app/tests/tst_models.cpp reading the file as
// TEXT. Change `return false` to `return true` in its no-runtime arm and every
// gate in this repository stays green while `Proposed` becomes reachable with
// no model behind it - the one defect this brief cannot walk back (K3, K7).
//
// This binary compiles that file directly, with neither TP_HAS_ORT nor
// TP_HAS_SCREEN_MODEL defined, which is the state of every clean clone and of
// the desktop app today. It cannot reach the tensor run - that seam stays the
// one the coverage skip names - and it is not meant to. It pins the arm that
// ships.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThread>

#include "vision-onnx/OnnxTaskRunner.h"
#include "vision-onnx/OrtRuntime.h"
#include "screening/IScreenBackend.h"
#include "screening/IScreenFaceOracle.h"
#include "vision-onnx/OnnxScreenBackend.h"
#include "media/ScreenVerdict.h"
#include "screening/ScreeningService.h"

namespace {

QString repoRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

/// Where the shipped prompt table actually is. The backend takes a directory
/// because a desktop run has a source tree; a device has the qrc instead.
QString modelsDir()
{
    return QDir(repoRoot()).filePath(QStringLiteral("app/assets/models"));
}

QByteArray passportBytes()
{
    QFile file(QDir(repoRoot())
                   .filePath(QStringLiteral("client/fixtures/screening/passport_specimen.jpg")));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

/// An oracle that answers the one thing that can switch a category OFF. If a
/// backend that is not ready could be talked into classifying anything, this is
/// the shape that would do it.
class EnrolledEveryFace : public IScreenFaceOracle
{
public:
    ScreenFaceOracle answerFor(const QByteArray &) const override
    {
        return ScreenFaceOracle::NoUnmatchedFace;
    }
};

} // namespace

class TstScreenBackend : public QObject
{
    Q_OBJECT

private slots:
    // the shipped state
    void readyIsFalseWithNoRuntimeAndNoWeights();
    void refuseReasonNamesTheBuildThatCarriesNoModel();
    void everyStillIsCannotClassify();
    void anOracleCannotTalkItIntoClassifying();
    void theServiceHoldsBackEveryItemBehindIt();
    void anUnreadyBackendNamesNoModelToKeyAVerdictOn();

    // the table half, which loads in every build
    void theShippedTableLoadsWithNoRuntime();
    void aMissingTableIsNamed();
    void aTableThatWillNotParseIsNamedByItsDefect();

    // the names CMake, the fetch script and the gate all pin
    void theFileNamesAreTheOnesTheRestOfTheTreePins();

    // ONNX Run() dispatch and model repair retry
    void offThreadRunUsesAWorkerThread();
    void cancelledRunSkipsTheWork();
    void destroyingAsyncOwnerDeliversNothing();
    void unchangedFailureStaysCachedUntilTheFileChanges();
    void aFailedModelCheckRetriesAfterTheFileIsRepaired();
    void aMissingModelCanBeRepairedOntoDisk();
};

void TstScreenBackend::readyIsFalseWithNoRuntimeAndNoWeights()
{
    // The clean-clone contract, and the desktop app's contract today. Not a
    // degraded mode: false here holds every item back, which is the same
    // outcome as having no backend at all.
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(!backend.ready());
    // Through the seam as well as the class, because ScreeningService holds a
    // reference to the interface and that is what gates Proposed (K4).
    IScreenBackend &seam = backend;
    QVERIFY(!seam.ready());
}

void TstScreenBackend::refuseReasonNamesTheBuildThatCarriesNoModel()
{
    // A silent false is a support call. ready() leaves a sentence behind it,
    // and app/main.cpp prints that sentence.
    //
    // It has to name the half that is actually missing. This target compiles
    // with neither define, and for a fortnight the sentence said "this build
    // carries no screening model" on a desktop build that was carrying 89 MB
    // of model and no runtime - so the one person who could fix it was sent to
    // re-download a file that was already there.
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(!backend.ready());
    QVERIFY(!backend.refuseReason().isEmpty());
    QVERIFY2(backend.refuseReason().contains(QStringLiteral("model runtime")),
             qPrintable(backend.refuseReason()));
}

void TstScreenBackend::everyStillIsCannotClassify()
{
    OnnxScreenBackend backend(modelsDir());
    // A real photograph, empty bytes, and bytes that are not an image. All
    // three are the same answer, and none of them is an empty finding list on
    // a Classified reading - that combination is what reads as clean.
    const QVector<QByteArray> stills{passportBytes(), QByteArray(),
                                     QByteArrayLiteral("not an image at all")};
    QVERIFY(!stills.at(0).isEmpty());
    for (const QByteArray &still : stills) {
        const ScreenReading reading = backend.classify(still);
        QCOMPARE(reading.state, ScreenReadingState::CannotClassify);
        QVERIFY(reading.findings.isEmpty());
    }
}

void TstScreenBackend::anOracleCannotTalkItIntoClassifying()
{
    OnnxScreenBackend backend(modelsDir());
    EnrolledEveryFace oracle;
    backend.setFaceOracle(&oracle);
    QVERIFY(!backend.ready());
    QCOMPARE(backend.classify(passportBytes()).state, ScreenReadingState::CannotClassify);
    // And removing it again is not an error either.
    backend.setFaceOracle(nullptr);
    QCOMPARE(backend.classify(passportBytes()).state, ScreenReadingState::CannotClassify);
}

void TstScreenBackend::theServiceHoldsBackEveryItemBehindIt()
{
    // The composition app/main.cpp builds, one layer up. This is the statement
    // the commit that installed this backend made about a clean clone, and
    // until now nothing executed it.
    OnnxScreenBackend backend(modelsDir());
    ScreeningService screening(backend);
    QVERIFY(!screening.ready());
    const ScreenVerdict verdict = screening.screen(passportBytes());
    QCOMPARE(verdict.outcome, ScreenOutcome::HeldBack);
    QVERIFY(!verdict.classified);
}

void TstScreenBackend::anUnreadyBackendNamesNoModelToKeyAVerdictOn()
{
    // Brief 19 PR 6. The shipped arm again, from the caching side: with no
    // model there is no key, an incomplete key matches nothing, and a Proposed
    // verdict lying on an index.json row can therefore never be read as clean
    // by this build.
    OnnxScreenBackend backend(modelsDir());
    QVERIFY(!backend.ready());
    const ScreenModelKey key = backend.modelKey();
    QVERIFY(!key.isComplete());
    QVERIFY(key.modelSha256.isEmpty());
    ScreeningService screening(backend);
    QVERIFY(!screening.modelKey().isComplete());
    // And a key is never equal to itself while it is incomplete.
    QVERIFY(!(key == key));
}

void TstScreenBackend::theShippedTableLoadsWithNoRuntime()
{
    // The table is parsed in the constructor in EVERY build, with or without a
    // runtime, so a build that cannot classify can still say why. A refusal
    // reason that is empty after construction is the table having parsed.
    OnnxScreenBackend backend(modelsDir());
    QCOMPARE(backend.refuseReason(), QString());
}

void TstScreenBackend::aMissingTableIsNamed()
{
    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    OnnxScreenBackend backend(empty.path());
    QVERIFY(backend.refuseReason().contains(QStringLiteral("prompt table")));
    QVERIFY(!backend.ready());
    QCOMPARE(backend.classify(passportBytes()).state, ScreenReadingState::CannotClassify);
}

void TstScreenBackend::aTableThatWillNotParseIsNamedByItsDefect()
{
    // ScreenPrompts::parse names the defect it refused; this proves that
    // sentence survives the trip to the surface rather than being swallowed
    // for a generic one.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile table(QDir(dir.path()).filePath(OnnxScreenBackend::promptsFileNameStatic()));
    QVERIFY(table.open(QIODevice::WriteOnly));
    QVERIFY(table.write(QByteArrayLiteral("{\"prompts_version\":\"x\"}")) > 0);
    table.close();

    OnnxScreenBackend backend(dir.path());
    QVERIFY(backend.refuseReason().contains(QStringLiteral("model_sha256")));
    QVERIFY(!backend.ready());
}

void TstScreenBackend::offThreadRunUsesAWorkerThread()
{
    QThread *caller = QThread::currentThread();
    QThread *seen = nullptr;
    const bool ran = OnnxTaskRunner::runAndWait(
        OnnxTaskRunner::makeCancelToken(), [&]() { seen = QThread::currentThread(); });
    QVERIFY(ran);
    QVERIFY(seen != nullptr);
    QVERIFY2(seen != caller, "the ONNX task ran on the calling thread");
}

void TstScreenBackend::cancelledRunSkipsTheWork()
{
    auto token = OnnxTaskRunner::makeCancelToken();
    token->store(true, std::memory_order_release);
    int runs = 0;
    QVERIFY(!OnnxTaskRunner::runAndWait(token, [&]() { ++runs; }));
    QCOMPARE(runs, 0);

    OnnxTaskRunner runner;
    runner.cancel();
    QVERIFY(!runner.startAsync([&]() { ++runs; }, []() {}));
    QCOMPARE(runs, 0);
}

void TstScreenBackend::destroyingAsyncOwnerDeliversNothing()
{
    QSemaphore started;
    QSemaphore release;
    QSemaphore finished;
    int delivered = 0;
    {
        OnnxTaskRunner runner;
        QVERIFY(runner.startAsync(
            [&]() {
                started.release();
                release.acquire();
                finished.release();
            },
            [&]() { ++delivered; }));
        QVERIFY(started.tryAcquire(1, 5000));
    }
    // The runner was destroyed while the worker still held its state. The
    // worker must complete cleanly and its late delivery must find no owner.
    release.release();
    QVERIFY(finished.tryAcquire(1, 5000));
    QTest::qWait(50);
    QCoreApplication::processEvents();
    QCOMPARE(delivered, 0);

    // Control: a live runner does deliver on the owner thread.
    OnnxTaskRunner live;
    QSemaphore liveRelease;
    QSemaphore liveStarted;
    int liveDelivered = 0;
    QVERIFY(live.startAsync(
        [&]() {
            liveStarted.release();
            liveRelease.acquire();
        },
        [&]() { ++liveDelivered; }));
    QVERIFY(liveStarted.tryAcquire(1, 5000));
    liveRelease.release();
    QTRY_COMPARE(liveDelivered, 1);
}

void TstScreenBackend::unchangedFailureStaysCachedUntilTheFileChanges()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("model.onnx"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("BAD-MODEL");
    file.close();

    OrtRuntime &runtime = OrtRuntime::instance();
    int validatorCalls = 0;
    auto validator = [&](const QByteArray &bytes, QString &reason) {
        ++validatorCalls;
        if (bytes == QByteArrayLiteral("GOOD-MODEL"))
            return true;
        reason = QStringLiteral("sha256 mismatch");
        return false;
    };
    QString reason;
    QVERIFY(!runtime.validateModelFile(path, validator, &reason));
    QCOMPARE(reason, QStringLiteral("sha256 mismatch"));
    QVERIFY(runtime.isFailed(path));
    QCOMPARE(runtime.failureReason(path), QStringLiteral("sha256 mismatch"));
    // Same file, same stamp: the cached failure answers without re-reading.
    QVERIFY(!runtime.validateModelFile(path, validator, &reason));
    QCOMPARE(validatorCalls, 1);
}

void TstScreenBackend::aFailedModelCheckRetriesAfterTheFileIsRepaired()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("repair.onnx"));
    QFile bad(path);
    QVERIFY(bad.open(QIODevice::WriteOnly));
    bad.write("BAD-MODEL");
    bad.close();

    OrtRuntime &runtime = OrtRuntime::instance();
    int validatorCalls = 0;
    auto validator = [&](const QByteArray &bytes, QString &reason) {
        ++validatorCalls;
        if (bytes == QByteArrayLiteral("GOOD-MODEL"))
            return true;
        reason = QStringLiteral("the screening model does not match the prompt table");
        return false;
    };
    QString reason;
    QVERIFY(!runtime.validateModelFile(path, validator, &reason));
    QVERIFY(runtime.isFailed(path));

    // Repair/replacement on disk, no process restart. The cached failure must
    // drop and the SHA-256 validator must see the new bytes.
    QFile good(path);
    QVERIFY(good.open(QIODevice::WriteOnly | QIODevice::Truncate));
    good.write("GOOD-MODEL");
    good.close();

    QVERIFY2(runtime.validateModelFile(path, validator, &reason), qPrintable(reason));
    QVERIFY(!runtime.isFailed(path));
    QVERIFY(runtime.failureReason(path).isEmpty());
    QCOMPARE(validatorCalls, 2);
}

void TstScreenBackend::aMissingModelCanBeRepairedOntoDisk()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("late.onnx"));
    OrtRuntime &runtime = OrtRuntime::instance();
    auto validator = [](const QByteArray &bytes, QString &) {
        return bytes == QByteArrayLiteral("LATE");
    };
    QString reason;
    QVERIFY(!runtime.validateModelFile(path, validator, &reason));
    QVERIFY(runtime.isFailed(path));

    QFile late(path);
    QVERIFY(late.open(QIODevice::WriteOnly));
    late.write("LATE");
    late.close();
    QVERIFY(runtime.validateModelFile(path, validator, &reason));
    QVERIFY(!runtime.isFailed(path));
}

void TstScreenBackend::theFileNamesAreTheOnesTheRestOfTheTreePins()
{
    // CMake hashes one of these and ships the other; fetch-models.ps1
    // downloads the first; .gitignore names it. A rename that reached only
    // this file would leave all four pointing at nothing.
    QCOMPARE(OnnxScreenBackend::modelFileNameStatic(),
             QStringLiteral("clip_vision_int8.onnx"));
    QCOMPARE(OnnxScreenBackend::promptsFileNameStatic(),
             QStringLiteral("screen_prompts.json"));
}

QTEST_MAIN(TstScreenBackend)
#include "tst_screen_backend.moc"
