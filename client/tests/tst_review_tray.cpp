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
    void trayRowsArePictureWeekdayAndBack();
    void trayHasNoDayChoiceChrome();
    void trayPaintsNoHeaderTileSplit();
    void chooseDayWithIsoStampsTheOffer();
    void useForNextWithEmptyDayLeavesNeedsDay();
    void useForNextIsOffTheTray();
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
    // Step 8: the tray is flat - one row per offer, no day headers.
    QCOMPARE(vm.tray()->rowCount(), 1);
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

    // Finding 10: the tray rows are the picture, a US weekday, and Back - the
    // confidence word and its reason line never surface on the tray.
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(!qml.contains("confidenceWord") && !qml.contains("reasonLine"),
             "the tray must not paint the confidence word or the reason line");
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
    QVERIFY2(!frameQml.contains("Memories.pendingCount > 0"),
             "the Memories tab must not open the review tray over the photos");
    QVERIFY2(!frameQml.contains("import TripPlanner.Memories"),
             "the shell must not import Memories on the first frame");
    QFile host(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/MemoriesHost.qml"));
    QVERIFY(host.open(QIODevice::ReadOnly));
    QVERIFY2(host.readAll().contains("Memories.closeTray()"),
             "leaving Memories closes the review tray");
    QVERIFY2(frameQml.contains("parent: todayScreen.bannerSlot"),
             "the banner must live in Today's slot, not as an overlay sibling");
}

void TstReviewTray::trayPaintsTheGateItIsGiven()
{
    // The tray row used to read shareDayEnabled and shareDayBlockedLine, and
    // both used to be declared CONSTANT while one of them was a literal false.
    // A property that changes and says it never does is a defect QML cannot
    // report, so the declaration is still pinned here.
    QFile header(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/memories/MemoriesViewModel.h"));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY2(text.contains("bool shareDayEnabled READ shareDayEnabled NOTIFY screeningChanged"),
             "shareDayEnabled must notify: it changes when the service arrives");
    QVERIFY2(text.contains("QString shareDayBlockedLine READ shareDayBlockedLine "
                           "NOTIFY screeningChanged"),
             "shareDayBlockedLine must notify: it empties when the gate opens");

    // Finding 10: the tray is the picture, a weekday, and Back. It paints no
    // share gate at all - "Screening is not ready." is banned here, and the
    // share control lives on the Memories list day headers (pinned by
    // tst_memories_review::memoriesPageRoutesCaptureThroughSingleton).
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(!qml.contains("Memories.shareDay("),
             "the tray must not open the gallery; share lives on the Memories list");
    QVERIFY2(!qml.contains("shareDayBlockedLine"),
             "the tray must not say Screening is not ready.");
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

void TstReviewTray::trayRowsArePictureWeekdayAndBack()
{
    // Finding 10 / step 8. Each tray row is the picture, a US weekday, and
    // Back - nothing else. The picture is the scan's chip replica carried on
    // the row's source role; the weekday is the ViewModel's US day heading;
    // Back closes the tray.
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(qml.contains("objectName: \"reviewTrayPicture\""),
             "the row must paint a named picture control");
    const int pictureAt = qml.indexOf("objectName: \"reviewTrayPicture\"");
    const int pictureBlockEnd = qml.indexOf('}', pictureAt);
    QVERIFY(pictureBlockEnd > pictureAt);
    QVERIFY2(qml.mid(pictureAt, pictureBlockEnd - pictureAt).contains("row.source"),
             "the picture must paint the row's source role, not a file path");
    QVERIFY2(qml.contains("Image"), "the picture is an Image");
    QVERIFY2(qml.contains("text: Memories.dayHeading(row.dayDate)"),
             "the row's weekday is the ViewModel's US day heading");
    QVERIFY2(qml.contains("text: Memories.backLabel"),
             "the row's way out says Back");
    QVERIFY2(qml.contains("Memories.closeTray()"),
             "Back must close the tray");
}

void TstReviewTray::trayHasNoDayChoiceChrome()
{
    // Step 8 removed the day-choice chrome from the tray: no chips, no
    // preselect checkbox, no Approve day. Day choice still works at the
    // ViewModel (chooseDayWithIsoStampsTheOffer); the library day headers keep
    // share (pinned by tst_memories_review).
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(!qml.contains("Memories.chooseDay("),
             "the tray must not choose a day");
    QVERIFY2(!qml.contains("Memories.approveDay("),
             "the tray must not approve a day");
    QVERIFY2(!qml.contains("row.preselected"),
             "the tray must not paint a preselect checkbox");
    QVERIFY2(!qml.contains("row.dayChips") && !qml.contains("row.plainDays"),
             "the tray must not paint day chips");
    QVERIFY2(!qml.contains("groupExtraLine"),
             "the tray must not paint group extra lines");
    QVERIFY2(!qml.contains("togglePreselect"),
             "the tray must not toggle preselect");
}

void TstReviewTray::trayPaintsNoHeaderTileSplit()
{
    // Step 8: the tray is flat - one row per offer, no header/tile split, and
    // no day choice anywhere in the tray QML. chooseDay still stamps at the
    // ViewModel and must not stamp "Needs a day" (the VM half of the old pin).
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(!qml.contains("row.isHeader"),
             "the tray is flat; it must not split header and tile rows");
    QVERIFY2(!qml.contains("Memories.chooseDay("),
             "the tray cannot name an offer to stamp a day on");

    ScanOffer offer;
    offer.key = QStringLiteral("k1");
    offer.bind.needsDay = true;
    MemoriesViewModel vm(nullptr);
    vm.setOffers({offer});
    vm.chooseDay(QStringLiteral(""), QStringLiteral("Needs a day"));
    vm.chooseDay(QStringLiteral(""), QStringLiteral("2026-10-01"));
    vm.chooseDay(QStringLiteral("k1"), QStringLiteral("Needs a day"));
    QAbstractItemModel *model = vm.tray();
    bool stillNeeds = false;
    QString stamped;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QModelIndex idx = model->index(i, 0);
        if (model->data(idx, MemoryListModel::IsHeaderRole).toBool())
            continue;
        if (model->data(idx, MemoryListModel::IdRole).toString() != QLatin1String("k1"))
            continue;
        stillNeeds = model->data(idx, MemoryListModel::NeedsDayRole).toBool();
        stamped = model->data(idx, MemoryListModel::DayDateRole).toString();
    }
    QVERIFY2(stillNeeds, "chooseDay must not stamp Needs a day onto an offer");
    QVERIFY(stamped != QStringLiteral("Needs a day"));
}

void TstReviewTray::chooseDayWithIsoStampsTheOffer()
{
    ScanOffer offer;
    offer.key = QStringLiteral("k1");
    offer.bind.needsDay = true;
    ShortlistChip chip;
    chip.dayDate = QStringLiteral("2026-10-01");
    offer.shortlist.chips.append(chip);
    MemoriesViewModel vm(nullptr);
    vm.setOffers({offer});
    vm.chooseDay(QStringLiteral("k1"), QStringLiteral("2026-10-01"));
    QAbstractItemModel *model = vm.tray();
    bool stillNeeds = true;
    QString stamped;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QModelIndex idx = model->index(i, 0);
        if (model->data(idx, MemoryListModel::IsHeaderRole).toBool())
            continue;
        if (model->data(idx, MemoryListModel::IdRole).toString() != QLatin1String("k1"))
            continue;
        stillNeeds = model->data(idx, MemoryListModel::NeedsDayRole).toBool();
        stamped = model->data(idx, MemoryListModel::DayDateRole).toString();
    }
    QVERIFY(!stillNeeds);
    QCOMPARE(stamped, QStringLiteral("2026-10-01"));
}

void TstReviewTray::useForNextWithEmptyDayLeavesNeedsDay()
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
    vm.useForNext(QStringLiteral("k0"), QString());
    int stillNeeds = 0;
    int datedEmpty = 0;
    for (int i = 0; i < vm.tray()->rowCount(); ++i) {
        const QModelIndex idx = vm.tray()->index(i, 0);
        if (vm.tray()->data(idx, MemoryListModel::IsHeaderRole).toBool())
            continue;
        if (vm.tray()->data(idx, MemoryListModel::NeedsDayRole).toBool())
            ++stillNeeds;
        else if (vm.tray()->data(idx, MemoryListModel::DayDateRole).toString().isEmpty())
            ++datedEmpty;
    }
    QCOMPARE(stillNeeds, 10);
    QCOMPARE(datedEmpty, 0);
}

void TstReviewTray::useForNextIsOffTheTray()
{
    // Finding 10: "Use for the next 7 items" is gone from the tray rows. The
    // control is not hidden-until-dated any more; it is not on the tray at
    // all. The ViewModel keeps useForNext (pinned at the VM level), but the
    // tray paints none of it.
    QFile tray(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/qml/components/ReviewTray.qml"));
    QVERIFY(tray.open(QIODevice::ReadOnly));
    const QByteArray qml = tray.readAll();
    QVERIFY2(!qml.contains("Memories.useForNextLabel"),
             "the tray must not paint the Use for the next 7 items label");
    QVERIFY2(!qml.contains("useForNext("),
             "the tray must not call useForNext");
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
