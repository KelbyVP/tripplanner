#pragma once

#include "speech/ISpeechController.h"

#include "FakeCaptureIndex.h"

#include <QString>

/// Scriptable ISpeechController. Capture tests inject this; they never need a
/// real recognizer. Owner rules match SpeechController (no error on conflict).
class FakeSpeechController : public ISpeechController
{
public:
    explicit FakeSpeechController(QObject *parent = nullptr)
        : ISpeechController(parent)
    {
    }

    bool available() const override { return m_available; }
    bool listening() const override { return m_listening; }

    bool tryAcquire(const QString &ownerId) override
    {
        if (ownerId.isEmpty())
            return false;
        if (m_ownerId.isEmpty() || m_ownerId == ownerId) {
            m_ownerId = ownerId;
            ++acquireCount;
            return true;
        }
        ++conflictCount;
        return false;
    }

    void release(const QString &ownerId) override
    {
        if (m_ownerId.isEmpty() || m_ownerId != ownerId)
            return;
        ++releaseCount;
        if (m_listening) {
            ++cancelCount;
            setListeningState(false);
        }
        m_ownerId.clear();
    }

    void startListening() override { startListeningWithPrompt(QString()); }

    void startListeningWithPrompt(const QString &prompt) override
    {
        lastPrompt = prompt;
        beginListen(QString());
    }

    void startListeningFile(const QString &absolutePath) override
    {
        beginListen(absolutePath);
    }

    void cancelListening() override
    {
        ++cancelCount;
        setListeningState(false);
    }

    void setAvailable(bool value) { m_available = value; }

    void setNext(const QString &text)
    {
        m_nextText = text;
        m_hasNext = true;
        m_nextError.clear();
    }

    void setNextError(const QString &message)
    {
        m_nextError = message;
        m_hasNext = false;
    }

    void simulateRecognized(const QString &text)
    {
        setListeningState(false);
        emit recognized(text);
    }

    void simulateError(const QString &message)
    {
        setListeningState(false);
        emit error(message);
    }

    QString currentOwner() const { return m_ownerId; }

    FakeCaptureIndex *rowGate{nullptr};
    bool startedBeforeRow{false};
    QString startedAtId;
    int startedAtClockCount{0};
    int startCount{0};
    int cancelCount{0};
    int acquireCount{0};
    int releaseCount{0};
    int conflictCount{0};
    QString lastPrompt;
    QString lastPath;

private:
    void beginListen(const QString &path)
    {
        if (m_ownerId.isEmpty()) {
            emit error(QStringLiteral("Voice input has no active session owner."));
            return;
        }
        if (m_listening)
            return;
        if (rowGate) {
            const QVector<CaptureRecord> rows = rowGate->listVisible();
            if (rows.isEmpty())
                startedBeforeRow = true;
            else
                startedAtId = rows.last().id;
            startedAtClockCount = rowGate->clocks().size();
            if (startedAtClockCount < 1)
                startedBeforeRow = true;
        }
        ++startCount;
        lastPath = path;
        setListeningState(true);
        if (!m_nextError.isEmpty()) {
            const QString message = m_nextError;
            m_nextError.clear();
            setListeningState(false);
            emit error(message);
            return;
        }
        if (m_hasNext) {
            const QString text = m_nextText;
            m_hasNext = false;
            setListeningState(false);
            emit recognized(text);
        }
    }

    void setListeningState(bool value)
    {
        if (m_listening == value)
            return;
        m_listening = value;
        emit listeningChanged();
    }

    bool m_available{true};
    bool m_listening{false};
    bool m_hasNext{false};
    QString m_ownerId;
    QString m_nextText;
    QString m_nextError;
};
