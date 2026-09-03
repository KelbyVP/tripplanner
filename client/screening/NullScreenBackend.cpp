#include "screening/NullScreenBackend.h"

bool NullScreenBackend::ready() const
{
    return false;
}

ScreenReading NullScreenBackend::classify(const QByteArray &)
{
    // The default-constructed reading is CannotClassify with no findings, so
    // the safe answer here is the answer this class was built to give.
    return {};
}
