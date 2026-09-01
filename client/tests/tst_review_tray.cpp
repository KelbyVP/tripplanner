#include "TpNoModalDialogs.h"

#include <QtTest>

#include "capture/LibraryScanner.h"
#include "memories/MemoriesViewModel.h"

class TstReviewTray : public QObject
{
    Q_OBJECT

private slots:
    void emptyTrayWhenNoOffers();
    void preselectsSingleton();
    void cannotTellHasZeroChips();
    void useForNextAppliesSeven();
    void shareDayDisabled();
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

QTEST_MAIN(TstReviewTray)
#include "tst_review_tray.moc"
