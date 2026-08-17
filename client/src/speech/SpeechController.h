#pragma once

#include "ISpeechController.h"

#include <QTimer>

class SpeechController;

/// Platform recognizer behind SpeechController. Produces text only.
class ISpeechBackend
{
public:
    virtual ~ISpeechBackend() = default;
    virtual bool available() const = 0;
    virtual void startListening(SpeechController *sink) = 0;
    virtual void cancelListening() = 0;
};

/// Default back end. No file-capable on-device recognizer exists today.
class NullSpeechBackend : public ISpeechBackend
{
public:
    bool available() const override;
    void startListening(SpeechController *sink) override;
    void cancelListening() override;
};

/// Owner arbitration for on-device speech. NullSpeechBackend is the default.
class SpeechController : public ISpeechController
{
    Q_OBJECT

public:
    explicit SpeechController(QObject *parent = nullptr);
    explicit SpeechController(ISpeechBackend *backend, QObject *parent = nullptr);
    ~SpeechController() override;

    bool available() const override;
    bool listening() const override;

    bool tryAcquire(const QString &ownerId) override;
    void release(const QString &ownerId) override;

    void startListening() override;
    void startListeningWithPrompt(const QString &prompt) override;
    void cancelListening() override;

    /// Current owner token, empty when Free. Test and debug only.
    QString currentOwner() const { return m_ownerId; }

    /// Shrinks the no-result watchdog so suites do not wait 30 s.
    void setWatchdogTimeoutForTest(int ms);

    /// Back ends report here. No-op when not listening.
    void completeRecognized(const QString &text);
    void completeError(const QString &message);

private:
    void setListening(bool value);
    void cancelListenOnly();
    void onWatchdogTimeout();

    NullSpeechBackend m_null;
    ISpeechBackend *m_backend{&m_null};
    QString m_ownerId;
    bool m_listening = false;
    QTimer m_watchdog;
    int m_watchdogMs = 30000;
};
