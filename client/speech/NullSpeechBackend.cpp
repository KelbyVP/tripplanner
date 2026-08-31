#include "speech/NullSpeechBackend.h"

NullSpeechBackend::NullSpeechBackend(QObject *parent)
    : ISpeechBackend(parent)
{
}

bool NullSpeechBackend::available() const
{
    return false;
}

void NullSpeechBackend::start(const QString &path)
{
    Q_UNUSED(path);
}

void NullSpeechBackend::cancel()
{
}
