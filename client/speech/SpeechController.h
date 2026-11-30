#pragma once

#include "speech/ISpeechController.h"
#include "speech/NullSpeechBackend.h"

#include <QTimer>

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
