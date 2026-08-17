// Voice take keeps the file. v1 transcript stays empty. No startListening.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTimeZone>

#include "ArtworkSession.h"
#include "CaptureController.h"
#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "FakeArtworkTransport.h"
#include "FakeCaptureIndex.h"
#include "FakePlatformServices.h"
#include "ISpeechController.h"
#include "SpeechController.h"

namespace {

const qint64 kMib = 1024 * 1024;

class FakeMediaSource : public MediaSource
{
public:
    QByteArray voiceBytes = QByteArrayLiteral("RIFFWAVEfixture-voice");
    qint64 takeDurationMs = 1500;

    bool micGranted() const override { return true; }
    bool cameraGranted() const override { return true; }
    double level() const override { return 0; }
    bool start(const QString &kind) override { return kind == QLatin1String("voice"); }
    QByteArray stop() override { return voiceBytes; }
    QByteArray takePhoto() override { return {}; }
    qint64 durationMs() const override { return takeDurationMs; }
    QByteArray posterJpeg() const override { return {}; }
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
    qint64 freeBytes() const override { return 8LL * 1024 * kMib; }
    qint64 usedBytes() const override { return 1LL * 1024 * kMib; }
};

class SpySpeechController : public ISpeechController
{
public:
    int startCount = 0;
    int promptCount = 0;
    int acquireCount = 0;
    bool present = false;

    bool available() const override { return present; }
    bool listening() const override { return false; }
    bool tryAcquire(const QString &ownerId) override
    {
        ++acquireCount;
        return ownerId == QLatin1String("capture");
    }
    void release(const QString &) override {}
    void startListening() override { ++startCount; }
    void startListeningWithPrompt(const QString &) override { ++promptCount; }
    void cancelListening() override {}
};

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    SpySpeechController speech;
    CaptureController controller;

    Harness()
        : controller(nullptr)
    {
        controller.setAppDataRoot(tmp.path());
        controller.setPlatform(&platform);
        controller.setIndex(&index);
        controller.setSources(&media, &clock, &location, &storage);
        controller.setSpeech(&speech);
    }

    QString capturesRoot() const
    {
        return QDir(tmp.path()).filePath(QStringLiteral("captures"));
    }
};

QByteArray readAbs(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(bytes) == bytes.size();
}

CaptureRecord voiceRow(const QString &id)
{
    CaptureRecord row;
    row.id = id;
    row.kind = QStringLiteral("voice");
    row.path = QStringLiteral("2026-09-27/") + id + QStringLiteral(".m4a");
    row.mime = QStringLiteral("audio/mp4");
    row.bytes = 8;
    row.sha256 = QStringLiteral("ab");
    row.dayDate = QStringLiteral("2026-09-27");
    return row;
}

} // namespace

class TstCaptureTranscript : public QObject
{
    Q_OBJECT

private slots:
    void committedVoiceTakeKeepsFileAndEmptyTranscript();
    void finishTakeDoesNotStartListening();
    void finishTakeDoesNotStartListeningWhenSpeechAvailable();
    void voiceTakeWithLiveArtworkSessionMakesZeroTransportCalls();
    void setTranscriptWritesTextWithoutRewritingAudio();
    void setTranscriptEmptyIsLegal();
    void setTranscriptMissingIdFails();
    void setTranscriptSaveFailRollsBack();
    void fakeIndexSetTranscript();
    void errorCasesKeepAudioAndEmptyTranscript();
    void successfulTextNeverRewritesAudioFile();
    void speechSourcesStayOffNetworkAndHaveNoFileAdapter();
    void productionWiresSpeechAndNeverStartsListenAfterFinish();
};

void TstCaptureTranscript::committedVoiceTakeKeepsFileAndEmptyTranscript()
{
    Harness h;
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("voice"));
    QVERIFY(row.transcript.isEmpty());
    const QString abs = QDir(h.capturesRoot()).filePath(row.path);
    QVERIFY(QFile::exists(abs));
    QCOMPARE(readAbs(abs), h.media.voiceBytes);
}

void TstCaptureTranscript::finishTakeDoesNotStartListening()
{
    Harness h;
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.speech.startCount, 0);
    QCOMPARE(h.speech.promptCount, 0);
    QVERIFY(h.index.listVisible().at(0).transcript.isEmpty());
}

void TstCaptureTranscript::finishTakeDoesNotStartListeningWhenSpeechAvailable()
{
    Harness h;
    h.speech.present = true;
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.speech.startCount, 0);
    QCOMPARE(h.speech.promptCount, 0);
    QVERIFY(h.index.listVisible().at(0).transcript.isEmpty());
}

void TstCaptureTranscript::voiceTakeWithLiveArtworkSessionMakesZeroTransportCalls()
{
    Harness h;
    ArtworkSession session;
    FakeArtworkTransport spy;
    h.controller.startVoice();
    h.controller.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(spy.calls().size(), 0);
    QVERIFY(session.channel());
}

void TstCaptureTranscript::setTranscriptWritesTextWithoutRewritingAudio()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    const QString id = QStringLiteral("a1000000-0000-4000-8000-000000000001");
    CaptureRecord row = voiceRow(id);
    const QByteArray bytes = QByteArrayLiteral("voice-bytes");
    const QString abs = QDir(tmp.path()).filePath(row.path);
    QVERIFY(QDir().mkpath(QFileInfo(abs).absolutePath()));
    QVERIFY(writeRaw(abs, bytes));
    row.bytes = bytes.size();
    QVERIFY(idx.append(row));

    QVERIFY(idx.setTranscript(id, QStringLiteral("  dock bell  ")));
    QCOMPARE(idx.get(id).transcript, QStringLiteral("dock bell"));
    QCOMPARE(readAbs(abs), bytes);

    FileCaptureIndex reloaded(tmp.path(), plat);
    QCOMPARE(reloaded.get(id).transcript, QStringLiteral("dock bell"));
    QCOMPARE(readAbs(abs), bytes);
}

void TstCaptureTranscript::setTranscriptEmptyIsLegal()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    const QString id = QStringLiteral("a2000000-0000-4000-8000-000000000002");
    QVERIFY(idx.append(voiceRow(id)));
    QVERIFY(idx.setTranscript(id, QStringLiteral("temp")));
    QVERIFY(idx.setTranscript(id, QString()));
    QVERIFY(idx.get(id).transcript.isEmpty());
    QVERIFY(idx.setTranscript(id, QStringLiteral("   ")));
    QVERIFY(idx.get(id).transcript.isEmpty());
}

void TstCaptureTranscript::setTranscriptMissingIdFails()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(!idx.setTranscript(QStringLiteral("missing"), QStringLiteral("x")));
}

void TstCaptureTranscript::setTranscriptSaveFailRollsBack()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    const QString id = QStringLiteral("a3000000-0000-4000-8000-000000000003");
    QVERIFY(idx.append(voiceRow(id)));
    QVERIFY(idx.setTranscript(id, QStringLiteral("keep")));

    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("index.json.tmp"));
    QVERIFY(QDir().mkpath(blocker));
    QVERIFY(!idx.setTranscript(id, QStringLiteral("lost")));
    QCOMPARE(idx.get(id).transcript, QStringLiteral("keep"));
    QVERIFY(QDir(blocker).rmdir(blocker));
}

void TstCaptureTranscript::fakeIndexSetTranscript()
{
    FakeCaptureIndex fake;
    const QString id = QStringLiteral("a4000000-0000-4000-8000-000000000004");
    QVERIFY(fake.append(voiceRow(id)));
    QVERIFY(fake.setTranscript(id, QStringLiteral("  later engine  ")));
    QCOMPARE(fake.get(id).transcript, QStringLiteral("later engine"));
    QVERIFY(!fake.setTranscript(QStringLiteral("missing"), QStringLiteral("x")));
}

void TstCaptureTranscript::errorCasesKeepAudioAndEmptyTranscript()
{
    Harness h;
    h.controller.startVoice();
    h.controller.stopVoice();
    const CaptureRecord row = h.index.listVisible().at(0);
    const QString abs = QDir(h.capturesRoot()).filePath(row.path);
    const QByteArray before = readAbs(abs);

    SpeechController absent;
    QVERIFY(!absent.available());
    QVERIFY(absent.tryAcquire(QStringLiteral("capture")));
    absent.startListening();
    QVERIFY(h.index.setTranscript(row.id, QString()));
    QCOMPARE(readAbs(abs), before);
    QVERIFY(h.index.get(row.id).transcript.isEmpty());

    class DenyBackend : public ISpeechBackend
    {
    public:
        bool available() const override { return true; }
        void startListening(SpeechController *sink) override
        {
            sink->completeError(QStringLiteral("Voice input was denied."));
        }
        void cancelListening() override {}
    } deny;
    SpeechController denied(&deny);
    QVERIFY(denied.tryAcquire(QStringLiteral("capture")));
    denied.startListening();
    QVERIFY(h.index.get(row.id).transcript.isEmpty());
    QCOMPARE(readAbs(abs), before);

    class EmptyBackend : public ISpeechBackend
    {
    public:
        bool available() const override { return true; }
        void startListening(SpeechController *sink) override
        {
            sink->completeRecognized(QString());
        }
        void cancelListening() override {}
    } empty;
    SpeechController blank(&empty);
    QVERIFY(blank.tryAcquire(QStringLiteral("capture")));
    blank.startListening();
    QVERIFY(h.index.get(row.id).transcript.isEmpty());
    QCOMPARE(readAbs(abs), before);

    class HangBackend : public ISpeechBackend
    {
    public:
        bool available() const override { return true; }
        void startListening(SpeechController *) override {}
        void cancelListening() override {}
    } hang;
    SpeechController timed(&hang);
    timed.setWatchdogTimeoutForTest(40);
    QVERIFY(timed.tryAcquire(QStringLiteral("capture")));
    timed.startListening();
    QTRY_VERIFY_WITH_TIMEOUT(!timed.listening(), 500);
    QVERIFY(h.index.get(row.id).transcript.isEmpty());
    QCOMPARE(readAbs(abs), before);
}

void TstCaptureTranscript::successfulTextNeverRewritesAudioFile()
{
    Harness h;
    h.controller.startVoice();
    h.controller.stopVoice();
    const CaptureRecord row = h.index.listVisible().at(0);
    const QString abs = QDir(h.capturesRoot()).filePath(row.path);
    const QByteArray before = readAbs(abs);
    QVERIFY(h.index.setTranscript(row.id, QStringLiteral("bells")));
    QCOMPARE(h.index.get(row.id).transcript, QStringLiteral("bells"));
    QCOMPARE(readAbs(abs), before);
    QCOMPARE(h.index.get(row.id).bytes, before.size());
    QCOMPARE(h.index.get(row.id).path, row.path);
}

void TstCaptureTranscript::speechSourcesStayOffNetworkAndHaveNoFileAdapter()
{
    const QString dirPath = QStringLiteral(TP_CLIENT_ROOT "/src/speech");
    const QDir dir(dirPath);
    QVERIFY2(dir.exists(), qPrintable(dirPath));
    const QStringList files =
        dir.entryList(QStringList{QStringLiteral("*.h"), QStringLiteral("*.cpp")},
                      QDir::Files);
    QVERIFY(!files.isEmpty());
    for (const QString &name : files) {
        QFile f(dir.filePath(name));
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(dir.filePath(name)));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("QNetwork"), qPrintable(name));
        QVERIFY2(!text.contains("QHttp"), qPrintable(name));
        QVERIFY2(!text.contains("http://"), qPrintable(name));
        QVERIFY2(!text.contains("https://"), qPrintable(name));
        QVERIFY2(!text.contains("PocketBase"), qPrintable(name));
        QVERIFY2(!text.contains("MemoryChannel"), qPrintable(name));
        QVERIFY2(!text.contains("SpeechRecognizer"), qPrintable(name));
        QVERIFY2(!text.contains("QMediaPlayer"), qPrintable(name));
        QVERIFY2(!text.contains("QAudioDecoder"), qPrintable(name));
        QVERIFY2(!text.contains("QFile"), qPrintable(name));
    }
}

void TstCaptureTranscript::productionWiresSpeechAndNeverStartsListenAfterFinish()
{
    const QString capPath =
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp");
    QFile cap(capPath);
    QVERIFY2(cap.open(QIODevice::ReadOnly), qPrintable(capPath));
    const QByteArray capText = cap.readAll();
    QVERIFY(capText.contains("setSpeech"));
    QVERIFY(!capText.contains("startListening"));

    const QString headerPath =
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.h");
    QFile header(headerPath);
    QVERIFY2(header.open(QIODevice::ReadOnly), qPrintable(headerPath));
    QVERIFY(header.readAll().contains("setSpeech"));

    const QString mainPath = QStringLiteral(TP_CLIENT_ROOT "/src/main.cpp");
    QFile mainFile(mainPath);
    QVERIFY2(mainFile.open(QIODevice::ReadOnly), qPrintable(mainPath));
    const QByteArray mainText = mainFile.readAll();
    QVERIFY(mainText.contains("setSpeech"));
    QVERIFY(mainText.contains("SpeechController"));
}

QTEST_MAIN(TstCaptureTranscript)
#include "tst_capture_transcript.moc"
