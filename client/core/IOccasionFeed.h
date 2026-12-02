#pragma once

#include "core/RepoTypes.h"

class IOccasionFeed
{
public:
    virtual ~IOccasionFeed() = default;

    virtual QVector<Occasion> occasions() const = 0;
    /// Brief 11 K4 and K13. The diary resolves its own source behind this
    /// interface, so a ViewModel paints occasions() and never branches on
    /// where they came from. occasionState() is the sync chip's input -
    /// idle | checking | ready | empty | offline | failed - and `empty` is an
    /// answered day with no rows, not a fault. occasionSource() is
    /// live | lastGood | fixture | empty | none, for tests and for the log.
    virtual QString occasionState() const = 0;
    virtual QString occasionSource() const = 0;
};
