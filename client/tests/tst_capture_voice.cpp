// Voice takes through CaptureController with fakes. No Multimedia.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>

#include "CaptureController.h"
#include "CaptureSources.h"
#include "FakeCaptureIndex.h"
#include "FakePlatformServices.h"

namespace {

const qint64 kMib = 1024 * 1024;
const qint64 kMinFree = 50 * kMib;

class FakeMediaSource : public MediaSource
{
public:
    bool micOk = true;
    bool startOk = true;
    QByteArray voiceBytes = QByteArrayLiteral("RIFFWAVEfixture-voice");
    qint64 takeDurationMs = 1500;
    double meter = 0;

    bool micGranted() const override { return micOk; }
    bool cameraGranted() const override { return true; }
    double level() const override { return meter; }
    bool start(const QString &kind) override
    {
        m_kind = kind;
        return startOk && kind == QLatin1String("voice");
    }
    QByteArray stop() override { return voiceBytes; }
    QByteArray takePhoto() override { return {}; }
    qint64 durationMs() const override { return takeDurationMs; }
    QByteArray posterJpeg() const override { return {}; }

private:
    QString m_kind;
};

class FakeClockSource : public ClockSource
{
public:
    QDateTime utc{QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC)};
    QDateTime wall{QDateTime(QDate(2026, 9, 27), QTime(11, 3, 11),
                             QTimeZone::fromSecondsAheadOfUtc(-3 * 3600))};

    QDateTime utcNow() const override { return utc; }
    QDateTime wallNow() const override { return wall; }
};

class FakeLocationSource : public LocationSource
{
public:
    LocationFix current() const override { return {}; }
};

class FakeStorageSource : public StorageSource
{
public:
    qint64 free = 8LL * 1024 * kMib;
    qint64 used = 1LL * 1024 * kMib;

    qint64 freeBytes() const override { return free; }
    qint64 usedBytes() const override { return used; }
};

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureController controller;

    Harness()
        : controller(nullptr)
    {
        controller.setAppDataRoot(tmp.path());
        controller.setPlatform(&platform);
        controller.setIndex(&index);
        controller.setSources(&media, &clock, &location, &storage);
    }

    QString capturesRoot() const
    {
        return QDir(tmp.path()).filePath(QStringLiteral("captures"));
    }
};

} // namespace

class TstCaptureVoice : public QObject
{
    Q_OBJECT

private slots:
    void startStopWritesVoiceRow();
    void lockSlideReleaseDoesNotStop();
    void micDeniedSetsToastAndWritesNothing();
    void levelComesFromSourceWhileRecording();
    void levelChangedEmitsWhileMeterMoves();
    void startFalseDoesNotToastRecording();
    void screenOffDoesNotFinalize();
    void emptyStopBytesDoNotWriteARow();
    void storageRefuseBelowFiftyMib();
    void captureBarLockSlideAndLevelBind();
    void controllerDoesNotHookAppState();
};

void TstCaptureVoice::startStopWritesVoiceRow()
{
    Harness h;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("voice"));
    QCOMPARE(row.mime, QStringLiteral("audio/mp4"));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(row.durationMs, h.media.takeDurationMs);
    QVERIFY(row.path.endsWith(QLatin1String(".m4a")));
    QFile f(QDir(h.capturesRoot()).filePath(row.path));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), h.media.voiceBytes);
}

void TstCaptureVoice::lockSlideReleaseDoesNotStop()
{
    Harness h;
    h.controller.startVoice();
    h.controller.lockVoice();
    QVERIFY(h.controller.voiceLocked());
    // QML skips stopVoice on release when locked. The take stays open.
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    QCOMPARE(h.index.listVisible().size(), 0);
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
    QVERIFY(!h.controller.voiceLocked());
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureVoice::micDeniedSetsToastAndWritesNothing()
{
    Harness h;
    h.media.micOk = false;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("denied"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Need the mic"));
    QCOMPARE(h.index.listVisible().size(), 0);
    QVERIFY(!QDir(h.capturesRoot()).exists());
}

void TstCaptureVoice::levelComesFromSourceWhileRecording()
{
    Harness h;
    h.media.meter = 0.42;
    QCOMPARE(h.controller.level(), 0.0);
    h.controller.startVoice();
    QCOMPARE(h.controller.level(), 0.42);
    h.controller.stopVoice();
    QCOMPARE(h.controller.level(), 0.0);
}

void TstCaptureVoice::levelChangedEmitsWhileMeterMoves()
{
    Harness h;
    h.media.meter = 0.1;
    QSignalSpy spy(&h.controller, &CaptureController::levelChanged);
    h.controller.startVoice();
    const int afterStart = spy.count();
    QVERIFY(afterStart >= 1);
    QTest::qWait(80);
    QCOMPARE(spy.count(), afterStart);
    h.media.meter = 0.7;
    QTRY_VERIFY_WITH_TIMEOUT(spy.count() > afterStart, 500);
    QCOMPARE(h.controller.level(), 0.7);
    h.controller.stopVoice();
}

void TstCaptureVoice::startFalseDoesNotToastRecording()
{
    Harness h;
    QFile state(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")));
    QVERIFY(state.open(QIODevice::WriteOnly | QIODevice::Truncate));
    state.write(R"({"first_use_done":true})");
    state.close();
    h.controller.setAppDataRoot(h.tmp.path());
    h.media.startOk = false;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("denied"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Need the mic"));
    QVERIFY(!h.controller.toast().contains(QLatin1String("Recording")));
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureVoice::screenOffDoesNotFinalize()
{
    Harness h;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    QEvent ev(QEvent::ApplicationStateChange);
    QCoreApplication::sendEvent(QCoreApplication::instance(), &ev);
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    QCOMPARE(h.index.listVisible().size(), 0);
    h.controller.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureVoice::emptyStopBytesDoNotWriteARow()
{
    Harness h;
    h.media.voiceBytes.clear();
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 0);
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
}

void TstCaptureVoice::storageRefuseBelowFiftyMib()
{
    Harness h;
    h.storage.free = kMinFree - 1;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("full"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Storage is low"));
    QCOMPARE(h.index.listVisible().size(), 0);
    QVERIFY(!QDir(h.capturesRoot()).exists());
}

void TstCaptureVoice::captureBarLockSlideAndLevelBind()
{
    const QString path =
        QStringLiteral(TP_CLIENT_ROOT "/qml/components/CaptureBar.qml");
    QFile f(path);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains("mouse.y < -8"));
    QVERIFY(text.contains("lockVoice"));
    QVERIFY(text.contains("Capture.level"));
    QVERIFY(!text.contains("QtMultimedia"));
    QVERIFY(!text.contains("QNetwork"));
}

void TstCaptureVoice::controllerDoesNotHookAppState()
{
    const QString path =
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp");
    QFile f(path);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
    QVERIFY(!f.readAll().contains("applicationStateChanged"));
}

QTEST_MAIN(TstCaptureVoice)
#include "tst_capture_voice.moc"
