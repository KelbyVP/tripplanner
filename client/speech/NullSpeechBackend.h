#pragma once

#include <QObject>
#include <QString>

/// Platform STT back end. SpeechController owns arbitration and the watchdog;
/// a back end only starts, cancels, and reports a result or error.
class ISpeechBackend : public QObject
{
    Q_OBJECT

public:
    explicit ISpeechBackend(QObject *parent = nullptr) : QObject(parent) {}
    ~ISpeechBackend() override = default;

    virtual bool available() const = 0;
    /// Path of the take already on disk. Null backend ignores it.
    virtual void start(const QString &path) = 0;
    virtual void cancel() = 0;

signals:
    void recognized(const QString &text);
    void error(const QString &message);
};

/// Default back end. A platform with no recognizer is not an error: available()
/// is false and the voice take still saves.
class NullSpeechBackend : public ISpeechBackend
{
public:
    explicit NullSpeechBackend(QObject *parent = nullptr);

    bool available() const override;
    void start(const QString &path) override;
    void cancel() override;
};
