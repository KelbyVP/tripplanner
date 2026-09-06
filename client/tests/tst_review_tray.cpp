#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QFile>

#include "capture/LibraryScanner.h"
#include "fake/FakeScreenBackend.h"
#include "memories/MemoriesViewModel.h"
#include "screening/ScreeningService.h"

class TstReviewTray : public QObject
{
    Q_OBJECT

private slots:
    void emptyTrayWhenNoOffers();
    void preselectsSingleton();
    void cannotTellHasZeroChips();
    void useForNextAppliesSeven();
    void shareDayDisabled();
    void shareDayEnabledOpensTheGallery();
    void trayPaintsTheGateItIsGiven();
    void bannerAndMemoriesTabOpenTheTray();
};

void TstReviewTray::emptyTrayWhenNoOffers()
{
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.pendingCount(), 0);
    QVERIFY(vm.pendingBadge().isEmpty());
    QCOMPARE(vm.tray()->rowCount(), 0);
    QVERIFY(!vm.bannerVisible());
}

void TstReviewTray::preselectsSingleton()
{
    ScanOffer offer;
    offer.key = QStringLiteral("k1");
    offer.bind.dayDate = QStringLiteral("2026-10-01");
    offer.group.ids = QStringList{QStringLiteral("k1")};
    MemoriesViewModel vm(nullptr);
    vm.setOffers({offer});
    QVERIFY(vm.pendingCount() == 1);
    QCOMPARE(vm.pendingBadge(), QStringLiteral("1"));
    QVERIFY(vm.tray()->rowCount() >= 2);
}

void TstReviewTray::cannotTellHasZeroChips()
{
    ScanOffer offer;
    offer.key = QStringLiteral("k1");
    offer.bind.needsDay = true;
    offer.shortlist.confidenceWord = QStringLiteral("Cannot tell");
    ShortlistChip chip;
    chip.dayDate = QStringLiteral("2026-10-01");
    offer.shortlist.chips.append(chip);
    MemoriesViewModel vm(nullptr);
    vm.setOffers({offer});
    vm.select(QStringLiteral("k1"));
    QCOMPARE(vm.confidenceWord(), QStringLiteral("Cannot tell"));
    QVERIFY(vm.dayChips().isEmpty());
}

void TstReviewTray::useForNextAppliesSeven()
{
    QVector<ScanOffer> offers;
    for (int i = 0; i < 10; ++i) {
        ScanOffer offer;
        offer.key = QStringLiteral("k%1").arg(i);
        offer.bind.needsDay = true;
        offers.append(offer);
    }
    MemoriesViewModel vm(nullptr);
    vm.setOffers(offers);
    vm.useForNext(QStringLiteral("k0"), QStringLiteral("2026-10-04"));
    int dated = 0;
    for (int i = 0; i < vm.tray()->rowCount(); ++i) {
        const QVariant needs =
            vm.tray()->data(vm.tray()->index(i, 0), MemoryListModel::NeedsDayRole);
        if (needs.isValid() && !needs.toBool()
            && !vm.tray()->data(vm.tray()->index(i, 0), MemoryListModel::IsHeaderRole).toBool())
            ++dated;
    }
    QCOMPARE(dated, 7);
}

void TstReviewTray::shareDayDisabled()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.shareDayEnabled());
    vm.shareDay(QStringLiteral("2026-10-01"));
    QVERIFY(!vm.shareDayEnabled());
}

void TstReviewTray::shareDayEnabledOpensTheGallery()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    ScreeningService service(backend);
    MemoriesViewModel vm(nullptr);
    vm.setScreening(&service);
    QSignalSpy spy(&vm, &MemoriesViewModel::shareDayRequested);
    QVERIFY(vm.shareDayEnabled());
    vm.shareDay(QStringLiteral("2026-10-02"));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toString(), QStringLiteral("2026-10-02"));
}

void TstReviewTray::bannerAndMemoriesTabOpenTheTray()
{
    QFile banner(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/app/qml/components/ReviewBanner.qml"));
    QVERIFY(banner.open(QIODevice::ReadOnly));
    const QByteArray bannerQml = banner.readAll();
    QVERIFY2(bannerQml.contains("Memories.openTray()"),
             "the banner tap must open the tray");
    QVERIFY2(!bannerQml.contains("dismissBanner()"),
             "the banner tap must not dismiss the tray it exists to open");

    QFile frame(QStringLiteral(TP_REPO_ROOT)
                + QStringLiteral("/app/qml/AppFrame.qml"));
    QVERIFY(frame.open(QIODevice::ReadOnly));
    const QByteArray frameQml = frame.readAll();
    QVERIFY2(frameQml.contains("Memories.pendingCount > 0"),
             "the Memories tab must ask pendingCount before opening the tray");
    QVERIFY2(frameQml.contains("Memories.openTray()"),
             "the Memories tab must open the tray when the count is pending");
}

void TstReviewTray::trayPaintsTheGateItIsGiven()
{
    // The tray row reads shareDayEnabled and shareDayBlockedLine, and both used
    // to be declared CONSTANT while one of them was a literal false. A property
    // that changes and says it never does is a defect QML cannot report, so the
    // declaration is pinned here.
    QFile header(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/memories/MemoriesViewModel.h"));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY2(text.contains("bool shareDayEnabled READ shareDayEnabled NOTIFY screeningChanged"),
             "shareDayEnabled must notify: it changes when the service arrives");
    QVERIFY2(text.contains("QString shareDayBlockedLine READ shareDayBlockedLine "
                           "NOTIFY screeningChanged"),
             "shareDayBlockedLine must notify: it empties when the gate opens");

    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(qml.contains("Memories.shareDay(row.dayDate)"),
             "the tray control must call shareDay, not open a page itself");
}

QTEST_MAIN(TstReviewTray)
#include "tst_review_tray.moc"
