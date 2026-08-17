#include "SpeechController.h"

bool NullSpeechBackend::available() const
{
    return false;
}

void NullSpeechBackend::startListening(SpeechController *sink)
{
    Q_UNUSED(sink);
}

void NullSpeechBackend::cancelListening()
{
}
