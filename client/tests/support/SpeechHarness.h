#pragma once

#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePlatformServices.h"
#include "fake/FakeSpeechController.h"
#include "support/FakeCaptureSources.h"

#include <QDate>
#include <QDir>
#include <QTemporaryDir>

namespace tptest {

struct SpeechHarness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakeSpeechController speech;
    CaptureController cap{nullptr};

    SpeechHarness()
    {
        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
        speech.setAvailable(false);
        speech.rowGate = &index;
        cap.setSpeech(&speech);
        DayIdentityRow day;
        day.date = QDate(2026, 9, 28);
        day.id = QStringLiteral("day_02");
        day.portName = QStringLiteral("Halifax");
        day.segmentTimeOffsetMin = 0;
        cap.setDayStamp(dayStampFrom(&day));
    }

    ~SpeechHarness()
    {
        cap.setSpeech(nullptr);
        cap.setIndex(nullptr);
        cap.setSources(nullptr, nullptr, nullptr, nullptr);
        cap.setPlatform(nullptr);
        cap.setAppStatePath(QString());
        cap.setMediaRoot(QString());
    }

    QString mediaFileFor(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures")))
            .filePath(row.path);
    }
};

} // namespace tptest
