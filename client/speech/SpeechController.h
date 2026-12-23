#pragma once

#include "speech/ISpeechController.h"
#include "speech/NullSpeechBackend.h"

#include <QProcess>
#include <QTimer>

#include <functional>

/// Platform speech recognizer back end: non-blocking PowerShell
/// System.Speech.Recognition.SpeechRecognitionEngine file recognizer on Windows
/// and JNI callback seam on Android.
class PlatformSpeechBackend : public ISpeechBackend
{
    Q_OBJECT

public:
    using AndroidStartFn = std::function<void(const QString &path,
                                              std::function<void(const QString &)> onText,
                                              std::function<void(const QString &)> onErr)>;
    using AndroidCancelFn = std::function<void()>;
    using AndroidAvailableFn = std::function<bool()>;

    explicit PlatformSpeechBackend(QObject *parent = nullptr);
    ~PlatformSpeechBackend() override;

    bool available() const override;
    void start(const QString &path) override;
    void cancel() override;

    static void setAndroidHooks(AndroidAvailableFn availFn,
                                AndroidStartFn startFn,
                                AndroidCancelFn cancelFn);

private:
    QProcess *m_process{nullptr};
    quint64 m_generation{0};
    bool m_active{false};
};

/// Platform speech-to-text behind ISpeechController. Adopted from Diet's
/// owner machine (Free | Owned(ownerId) | OwnedListening(ownerId)); not a
/// rewrite. The recording is the memory; this class only produces text.
///
/// Default back end is NullSpeechBackend: available() is false and start
/// reports error without flipping listening(). Tests inject a fake back end.
/// A no-result watchdog bounds every session so listening() cannot wedge.
class SpeechController : public ISpeechController
{
    Q_OBJECT

public:
    explicit SpeechController(QObject *parent = nullptr);
    /// timeoutMs is the no-result watchdog. Production leaves the default.
    /// A test passes a short budget so it does not wait out the live timeout.
    explicit SpeechController(ISpeechBackend *backend, int timeoutMs = 30000,
                              QObject *parent = nullptr);
    ~SpeechController() override;

    bool available() const override;
    bool listening() const override;

    bool tryAcquire(const QString &ownerId) override;
    void release(const QString &ownerId) override;

    void startListening() override;
    void startListeningWithPrompt(const QString &prompt) override;
    void startListeningFile(const QString &absolutePath) override;
    void cancelListening() override;

    /// Current owner token, empty when Free. Test / debug only.
    QString currentOwner() const { return m_ownerId; }

    /// Factory for the real platform backend, and opt-in switch for default
    /// construction outside unit-test binaries.
    static ISpeechBackend *createPlatformBackend(QObject *parent = nullptr);
    static void setUsePlatformDefault(bool enabled);

protected:
    /// Updates m_listening, arms/clears the watchdog, and emits
    /// listeningChanged() iff the value actually changed. Protected so a test
    /// subclass can drive listening state.
    void setListening(bool value);

private:
    void onWatchdogTimeout();
    void onBackendRecognized(const QString &text);
    void onBackendError(const QString &message);
    /// Cancel platform listen without clearing owner (OwnedListening → Owned).
    void cancelListenOnly();
    void bindBackend();

    ISpeechBackend *m_backend{nullptr};
    QString m_ownerId;
    bool m_listening{false};
    QTimer m_watchdog;
    int m_watchdogMs{30000};
};
