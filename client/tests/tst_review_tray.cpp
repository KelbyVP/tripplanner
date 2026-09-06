#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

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
    void dayChipsIsAModelRole();
    void needsDayHeaderChoosesADay();
    void singletonListViewsCarryObjectName();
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
    QVERIFY2(bannerQml.contains("objectName: \"reviewBannerTap\""),
             "the tap that opens the tray must be a named control");
    QVERIFY2(bannerQml.contains("objectName: \"reviewBannerDismiss\""),
             "a separate dismiss control must exist");
    QVERIFY2(bannerQml.contains("Memories.dismissBanner()"),
             "the dismiss control must call dismissBanner");
    const int tapAt = bannerQml.indexOf("objectName: \"reviewBannerTap\"");
    const int dismissAt = bannerQml.indexOf("objectName: \"reviewBannerDismiss\"");
    QVERIFY(tapAt >= 0);
    QVERIFY(dismissAt >= 0);
    const int tapBlockEnd = bannerQml.indexOf('}', tapAt);
    QVERIFY(tapBlockEnd > tapAt);
    QVERIFY2(!bannerQml.mid(tapAt, tapBlockEnd - tapAt).contains("dismissBanner()"),
             "the banner tap must not dismiss the tray it exists to open");

    QFile frame(QStringLiteral(TP_REPO_ROOT)
                + QStringLiteral("/app/qml/AppFrame.qml"));
    QVERIFY(frame.open(QIODevice::ReadOnly));
    const QByteArray frameQml = frame.readAll();
    QVERIFY2(frameQml.contains("Memories.pendingCount > 0"),
             "the Memories tab must ask pendingCount before opening the tray");
    QVERIFY2(frameQml.contains("Memories.openTray()"),
             "the Memories tab must open the tray when the count is pending");
    QVERIFY2(frameQml.contains("parent: todayScreen.bannerSlot"),
             "the banner must live in Today's slot, not as an overlay sibling");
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

void TstReviewTray::dayChipsIsAModelRole()
{
    ScanOffer offer;
    offer.key = QStringLiteral("k1");
    offer.bind.needsDay = true;
    offer.shortlist.confidenceWord = QStringLiteral("Probably");
    ShortlistChip chip;
    chip.dayDate = QStringLiteral("2026-10-01");
    offer.shortlist.chips.append(chip);
    offer.shortlist.plainDays = QStringList{QStringLiteral("2026-10-02")};
    MemoriesViewModel vm(nullptr);
    vm.setOffers({offer});
    QAbstractItemModel *tray = vm.tray();
    QVERIFY(tray);
    const QHash<int, QByteArray> names = tray->roleNames();
    QVERIFY2(names.values().contains("dayChips"),
             "dayChips must be a model role so the tray can paint chips");
    QVERIFY2(names.values().contains("plainDays"),
             "plainDays must be a model role when chips are empty");
    bool sawItem = false;
    for (int i = 0; i < tray->rowCount(); ++i) {
        const QModelIndex idx = tray->index(i, 0);
        if (tray->data(idx, MemoryListModel::IsHeaderRole).toBool())
            continue;
        sawItem = true;
        QCOMPARE(tray->data(idx, names.key("dayChips")).toStringList(),
                 QStringList{QStringLiteral("2026-10-01")});
        QCOMPARE(tray->data(idx, names.key("plainDays")).toStringList(),
                 QStringList{QStringLiteral("2026-10-02")});
    }
    QVERIFY(sawItem);
}

void TstReviewTray::needsDayHeaderChoosesADay()
{
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(qml.contains("Memories.chooseDayLabel"),
             "Needs-a-day header must bind Choose-a-day, not a QML literal");
    QVERIFY2(qml.contains("Memories.chooseDay("),
             "the Choose-a-day control must call chooseDay");
    QVERIFY2(qml.contains("row.dayChips"),
             "Needs-a-day tiles must paint the dayChips role");
    QVERIFY2(qml.contains("row.preselected"),
             "the checkbox must bind the preselected role");
    QVERIFY2(qml.contains("!row.needsDay"),
             "Approve/Share must not paint on the Needs-a-day header");
    QVERIFY2(qml.contains("Memories.approveDay(row.dayDate)"),
             "dated headers still approve");
}

void TstReviewTray::singletonListViewsCarryObjectName()
{
    const QStringList roots = {
        QStringLiteral("/app/qml"),
        QStringLiteral("/client/qml"),
        QStringLiteral("/features/today/qml"),
        QStringLiteral("/features/leave-by/qml"),
    };
    QStringList offenders;
    const QRegularExpression modelRe(
            QStringLiteral("model:\\s*[A-Z][A-Za-z0-9_]*\\.[A-Za-z_][A-Za-z0-9_]*"));
    for (const QString &rel : roots) {
        QDir dir(QStringLiteral(TP_REPO_ROOT) + rel);
        const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.qml")}, QDir::Files);
        for (const QFileInfo &fi : files) {
            QFile f(fi.absoluteFilePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(f.readAll());
            int from = 0;
            while (true) {
                const int viewAt = text.indexOf(QStringLiteral("ListView"), from);
                if (viewAt < 0)
                    break;
                const int brace = text.indexOf(QLatin1Char('{'), viewAt);
                if (brace < 0)
                    break;
                int depth = 0;
                int end = brace;
                for (; end < text.size(); ++end) {
                    if (text.at(end) == QLatin1Char('{'))
                        ++depth;
                    else if (text.at(end) == QLatin1Char('}')) {
                        --depth;
                        if (depth == 0)
                            break;
                    }
                }
                const QString block = text.mid(brace, end - brace + 1);
                from = end + 1;
                if (!modelRe.match(block).hasMatch())
                    continue;
                if (block.contains(QStringLiteral("objectName:")))
                    continue;
                offenders.append(fi.fileName());
            }
        }
    }
    QVERIFY2(offenders.isEmpty(),
             qPrintable(QStringLiteral("ListView model: Singleton.x without objectName: ")
                        + offenders.join(QLatin1Char(' '))));
}

QTEST_MAIN(TstReviewTray)
#include "tst_review_tray.moc"
