// Diet owner seam plus NullSpeechBackend. No file adapter.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSignalSpy>

#include "ISpeechController.h"
#include "SpeechController.h"

namespace {

class FakeSpeechBackend : public ISpeechBackend
{
public:
    enum class Mode { Hang, Text, Empty, Deny };

    bool present = false;
    Mode mode = Mode::Hang;
    QString text;
    int startCount = 0;
    int cancelCount = 0;
    SpeechController *lastSink = nullptr;

    bool available() const override { return present; }

    void startListening(SpeechController *sink) override
    {
        ++startCount;
        lastSink = sink;
        if (!sink)
            return;
        if (mode == Mode::Text)
            sink->completeRecognized(text);
        else if (mode == Mode::Empty)
            sink->completeRecognized(QString());
        else if (mode == Mode::Deny)
            sink->completeError(QStringLiteral("Voice input was denied."));
    }

    void cancelListening() override { ++cancelCount; }
};

} // namespace

class TstSpeechController : public QObject
{
    Q_OBJECT

private slots:
    void nullBackendUnavailableOnThisPlatform();
    void nullBackendStartAndCancelAreNoops();
    void defaultControllerUsesNullBackend();
    void acquireCaptureOwnerFromFree();
    void sameOwnerAcquireIsIdempotent();
    void emptyOwnerAcquireFails();
    void crossOwnerAcquireReturnsFalseWithoutError();
    void startWithoutOwnerEmitsError();
    void startWhenUnavailableKeepsOwnedNotListening();
    void startWhenAvailableBecomesOwnedListening();
    void sameOwnerReentryWhileListeningIsNoop();
    void recognizedTextLeavesOwnerOwned();
    void emptyResultEmitsErrorNotRecognized();
    void deniedEmitsErrorKeepsOwner();
    void watchdogTimeoutEmitsError();
    void cancelKeepsOwnerAndDropsListening();
    void releaseWrongOwnerIsNoop();
    void releaseOwnerReturnsFree();
    void staleCompleteAfterCancelIsIgnored();
    void listeningChangedSkipsUnchangedValue();
};

void TstSpeechController::nullBackendUnavailableOnThisPlatform()
{
    NullSpeechBackend backend;
    QVERIFY(!backend.available());
}

void TstSpeechController::nullBackendStartAndCancelAreNoops()
{
    NullSpeechBackend backend;
    backend.startListening(nullptr);
    backend.cancelListening();
    QVERIFY(!backend.available());
}

void TstSpeechController::defaultControllerUsesNullBackend()
{
    SpeechController speech;
    QVERIFY(!speech.available());
    QVERIFY(!speech.listening());
    QVERIFY(speech.currentOwner().isEmpty());
}

void TstSpeechController::acquireCaptureOwnerFromFree()
{
    SpeechController speech;
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
    QVERIFY(!speech.listening());
}

void TstSpeechController::sameOwnerAcquireIsIdempotent()
{
    SpeechController speech;
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::emptyOwnerAcquireFails()
{
    SpeechController speech;
    QVERIFY(!speech.tryAcquire(QString()));
    QVERIFY(speech.currentOwner().isEmpty());
}

void TstSpeechController::crossOwnerAcquireReturnsFalseWithoutError()
{
    SpeechController speech;
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errors(&speech, &ISpeechController::error);
    QVERIFY(!speech.tryAcquire(QStringLiteral("other")));
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
    QCOMPARE(errors.count(), 0);
}

void TstSpeechController::startWithoutOwnerEmitsError()
{
    SpeechController speech;
    QSignalSpy errors(&speech, &ISpeechController::error);
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    speech.startListening();
    QCOMPARE(errors.count(), 1);
    QVERIFY(errors.at(0).at(0).toString().contains(QLatin1String("owner")));
    QCOMPARE(heard.count(), 0);
    QVERIFY(!speech.listening());
}

void TstSpeechController::startWhenUnavailableKeepsOwnedNotListening()
{
    FakeSpeechBackend backend;
    backend.present = false;
    SpeechController speech(&backend);
    QVERIFY(!speech.available());
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy errors(&speech, &ISpeechController::error);
    QSignalSpy listen(&speech, &ISpeechController::listeningChanged);
    speech.startListening();
    QCOMPARE(backend.startCount, 0);
    QVERIFY(!speech.listening());
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
    QCOMPARE(errors.count(), 1);
    QCOMPARE(listen.count(), 0);
}

void TstSpeechController::startWhenAvailableBecomesOwnedListening()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.available());
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy listen(&speech, &ISpeechController::listeningChanged);
    speech.startListeningWithPrompt(QStringLiteral("say something"));
    QVERIFY(speech.listening());
    QCOMPARE(backend.startCount, 1);
    QCOMPARE(listen.count(), 1);
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
    speech.cancelListening();
}

void TstSpeechController::sameOwnerReentryWhileListeningIsNoop()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    speech.startListening();
    speech.startListening();
    QCOMPARE(backend.startCount, 1);
    QVERIFY(speech.listening());
    speech.cancelListening();
}

void TstSpeechController::recognizedTextLeavesOwnerOwned()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Text;
    backend.text = QStringLiteral("  harbour fog  ");
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    QSignalSpy errors(&speech, &ISpeechController::error);
    speech.startListening();
    QCOMPARE(heard.count(), 1);
    QCOMPARE(heard.at(0).at(0).toString(), QStringLiteral("harbour fog"));
    QCOMPARE(errors.count(), 0);
    QVERIFY(!speech.listening());
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::emptyResultEmitsErrorNotRecognized()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Empty;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    QSignalSpy errors(&speech, &ISpeechController::error);
    speech.startListening();
    QCOMPARE(heard.count(), 0);
    QCOMPARE(errors.count(), 1);
    QVERIFY(!speech.listening());
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::deniedEmitsErrorKeepsOwner()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Deny;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    QSignalSpy errors(&speech, &ISpeechController::error);
    speech.startListening();
    QCOMPARE(heard.count(), 0);
    QCOMPARE(errors.count(), 1);
    QVERIFY(errors.at(0).at(0).toString().contains(QLatin1String("denied")));
    QVERIFY(!speech.listening());
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::watchdogTimeoutEmitsError()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    speech.setWatchdogTimeoutForTest(40);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    QSignalSpy errors(&speech, &ISpeechController::error);
    speech.startListening();
    QVERIFY(speech.listening());
    QTRY_VERIFY_WITH_TIMEOUT(errors.count() == 1, 500);
    QCOMPARE(heard.count(), 0);
    QVERIFY(!speech.listening());
    QVERIFY(backend.cancelCount >= 1);
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
}

void TstSpeechController::cancelKeepsOwnerAndDropsListening()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    QSignalSpy errors(&speech, &ISpeechController::error);
    speech.startListening();
    speech.cancelListening();
    QVERIFY(!speech.listening());
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
    QCOMPARE(heard.count(), 0);
    QCOMPARE(errors.count(), 0);
    QVERIFY(backend.cancelCount >= 1);
}

void TstSpeechController::releaseWrongOwnerIsNoop()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    speech.startListening();
    speech.release(QStringLiteral("other"));
    QCOMPARE(speech.currentOwner(), QStringLiteral("capture"));
    QVERIFY(speech.listening());
    speech.cancelListening();
}

void TstSpeechController::releaseOwnerReturnsFree()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    speech.startListening();
    speech.release(QStringLiteral("capture"));
    QVERIFY(speech.currentOwner().isEmpty());
    QVERIFY(!speech.listening());
    QVERIFY(backend.cancelCount >= 1);
}

void TstSpeechController::staleCompleteAfterCancelIsIgnored()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    speech.startListening();
    speech.cancelListening();
    QSignalSpy heard(&speech, &ISpeechController::recognized);
    QSignalSpy errors(&speech, &ISpeechController::error);
    speech.completeRecognized(QStringLiteral("late"));
    speech.completeError(QStringLiteral("late error"));
    QCOMPARE(heard.count(), 0);
    QCOMPARE(errors.count(), 0);
}

void TstSpeechController::listeningChangedSkipsUnchangedValue()
{
    FakeSpeechBackend backend;
    backend.present = true;
    backend.mode = FakeSpeechBackend::Mode::Hang;
    SpeechController speech(&backend);
    QVERIFY(speech.tryAcquire(QStringLiteral("capture")));
    QSignalSpy listen(&speech, &ISpeechController::listeningChanged);
    speech.cancelListening();
    QCOMPARE(listen.count(), 0);
    speech.startListening();
    QCOMPARE(listen.count(), 1);
    speech.startListening();
    QCOMPARE(listen.count(), 1);
    speech.cancelListening();
    QCOMPARE(listen.count(), 2);
}

QTEST_MAIN(TstSpeechController)
#include "tst_speech_controller.moc"
