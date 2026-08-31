#include "speech/NullSpeechBackend.h"

NullSpeechBackend::NullSpeechBackend(QObject *parent)
    : ISpeechBackend(parent)
{
}

bool NullSpeechBackend::available() const
{
    return false;
}

void NullSpeechBackend::start(const QString &prompt)
{
    Q_UNUSED(prompt);
}

void NullSpeechBackend::cancel()
{
}
