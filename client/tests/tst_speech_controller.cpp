// Brief 15 PR 7. Adopted SpeechController owner machine + null backend.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>

#include "speech/NullSpeechBackend.h"
#include "speech/SpeechController.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

class TestableSpeechController : public SpeechController
{
public:
    using SpeechController::SpeechController;
    using SpeechController::setListening;
};

class FakeSpeechBackend : public ISpeechBackend
{
public:
    explicit FakeSpeechBackend(QObject *parent = nullptr)
        : ISpeechBackend(parent)
    {
    }

    bool available() const override { return m_available; }
    void setAvailable(bool value) { m_available = value; }

    void start(const QString &prompt) override
    {
        ++startCount;
        lastPrompt = prompt;
        if (m_hang)
            return;
        if (!m_error.isEmpty()) {
            emit error(m_error);
            return;
        }
        emit recognized(m_text);
    }

    void cancel() override { ++cancelCount; }

    void setHang(bool value) { m_hang = value; }
    void setResult(const QString &text)
    {
        m_text = text;
        m_error.clear();
    }
    void setError(const QString &message) { m_error = message; }

    int startCount{0};
    int cancelCount{0};
    QString lastPrompt;

private:
    bool m_available{true};
    bool m_hang{false};
    QString m_text{QStringLiteral("harbour tour")};
    QString m_error;
};

} // namespace

class TstSpeechController : public QObject
{
    Q_OBJECT

private slots:
    void nullBackendUnavailable();
    void tryAcquireSameOwnerIdempotentCrossOwnerNoError();
    void startWithoutOwnerEmitsError();
    void watchdogTimeoutClearsListeningKeepsOwner();
    void fakeBackendRecognizedNotError();
    void structuralSpeechLibNotVoiceCapture();
    void startWithNullBackendErrorsWithoutListening();
    void tryAcquireEmptyOwnerIdFails();
    void releaseWrongOwnerIsNoOp();
    void cancelListeningRetainsOwner();
    void startReentryWhileListeningIsSilent();
    void backendErrorWhileListening();
    void recognizedWhileNotListeningIsIgnored();
    void nullBackendStartAndCancelAreNoOps();
};

void TstSpeechController::nullBackendUnavailable()
{
    SpeechController controller;
    QCOMPARE(controller.available(), false);
    QCOMPARE(controller.listening(), false);
    QVERIFY(controller.currentOwner().isEmpty());
}

void TstSpeechController::tryAcquireSameOwnerIdempotentCrossOwnerNoError()
{
    SpeechController controller;
    QSignalSpy errorSpy(&controller, &SpeechController::error);

    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QCOMPARE(controller.currentOwner(), QStringLiteral("capture"));

    QVERIFY(!controller.tryAcquire(QStringLiteral("other")));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(controller.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::startWithoutOwnerEmitsError()
{
    SpeechController controller;
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    QSignalSpy recognizedSpy(&controller, &SpeechController::recognized);

    controller.startListening();

    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(recognizedSpy.count(), 0);
    QVERIFY(errorSpy.first().at(0).toString().contains(QStringLiteral("owner"),
                                                       Qt::CaseInsensitive));
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::watchdogTimeoutClearsListeningKeepsOwner()
{
    TestableSpeechController controller;
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    controller.setWatchdogTimeoutForTest(50);
    QSignalSpy errorSpy(&controller, &SpeechController::error);

    controller.setListening(true);
    QVERIFY(controller.listening());

    QTRY_COMPARE(errorSpy.count(), 1);
    QCOMPARE(controller.listening(), false);
    QVERIFY(errorSpy.first().at(0).toString().contains(QStringLiteral("timed out")));
    QCOMPARE(controller.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::fakeBackendRecognizedNotError()
{
    FakeSpeechBackend backend;
    backend.setResult(QStringLiteral("harbour tour"));
    SpeechController controller(&backend);
    QVERIFY(controller.available());
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy recognizedSpy(&controller, &SpeechController::recognized);
    QSignalSpy errorSpy(&controller, &SpeechController::error);

    controller.startListeningWithPrompt(QStringLiteral("voice take"));

    QCOMPARE(recognizedSpy.count(), 1);
    QCOMPARE(recognizedSpy.first().at(0).toString(), QStringLiteral("harbour tour"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(controller.listening(), false);
    QCOMPARE(backend.lastPrompt, QStringLiteral("voice take"));
}

void TstSpeechController::structuralSpeechLibNotVoiceCapture()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(!client.contains("voice-capture"),
             "K34: no voice-capture target");

    const QByteArray speechCmake =
        readRepo(QStringLiteral("client/speech/CMakeLists.txt"));
    QVERIFY2(!speechCmake.isEmpty(), "client/speech/CMakeLists.txt is missing");
    QVERIFY2(speechCmake.contains("TripPlannerSpeech")
                 || speechCmake.contains("qt_add_library(speech"),
             "speech static lib (TripPlannerSpeech) is missing");
    QVERIFY2(speechCmake.contains("STATIC"), "speech must be a static library");
    QVERIFY2(!speechCmake.contains("voice-capture"),
             "K34: no voice-capture target");

    const QByteArray tests = readRepo(QStringLiteral("client/tests/CMakeLists.txt"));
    QVERIFY2(!tests.contains("voice-capture"),
             "K34: no voice-capture test target");
    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(!app.contains("voice-capture"),
             "K34: no voice-capture app target");

    QVERIFY2(QFileInfo(QDir(QStringLiteral(TP_REPO_ROOT))
                           .filePath(QStringLiteral("client/speech/SpeechController.cpp")))
                 .isFile(),
             "SpeechController.cpp must live under client/speech/");
    QVERIFY2(QFileInfo(QDir(QStringLiteral(TP_REPO_ROOT))
                           .filePath(QStringLiteral("client/speech/ISpeechController.h")))
                 .isFile(),
             "ISpeechController.h must live under client/speech/");
}

void TstSpeechController::startWithNullBackendErrorsWithoutListening()
{
    SpeechController controller;
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    QSignalSpy listeningSpy(&controller, &SpeechController::listeningChanged);
    controller.startListening();
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(controller.listening(), false);
    QCOMPARE(listeningSpy.count(), 0);
}

void TstSpeechController::tryAcquireEmptyOwnerIdFails()
{
    SpeechController controller;
    QVERIFY(!controller.tryAcquire(QString()));
    QVERIFY(controller.currentOwner().isEmpty());
}

void TstSpeechController::releaseWrongOwnerIsNoOp()
{
    TestableSpeechController controller;
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    controller.setListening(true);
    controller.release(QStringLiteral("other"));
    QCOMPARE(controller.currentOwner(), QStringLiteral("capture"));
    QCOMPARE(controller.listening(), true);
    controller.release(QStringLiteral("capture"));
    QVERIFY(controller.currentOwner().isEmpty());
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::cancelListeningRetainsOwner()
{
    TestableSpeechController controller;
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    controller.setListening(true);
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    controller.cancelListening();
    QCOMPARE(controller.listening(), false);
    QCOMPARE(controller.currentOwner(), QStringLiteral("capture"));
    QCOMPARE(errorSpy.count(), 0);
}

void TstSpeechController::startReentryWhileListeningIsSilent()
{
    TestableSpeechController controller;
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    controller.setListening(true);
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    QSignalSpy recognizedSpy(&controller, &SpeechController::recognized);
    controller.startListening();
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(recognizedSpy.count(), 0);
    QCOMPARE(controller.listening(), true);
    controller.cancelListening();
}

void TstSpeechController::backendErrorWhileListening()
{
    FakeSpeechBackend backend;
    backend.setError(QStringLiteral("Speech recognition denied."));
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    QSignalSpy recognizedSpy(&controller, &SpeechController::recognized);
    controller.startListening();
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(errorSpy.first().at(0).toString(),
             QStringLiteral("Speech recognition denied."));
    QCOMPARE(recognizedSpy.count(), 0);
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::recognizedWhileNotListeningIsIgnored()
{
    FakeSpeechBackend backend;
    backend.setHang(true);
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy recognizedSpy(&controller, &SpeechController::recognized);
    emit backend.recognized(QStringLiteral("late"));
    QCOMPARE(recognizedSpy.count(), 0);
    emit backend.error(QStringLiteral("late-error"));
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::nullBackendStartAndCancelAreNoOps()
{
    NullSpeechBackend backend;
    QCOMPARE(backend.available(), false);
    backend.start(QStringLiteral("ignored"));
    backend.cancel();
}

QTEST_MAIN(TstSpeechController)
#include "tst_speech_controller.moc"
