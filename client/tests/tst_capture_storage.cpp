// Brief 15 PR 5. CaptureStorage K24: 50 MiB floor, video budget, 80% warn.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "capture/CaptureStorage.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

const qint64 kFiftyMiB = 50LL * 1024 * 1024;
const qint64 kTwoHundredMiB = 200LL * 1024 * 1024;
const qint64 kSmoothBudget = 360000000;
const qint64 kStandardBudget = 202500000;

} // namespace

class TstCaptureStorage : public QObject
{
    Q_OBJECT

private slots:
    void freeBelow50MiBRefusesAnyWrite();
    void freeAtLeast50MiBAcceptsPhotoVoice();
    void videoSmoothRefusesBelowBudgetPlusHeadroom();
    void videoStandardUsesNineMbpsBudget();
    void warnAtEightyPercentWithoutRefusing();
    void belowEightyPercentDoesNotWarn();
    void injectedUsedFreeNotLiveDisk();
    void productionWiresCaptureStorageOnClient();
    void emptyRootAndMissingVolume();
    void fileLargerThanFreeRefuses();
};

void TstCaptureStorage::freeBelow50MiBRefusesAnyWrite()
{
    CaptureStorage store;
    store.setUsedFree(1000, kFiftyMiB - 1);
    QVERIFY(!store.canAccept(1));
    QVERIFY(!store.canAccept(100));
    QVERIFY(!store.canAcceptVideo(QStringLiteral("smooth")));
    QVERIFY(!store.canAcceptVideo(QStringLiteral("standard")));
}

void TstCaptureStorage::freeAtLeast50MiBAcceptsPhotoVoice()
{
    CaptureStorage store;
    store.setUsedFree(1000, kFiftyMiB);
    QVERIFY(store.canAccept(1));
    QVERIFY(store.canAccept(50));
    store.setUsedFree(1000, kFiftyMiB + 1);
    QVERIFY(store.canAccept(1));
}

void TstCaptureStorage::videoSmoothRefusesBelowBudgetPlusHeadroom()
{
    CaptureStorage store;
    const qint64 need = kSmoothBudget + kTwoHundredMiB;
    store.setUsedFree(1000, need - 1);
    QVERIFY(store.canAccept(1));
    QVERIFY(!store.canAcceptVideo(QStringLiteral("smooth")));
    store.setUsedFree(1000, need);
    QVERIFY(store.canAcceptVideo(QStringLiteral("smooth")));
    store.setUsedFree(1000, need + 1);
    QVERIFY(store.canAcceptVideo(QStringLiteral("smooth")));
}

void TstCaptureStorage::videoStandardUsesNineMbpsBudget()
{
    CaptureStorage store;
    const qint64 standardNeed = kStandardBudget + kTwoHundredMiB;
    const qint64 smoothNeed = kSmoothBudget + kTwoHundredMiB;
    store.setUsedFree(1000, standardNeed);
    QVERIFY(store.canAcceptVideo(QStringLiteral("standard")));
    QVERIFY(!store.canAcceptVideo(QStringLiteral("smooth")));
    store.setUsedFree(1000, standardNeed - 1);
    QVERIFY(!store.canAcceptVideo(QStringLiteral("standard")));
    store.setUsedFree(1000, smoothNeed);
    QVERIFY(store.canAcceptVideo(QStringLiteral("standard")));
    QVERIFY(store.canAcceptVideo(QStringLiteral("smooth")));
}

void TstCaptureStorage::warnAtEightyPercentWithoutRefusing()
{
    CaptureStorage store;
    const qint64 need = kSmoothBudget + kTwoHundredMiB;
    store.setUsedFree(need * 4, need);
    QVERIFY(store.shouldWarn());
    QVERIFY(store.canAccept(1));
    QVERIFY(store.canAcceptVideo(QStringLiteral("smooth")));
}

void TstCaptureStorage::belowEightyPercentDoesNotWarn()
{
    CaptureStorage store;
    store.setUsedFree(79 * kFiftyMiB, 21 * kFiftyMiB);
    QVERIFY(!store.shouldWarn());
    QVERIFY(store.canAccept(1));
    store.setUsedFree(0, kFiftyMiB);
    QVERIFY(!store.shouldWarn());
    store.setUsedFree(0, 0);
    QVERIFY(!store.shouldWarn());
}

void TstCaptureStorage::injectedUsedFreeNotLiveDisk()
{
    CaptureStorage store;
    store.setRoot(QDir::tempPath());
    store.setUsedFree(4, 1);
    QVERIFY(!store.canAccept(1));
    QVERIFY(store.shouldWarn());
    store.setUsedFree(0, kFiftyMiB);
    QVERIFY(store.canAccept(1));
    QVERIFY(!store.shouldWarn());
    (void)store.canAcceptVideo(QStringLiteral("smooth"));

    CaptureStorage live;
    live.setRoot(QDir::tempPath());
    (void)live.canAccept(1);
    (void)live.canAcceptVideo(QStringLiteral("standard"));
    (void)live.shouldWarn();
}

void TstCaptureStorage::emptyRootAndMissingVolume()
{
    CaptureStorage emptyRoot;
    (void)emptyRoot.canAccept(1);
    (void)emptyRoot.canAcceptVideo(QStringLiteral("smooth"));
    (void)emptyRoot.shouldWarn();
    CaptureStorage missing;
    missing.setRoot(QStringLiteral("Z:/tp-pr5-no-such-volume"));
    (void)missing.canAccept(1);
    (void)missing.canAcceptVideo(QStringLiteral("standard"));
    (void)missing.shouldWarn();
}

void TstCaptureStorage::fileLargerThanFreeRefuses()
{
    CaptureStorage store;
    store.setUsedFree(1000, kFiftyMiB);
    QVERIFY(store.canAccept(kFiftyMiB));
    QVERIFY(!store.canAccept(kFiftyMiB + 1));
}

void TstCaptureStorage::productionWiresCaptureStorageOnClient()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureController.cpp"));
    QVERIFY2(client.contains("capture/CaptureStorage.cpp"),
             "CaptureStorage.cpp belongs on TripPlannerClient");
    QVERIFY2(!client.contains("QtMediaSource.cpp"),
             "QtMediaSource.cpp stays off Client");
    QVERIFY2(ctrl.contains("CaptureStorage"),
             "wireProduction uses CaptureStorage");
    QVERIFY2(!ctrl.contains("FakeMediaSource"),
             "wireProduction plants no FakeMediaSource");
    QVERIFY2(!ctrl.contains("FakeLocationSource"),
             "wireProduction plants no FakeLocationSource");
}

QTEST_MAIN(TstCaptureStorage)
#include "tst_capture_storage.moc"
