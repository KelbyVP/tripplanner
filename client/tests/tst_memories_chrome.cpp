#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QLocale>
#include <QFile>
#include <QRegularExpression>

#include "fake/FakeCaptureIndex.h"
#include "fake/FakeTripRepository.h"
#include "memories/MemoriesViewModel.h"
#include "memories/VoyageStatsService.h"

class TstMemoriesChrome : public QObject
{
    Q_OBJECT

private slots:
    void emptyLineIsTwoWords();
    void noPercentageStrings();
    void voyageStatsHiddenWithoutRepository();
    void voyageStatsHiddenWithEmptyDays();
    void voyageStatsLinesPaintTheSeventeenDayVoyage();
    void voyageDistanceLineIsDashWhenDistanceIsZero();
    void voyageSpanLineClearsForASinglePort();
    void voyageStatsRecomputeWhenTheRepositoryChanges();
    void voyageStatsVanishWhenTheRepositoryLeaves();
    void voyageHeaderAndMetricLabels();
    void voyageStatsCardSitsAtTheTopOfTheList();
    void driveOfferControlsAreBinds();
    void memoriesScreenPaintsTheNewLayout();
    void theCanIsReachableOnAnEmptyLibraryWithANonEmptyTrash();
};

namespace {

int words(const QString &text)
{
    if (text.trimmed().isEmpty())
        return 0;
    return text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
}

DayRow makeDay(const QDate &date, const QString &kind, const QString &portName,
               const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

// The 17-day Escape itinerary VoyageStatsService is verified against
// (tst_voyage_stats.cpp): 9 port days, 6 sea days, 5 countries, >3000 nm.
QVector<DayRow> escapeDays()
{
    return {
        makeDay(QDate(2026, 9, 26), QStringLiteral("embark"), QStringLiteral("New York"), QStringLiteral("USA")),
        makeDay(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"), QString()),
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
        makeDay(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"), QStringLiteral("Canada")),
        makeDay(QDate(2026, 9, 30), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 1), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 2), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 3), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 5), QStringLiteral("sea"), QString(), QString()),
        makeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"), QStringLiteral("UK territory")),
        makeDay(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 9), QStringLiteral("port"), QStringLiteral("Melilla"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 10), QStringLiteral("port"), QStringLiteral("Ibiza"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 11), QStringLiteral("port"), QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 12), QStringLiteral("disembark"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
}

} // namespace

void TstMemoriesChrome::emptyLineIsTwoWords()
{
    MemoriesViewModel vm(nullptr);
    QCOMPARE(words(vm.emptyLine()), 2);
    QCOMPARE(words(vm.keepLabel()) + words(vm.trashAction()) + words(vm.confirmLabel()), 3);
}

void TstMemoriesChrome::noPercentageStrings()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.emptyLine().contains(QLatin1Char('%')));
    QVERIFY(!vm.bannerLine().contains(QLatin1Char('%')));
    QVERIFY(!vm.shareDayLabel().contains(QLatin1Char('%')));
    QVERIFY(!vm.confidenceWord().contains(QLatin1Char('%')));
    QVERIFY(!vm.shareDayBlockedLine().contains(QLatin1Char('%')));
}

void TstMemoriesChrome::voyageStatsHiddenWithoutRepository()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().isEmpty());
    QVERIFY(vm.voyageCountriesLine().isEmpty());
    QVERIFY(vm.voyageDurationLine().isEmpty());
    QVERIFY(vm.voyagePortSeaLine().isEmpty());
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageStatsHiddenWithEmptyDays()
{
    FakeTripRepository fake;
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(!vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().isEmpty());
    QVERIFY(vm.voyageCountriesLine().isEmpty());
    QVERIFY(vm.voyageDurationLine().isEmpty());
    QVERIFY(vm.voyagePortSeaLine().isEmpty());
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageStatsLinesPaintTheSeventeenDayVoyage()
{
    QVector<DayRow> days = escapeDays();
    FakeTripRepository fake;
    fake.setDayRows(days);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    QVERIFY(vm.voyageStatsAvailable());
    VoyageStatsService service;
    const VoyageStats stats = service.calculateStats(days);
    QVERIFY(stats.totalDistanceNauticalMiles > 3000);
    QCOMPARE(vm.voyageDistanceLine(),
             QStringLiteral("%1 nm").arg(QLocale().toString(stats.totalDistanceNauticalMiles)));
    QCOMPARE(vm.voyageCountriesLine(), QStringLiteral("5"));
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("17 days"));
    QCOMPARE(vm.voyagePortSeaLine(), QStringLiteral("9 ports \u00B7 6 sea"));
    QCOMPARE(vm.voyageSpanLine(), QStringLiteral("New York \u2192 Palma de Mallorca"));
}

void TstMemoriesChrome::voyageDistanceLineIsDashWhenDistanceIsZero()
{
    // One port day with no leg behind it: the trip is real (one day), so the
    // card stays, but there is no distance to claim and no east-west span.
    QVector<DayRow> days = {
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
    };
    FakeTripRepository fake;
    fake.setDayRows(days);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    QVERIFY(vm.voyageStatsAvailable());
    QCOMPARE(vm.voyageDistanceLine(), QStringLiteral("\u2014"));
    QCOMPARE(vm.voyageCountriesLine(), QStringLiteral("1"));
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("1 days"));
    QCOMPARE(vm.voyagePortSeaLine(), QStringLiteral("1 ports \u00B7 0 sea"));
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageSpanLineClearsForASinglePort()
{
    // Known coordinates twice over: the distance stays zero and the two
    // extremes are the same port, so the span names no direction.
    QVector<DayRow> days = {
        makeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
    };
    FakeTripRepository fake;
    fake.setDayRows(days);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    QVERIFY(vm.voyageStatsAvailable());
    QCOMPARE(vm.voyageDistanceLine(), QStringLiteral("\u2014"));
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageStatsRecomputeWhenTheRepositoryChanges()
{
    QVector<DayRow> oneDay = {
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
    };
    FakeTripRepository fake;
    fake.setDayRows(oneDay);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.voyageStatsAvailable());
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("1 days"));

    QSignalSpy changed(&vm, &MemoriesViewModel::voyageStatsChanged);
    fake.setDayRows(escapeDays());
    fake.emitChanged();

    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("17 days"));
    QCOMPARE(vm.voyageSpanLine(), QStringLiteral("New York \u2192 Palma de Mallorca"));
    QVERIFY(changed.count() >= 1);
}

void TstMemoriesChrome::voyageStatsVanishWhenTheRepositoryLeaves()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.voyageStatsAvailable());

    vm.setTripRepository(nullptr);
    QVERIFY(!vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().isEmpty());
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageHeaderAndMetricLabels()
{
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.voyageHeaderTitle(), QStringLiteral("Voyage Retrospective"));
    QCOMPARE(vm.metricSailedLabel(), QStringLiteral("Sailed"));
    QCOMPARE(vm.metricCountriesLabel(), QStringLiteral("Countries"));
    QCOMPARE(vm.metricDaysLabel(), QStringLiteral("Transatlantic"));
    QCOMPARE(vm.metricPortsLabel(), QStringLiteral("Calls & Sea"));
}

void TstMemoriesChrome::voyageStatsCardSitsAtTheTopOfTheList()
{
    // Brief 27 PR 3. The QML test pins the placement against the built
    // screen; this pin holds the visibility contract that the
    // repository-less QML harness cannot flip: the card answers to a live
    // voyage and a closed bin, and to nothing else — not showingEmpty. The
    // take row, the filters, the can, and the Drive offer keep their
    // memories-layout-1002 shapes; the card is a new row at the top of the
    // list Flow, declared ahead of the day-line Repeater.
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QString src = QString::fromUtf8(screen.readAll());

    const int grid = src.indexOf(QLatin1String("objectName: \"memoriesGrid\""));
    const int card = src.indexOf(QLatin1String("objectName: \"voyageStatsCard\""));
    QVERIFY2(grid > 0, "the memories list is on the screen");
    QVERIFY2(card > grid, "the voyage card is declared inside the memories list");
    const int repeater = src.indexOf(QLatin1String("Repeater {"), card);
    QVERIFY2(repeater > card,
             "the voyage card is the list's first row, above the day lines");
    const QString cardBlock = src.mid(card, repeater - card);
    QVERIFY2(cardBlock.contains(QLatin1String(
                 "Memories.voyageStatsAvailable && !Memories.trashOpen")),
             "the card is visible only for a live voyage and a closed bin");
    QVERIFY2(!cardBlock.contains(QLatin1String("showingEmpty")),
             "the card is never tied to showingEmpty");
}

void TstMemoriesChrome::driveOfferControlsAreBinds()
{
    // Product-spec 14.6. The offer's two controls are ViewModel strings, and
    // one short bind states there is no off-phone copy. Google Photos is not
    // a choice and names no string here. With no plan wired there is no
    // connected answer and no space line.
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.connectDriveLabel(), QStringLiteral("Connect Google Drive"));
    QCOMPARE(vm.notNowLabel(), QStringLiteral("Not now"));
    QVERIFY(!vm.noOffPhoneCopyLine().isEmpty());
    QVERIFY(words(vm.noOffPhoneCopyLine()) <= 6);
    QVERIFY(!vm.noOffPhoneCopyLine().contains(QLatin1Char('%')));
    QVERIFY(vm.driveSpaceLine().isEmpty());
    QVERIFY(!vm.driveConnected());
}

void TstMemoriesChrome::memoriesScreenPaintsTheNewLayout()
{
    // memories-layout-1002. The geometry itself is pinned by the QML test
    // (tst_memories_screen.qml), which runs against the empty library these
    // binds produce; these pins hold the screen source to the same shape on
    // the parts the empty library cannot instantiate - the day header line
    // and the can at its end.
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QByteArray bytes = screen.readAll();
    const QString src = QString::fromUtf8(bytes);

    // 4. The upper "Pictures live only in this app" line is gone from the
    // page, and no sentence took its place.
    QVERIFY2(!src.contains(QLatin1String("memoriesLocalOnly")),
             "the local-only line is removed from the page");

    // 5. Day headers are one line (about 32px), not a 64px band, and the can
    // is a 44px target at the end of the first day line, drawn with the
    // colour-blind-safe vermilion, opening the bin. Not the word Trash.
    QVERIFY2(src.contains(QLatin1String("row.isHeader ? 32 : row.tile")),
             "a day header is a 32px line");
    QVERIFY2(!src.contains(QLatin1String("row.isHeader ? 64")),
             "the 64px day band is gone");
    const int dayTitle = src.indexOf(QLatin1String("objectName: \"memoriesDayTitle\""));
    const int shareDay = src.indexOf(QLatin1String("objectName: \"memoriesShareDay\""));
    // Search from the day title: the empty library carries its own
    // loader-gated can (review finding 2) earlier in the source; this pin
    // holds the day-line can.
    const int can = src.indexOf(QLatin1String("objectName: \"memoriesCan\""), dayTitle);
    QVERIFY(dayTitle > 0);
    QVERIFY(shareDay > dayTitle);
    QVERIFY2(can > dayTitle && can < shareDay,
             "the can sits on the first day line, between the title and Share");
    const QString canBlock = src.mid(can, shareDay - can);
    QVERIFY2(canBlock.contains(QLatin1String("row.index === 0")),
             "the can is the first day line's control, not every day's");
    QVERIFY2(canBlock.contains(QLatin1String("width: 44"))
                 && canBlock.contains(QLatin1String("height: 44")),
             "the can is a 44px target");
    QVERIFY2(canBlock.contains(QLatin1String("Skin.binCanStroke")),
             "the can strokes the colour-blind-safe vermilion");
    QVERIFY2(canBlock.contains(QLatin1String("Memories.openTrash()")),
             "the can opens the bin");
    QVERIFY2(!canBlock.contains(QLatin1String("Memories.trashLabel")),
             "the can is the control; the word Trash paints nowhere");
    const int toggle = src.indexOf(QLatin1String("objectName: \"memoriesTrashToggle\""));
    const int back = src.indexOf(QLatin1String("objectName: \"memoriesTrashBack\""));
    QVERIFY(toggle > 0 && back > toggle);
    QVERIFY2(!src.mid(toggle, back - toggle).contains(QLatin1String("memoriesCan")),
             "the toggle holds Back only; the can lives on the day line");

    // 6. The Drive block sits in the layout under the photos, never anchored
    // to the bottom of the screen, and the list's bottom clears it. Connect is
    // full width; Not now is text, not a second navy pill.
    const int offer = src.indexOf(QLatin1String("objectName: \"memoriesDriveOffer\""));
    const int toast = src.indexOf(QLatin1String("objectName: \"memoriesCaptureToast\""));
    QVERIFY(offer > 0 && toast > offer);
    QVERIFY2(!src.mid(offer, toast - offer).contains(QLatin1String("anchors.bottom")),
             "the Drive offer is not bottom-anchored");
    const int list = src.indexOf(QLatin1String("objectName: \"memoriesList\""));
    const int trashList = src.indexOf(QLatin1String("objectName: \"memoriesTrashList\""));
    QVERIFY(list > 0 && trashList > list);
    QVERIFY2(src.mid(list, trashList - list).contains(QLatin1String("driveOffer.height")),
             "the photo list's bottom clears the Drive block");
    const int actions = src.indexOf(QLatin1String("objectName: \"memoriesDriveActions\""));
    const int notNow = src.indexOf(QLatin1String("objectName: \"memoriesNotNow\""));
    QVERIFY(actions > 0 && notNow > actions);
    const QString connectBlock = src.mid(actions, notNow - actions);
    QVERIFY2(connectBlock.contains(QLatin1String("width: parent.width")),
             "Connect Google Drive is full width");
    QVERIFY2(connectBlock.contains(QLatin1String("Skin.navy")),
             "Connect Google Drive stays the navy pill");
    const int notNowTap = src.indexOf(QLatin1String("objectName: \"memoriesNotNowTap\""));
    QVERIFY(notNowTap > notNow);
    const QString notNowBlock = src.mid(notNow, notNowTap - notNow);
    QVERIFY2(!notNowBlock.contains(QLatin1String("Rectangle")),
             "Not now is text, not a second navy pill");
    QVERIFY2(!notNowBlock.contains(QLatin1String("Skin.navy")),
             "Not now paints no navy pill");
    QVERIFY2(src.mid(notNowTap, 200).contains(QLatin1String("Memories.notNow()")),
             "Not now still calls Memories.notNow()");

    // 1/2/3. The take row is one line of three equal cells; Add photos is its
    // own full-width row with a navy border, not a navy pill.
    const int takeRow = src.indexOf(QLatin1String("objectName: \"memoriesTakeRow\""));
    const int addRow = src.indexOf(QLatin1String("objectName: \"memoriesAddRow\""));
    const int filterRow = src.indexOf(QLatin1String("objectName: \"memoriesFilterRow\""));
    QVERIFY(takeRow > 0 && addRow > takeRow && filterRow > addRow);
    const QString takeBlock = src.mid(takeRow, addRow - takeRow);
    QVERIFY2(!takeBlock.contains(QLatin1String("Flow {")),
             "the take verbs do not wrap");
    QVERIFY2(!takeBlock.contains(QLatin1String("Row {")),
             "the take cells carry explicit equal widths, not a positioner");
    QVERIFY2(takeBlock.contains(QLatin1String("Memories.takePhotoLabel"))
                 && takeBlock.contains(QLatin1String("Memories.takeVideoLabel"))
                 && takeBlock.contains(QLatin1String("Memories.takeVoiceLabel")),
             "the three take cells bind their existing labels");
    QVERIFY2(!takeBlock.contains(QLatin1String("Memories.addPhotosLabel")),
             "Add photos is not a fourth cell of the take row");
    const QString addBlock = src.mid(addRow, filterRow - addRow);
    QVERIFY2(addBlock.contains(QLatin1String("Capture.importPhotos()")),
             "Add photos calls Capture.importPhotos()");
    QVERIFY2(addBlock.contains(QLatin1String("border.color: Skin.navy")),
             "Add photos carries the navy border");
    QVERIFY2(addBlock.count(QLatin1String("Skin.navy")) == 1,
             "Add photos is not a navy pill: the navy is its border only");
}

void TstMemoriesChrome::theCanIsReachableOnAnEmptyLibraryWithANonEmptyTrash()
{
    // Review finding 2 (memories-layout-1002): with an empty library and a
    // non-empty trash the first day line never exists, so the day-line can is
    // never created and the last deleted memory could never be restored - the
    // record would simply age out. The "Nothing captured." line carries the
    // same can in exactly that state: same stroke, same 44px target, never a
    // full-width hit target, and loader-gated so the can is absent - not
    // merely invisible - while the trash is empty or the library has rows.
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QString src = QString::fromUtf8(screen.readAll());

    const int emptyLine = src.indexOf(QLatin1String("objectName: \"memoriesEmptyLine\""));
    const int emptyCan = src.indexOf(QLatin1String("objectName: \"memoriesEmptyCan\""));
    const int toggle = src.indexOf(QLatin1String("objectName: \"memoriesTrashToggle\""));
    QVERIFY(emptyLine > 0 && emptyCan > emptyLine && toggle > emptyCan);
    // The whole line block, from its first token; the seat span starts at the
    // Loader's objectName, past the Loader keyword, so the never-full-width
    // check reads the seat alone.
    const QString line = src.mid(emptyLine, toggle - emptyLine);
    const QString seat = src.mid(emptyCan, toggle - emptyCan);
    QVERIFY2(line.contains(QLatin1String("Loader")),
             "the empty-line can is loader-gated: absent, not invisible, while the trash is empty");
    QVERIFY2(line.contains(QLatin1String("Memories.trashCount > 0"))
                  && line.contains(QLatin1String("Memories.capturedCount === 0")),
             "the empty-line can exists only for a non-empty trash on an empty library");
    QVERIFY2(line.contains(QLatin1String("anchors.right: parent.right")),
             "the empty-line can sits at the end of the Nothing captured. line");
    QVERIFY2(line.contains(QLatin1String("width: 44"))
                  && line.contains(QLatin1String("height: 44")),
             "the empty-line can is the same 44px target");
    QVERIFY2(!seat.contains(QLatin1String("width: parent.width")),
             "the empty-line can is never a full-width hit target");
    QVERIFY2(line.contains(QLatin1String("Skin.binCanStroke")),
             "the empty-line can strokes the same colour-blind-safe vermilion");
    QVERIFY2(line.contains(QLatin1String("Memories.openTrash()")),
             "the empty-line can opens the bin");
    QVERIFY2(!line.contains(QLatin1String("Memories.trashLabel")),
             "the word Trash paints nowhere on the empty line either");
}

QTEST_MAIN(TstMemoriesChrome)
#include "tst_memories_chrome.moc"
