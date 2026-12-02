// PR 5 D2. ScanSession owns library scan, ranking, and approve(key).
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QColor>
#include <QDir>
#include <QHash>
#include <QFile>
#include <QImage>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QTimeZone>

#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/ScanSession.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeLibraryScanner.h"
#include "fake/FakePlatformServices.h"
#include "support/RepoBytes.h"
#include "support/LibraryFixture.h"

namespace {

using tptest::photoItem;
using tptest::utc;
using tptest::appendNeedsDayVideos;
using tptest::binderTrip;
inline TripWindow trip() { return binderTrip(); }

using tptest::readRepo;

QByteArray jpegFill(const QColor &color, int w, int h, const QByteArray &salt = {})
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(color);
    if (!salt.isEmpty())
        img.setPixel(0, 0, uint(qHash(salt)));
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);
    return bytes;
}

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeClockSource clock;
    FakeStorageSource storage;
    FakeLibraryScanner scanner;
    ScanState state;
    ScanSession scan{nullptr};

    Harness()
        : state(QDir(tmp.path()).filePath(QStringLiteral("captures")))
    {
        const QString root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        index.root = root;
        scan.setScanner(&scanner);
        scan.setScanState(&state);
        scan.setIndex(&index);
        scan.setMediaRoot(root);
        scan.setPlatform(&platform);
        scan.setStorage(&storage);
        scan.setClock(&clock);
        scan.setTripWindow(trip());
    }
};

} // namespace

class TstScanSession : public QObject
{
    Q_OBJECT

private slots:
    void qmlSingletonNamedScan();
    void libraryScanIsAMember();
    void openRanksShortlistOnEveryNeedsDayOffer();
    void approveImportsByKey();
    void openWithoutScannerStillWritesNothing();
    void createReturnsIdleSingleton();
    void createWiresTheQmlScanSingleton();
};

void TstScanSession::qmlSingletonNamedScan()
{
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/ScanSession.h"));
    QVERIFY2(hdr.contains("QML_NAMED_ELEMENT(Scan)"), "Scan is the QML name");
    QVERIFY2(hdr.contains("QML_SINGLETON"), "Scan is a QML singleton");
    QVERIFY2(hdr.contains("offers()"), "Scan.offers()");
    QVERIFY2(hdr.contains("open()"), "Scan.open()");
    QVERIFY2(hdr.contains("approve("), "Scan.approve(key)");
    QVERIFY2(!readRepo(QStringLiteral("client/capture/CaptureController.h"))
                  .contains("shortlistChips"),
             "Capture has no shortlistChips");
}

void TstScanSession::libraryScanIsAMember()
{
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/ScanSession.h"));
    QVERIFY2(hdr.contains("LibraryScan m_scan"), "LibraryScan is a member of ScanSession");
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/ScanSession.cpp"));
    QVERIFY2(cpp.contains("rankNeedsDay"), "ScanSession owns rankNeedsDay");
    QVERIFY2(cpp.contains("offerToNeedsItem"), "ScanSession owns offerToNeedsItem");
    QVERIFY2(cpp.contains("gpsSessionWallMs"), "live scan keeps GPS UTC distinct from wall");
    QVERIFY2(cpp.contains("void ScanSession::rankScanOffers")
                 || cpp.contains("rankScanOffers("),
             "ScanSession owns rankScanOffers");
}

void TstScanSession::openRanksShortlistOnEveryNeedsDayOffer()
{
    Harness h;
    h.scanner.live = LibraryAccess::Full;
    appendNeedsDayVideos(h.scanner.all,
                         jpegFill(Qt::red, 16, 16, "v4a"),
                         jpegFill(Qt::blue, 16, 16, "v4b"),
                         utc(9, 28).toMSecsSinceEpoch(),
                         utc(10, 8).toMSecsSinceEpoch());
    h.scan.open();
    int needs = 0;
    for (const ScanOffer &o : h.scan.offers()) {
        if (!o.bind.needsDay)
            continue;
        QVERIFY(!o.shortlist.rung.isEmpty());
        ++needs;
    }
    QCOMPARE(needs, 2);
}

void TstScanSession::approveImportsByKey()
{
    Harness h;
    h.scanner.live = LibraryAccess::Full;
    h.scanner.all.append(
        photoItem(QStringLiteral("p"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "p")));
    h.scan.open();
    QCOMPARE(h.scan.offers().size(), 1);
    QCOMPARE(h.scan.approve(QStringLiteral("p")).added, 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).importRoute, QStringLiteral("scan"));
}

void TstScanSession::openWithoutScannerStillWritesNothing()
{
    ScanSession bare{nullptr};
    bare.open();
    QCOMPARE(bare.offers().size(), 0);
    QCOMPARE(bare.approve(QStringLiteral("missing")).added, 0);
}

void TstScanSession::createReturnsIdleSingleton()
{
    QQmlEngine engine;
    ScanSession *created = ScanSession::create(&engine, nullptr);
    QVERIFY(created);
    QCOMPARE(created, ScanSession::instance());
    QCOMPARE(ScanSession::create(&engine, nullptr), created);
    QCOMPARE(created->offers().size(), 0);
}

void TstScanSession::createWiresTheQmlScanSingleton()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    QVERIFY(cap);
    QCOMPARE(cap, CaptureController::instance());

    const QByteArray hdr = readRepo(QStringLiteral("client/capture/CaptureController.h"));
    QVERIFY2(!hdr.contains("ScanSession m_scan;"),
             "Capture must not own a second ScanSession value");
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/CaptureController.cpp"));
    QVERIFY2(cpp.contains("ScanSession::instance()"),
             "production Capture must use ScanSession::instance()");

    FakeLibraryScanner scanner;
    scanner.live = LibraryAccess::Full;
    scanner.all.append(
        photoItem(QStringLiteral("p"), 3, utc(9, 28), jpegFill(Qt::red, 16, 16, "p")));
    ScanState state(QDir(tmp.path()).filePath(QStringLiteral("captures")));
    cap->setScanner(&scanner);
    cap->setScanState(&state);
    cap->setTripWindow(trip());
    cap->scanOnOpen();

    ScanSession *scan = ScanSession::instance();
    QCOMPARE(scan->offers().size(), cap->rankedOffers().size());
    QVERIFY(scan->offers().size() >= 1);
    QCOMPARE(scan->offers().at(0).key, cap->rankedOffers().at(0).key);
    scan->open();
    QCOMPARE(scan->offers().size(), cap->rankedOffers().size());
    CaptureController::setProductionRootForTest(QString());
}

QTEST_MAIN(TstScanSession)
#include "tst_scan_session.moc"
