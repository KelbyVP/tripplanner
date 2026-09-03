#pragma once

#include "screening/IScreenBackend.h"

/// Brief 19 K3. The backend that ships until PR 2 lands a model. It holds
/// everything back and it never passes anything: ready() is false, and every
/// item classifies as CannotClassify whatever its bytes are, so the Proposed
/// column is empty and share is unavailable by construction rather than by a
/// separate flag.
///
/// Brief 15 stamps every capture screened = false. That has never meant clean,
/// and this class is what keeps it from becoming clean.
class NullScreenBackend : public IScreenBackend
{
public:
    bool ready() const override;
    ScreenReading classify(const QByteArray &image) override;
};
