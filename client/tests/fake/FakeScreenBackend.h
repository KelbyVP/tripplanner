#pragma once

#include "screening/IScreenBackend.h"

#include <QByteArray>
#include <QHash>
#include <QVector>

/// Brief 19. The classifier every client test injects: it answers what the test
/// staged and nothing else.
///
/// It is the ONE fake for this seam. PR 6 wrote this file with exactly that
/// reason on it - "a second copy of a fake is how two suites start disagreeing
/// about what a backend does" - and left three copies of the class standing in
/// tst_screening_service, tst_screen_tier0 and tst_video_sampler. None of those
/// three answered `modelKey()` at all, so three suites were measuring a backend
/// shape the shipped fake does not have. `client/tests/fake_guard.cpp`'s sweep
/// fails the build if a fourth copy appears.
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
    /// The last image handed over, and every image in order. Two suites count
    /// what the service asked for, and asking is the behaviour under test.
    QByteArray lastImage;
    QVector<QByteArray> seen;

    bool ready() const override { return isReady; }

    ScreenModelKey modelKey() const override { return key; }

    ScreenReading classify(const QByteArray &image) override
    {
        ++classifyCalls;
        lastImage = image;
        seen.append(image);
        return perImage.contains(image) ? perImage.value(image) : reading;
    }
};
