// CaptureController: fake takes, locked toasts, idle drain. No Multimedia.
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QAbstractItemModel>
#include <QCryptographicHash>
#include <QSignalSpy>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QTimeZone>

#include "CaptureClock.h"
#include "CaptureController.h"
#include "CaptureSources.h"
#include "FakeCaptureIndex.h"
#include "FakePhotoPicker.h"
#include "FakePlatformServices.h"
#include "PhotoPicker.h"

namespace {

const qint64 kMib = 1024 * 1024;
const qint64 kMinFree = 50 * kMib;
const qint64 kVideoPad = 200 * kMib;
const qint64 kSmoothBudget = 400 * kMib;
const qint64 kStandardBudget = 600 * kMib;

class FakeMediaSource : public MediaSource
{
public:
    bool micOk = true;
    bool cameraOk = true;
    QByteArray voiceBytes = QByteArrayLiteral("RIFFWAVEfixture-voice");
    QByteArray photoBytes = QByteArrayLiteral("\xff\xd8\xff\xe0")
        + QByteArrayLiteral("fixture-jpeg");
    QByteArray videoBytes = QByteArrayLiteral("ftypisomfixture-mp4");
    QByteArray posterBytes = QByteArrayLiteral("\xff\xd8\xff\xe0")
        + QByteArrayLiteral("fixture-poster");
    qint64 takeDurationMs = 1500;
    bool startOk = true;

    bool micGranted() const override { return micOk; }
    bool cameraGranted() const override { return cameraOk; }
    double level() const override { return 0; }
    bool start(const QString &kind) override
    {
        m_kind = kind;
        return startOk;
    }
    QByteArray stop() override
    {
        if (m_kind == QLatin1String("video"))
            return videoBytes;
        return voiceBytes;
    }
    QByteArray takePhoto() override { return photoBytes; }
    qint64 durationMs() const override { return takeDurationMs; }
    QByteArray posterJpeg() const override { return posterBytes; }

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
    LocationFix fix;

    LocationFix current() const override { return fix; }
};

class FakeStorageSource : public StorageSource
{
public:
    qint64 free = 8LL * 1024 * kMib;
    qint64 used = 1LL * 1024 * kMib;

    qint64 freeBytes() const override { return free; }
    qint64 usedBytes() const override { return used; }
};

class FailAppendIndex : public FakeCaptureIndex
{
public:
    bool append(const CaptureRecord &) override { return false; }
};

class FailClockIndex : public FakeCaptureIndex
{
public:
    bool appendClock(const ClockObservation &) override { return false; }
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

    QString absMedia(const CaptureRecord &row) const
    {
        return QDir(capturesRoot()).filePath(row.path);
    }

    QJsonObject appState() const
    {
        QFile f(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        if (!f.open(QIODevice::ReadOnly))
            return {};
        return QJsonDocument::fromJson(f.readAll()).object();
    }
};

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(bytes) == bytes.size();
}

void restoreEnv(const char *name, bool had, const QByteArray &old)
{
    if (had)
        qputenv(name, old);
    else
        qunsetenv(name);
}

} // namespace

class TstCaptureController : public QObject
{
    Q_OBJECT

private slots:
    void fakeVoiceTakeWritesBytesAndIndexRow();
    void fakePhotoTakeWritesBytesAndIndexRow();
    void fakeVideoTakeWritesBytesPosterAndIndexRow();
    void firstSaveToastAndAppStateFlag();
    void laterTakesUseLaterToasts();
    void laterVoiceStartToastIsRecording();
    void micDeniedSetsStateAndToast();
    void cameraDeniedSetsStateAndToast();
    void storageRefuseBelowFiftyMib();
    void storageWarnAtEightyPercent();
    void videoRefusesWhenBudgetMissing();
    void setDayStampExtraZeroIsDayField();
    void setDayStampExtraNonzeroIsDayField();
    void setDayStampExtraAbsentIsUnknownZero();
    void setDayStampEmptyDayStillWrites();
    void drainIsNoOpWhenUnset();
    void drainIsNoOpForArtworkClient();
    void drainIsNoOpForTravelerSession();
    void takePathDoesNotNameArtworkOrCallDrain();
    void repeatedSameToastStillNotifies();
    void secondPressEndsLockedVoice();
    void fakeLevelIsZero();
    void noWriteToDeviceLocalJson();
    void offsetSourceNeverExif();
    void lockVoiceWhileRecording();
    void lockVoiceIgnoredWhenIdle();
    void openAndCloseCamera();
    void takePhotoFromPreviewStaysPreview();
    void missingSourcesAndIndexDoNotCrash();
    void writeFailureDoesNotIndex();
    void appendFailureDoesNotKeepToast();
    void emptyBytesDoNotIndex();
    void clipRemainSFollowsClock();
    void clipCapToastOnLongTake();
    void locationFreshIsKept();
    void locationStaleOrMissingIsOmitted();
    void modeAndQualityRejectUnknown();
    void alreadyRecordingIgnoresNewStart();
    void singletonFactoryIsSafeToCall();
    void propertySweepDoesNotThrow();
    void recentModelIsReverseChronological();
    void sourcesMustNotNameDeviceLocalJson();
    void requestImportThenOnePickedWritesImportedRow();
    void requestImportFiveItems();
    void pickCancelledWritesNothing();
    void duplicateImportToastsAlreadyImported();
    void importRefusesWhenStorageLow();
    void onPickedAfterStorageDropToastsLow();
    void setPhotoPickerDisconnectsPrevious();
    void mixedBatchToastsPhotoSaved();
};

void TstCaptureController::fakeVoiceTakeWritesBytesAndIndexRow()
{
    Harness h;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("voice"));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(row.backup, QStringLiteral("local_only"));
    QCOMPARE(row.caption, QString());
    QCOMPARE(row.screened, false);
    QCOMPARE(row.deviceLocalId, QStringLiteral("fake-device-id"));
    QCOMPARE(row.durationMs, h.media.takeDurationMs);
    QCOMPARE(row.sha256, shaHex(h.media.voiceBytes));
    QFile f(h.absMedia(row));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), h.media.voiceBytes);
    QCOMPARE(h.index.clocks().size(), 1);
}

void TstCaptureController::fakePhotoTakeWritesBytesAndIndexRow()
{
    Harness h;
    h.controller.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(row.backup, QStringLiteral("local_only"));
    QFile f(h.absMedia(row));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), h.media.photoBytes);
}

void TstCaptureController::fakeVideoTakeWritesBytesPosterAndIndexRow()
{
    Harness h;
    h.controller.startVideo();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("video"));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(row.backup, QStringLiteral("local_only"));
    QVERIFY(!row.poster.isEmpty());
    QFile f(h.absMedia(row));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), h.media.videoBytes);
    QFile poster(QDir(h.capturesRoot()).filePath(row.poster));
    QVERIFY(poster.open(QIODevice::ReadOnly));
    QCOMPARE(poster.readAll(), h.media.posterBytes);
}

void TstCaptureController::firstSaveToastAndAppStateFlag()
{
    Harness h;
    h.controller.takePhoto();
    QCOMPARE(h.controller.toast(), QStringLiteral("Saved to you only."));
    const QJsonObject state = h.appState();
    QCOMPARE(state.value(QStringLiteral("first_use_done")).toBool(), true);
    QVERIFY(!state.contains(QStringLiteral("device_id")));
    QVERIFY(!state.contains(QStringLiteral("device_local_id")));
    QCOMPARE(state.size(), 1);
}

void TstCaptureController::laterTakesUseLaterToasts()
{
    Harness h;
    QVERIFY(writeRaw(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")),
                     QByteArrayLiteral("{\"first_use_done\":true}")));
    h.controller.setAppDataRoot(h.tmp.path());
    h.controller.takePhoto();
    QCOMPARE(h.controller.toast(), QStringLiteral("Photo saved"));
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.controller.toast(), QStringLiteral("Voice saved"));
    h.media.posterBytes.clear();
    h.controller.startVideo();
    h.controller.stopVideo();
    QCOMPARE(h.controller.toast(), QStringLiteral("Video saved"));
}

void TstCaptureController::laterVoiceStartToastIsRecording()
{
    Harness h;
    h.controller.takePhoto();
    h.controller.startVoice();
    QCOMPARE(h.controller.toast(), QStringLiteral("Recording"));
    QVERIFY(!h.controller.toast().contains(QLatin1String("fixture")));
}

void TstCaptureController::micDeniedSetsStateAndToast()
{
    Harness h;
    h.media.micOk = false;
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("denied"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Need the mic"));
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::cameraDeniedSetsStateAndToast()
{
    Harness h;
    h.media.cameraOk = false;
    h.controller.openCamera();
    QCOMPARE(h.controller.state(), QStringLiteral("denied"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Need the camera"));
    h.controller.takePhoto();
    QCOMPARE(h.controller.toast(), QStringLiteral("Need the camera"));
    h.controller.startVideo();
    QCOMPARE(h.controller.toast(), QStringLiteral("Need the camera"));
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::storageRefuseBelowFiftyMib()
{
    Harness h;
    h.storage.free = kMinFree - 1;
    h.controller.takePhoto();
    QCOMPARE(h.controller.state(), QStringLiteral("full"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Storage is low"));
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::storageWarnAtEightyPercent()
{
    Harness h;
    h.storage.used = 400 * kMib;
    h.storage.free = 80 * kMib;
    h.controller.startVoice();
    QCOMPARE(h.controller.toast(), QStringLiteral("Storage is low"));
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVoice();
    QCOMPARE(h.controller.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureController::videoRefusesWhenBudgetMissing()
{
    Harness h;
    h.controller.setQuality(QStringLiteral("smooth"));
    h.storage.free = kVideoPad + kSmoothBudget - 1;
    h.controller.startVideo();
    QCOMPARE(h.controller.state(), QStringLiteral("full"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Storage is low"));
    h.storage.free = kVideoPad + kSmoothBudget;
    h.controller.startVideo();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVideo();
    h.controller.setQuality(QStringLiteral("standard"));
    h.storage.free = kVideoPad + kStandardBudget - 1;
    h.controller.startVideo();
    QCOMPARE(h.controller.state(), QStringLiteral("full"));
}

void TstCaptureController::setDayStampExtraZeroIsDayField()
{
    Harness h;
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), 0);
    DayStamp stamp = resolveDayOffset(extra);
    stamp.date = QStringLiteral("2026-09-27");
    stamp.dayId = QStringLiteral("day-halifax");
    stamp.portName = QStringLiteral("Halifax");
    h.controller.setDayStamp(stamp);
    h.controller.takePhoto();
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(row.shipOffsetMin, 0);
    QCOMPARE(row.clockConfidence, 0.4);
    QCOMPARE(row.dayDate, QStringLiteral("2026-09-27"));
    QCOMPARE(row.dayId, QStringLiteral("day-halifax"));
    QVERIFY(row.portAt.isEmpty());
    QCOMPARE(row.placeName, QStringLiteral("Halifax"));
}

void TstCaptureController::setDayStampExtraNonzeroIsDayField()
{
    Harness h;
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), 180);
    DayStamp stamp = resolveDayOffset(extra);
    stamp.date = QStringLiteral("2026-09-27");
    h.controller.setDayStamp(stamp);
    h.controller.takePhoto();
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(row.shipOffsetMin, 180);
    QCOMPARE(row.clockConfidence, 0.4);
    QCOMPARE(row.shipAt, h.clock.utc.addSecs(180 * 60));
}

void TstCaptureController::setDayStampExtraAbsentIsUnknownZero()
{
    Harness h;
    DayStamp stamp = resolveDayOffset(QJsonObject());
    stamp.date = QStringLiteral("2026-09-27");
    h.controller.setDayStamp(stamp);
    h.controller.takePhoto();
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(row.shipOffsetMin, 0);
    QCOMPARE(row.clockConfidence, 0.0);
}

void TstCaptureController::setDayStampEmptyDayStillWrites()
{
    Harness h;
    h.controller.takePhoto();
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.dayDate.isEmpty());
    QVERIFY(QFile::exists(h.absMedia(row)));
}

void TstCaptureController::drainIsNoOpWhenUnset()
{
    Harness h;
    const bool hadE = qEnvironmentVariableIsSet("TP_MEMORIES_EMAIL");
    const bool hadP = qEnvironmentVariableIsSet("TP_MEMORIES_PASSWORD");
    const QByteArray oldE = qgetenv("TP_MEMORIES_EMAIL");
    const QByteArray oldP = qgetenv("TP_MEMORIES_PASSWORD");
    qunsetenv("TP_MEMORIES_EMAIL");
    qunsetenv("TP_MEMORIES_PASSWORD");
    h.controller.drain();
    QCOMPARE(h.index.listVisible().size(), 0);
    restoreEnv("TP_MEMORIES_EMAIL", hadE, oldE);
    restoreEnv("TP_MEMORIES_PASSWORD", hadP, oldP);
}

void TstCaptureController::drainIsNoOpForArtworkClient()
{
    Harness h;
    const bool hadE = qEnvironmentVariableIsSet("TP_MEMORIES_EMAIL");
    const bool hadP = qEnvironmentVariableIsSet("TP_MEMORIES_PASSWORD");
    const QByteArray oldE = qgetenv("TP_MEMORIES_EMAIL");
    const QByteArray oldP = qgetenv("TP_MEMORIES_PASSWORD");
    qputenv("TP_MEMORIES_EMAIL", "artwork-client@tripplanner.local");
    qputenv("TP_MEMORIES_PASSWORD", "secret");
    h.controller.drain();
    QCOMPARE(h.index.listVisible().size(), 0);
    restoreEnv("TP_MEMORIES_EMAIL", hadE, oldE);
    restoreEnv("TP_MEMORIES_PASSWORD", hadP, oldP);
}

void TstCaptureController::drainIsNoOpForTravelerSession()
{
    Harness h;
    const bool hadE = qEnvironmentVariableIsSet("TP_MEMORIES_EMAIL");
    const bool hadP = qEnvironmentVariableIsSet("TP_MEMORIES_PASSWORD");
    const QByteArray oldE = qgetenv("TP_MEMORIES_EMAIL");
    const QByteArray oldP = qgetenv("TP_MEMORIES_PASSWORD");
    qputenv("TP_MEMORIES_EMAIL", "kelby@example.com");
    qputenv("TP_MEMORIES_PASSWORD", "secret");
    h.controller.drain();
    QCOMPARE(h.index.listVisible().size(), 0);
    restoreEnv("TP_MEMORIES_EMAIL", hadE, oldE);
    restoreEnv("TP_MEMORIES_PASSWORD", hadP, oldP);
}

void TstCaptureController::takePathDoesNotNameArtworkOrCallDrain()
{
    const QString path =
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp");
    QFile f(path);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("ArtworkSession"));
    QVERIFY(!text.contains("ArtworkChannel"));
    QVERIFY(!text.contains("ArtworkTransport"));
    QVERIFY(!text.contains("drain();"));
    Harness h;
    h.controller.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureController::repeatedSameToastStillNotifies()
{
    Harness h;
    QVERIFY(writeRaw(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")),
                     QByteArrayLiteral("{\"first_use_done\":true}")));
    h.controller.setAppDataRoot(h.tmp.path());
    QSignalSpy spy(&h.controller, &CaptureController::toastChanged);
    h.controller.takePhoto();
    h.controller.takePhoto();
    QCOMPARE(spy.count(), 2);
    QCOMPARE(h.controller.toast(), QStringLiteral("Photo saved"));
}

void TstCaptureController::secondPressEndsLockedVoice()
{
    Harness h;
    h.controller.startVoice();
    h.controller.lockVoice();
    QVERIFY(h.controller.voiceLocked());
    h.controller.startVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
    QVERIFY(!h.controller.voiceLocked());
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureController::fakeLevelIsZero()
{
    Harness h;
    QCOMPARE(h.controller.level(), 0.0);
    h.controller.startVoice();
    QCOMPARE(h.controller.level(), 0.0);
    h.controller.stopVoice();
    QCOMPARE(h.controller.level(), 0.0);
}

void TstCaptureController::noWriteToDeviceLocalJson()
{
    Harness h;
    h.controller.takePhoto();
    QVERIFY(!QFile::exists(QDir(h.tmp.path()).filePath(QStringLiteral("device_local.json"))));
    QVERIFY(!QFile::exists(
        QDir(h.capturesRoot()).filePath(QStringLiteral("device_local.json"))));
    QDirIterator it(h.tmp.path(), QStringList{QStringLiteral("device_local.json")},
                    QDir::Files, QDirIterator::Subdirectories);
    QVERIFY(!it.hasNext());
}

void TstCaptureController::offsetSourceNeverExif()
{
    Harness h;
    DayStamp stamp;
    stamp.offsetSource = QStringLiteral("exif");
    stamp.shipOffsetMin = 99;
    h.controller.setDayStamp(stamp);
    h.controller.takePhoto();
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.offsetSource != QLatin1String("exif"));
}

void TstCaptureController::lockVoiceWhileRecording()
{
    Harness h;
    h.controller.startVoice();
    QVERIFY(!h.controller.voiceLocked());
    h.controller.lockVoice();
    QVERIFY(h.controller.voiceLocked());
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVoice();
    QVERIFY(!h.controller.voiceLocked());
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureController::lockVoiceIgnoredWhenIdle()
{
    Harness h;
    h.controller.lockVoice();
    QVERIFY(!h.controller.voiceLocked());
    h.controller.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::openAndCloseCamera()
{
    Harness h;
    h.controller.openCamera();
    QCOMPARE(h.controller.state(), QStringLiteral("preview"));
    h.controller.openCamera();
    QCOMPARE(h.controller.state(), QStringLiteral("preview"));
    h.controller.closeCamera();
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
    h.controller.closeCamera();
    QCOMPARE(h.controller.state(), QStringLiteral("idle"));
}

void TstCaptureController::takePhotoFromPreviewStaysPreview()
{
    Harness h;
    h.controller.openCamera();
    h.controller.takePhoto();
    QCOMPARE(h.controller.state(), QStringLiteral("preview"));
    QCOMPARE(h.index.listVisible().size(), 1);
    h.controller.startVideo();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    h.controller.stopVideo();
    QCOMPARE(h.controller.state(), QStringLiteral("preview"));
}

void TstCaptureController::missingSourcesAndIndexDoNotCrash()
{
    CaptureController c(nullptr);
    c.startVoice();
    c.stopVoice();
    c.lockVoice();
    c.openCamera();
    c.closeCamera();
    c.takePhoto();
    c.startVideo();
    c.stopVideo();
    c.requestImport();
    c.drain();
    QCOMPARE(c.state(), QStringLiteral("idle"));
    c.setSources(nullptr, nullptr, nullptr, nullptr);
    c.setIndex(nullptr);
    c.takePhoto();
    QCOMPARE(c.recentModel()->rowCount(), 0);
}

void TstCaptureController::writeFailureDoesNotIndex()
{
    Harness h;
    const QString blocker = QDir(h.tmp.path()).filePath(QStringLiteral("not-a-dir"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));
    CaptureController c(nullptr);
    c.setAppDataRoot(blocker);
    c.setPlatform(&h.platform);
    c.setIndex(&h.index);
    c.setSources(&h.media, &h.clock, &h.location, &h.storage);
    c.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::appendFailureDoesNotKeepToast()
{
    Harness h;
    FailAppendIndex fail;
    h.controller.setIndex(&fail);
    h.controller.takePhoto();
    QVERIFY(h.controller.toast() != QLatin1String("Saved to you only."));
    QCOMPARE(fail.listVisible().size(), 0);
    FailClockIndex failClock;
    h.controller.setIndex(&failClock);
    h.controller.takePhoto();
    QCOMPARE(failClock.listVisible().size(), 1);
}

void TstCaptureController::emptyBytesDoNotIndex()
{
    Harness h;
    h.media.photoBytes.clear();
    h.controller.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 0);

    CaptureController bare(nullptr);
    bare.setPlatform(&h.platform);
    bare.setIndex(&h.index);
    bare.setSources(&h.media, &h.clock, &h.location, &h.storage);
    h.media.photoBytes = QByteArrayLiteral("x");
    bare.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::clipRemainSFollowsClock()
{
    Harness h;
    QCOMPARE(h.controller.clipRemainS(), 0);
    h.controller.startVoice();
    QCOMPARE(h.controller.clipRemainS(), 180);
    h.clock.utc = h.clock.utc.addSecs(60);
    QCOMPARE(h.controller.clipRemainS(), 120);
    h.clock.utc = h.clock.utc.addSecs(200);
    QCOMPARE(h.controller.clipRemainS(), 0);
}

void TstCaptureController::clipCapToastOnLongTake()
{
    Harness h;
    QVERIFY(writeRaw(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")),
                     QByteArrayLiteral("{\"first_use_done\":true}")));
    h.controller.setAppDataRoot(h.tmp.path());
    h.media.takeDurationMs = 180000;
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.controller.toast(), QStringLiteral("Clip limit 3 min"));
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureController::locationFreshIsKept()
{
    Harness h;
    h.location.fix.valid = true;
    h.location.fix.lat = 44.65;
    h.location.fix.lon = -63.57;
    h.location.fix.accuracyM = 8;
    h.location.fix.ageS = 10;
    h.controller.takePhoto();
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.hasCoords);
    QCOMPARE(row.lat, 44.65);
    QCOMPARE(row.lon, -63.57);
    QCOMPARE(row.fixAccuracyM, 8.0);
}

void TstCaptureController::locationStaleOrMissingIsOmitted()
{
    Harness h;
    h.location.fix.valid = true;
    h.location.fix.lat = 44.65;
    h.location.fix.lon = -63.57;
    h.location.fix.ageS = 121;
    h.controller.takePhoto();
    QVERIFY(!h.index.listVisible().at(0).hasCoords);
    h.location.fix.valid = false;
    h.location.fix.ageS = 1;
    h.controller.takePhoto();
    QVERIFY(!h.index.listVisible().at(1).hasCoords);
}

void TstCaptureController::modeAndQualityRejectUnknown()
{
    Harness h;
    QCOMPARE(h.controller.mode(), QStringLiteral("photo"));
    QCOMPARE(h.controller.quality(), QStringLiteral("smooth"));
    h.controller.setMode(QStringLiteral("photo"));
    h.controller.setQuality(QStringLiteral("smooth"));
    h.controller.setMode(QStringLiteral("video"));
    QCOMPARE(h.controller.mode(), QStringLiteral("video"));
    h.controller.setMode(QStringLiteral("video"));
    h.controller.setMode(QStringLiteral("nope"));
    QCOMPARE(h.controller.mode(), QStringLiteral("video"));
    h.controller.setQuality(QStringLiteral("standard"));
    QCOMPARE(h.controller.quality(), QStringLiteral("standard"));
    h.controller.setQuality(QStringLiteral("standard"));
    h.controller.setQuality(QStringLiteral("nope"));
    QCOMPARE(h.controller.quality(), QStringLiteral("standard"));
}

void TstCaptureController::alreadyRecordingIgnoresNewStart()
{
    Harness h;
    h.controller.startVoice();
    h.controller.startVoice();
    h.controller.startVideo();
    h.controller.takePhoto();
    h.controller.openCamera();
    h.controller.lockVoice();
    h.controller.lockVoice();
    QCOMPARE(h.controller.state(), QStringLiteral("recording"));
    QVERIFY(h.controller.voiceLocked());
    h.controller.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("voice"));
}

void TstCaptureController::singletonFactoryIsSafeToCall()
{
    QQmlEngine engine;
    CaptureController *c = CaptureController::create(&engine, nullptr);
    QVERIFY(c);
    c->startVoice();
    QCOMPARE(c->state(), QStringLiteral("idle"));
    tpSweepProperties(c);
    delete c;
}

void TstCaptureController::propertySweepDoesNotThrow()
{
    Harness h;
    tpSweepProperties(&h.controller);
    QVERIFY(h.controller.recentModel());
}

void TstCaptureController::recentModelIsReverseChronological()
{
    Harness h;
    h.controller.takePhoto();
    h.controller.startVoice();
    h.controller.stopVoice();
    QAbstractItemModel *model = h.controller.recentModel();
    QCOMPARE(model->rowCount(), 2);
    const QHash<int, QByteArray> roles = model->roleNames();
    QVERIFY(roles.values().contains("kind"));
    const int kindRole = roles.key("kind");
    const int pathRole = roles.key("path");
    const int dayRole = roles.key("dayDate");
    const int wallRole = roles.key("wallAt");
    QCOMPARE(model->data(model->index(0, 0), kindRole).toString(),
             QStringLiteral("voice"));
    QCOMPARE(model->data(model->index(1, 0), kindRole).toString(),
             QStringLiteral("photo"));
    QVERIFY(!model->data(model->index(0, 0), pathRole).toString().isEmpty());
    QVERIFY(model->data(model->index(0, 0), dayRole).toString().isEmpty());
    QVERIFY(model->data(model->index(0, 0), wallRole).toDateTime().isValid());
    QVERIFY(!model->data(model->index(0, 0), -1).isValid());
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
}

void TstCaptureController::sourcesMustNotNameDeviceLocalJson()
{
    const QStringList files = {
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.h"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureSources.h"),
    };
    for (const QString &path : files) {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("device_local.json"), qPrintable(path));
    }
}

void TstCaptureController::requestImportThenOnePickedWritesImportedRow()
{
    Harness h;
    FakePhotoPicker picker;
    picker.nextItems.append(PickedMedia{
        QByteArrayLiteral("\xff\xd8\xffimported-one"),
        QStringLiteral("one.jpg"),
        QStringLiteral("image/jpeg")});
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(picker.requestCount, 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.source, QStringLiteral("imported"));
    QCOMPARE(row.importRoute, QStringLiteral("picker"));
    QCOMPARE(row.importFilename, QStringLiteral("one.jpg"));
    QCOMPARE(row.scopeKind, QStringLiteral("personal"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Saved to you only."));

    picker.nextItems[0].bytes = QByteArrayLiteral("\xff\xd8second");
    picker.nextItems[0].filename = QStringLiteral("two.jpg");
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 2);
    QCOMPARE(h.index.listVisible().last().scopeKind, QStringLiteral("personal"));
}

void TstCaptureController::requestImportFiveItems()
{
    Harness h;
    FakePhotoPicker picker;
    for (int i = 0; i < 5; ++i) {
        picker.nextItems.append(PickedMedia{
            QByteArrayLiteral("jpeg-") + QByteArray::number(i),
            QStringLiteral("n%1.jpg").arg(i),
            QStringLiteral("image/jpeg")});
    }
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 5);
}

void TstCaptureController::pickCancelledWritesNothing()
{
    Harness h;
    FakePhotoPicker picker;
    picker.cancelNext = true;
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::duplicateImportToastsAlreadyImported()
{
    Harness h;
    const QByteArray bytes = QByteArrayLiteral("\xff\xd8") + QByteArrayLiteral("dup");
    FakePhotoPicker picker;
    picker.nextItems.append(PickedMedia{
        bytes, QStringLiteral("a.jpg"), QStringLiteral("image/jpeg")});
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 1);
    picker.nextItems[0].filename = QStringLiteral("b.jpg");
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.controller.toast(), QStringLiteral("Already imported"));
}

void TstCaptureController::importRefusesWhenStorageLow()
{
    Harness h;
    h.storage.free = kMinFree - 1;
    FakePhotoPicker picker;
    picker.nextItems.append(PickedMedia{
        QByteArrayLiteral("x"), QStringLiteral("x.jpg"),
        QStringLiteral("image/jpeg")});
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(h.controller.state(), QStringLiteral("full"));
    QCOMPARE(h.controller.toast(), QStringLiteral("Storage is low"));
    QCOMPARE(h.index.listVisible().size(), 0);
    QCOMPARE(picker.requestCount, 0);

    h.storage.free = 8LL * 1024 * kMib;
    h.controller.startVoice();
    h.controller.requestImport();
    QCOMPARE(picker.requestCount, 0);
    h.controller.stopVoice();
    h.controller.setPhotoPicker(nullptr);
    h.controller.requestImport();
    QCOMPARE(picker.requestCount, 0);
}

class HoldPicker : public PhotoPicker
{
public:
    int requestCount{0};
    void requestPick() override { ++requestCount; }
    void fire(const QVector<PickedMedia> &items) { emit picked(items); }
};

void TstCaptureController::onPickedAfterStorageDropToastsLow()
{
    Harness h;
    QVERIFY(writeRaw(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")),
                     QByteArrayLiteral("{\"first_use_done\":true}")));
    h.controller.setAppDataRoot(h.tmp.path());
    HoldPicker picker;
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(picker.requestCount, 1);
    h.storage.free = kMinFree;
    PickedMedia huge;
    huge.bytes = QByteArray(int(kMinFree) + 1, 'y');
    huge.filename = QStringLiteral("huge.jpg");
    huge.mime = QStringLiteral("image/jpeg");
    picker.fire({huge});
    QCOMPARE(h.controller.toast(), QStringLiteral("Storage is low"));
    QCOMPARE(h.index.listVisible().size(), 0);

    h.storage.free = kMinFree - 1;
    picker.fire({PickedMedia{QByteArrayLiteral("tiny"), QStringLiteral("t.jpg"),
                             QStringLiteral("image/jpeg")}});
    QCOMPARE(h.controller.state(), QStringLiteral("full"));

    h.controller.setSources(&h.media, nullptr, &h.location, &h.storage);
    picker.fire({PickedMedia{QByteArrayLiteral("noclock"), QStringLiteral("n.jpg"),
                             QStringLiteral("image/jpeg")}});
    h.controller.setSources(&h.media, &h.clock, &h.location, &h.storage);
    h.controller.setIndex(nullptr);
    picker.fire({PickedMedia{QByteArrayLiteral("z"), QStringLiteral("z.jpg"),
                             QStringLiteral("image/jpeg")}});
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::setPhotoPickerDisconnectsPrevious()
{
    Harness h;
    FakePhotoPicker first;
    first.nextItems.append(PickedMedia{
        QByteArrayLiteral("aa"), QStringLiteral("a.jpg"),
        QStringLiteral("image/jpeg")});
    FakePhotoPicker second;
    second.cancelNext = true;
    h.controller.setPhotoPicker(&first);
    h.controller.setPhotoPicker(&second);
    h.controller.requestImport();
    QCOMPARE(first.requestCount, 0);
    QCOMPARE(second.requestCount, 1);
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstCaptureController::mixedBatchToastsPhotoSaved()
{
    Harness h;
    QVERIFY(writeRaw(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")),
                     QByteArrayLiteral("{\"first_use_done\":true}")));
    h.controller.setAppDataRoot(h.tmp.path());
    const QByteArray first = QByteArrayLiteral("\xff\xd8") + QByteArrayLiteral("mix-a");
    FakePhotoPicker picker;
    picker.nextItems.append(PickedMedia{
        first, QStringLiteral("a.jpg"), QStringLiteral("image/jpeg")});
    h.controller.setPhotoPicker(&picker);
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 1);
    picker.nextItems.clear();
    picker.nextItems.append(PickedMedia{
        first, QStringLiteral("a2.jpg"), QStringLiteral("image/jpeg")});
    picker.nextItems.append(PickedMedia{
        QByteArrayLiteral("\xff\xd8") + QByteArrayLiteral("mix-b"),
        QStringLiteral("b.jpg"), QStringLiteral("image/jpeg")});
    h.controller.requestImport();
    QCOMPARE(h.index.listVisible().size(), 2);
    QCOMPARE(h.controller.toast(), QStringLiteral("Photo saved"));
}

QTEST_MAIN(TstCaptureController)
#include "tst_capture_controller.moc"
