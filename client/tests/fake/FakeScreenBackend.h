#pragma once

#include "screening/IScreenBackend.h"

#include <QHash>

/// Brief 19. The classifier every client test injects: it answers what the test
/// staged and nothing else.
///
/// It lives here rather than inside one test file because PR 6 gave a second
/// suite - the Memories share gate - a reason to need a ready backend, and a
/// second copy of a fake is how two suites start disagreeing about what a
/// backend does.
///
/// `key` is empty by default, which is what a backend with no model answers, and
/// an empty key is never trusted and never written (K3). A test that wants the
/// verdict cache stages a complete one.
class FakeScreenBackend : public IScreenBackend
{
public:
    bool isReady{false};
    ScreenReading reading;
    QHash<QByteArray, ScreenReading> perImage;
    ScreenModelKey key;
    mutable int classifyCalls{0};

    bool ready() const override { return isReady; }

    ScreenModelKey modelKey() const override { return key; }

    ScreenReading classify(const QByteArray &image) override
    {
        ++classifyCalls;
        return perImage.contains(image) ? perImage.value(image) : reading;
    }
};
