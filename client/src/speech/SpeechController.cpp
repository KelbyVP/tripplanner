#include "SpeechController.h"

SpeechController::SpeechController(QObject *parent)
    : SpeechController(nullptr, parent)
{
}

SpeechController::SpeechController(ISpeechBackend *backend, QObject *parent)
    : ISpeechController(parent)
    , m_backend(backend ? backend : &m_null)
{
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, &SpeechController::onWatchdogTimeout);
}

SpeechController::~SpeechController()
{
    m_watchdog.stop();
    if (m_backend)
        m_backend->cancelListening();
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
        return true;
    // error() is broadcast and would tear down the current owner's handlers.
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
        m_backend->cancelListening();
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
        m_backend->cancelListening();
    setListening(false);
    emit error(QStringLiteral("Voice input timed out."));
}

void SpeechController::startListening()
{
    startListeningWithPrompt(QString());
}

void SpeechController::startListeningWithPrompt(const QString &prompt)
{
    Q_UNUSED(prompt);
    if (m_ownerId.isEmpty()) {
        emit error(QStringLiteral("Voice input has no active session owner."));
        return;
    }
    if (m_listening)
        return;
    if (!available()) {
        emit error(QStringLiteral("Voice input is not available."));
        return;
    }
    setListening(true);
    m_backend->startListening(this);
}

void SpeechController::cancelListening()
{
    cancelListenOnly();
}

void SpeechController::completeRecognized(const QString &text)
{
    if (!m_listening)
        return;
    const QString trimmed = text.trimmed();
    setListening(false);
    if (trimmed.isEmpty()) {
        emit error(QStringLiteral("Voice input produced no text."));
        return;
    }
    emit recognized(trimmed);
}

void SpeechController::completeError(const QString &message)
{
    if (!m_listening)
        return;
    setListening(false);
    emit error(message);
}
