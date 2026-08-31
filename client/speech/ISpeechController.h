#pragma once

#include <QObject>
#include <QString>

/// Abstract speech-to-text seam so capture tests inject a fake recognizer.
/// Contract: exactly one of recognized()/error() fires per started session,
/// and listening() is true from start until that terminal signal (or
/// cancelListening()).
///
/// Session ownership:
///   Free → tryAcquire(id) → Owned(id) → start* → OwnedListening(id)
///   release(id) returns Free (cancels if still listening). Wrong-owner
///   release is a silent no-op (does not emit error).
/// Cross-owner tryAcquire returns false only — does **not** emit error(),
/// because error() is broadcast and would tear down the legitimate owner's
/// session handlers. Callers branch on the bool for busy UX. Start without
/// owner refuses + emits error(). Same-owner re-entry while listening() may
/// remain a silent no-op.
class ISpeechController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool listening READ listening NOTIFY listeningChanged)

public:
    explicit ISpeechController(QObject *parent = nullptr) : QObject(parent) {}
    ~ISpeechController() override = default;

    /// True only when a speech recognition service is present on this
    /// device/platform. Constant for the lifetime of the controller.
    virtual bool available() const = 0;

    /// True while a recognition request is in flight: from a start call until
    /// recognized(), error(), or cancelListening().
    virtual bool listening() const = 0;

    /// Claim exclusive ownership of the STT session. Idempotent for the same
    /// ownerId. Cross-owner conflict returns false only (no error() emit —
    /// avoids broadcasting into the current owner's session handlers).
    Q_INVOKABLE virtual bool tryAcquire(const QString &ownerId) = 0;

    /// Drop ownership. No-op if ownerId is not the current owner. Cancels any
    /// in-flight listen first, then returns Free.
    Q_INVOKABLE virtual void release(const QString &ownerId) = 0;

    /// Starts one recognition session. Requires a prior successful tryAcquire;
    /// otherwise refuses + error().
    Q_INVOKABLE virtual void startListening() = 0;

    /// Same as startListening() with an advisory prompt string (kept for API
    /// stability; the in-app recognizer shows no prompt UI). Not a file path.
    Q_INVOKABLE virtual void startListeningWithPrompt(const QString &prompt) = 0;

    /// Transcribe a take already on disk. `absolutePath` must be absolute.
    /// Relative or empty paths refuse + error() and do not start the backend.
    Q_INVOKABLE virtual void startListeningFile(const QString &absolutePath) = 0;

    /// Cancels any in-flight session: listening() becomes false and neither
    /// recognized() nor error() fires for the cancelled session. Owner is
    /// retained (Owned, not Free) until release().
    Q_INVOKABLE virtual void cancelListening() = 0;

signals:
    /// Emitted with the recognized utterance once the recognizer returns a
    /// usable result. Never emitted together with error() for the same request.
    void recognized(const QString &text);

    /// Emitted when recognition could not be started, failed, or produced no
    /// usable result. Also emitted on start without owner. Not emitted on
    /// cross-owner tryAcquire conflict (bool return only). `message` is
    /// user-presentable.
    void error(const QString &message);

    void listeningChanged();
};
