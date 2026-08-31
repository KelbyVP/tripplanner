#include "speech/SpeechController.h"

SpeechController::SpeechController(QObject *parent)
    : SpeechController(nullptr, parent)
{
}

SpeechController::SpeechController(ISpeechBackend *backend, QObject *parent)
    : ISpeechController(parent)
    , m_backend(backend)
{
    if (!m_backend)
        m_backend = new NullSpeechBackend(this);
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, &SpeechController::onWatchdogTimeout);
    bindBackend();
}

SpeechController::~SpeechController() = default;

void SpeechController::bindBackend()
{
    if (!m_backend)
        return;
    connect(m_backend, &ISpeechBackend::recognized,
            this, &SpeechController::onBackendRecognized);
    connect(m_backend, &ISpeechBackend::error,
            this, &SpeechController::onBackendError);
}

bool SpeechController::available() const
{
    return m_backend && m_backend->available();
}

bool SpeechController::listening() const
{
    return m_listening;
}

bool SpeechController::tryAcquire(const QString &ownerId)
{
    if (ownerId.isEmpty())
        return false;
    if (m_ownerId.isEmpty()) {
        m_ownerId = ownerId;
        return true;
    }
    if (m_ownerId == ownerId)
        return true; // idempotent
    // Conflict: false only — do not emit error(). error() is broadcast and
    // would make the current owner's handlers release/end their session.
    return false;
}

void SpeechController::release(const QString &ownerId)
{
    if (m_ownerId.isEmpty() || m_ownerId != ownerId)
        return;
    cancelListenOnly();
    m_ownerId.clear();
}

void SpeechController::cancelListenOnly()
{
    if (m_backend)
        m_backend->cancel();
    setListening(false);
}

void SpeechController::setListening(bool value)
{
    if (m_listening == value)
        return;
    m_listening = value;
    if (value)
        m_watchdog.start(m_watchdogMs);
    else
        m_watchdog.stop();
    emit listeningChanged();
}

void SpeechController::setWatchdogTimeoutForTest(int ms)
{
    m_watchdogMs = ms;
}

void SpeechController::onWatchdogTimeout()
{
    if (!m_listening)
        return;
    if (m_backend)
        m_backend->cancel();
    setListening(false);
    emit error(QStringLiteral("Voice input timed out."));
}

void SpeechController::onBackendRecognized(const QString &text)
{
    if (!m_listening)
        return;
    setListening(false);
    emit recognized(text);
}

void SpeechController::onBackendError(const QString &message)
{
    if (!m_listening)
        return;
    setListening(false);
    emit error(message);
}

void SpeechController::startListening()
{
    startListeningWithPrompt(QString());
}

void SpeechController::startListeningWithPrompt(const QString &prompt)
{
    if (m_ownerId.isEmpty()) {
        emit error(QStringLiteral("Voice input has no active session owner."));
        return;
    }
    // Same-owner re-entry while listening remains a silent no-op.
    if (m_listening)
        return;
    if (!m_backend || !m_backend->available()) {
        emit error(QStringLiteral("Voice input is not available on this device."));
        return;
    }
    setListening(true);
    // Prompt slot carries the take path from Capture; Diet callers pass an advisory prompt.
    m_backend->start(prompt);
}

void SpeechController::cancelListening()
{
    // Owner retained (Owned, not Free) until release().
    cancelListenOnly();
}
