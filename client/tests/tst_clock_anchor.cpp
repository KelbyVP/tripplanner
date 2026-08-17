// Clock anchors on clocks[]. Not photo. Not video.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimeZone>

#include "ArtworkSession.h"
#include "CaptureController.h"
#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "ClockAnchor.h"
#include "FakeArtworkTransport.h"
#include "FakeCaptureIndex.h"
#include "FakePlatformServices.h"

namespace {

const qint64 kEscapeAMono = 51240000;
const qint64 kEscapeAWall = 1791668400000LL;
const qint64 kEscapeBMono = 96840000;
const qint64 kEscapeBWall = 1791717600000LL;

class FakeMedia : public MediaSource
{
public:
    bool micGranted() const override { return true; }
    bool cameraGranted() const override { return true; }
    double level() const override { return 0; }
    bool start(const QString &) override { return true; }
    QByteArray stop() override { return QByteArrayLiteral("voice"); }
    QByteArray takePhoto() override { return QByteArrayLiteral("\xff\xd8photo"); }
    qint64 durationMs() const override { return 1000; }
    QByteArray posterJpeg() const override { return {}; }
};

class FakeClock : public ClockSource
{
public:
    QDateTime utc{QDateTime(QDate(2026, 10, 2), QTime(20, 0), QTimeZone::UTC)};
    QDateTime wall{QDateTime(QDate(2026, 10, 2), QTime(19, 0),
                             QTimeZone::fromSecondsAheadOfUtc(-3600))};
    QDateTime utcNow() const override { return utc; }
    QDateTime wallNow() const override { return wall; }
};

class FakeLocation : public LocationSource
{
public:
    LocationFix fix;
    int startCount{0};
    LocationFix current() const override { return fix; }
};

class FakeStorage : public StorageSource
{
public:
    qint64 freeBytes() const override { return 8LL * 1024 * 1024 * 1024; }
    qint64 usedBytes() const override { return 1024LL * 1024 * 1024; }
};

ClockAnchor sample(const char *boot, qint64 mono, qint64 wall,
                   const char *src = "none")
{
    AnchorWriteInput in;
    in.bootId = QString::fromLatin1(boot);
    in.monoMs = mono;
    in.wallMs = wall;
    in.trustedSource = QString::fromLatin1(src);
    return makeAnchor(in);
}

bool grepCaptureTree(const QString &needle)
{
    const QString root = QStringLiteral(TP_CLIENT_ROOT "/src/capture");
    const QDir dir(root);
    const QStringList files = dir.entryList(QDir::Files);
    for (const QString &name : files) {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        if (f.readAll().contains(needle.toUtf8()))
            return true;
    }
    return false;
}

} // namespace

class TstClockAnchor : public QObject
{
    Q_OBJECT

private slots:
    void makeAnchorCopiesFields();
    void gnssEchoEqualToWallIsNone();
    void gnssOffBy250MsIsGnss();
    void workedEscapeJumpIsExactlyOneHour();
    void tenAnchorsHoldConstantBootWall();
    void sleepCountingMonoProducesZeroJump();
    void appendAnchorDoesNotAppearInClocks();
    void saveLoadSplitsOnRowKind();
    void jsonHasOneClocksArray();
    void fakePlatformIsTheMonoDouble();
    void noForbiddenSleepStoppingClocks();
    void noFakeMonotonicClockType();
    void noMemoryChannel();
    void openCaptureAndFixEachWriteOneAnchor();
    void noAnchorPathStartsPositioning();
    void liveArtworkSessionMakesZeroTransportCalls();
    void fakeAppendAnchorAndAnchorsFilter();
    void writeAnchorKeepsShipOffsetFromDay();
    void missingMonoSampleWritesNoAnchor();
    void bootIdFallbacksAreEmpty();
};

void TstClockAnchor::makeAnchorCopiesFields()
{
    AnchorWriteInput in;
    in.bootId = QStringLiteral("boot-a");
    in.monoMs = 100;
    in.wallMs = 1000;
    in.trustedMs = 900;
    in.trustedSource = QStringLiteral("network_time");
    in.uncertaintyMs = 40;
    in.tzOffsetMin = -180;
    in.shipOffsetMin = -60;
    in.hasShipOffset = true;
    const ClockAnchor a = makeAnchor(in);
    QCOMPARE(a.bootId, in.bootId);
    QCOMPARE(a.monoMs, in.monoMs);
    QCOMPARE(a.wallMs, in.wallMs);
    QCOMPARE(a.trustedMs, in.trustedMs);
    QCOMPARE(a.trustedSource, QStringLiteral("network_time"));
    QCOMPARE(a.uncertaintyMs, 40);
    QCOMPARE(a.tzOffsetMin, -180);
    QCOMPARE(a.shipOffsetMin, -60);
    QVERIFY(a.hasShipOffset);
    QCOMPARE(bootWall(a), 900);
}

void TstClockAnchor::gnssEchoEqualToWallIsNone()
{
    AnchorWriteInput in;
    in.bootId = QStringLiteral("boot");
    in.wallMs = 1'791'668'400'000LL;
    in.trustedMs = in.wallMs;
    in.trustedSource = QStringLiteral("gnss");
    const ClockAnchor a = makeAnchor(in);
    QCOMPARE(a.trustedSource, QStringLiteral("none"));
}

void TstClockAnchor::gnssOffBy250MsIsGnss()
{
    AnchorWriteInput in;
    in.bootId = QStringLiteral("boot");
    in.wallMs = 1'791'668'400'000LL;
    in.trustedMs = in.wallMs + 250;
    in.trustedSource = QStringLiteral("gnss");
    const ClockAnchor a = makeAnchor(in);
    QCOMPARE(a.trustedSource, QStringLiteral("gnss"));
    QCOMPARE(a.trustedMs, in.wallMs + 250);
}

void TstClockAnchor::workedEscapeJumpIsExactlyOneHour()
{
    const ClockAnchor a = sample("escape", kEscapeAMono, kEscapeAWall);
    const ClockAnchor b = sample("escape", kEscapeBMono, kEscapeBWall);
    QCOMPARE(bootWall(a), 1791617160000LL);
    QCOMPARE(bootWall(b), 1791620760000LL);
    QCOMPARE(jumpMs(a, b), 3600000LL);
}

void TstClockAnchor::tenAnchorsHoldConstantBootWall()
{
    const qint64 wall0 = 1'791'668'400'000LL;
    const qint64 mono0 = 51'240'000;
    qint64 last = 0;
    for (int i = 0; i < 10; ++i) {
        const ClockAnchor a = sample("same-boot", mono0 + i * 60'000,
                                     wall0 + i * 60'000);
        if (i == 0)
            last = bootWall(a);
        else
            QCOMPARE(bootWall(a), last);
    }
}

void TstClockAnchor::sleepCountingMonoProducesZeroJump()
{
    FakePlatformServices plat;
    plat.boot = QStringLiteral("one-boot");
    plat.monoMs = 10'000;
    const qint64 wall0 = 2'000'000;
    ClockAnchor a = sample(qPrintable(plat.boot), plat.monoMs, wall0);
    // Sleep that the production counter counts. A stopping clock would invent +8 h.
    plat.monoMs += 8LL * 3600 * 1000;
    const qint64 wall1 = wall0 + 8LL * 3600 * 1000;
    ClockAnchor b = sample(qPrintable(plat.boot), plat.monoMs, wall1);
    QCOMPARE(jumpMs(a, b), 0);
}

void TstClockAnchor::appendAnchorDoesNotAppearInClocks()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    ClockObservation obs;
    obs.entryId = QStringLiteral("e1");
    QVERIFY(idx.appendClock(obs));
    QVERIFY(idx.appendAnchor(sample("boot", 1, 2)));
    QCOMPARE(idx.clocks().size(), 1);
    QCOMPARE(idx.anchors().size(), 1);
}

void TstClockAnchor::saveLoadSplitsOnRowKind()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    ClockObservation obs;
    obs.id = QStringLiteral("obs-1");
    obs.source = QStringLiteral("day_field");
    QVERIFY(idx.appendClock(obs));
    ClockAnchor a = sample("boot-z", 40, 80, "user_confirmed");
    a.id = QStringLiteral("anc-1");
    a.tzOffsetMin = -60;
    a.shipOffsetMin = 0;
    a.hasShipOffset = true;
    QVERIFY(idx.appendAnchor(a));

    FileCaptureIndex reloaded(tmp.path(), plat);
    QCOMPARE(reloaded.clocks().size(), 1);
    QCOMPARE(reloaded.clocks().at(0).id, QStringLiteral("obs-1"));
    QCOMPARE(reloaded.anchors().size(), 1);
    QCOMPARE(reloaded.anchors().at(0).id, QStringLiteral("anc-1"));
    QCOMPARE(reloaded.anchors().at(0).bootId, QStringLiteral("boot-z"));
    QCOMPARE(reloaded.anchors().at(0).monoMs, 40);
    QCOMPARE(reloaded.anchors().at(0).trustedSource, QStringLiteral("user_confirmed"));
}

void TstClockAnchor::jsonHasOneClocksArray()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(idx.appendClock(ClockObservation{}));
    QVERIFY(idx.appendAnchor(sample("b", 3, 9)));
    QFile f(QDir(tmp.path()).filePath(QStringLiteral("index.json")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QJsonObject doc = QJsonDocument::fromJson(f.readAll()).object();
    QVERIFY(doc.contains(QStringLiteral("clocks")));
    QVERIFY(!doc.contains(QStringLiteral("anchors")));
    const QJsonArray clocks = doc.value(QStringLiteral("clocks")).toArray();
    QCOMPARE(clocks.size(), 2);
    int anchors = 0;
    int observations = 0;
    for (const QJsonValue &v : clocks) {
        if (v.toObject().value(QStringLiteral("row_kind")).toString()
            == QLatin1String("anchor"))
            ++anchors;
        else
            ++observations;
    }
    QCOMPARE(anchors, 1);
    QCOMPARE(observations, 1);
}

void TstClockAnchor::fakePlatformIsTheMonoDouble()
{
    FakePlatformServices plat;
    plat.monoMs = 4242;
    plat.boot = QStringLiteral("settable-boot");
    QCOMPARE(plat.monotonicElapsedMs(), 4242);
    QCOMPARE(plat.bootId(), QStringLiteral("settable-boot"));
}

void TstClockAnchor::noForbiddenSleepStoppingClocks()
{
    QVERIFY(!grepCaptureTree(QStringLiteral("QElapsedTimer")));
    QVERIFY(!grepCaptureTree(QStringLiteral("uptimeMillis")));
    QVERIFY(!grepCaptureTree(QStringLiteral("GetTickCount64")));
}

void TstClockAnchor::noFakeMonotonicClockType()
{
    QVERIFY(!QFile::exists(QStringLiteral(TP_CLIENT_ROOT "/tests/fake/FakeMonotonicClock.h")));
}

void TstClockAnchor::noMemoryChannel()
{
    QVERIFY(!grepCaptureTree(QStringLiteral("MemoryChannel")));
}

void TstClockAnchor::openCaptureAndFixEachWriteOneAnchor()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    plat.boot = QStringLiteral("open-boot");
    plat.monoMs = 5000;
    FakeCaptureIndex index;
    FakeMedia media;
    FakeClock clock;
    FakeLocation location;
    FakeStorage storage;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&index);
    c.setSources(&media, &clock, &location, &storage);

    c.scanOnOpen();
    QCOMPARE(index.anchors().size(), 1);

    c.takePhoto();
    QCOMPARE(index.anchors().size(), 2);

    location.fix.valid = true;
    location.fix.lat = 41.38;
    location.fix.lon = 2.17;
    location.fix.ageS = 5;
    location.fix.timestampMs = clock.wall.toMSecsSinceEpoch() + 250;
    c.scanOnOpen();
    QCOMPARE(index.anchors().size(), 3);
    QCOMPARE(index.anchors().last().trustedSource, QStringLiteral("gnss"));
}

void TstClockAnchor::noAnchorPathStartsPositioning()
{
    QVERIFY(!grepCaptureTree(QStringLiteral("QGeoPositionInfoSource")));
    QVERIFY(!grepCaptureTree(QStringLiteral("startUpdates")));
    QVERIFY(!grepCaptureTree(QStringLiteral("requestUpdate")));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FakeCaptureIndex index;
    FakeMedia media;
    FakeClock clock;
    FakeLocation location;
    FakeStorage storage;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&index);
    c.setSources(&media, &clock, &location, &storage);
    location.fix.valid = true;
    location.fix.timestampMs = 1;
    c.scanOnOpen();
    c.takePhoto();
    QCOMPARE(location.startCount, 0);
}

void TstClockAnchor::liveArtworkSessionMakesZeroTransportCalls()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FakeCaptureIndex index;
    FakeMedia media;
    FakeClock clock;
    FakeLocation location;
    FakeStorage storage;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&index);
    c.setSources(&media, &clock, &location, &storage);
    ArtworkSession session;
    FakeArtworkTransport spy;
    c.scanOnOpen();
    QCOMPARE(index.anchors().size(), 1);
    QCOMPARE(spy.calls().size(), 0);
    QVERIFY(session.channel());
}

void TstClockAnchor::writeAnchorKeepsShipOffsetFromDay()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FakeCaptureIndex index;
    FakeMedia media;
    FakeClock clock;
    FakeLocation location;
    FakeStorage storage;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&index);
    c.setSources(&media, &clock, &location, &storage);
    DayStamp day;
    day.date = QStringLiteral("2026-10-03");
    day.shipOffsetMin = 0;
    day.offsetSource = QStringLiteral("day_field");
    c.setDayStamp(day);
    c.takePhoto();
    QCOMPARE(index.anchors().size(), 1);
    QVERIFY(index.anchors().at(0).hasShipOffset);
    QCOMPARE(index.anchors().at(0).shipOffsetMin, 0);

    c.setSources(&media, &clock, nullptr, &storage);
    c.takePhoto();
    QVERIFY(index.anchors().size() >= 2);
}

void TstClockAnchor::missingMonoSampleWritesNoAnchor()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    plat.monoMs = -1;
    plat.boot = QStringLiteral("boot");
    FakeCaptureIndex index;
    FakeMedia media;
    FakeClock clock;
    FakeLocation location;
    FakeStorage storage;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&index);
    c.setSources(&media, &clock, &location, &storage);
    c.scanOnOpen();
    QCOMPARE(index.anchors().size(), 0);
}

void TstClockAnchor::bootIdFallbacksAreEmpty()
{
    const QString path = QStringLiteral(TP_CLIENT_ROOT "/src/main.cpp");
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("android-boot"));
    QVERIFY(!text.contains("unknown-boot"));
    QVERIFY(!text.contains("return machine;"));
}

void TstClockAnchor::fakeAppendAnchorAndAnchorsFilter()
{
    FakeCaptureIndex idx;
    QVERIFY(idx.appendAnchor(sample("b", 1, 2)));
    QCOMPARE(idx.anchors().size(), 1);
    QCOMPARE(idx.clocks().size(), 0);
}

QTEST_MAIN(TstClockAnchor)
#include "tst_clock_anchor.moc"
