// Brief 15 PR 7. Attach on-device transcript to a voice take; failures keep audio.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QTemporaryDir>

#include "capture/CaptureController.h"
#include "capture/CaptureSources.h"
#include "capture/CaptureClock.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePlatformServices.h"
#include "fake/FakeSpeechController.h"
#include "speech/NullSpeechBackend.h"
#include "speech/SpeechController.h"

namespace {

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

class HangSpeechBackend : public ISpeechBackend
{
public:
    bool available() const override { return true; }
    void start(const QString &path) override
    {
        ++startCount;
        lastPath = path;
    }
    void cancel() override { ++cancelCount; }
    int startCount{0};
    int cancelCount{0};
    QString lastPath;
};

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakeSpeechController speech;
    CaptureController cap{nullptr};

    Harness()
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

    ~Harness()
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

    void consumeFirstUse()
    {
        cap.startVoice();
        cap.stopVoice();
        QCOMPARE(cap.toast(), QStringLiteral("Saved to you only."));
    }
};

} // namespace

class TstCaptureTranscript : public QObject
{
    Q_OBJECT

private slots:
    void successfulFakeTranscriptKeepsAudio();
    void nullRecognizerKeepsAudioEmptyTranscript();
    void deniedRecognizerKeepsAudioEmptyTranscript();
    void watchdogTimeoutKeepsAudioEmptyTranscript();
    void emptyResultKeepsAudioEmptyTranscript();
    void photoAndVideoDoNotCallRecognizer();
    void indexJsonRoundTripKeepsTranscript();
    void noNetworkLiteralsUnderClientSpeech();
    void takePathIsAbsoluteNotPrompt();
    void acquireConflictLeavesTranscriptEmpty();
    void emptyRootSetTranscriptFails();
    void staleRecognizedDoesNotWriteTranscript();
    void secondVoiceTakeWhileListeningDoesNotRetarget();
    void errorLegReleasesAcquireAndNextTakeStillTranscribes();
};

void TstCaptureTranscript::successfulFakeTranscriptKeepsAudio()
{
    Harness h;
    h.consumeFirstUse();
    h.speech.setAvailable(true);
    h.speech.setNext(QStringLiteral("harbour tour"));
    h.cap.startVoice();
    h.cap.stopVoice();

    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    QCOMPARE(h.index.listVisible().size(), 2);
    const CaptureRecord row = h.index.listVisible().at(1);
    QCOMPARE(row.kind, QStringLiteral("voice"));
    QCOMPARE(row.transcript, QStringLiteral("harbour tour"));
    QVERIFY(QFileInfo::exists(h.mediaFileFor(row)));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VOICE"));
    QVERIFY(!h.speech.startedBeforeRow);
    QVERIFY(h.speech.startCount >= 1);
    QCOMPARE(h.speech.startedAtId, row.id);
    QCOMPARE(h.speech.startedAtClockCount, h.index.clocks().size());
    QVERIFY(h.speech.startedAtClockCount >= 1);
    QVERIFY(QFileInfo(h.speech.lastPath).isAbsolute());
    QCOMPARE(h.speech.lastPath, QFileInfo(h.mediaFileFor(row)).absoluteFilePath());
    QVERIFY(h.speech.lastPath != row.path);
}

void TstCaptureTranscript::nullRecognizerKeepsAudioEmptyTranscript()
{
    Harness h;
    SpeechController nullSpeech;
    h.cap.setSpeech(&nullSpeech);
    QCOMPARE(nullSpeech.available(), false);

    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.transcript.isEmpty());
    QVERIFY(QFileInfo::exists(h.mediaFileFor(row)));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VOICE"));

    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    QCOMPARE(h.index.listVisible().at(1).transcript, QString());
    h.cap.setSpeech(nullptr);
}

void TstCaptureTranscript::deniedRecognizerKeepsAudioEmptyTranscript()
{
    Harness h;
    h.consumeFirstUse();
    h.speech.setAvailable(true);
    h.speech.setNextError(QStringLiteral("Speech recognition denied."));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    const CaptureRecord row = h.index.listVisible().last();
    QVERIFY(row.transcript.isEmpty());
    QVERIFY(QFileInfo::exists(h.mediaFileFor(row)));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VOICE"));
}

void TstCaptureTranscript::watchdogTimeoutKeepsAudioEmptyTranscript()
{
    HangSpeechBackend hang;
    SpeechController speech(&hang);
    speech.setWatchdogTimeoutForTest(50);
    Harness h;
    h.consumeFirstUse();
    h.cap.setSpeech(&speech);

    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    QCOMPARE(h.index.listVisible().size(), 2);
    const CaptureRecord row = h.index.listVisible().last();
    QVERIFY(QFileInfo::exists(h.mediaFileFor(row)));
    QVERIFY(QFileInfo(hang.lastPath).isAbsolute());
    QCOMPARE(hang.lastPath, QFileInfo(h.mediaFileFor(row)).absoluteFilePath());
    QTRY_COMPARE(speech.listening(), false);
    QCOMPARE(h.index.get(row.id).transcript, QString());
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VOICE"));
    QVERIFY(hang.startCount >= 1);
    h.cap.setSpeech(nullptr);
}

void TstCaptureTranscript::emptyResultKeepsAudioEmptyTranscript()
{
    Harness h;
    h.consumeFirstUse();
    h.speech.setAvailable(true);
    h.speech.setNext(QStringLiteral("   "));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    const CaptureRecord row = h.index.listVisible().last();
    QVERIFY(row.transcript.isEmpty());
    QVERIFY(QFileInfo::exists(h.mediaFileFor(row)));
}

void TstCaptureTranscript::photoAndVideoDoNotCallRecognizer()
{
    Harness h;
    h.consumeFirstUse();
    h.speech.setAvailable(true);
    const int afterVoice = h.speech.startCount;
    h.cap.openCamera();
    h.cap.takePhoto();
    QCOMPARE(h.speech.startCount, afterVoice);
    QVERIFY(h.index.listVisible().last().transcript.isEmpty());
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.speech.startCount, afterVoice);
    QVERIFY(h.index.listVisible().last().transcript.isEmpty());
}

void TstCaptureTranscript::indexJsonRoundTripKeepsTranscript()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row;
    row.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000099");
    row.kind = QStringLiteral("voice");
    row.source = QStringLiteral("app_capture");
    row.path = QStringLiteral("2026-09-28/") + row.id + QStringLiteral(".m4a");
    row.mime = QStringLiteral("audio/mp4");
    row.bytes = 5;
    row.sha256 = QStringLiteral(
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    row.wallAt = QStringLiteral("2026-09-28T14:03:11-03:00");
    row.shipAt = QStringLiteral("2026-09-28T17:03:11Z");
    row.deviceLocalId = platform.deviceId();
    row.scopeKind = QStringLiteral("personal");
    row.backup = QStringLiteral("local_only");
    row.reviewState = QStringLiteral("kept");
    QVERIFY(idx.append(row));
    QVERIFY(idx.get(row.id).transcript.isEmpty());
    QVERIFY(idx.setTranscript(row.id, QStringLiteral("  harbour tour  ")));
    QCOMPARE(idx.get(row.id).transcript, QStringLiteral("harbour tour"));

    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.get(row.id).transcript, QStringLiteral("harbour tour"));
    QVERIFY(loaded.setTranscript(row.id, QStringLiteral("   ")));
    QCOMPARE(loaded.get(row.id).transcript, QString());
    QVERIFY(!idx.setTranscript(QStringLiteral("missing"), QStringLiteral("x")));
}

void TstCaptureTranscript::takePathIsAbsoluteNotPrompt()
{
    const QByteArray session = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    QVERIFY2(session.contains("startListeningFile"),
             "CaptureSession must call startListeningFile");
    const int req = session.indexOf("requestTranscript");
    QVERIFY(req >= 0);
    const int nextFn = session.indexOf("\nvoid CaptureSession::", req + 10);
    const QByteArray body = session.mid(req, nextFn > req ? nextFn - req : 400);
    QVERIFY2(!body.contains("startListeningWithPrompt"),
             "requestTranscript must not stuff a relative path into the prompt API");
}

void TstCaptureTranscript::noNetworkLiteralsUnderClientSpeech()
{
    const QStringList files = {
        QStringLiteral("client/speech/ISpeechController.h"),
        QStringLiteral("client/speech/SpeechController.h"),
        QStringLiteral("client/speech/SpeechController.cpp"),
        QStringLiteral("client/speech/NullSpeechBackend.h"),
        QStringLiteral("client/speech/NullSpeechBackend.cpp"),
    };
    for (const QString &rel : files) {
        const QByteArray body = readRepo(rel);
        QVERIFY2(!body.isEmpty(), qPrintable(rel + QStringLiteral(" is missing")));
        QVERIFY2(!body.contains("QNetwork"), qPrintable(rel));
        QVERIFY2(!body.contains("http://"), qPrintable(rel));
        QVERIFY2(!body.contains("https://"), qPrintable(rel));
        QVERIFY2(!body.contains("PocketBase"), qPrintable(rel));
        QVERIFY2(!body.contains(":8091"), qPrintable(rel));
        QVERIFY2(!body.contains("100.102.12.105"), qPrintable(rel));
    }
}

void TstCaptureTranscript::acquireConflictLeavesTranscriptEmpty()
{
    Harness h;
    h.consumeFirstUse();
    h.speech.setAvailable(true);
    h.speech.setNext(QStringLiteral("harbour tour"));
    QVERIFY(h.speech.tryAcquire(QStringLiteral("other")));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    QVERIFY(h.index.listVisible().last().transcript.isEmpty());
    QVERIFY(QFileInfo::exists(h.mediaFileFor(h.index.listVisible().last())));
}

void TstCaptureTranscript::staleRecognizedDoesNotWriteTranscript()
{
    Harness h;
    h.consumeFirstUse();
    h.speech.simulateRecognized(QStringLiteral("stale"));
    QVERIFY(h.index.listVisible().last().transcript.isEmpty());
    h.cap.setIndex(nullptr);
    h.speech.simulateRecognized(QStringLiteral("also-stale"));
}

void TstCaptureTranscript::secondVoiceTakeWhileListeningDoesNotRetarget()
{
    HangSpeechBackend hang;
    SpeechController speech(&hang);
    speech.setWatchdogTimeoutForTest(5000);
    Harness h;
    h.consumeFirstUse();
    h.cap.setSpeech(&speech);

    h.cap.startVoice();
    h.cap.stopVoice();
    const CaptureRecord a = h.index.listVisible().last();
    QVERIFY(speech.listening());
    QCOMPARE(hang.startCount, 1);
    QVERIFY(QFileInfo(hang.lastPath).isAbsolute());
    QCOMPARE(hang.lastPath, QFileInfo(h.mediaFileFor(a)).absoluteFilePath());

    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 3);
    const CaptureRecord b = h.index.listVisible().last();
    QVERIFY(a.id != b.id);
    QVERIFY(speech.listening());
    QCOMPARE(hang.startCount, 1);

    emit hang.recognized(QStringLiteral("first take words"));
    QCOMPARE(h.index.get(a.id).transcript, QStringLiteral("first take words"));
    QVERIFY(h.index.get(b.id).transcript.isEmpty());
    QVERIFY(QFileInfo::exists(h.mediaFileFor(a)));
    QVERIFY(QFileInfo::exists(h.mediaFileFor(b)));
    h.cap.setSpeech(nullptr);
}

void TstCaptureTranscript::emptyRootSetTranscriptFails()
{
    FakePlatformServices platform;
    FileCaptureIndex empty(QString(), platform);
    QVERIFY(!empty.setTranscript(QStringLiteral("missing"), QStringLiteral("x")));
}

void TstCaptureTranscript::errorLegReleasesAcquireAndNextTakeStillTranscribes()
{
    // Transcript error-path pin (drafts §4 PR 7): an error leg must release
    // the capture owner and clear the pending id (onSpeechError), otherwise
    // every later voice take is silently dropped by requestTranscript's
    // listening/pending guards. Failures keep audio - and must not wedge
    // the next take.
    Harness h;
    h.consumeFirstUse();
    h.speech.setAvailable(true);
    h.speech.setNextError(QStringLiteral("Speech recognition denied."));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    const CaptureRecord first = h.index.listVisible().last();
    QVERIFY(first.transcript.isEmpty());
    QVERIFY(QFileInfo::exists(h.mediaFileFor(first)));
    QCOMPARE(readRaw(h.mediaFileFor(first)), QByteArrayLiteral("VOICE"));
    QVERIFY(h.speech.startCount >= 1);
    QVERIFY(h.speech.releaseCount >= 1);
    QVERIFY(!h.speech.listening());
    QCOMPARE(h.speech.currentOwner(), QString());
    const int startsAfterError = h.speech.startCount;

    h.speech.setNext(QStringLiteral("harbour tour"));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    const CaptureRecord second = h.index.listVisible().last();
    QVERIFY(second.id != first.id);
    QCOMPARE(second.transcript, QStringLiteral("harbour tour"));
    QVERIFY(h.speech.startCount > startsAfterError);
    QCOMPARE(h.speech.startedAtId, second.id);
    QVERIFY(QFileInfo::exists(h.mediaFileFor(second)));
}

QTEST_MAIN(TstCaptureTranscript)
#include "tst_capture_transcript.moc"
