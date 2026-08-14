#pragma once

#include "FixtureTrip.h"

/// Connects a ViewModel to one FixtureTrip. Replaces a previous attach.
template<typename Receiver>
void attachFixture(FixtureTrip *&current, FixtureTrip *next, Receiver *self,
                   void (Receiver::*slot)())
{
    if (current != next) {
        if (current)
            QObject::disconnect(current, nullptr, self, nullptr);
        current = next;
        if (current)
            QObject::connect(current, &FixtureTrip::tripChanged, self, slot);
    }
}
