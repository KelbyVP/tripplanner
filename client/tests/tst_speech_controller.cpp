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

    void start(const QString &path) override
    {
        ++startCount;
        lastPrompt = path;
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
    void startListeningFilePassesAbsolutePathToBackend();
    void startListeningFileRejectsRelativePath();
    void startListeningFileRejectsEmptyPath();
    void startListeningFileMissingFileErrors();
    void startListeningWithPromptDoesNotStuffPath();
    void startListeningFileWithoutOwnerErrors();
    void startListeningFileReentryWhileListeningIsSilent();
    void startListeningFileBackendUnavailable();
    void startListeningFileRejectsDirectory();
    void speechLibDoesNotLinkMultimedia();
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
    TestableSpeechController controller(nullptr, SpeechWatchdogPolicy{50});
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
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

    const QString abs = QDir::temp().absoluteFilePath(QStringLiteral("tp-voice.m4a"));
    QFile f(abs);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArrayLiteral("VOICE"));
    f.close();
    controller.startListeningFile(abs);

    QCOMPARE(recognizedSpy.count(), 1);
    QCOMPARE(recognizedSpy.first().at(0).toString(), QStringLiteral("harbour tour"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(controller.listening(), false);
    QCOMPARE(backend.lastPrompt, abs);
    QVERIFY(QFileInfo(backend.lastPrompt).isAbsolute());
    QVERIFY(QFile::remove(abs));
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
    const QByteArray speechHeader =
        readRepo(QStringLiteral("client/speech/SpeechController.h"));
    const QByteArray speechBody =
        readRepo(QStringLiteral("client/speech/SpeechController.cpp"));
    QVERIFY2(!speechHeader.contains("setWatchdogTimeoutForTest"),
             "SpeechController still exposes a test setter for the watchdog");
    QVERIFY2(!speechBody.contains("setWatchdogTimeoutForTest"),
             "SpeechController.cpp still sets the watchdog from a test setter");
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

void TstSpeechController::startListeningFilePassesAbsolutePathToBackend()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    const QString abs = QDir::temp().absoluteFilePath(QStringLiteral("tp-abs-voice.m4a"));
    QFile f(abs);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArrayLiteral("x"));
    f.close();
    QVERIFY(QFileInfo(abs).isAbsolute());
    QSignalSpy recognizedSpy(&controller, &SpeechController::recognized);
    controller.startListeningFile(abs);
    QCOMPARE(backend.startCount, 1);
    QCOMPARE(backend.lastPrompt, abs);
    QVERIFY(QFileInfo(backend.lastPrompt).isAbsolute());
    QCOMPARE(recognizedSpy.count(), 1);
    QVERIFY(QFile::remove(abs));
}

void TstSpeechController::startListeningFileRejectsRelativePath()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    controller.startListeningFile(QStringLiteral("2026-09-28/take.m4a"));
    QCOMPARE(backend.startCount, 0);
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(errorSpy.first().at(0).toString().contains(QStringLiteral("absolute"),
                                                       Qt::CaseInsensitive));
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::startListeningFileRejectsEmptyPath()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    controller.startListeningFile(QString());
    QCOMPARE(backend.startCount, 0);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::startListeningFileMissingFileErrors()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    const QString abs = QDir::temp().absoluteFilePath(
        QStringLiteral("tp-missing-voice-zzzz.m4a"));
    QVERIFY(!QFileInfo::exists(abs));
    QVERIFY(QFileInfo(abs).isAbsolute());
    controller.startListeningFile(abs);
    QCOMPARE(backend.startCount, 0);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::startListeningWithPromptDoesNotStuffPath()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    controller.startListeningWithPrompt(QStringLiteral("2026-09-28/take.m4a"));
    QCOMPARE(backend.startCount, 1);
    QVERIFY(backend.lastPrompt.isEmpty());
}


void TstSpeechController::startListeningFileWithoutOwnerErrors()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    const QString abs = QDir::temp().absoluteFilePath(QStringLiteral("tp-no-owner.m4a"));
    QFile f(abs);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArrayLiteral("x"));
    f.close();
    controller.startListeningFile(abs);
    QCOMPARE(backend.startCount, 0);
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(QFile::remove(abs));
}

void TstSpeechController::startListeningFileReentryWhileListeningIsSilent()
{
    FakeSpeechBackend backend;
    backend.setHang(true);
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    const QString abs = QDir::temp().absoluteFilePath(QStringLiteral("tp-reentry.m4a"));
    QFile f(abs);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArrayLiteral("x"));
    f.close();
    controller.startListeningFile(abs);
    QCOMPARE(backend.startCount, 1);
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    controller.startListeningFile(abs);
    QCOMPARE(backend.startCount, 1);
    QCOMPARE(errorSpy.count(), 0);
    controller.cancelListening();
    QVERIFY(QFile::remove(abs));
}

void TstSpeechController::startListeningFileBackendUnavailable()
{
    SpeechController controller;
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    const QString abs = QDir::temp().absoluteFilePath(QStringLiteral("tp-null-be.m4a"));
    QFile f(abs);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArrayLiteral("x"));
    f.close();
    controller.startListeningFile(abs);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(controller.listening(), false);
    QVERIFY(QFile::remove(abs));
}

void TstSpeechController::startListeningFileRejectsDirectory()
{
    FakeSpeechBackend backend;
    SpeechController controller(&backend);
    QVERIFY(controller.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errorSpy(&controller, &SpeechController::error);
    const QString abs = QDir::temp().absolutePath();
    QVERIFY(QFileInfo(abs).isAbsolute());
    QVERIFY(QFileInfo(abs).isDir());
    controller.startListeningFile(abs);
    QCOMPARE(backend.startCount, 0);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(controller.listening(), false);
}

void TstSpeechController::speechLibDoesNotLinkMultimedia()
{
    const QByteArray speechCmake =
        readRepo(QStringLiteral("client/speech/CMakeLists.txt"));
    QVERIFY2(!speechCmake.contains("Multimedia"),
             "K20: TripPlannerSpeech must not link Qt6::Multimedia");
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.contains("QtMediaSource.cpp"),
             "K20: QtMediaSource.cpp stays off Client");
    QByteArray stripped;
    stripped.reserve(client.size());
    for (int i = 0; i < client.size(); ++i) {
        if (client.at(i) == '#') {
            while (i < client.size() && client.at(i) != '\n')
                ++i;
            if (i < client.size())
                stripped += client.at(i);
            continue;
        }
        stripped += client.at(i);
    }
    int search = 0;
    const QByteArray needle = QByteArrayLiteral("target_link_libraries(TripPlannerClient");
    int found = 0;
    while (true) {
        const int at = stripped.indexOf(needle, search);
        if (at < 0)
            break;
        const int close = stripped.indexOf(')', at);
        QVERIFY(close > at);
        const QByteArray args = stripped.mid(at, close - at);
        QVERIFY2(!args.contains("Multimedia"),
                 "K20: TripPlannerClient must not link Qt6::Multimedia");
        ++found;
        search = close + 1;
    }
    QVERIFY2(found >= 1, "TripPlannerClient target_link_libraries must exist");
}

QTEST_MAIN(TstSpeechController)
#include "tst_speech_controller.moc"
