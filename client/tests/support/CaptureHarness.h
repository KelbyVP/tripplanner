#pragma once

#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePlatformServices.h"
#include "support/FakeCaptureSources.h"

#include <QDate>
#include <QDir>
#include <QTemporaryDir>

namespace tptest {

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureController cap{nullptr};

    explicit Harness(bool stampPortName = true)
    {
        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
        DayIdentityRow day;
        day.date = QDate(2026, 9, 28);
        day.id = QStringLiteral("day_02");
        if (stampPortName)
            day.portName = QStringLiteral("Halifax");
        day.segmentTimeOffsetMin = 0;
        cap.setDayStamp(dayStampFrom(&day));
    }

    QString mediaFileFor(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures")))
            .filePath(row.path);
    }

    QString posterFileFor(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures")))
            .filePath(row.poster);
    }
};

} // namespace tptest

// Expands in the test slot so a failed compare returns from that slot.
#define TP_VIDEO_DENIED_STAYS_PREVIEW()                                                        \
    do {                                                                                       \
        struct FailVideo : FakeMediaSource {                                                   \
            bool permitted(MediaKind kind) const override                                      \
            {                                                                                  \
                if (kind == MediaKind::Video)                                                  \
                    return false;                                                              \
                return FakeMediaSource::permitted(kind);                                       \
            }                                                                                  \
        } videoBlind;                                                                          \
        tptest::Harness h;                                                                     \
        h.cap.setSources(&videoBlind, &h.clock, &h.location, &h.storage);                      \
        h.cap.openCamera();                                                                    \
        QCOMPARE(h.cap.state(), QStringLiteral("preview"));                                    \
        QVERIFY(h.cap.cameraOpen());                                                           \
        h.cap.startVideo();                                                                    \
        QCOMPARE(h.cap.state(), QStringLiteral("preview"));                                    \
        QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));                            \
        QVERIFY(h.cap.cameraOpen());                                                           \
        h.cap.closeCamera();                                                                   \
        QCOMPARE(h.cap.state(), QStringLiteral("idle"));                                       \
        QVERIFY(!h.cap.cameraOpen());                                                          \
    } while (0)
