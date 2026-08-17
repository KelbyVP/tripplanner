#pragma once

#include <QObject>
#include <QString>

/// On-device speech-to-text seam. Owner states: Free, Owned(ownerId),
/// OwnedListening(ownerId). Capture uses owner "capture".
///
/// Exactly one of recognized()/error() fires per started session.
/// listening() is true from start until that terminal signal or cancel.
///
/// Cross-owner tryAcquire returns false only. It does not emit error(),
/// because error() is broadcast and would tear down the current owner.
class ISpeechController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool listening READ listening NOTIFY listeningChanged)

public:
    explicit ISpeechController(QObject *parent = nullptr) : QObject(parent) {}
    ~ISpeechController() override = default;

    /// True only when a file-capable on-device recognizer is present.
    virtual bool available() const = 0;

    /// True while a recognition request is in flight.
    virtual bool listening() const = 0;

    /// Claim exclusive ownership. Idempotent for the same ownerId.
    Q_INVOKABLE virtual bool tryAcquire(const QString &ownerId) = 0;

    /// Drop ownership. No-op if ownerId is not the current owner.
    Q_INVOKABLE virtual void release(const QString &ownerId) = 0;

    /// Start one recognition session. Requires a prior successful tryAcquire.
    Q_INVOKABLE virtual void startListening() = 0;

    /// Same as startListening(); prompt is advisory only.
    Q_INVOKABLE virtual void startListeningWithPrompt(const QString &prompt) = 0;

    /// Cancel an in-flight session. Owner stays Owned until release().
    Q_INVOKABLE virtual void cancelListening() = 0;

signals:
    void recognized(const QString &text);
    void error(const QString &message);
    void listeningChanged();
};
