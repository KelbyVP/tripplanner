#include "TpNoModalDialogs.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

#include "DestinationCatalogue.h"
#include "InTownFit.h"
#include "TasteProfile.h"
#include "TasteProfileService.h"
#include "intown/InTownViewModel.h"

namespace {

QString packPath()
{
    return QDir(QStringLiteral(TP_REPO_ROOT))
        .filePath(QStringLiteral("kit/data/intown/packs/2026.08.1.json"));
}

} // namespace

class TstInTownChrome : public QObject
{
    Q_OBJECT

private slots:
    void emptyPlateShowsStandardHonestCopy();
    void overlayRegisteredUnderPorts();
    void titleIsNormativeInTown();
    void initialAshoreStateIsEmpty();
    void lookLockInjectsHalifaxAndFiveSkins();
    void settersNoOpOnSameValue();
    void createBuildsTheSingleton();

    // Brief 20 PR 2 / PR 5 (client half), K3, K6, K24, K25, K26, K35, K41.
    void statusLineStatesFollowK25();
    void openPlaceBuildsThePackShortlist();
    void cardFieldsComeFromThePack();
    void rankTapCyclesThroughTheViewModel();
    void cantAndSkipMarksLand();
    void hardConflictAutoCantsOnOpen();
    void cardFitsUsesTheKitDeadlinePhysics();
    void chromeWordsArePinned();
    void heroDeadlineAndUnknownPlace();
    void interviewMutatorsRoundTrip();
};

void TstInTownChrome::emptyPlateShowsStandardHonestCopy()
{
    InTownViewModel vm{QString()};
    // Brief 20 K15, K25. Empty / offline / unready copy is locked: "No plan for this place yet."
    QCOMPARE(vm.emptyLine(), QStringLiteral("No plan for this place yet."));
    QVERIFY(vm.isEmpty());
}

void TstInTownChrome::overlayRegisteredUnderPorts()
{
    // Brief 20 K2: In Town is an overlay over the Ports tab
    QVERIFY(DestinationCatalogue::hasOverlay(QStringLiteral("intown")));
    QVERIFY(DestinationCatalogue::hasPage(QStringLiteral("intown")));
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("intown")), QStringLiteral("ports"));
}

void TstInTownChrome::titleIsNormativeInTown()
{
    InTownViewModel vm{QString()};
    // Brief 20 K1: Working name is In Town
    QCOMPARE(vm.title(), QStringLiteral("In Town"));
}

void TstInTownChrome::initialAshoreStateIsEmpty()
{
    InTownViewModel vm{QString()};
    QVERIFY(vm.placeName().isEmpty());
    QVERIFY(vm.ashoreNumeral().isEmpty());
    QVERIFY(vm.ashoreUnit().isEmpty());
    QVERIFY(!vm.isLookLocked());
}

void TstInTownChrome::lookLockInjectsHalifaxAndFiveSkins()
{
    InTownViewModel vm{QString()};
    QCOMPARE(vm.availableSkins().size(), 5);
    QVERIFY(vm.availableSkins().contains(QStringLiteral("ocean")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("sand")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("forest")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("glacier")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("slate")));

    vm.applyLookLock(QStringLiteral("glacier"));
    QVERIFY(vm.isLookLocked());
    QVERIFY(!vm.isEmpty());
    QCOMPARE(vm.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(vm.ashoreNumeral(), QStringLiteral("7 h 41 m"));
    QCOMPARE(vm.ashoreUnit(), QStringLiteral("ashore"));
    QCOMPARE(vm.currentSkin(), QStringLiteral("glacier"));

    vm.clearLookLock();
    QVERIFY(!vm.isLookLocked());
    QVERIFY(vm.isEmpty());
}

void TstInTownChrome::settersNoOpOnSameValue()
{
    // Stack VMs must not call create()/instance(): the constructor plants
    // s_instance, and a destroyed stack object leaves a dangling singleton.
    InTownViewModel vm{QString()};
    vm.setPlaceName(QStringLiteral("Halifax"));
    vm.setPlaceName(QStringLiteral("Halifax"));
    vm.setAshore(QStringLiteral("1 h"), QStringLiteral("ashore"));
    vm.setAshore(QStringLiteral("1 h"), QStringLiteral("ashore"));
    vm.setIsEmpty(false);
    vm.setIsEmpty(false);
    QCOMPARE(vm.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(vm.ashoreNumeral(), QStringLiteral("1 h"));
    QVERIFY(!vm.isEmpty());

    vm.applyLookLock(QString());
    QCOMPARE(vm.currentSkin(), QStringLiteral("ocean"));
    vm.clearLookLock();
}

void TstInTownChrome::createBuildsTheSingleton()
{
    InTownViewModel *made = InTownViewModel::create(nullptr, nullptr);
    QVERIFY(made);
    QCOMPARE(InTownViewModel::instance(), made);
    QCOMPARE(made->placeName(), QString());
}

void TstInTownChrome::statusLineStatesFollowK25()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());

    // Idle plate keeps the locked empty copy.
    QCOMPARE(vm.statusLine(), QStringLiteral("No plan for this place yet."));

    // A window with no profile: K25 "No interview: Tell us about you."
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 990, 510);
    QVERIFY(!vm.isEmpty());
    QCOMPARE(vm.statusLine(), QStringLiteral("Tell us about you."));

    // Interview done: options ready, this user has not voted: "Your picks."
    vm.beginInterview();
    vm.finishInterview();
    QVERIFY(vm.hasProfile());
    QVERIFY(!vm.interviewActive());
    QCOMPARE(vm.statusLine(), QStringLiteral("Your picks."));

    // Others outstanding: "Waiting on Jill." - the roster minus this traveler.
    vm.setTravelerRoster({QStringLiteral("Jill"), QStringLiteral("Clint"), QStringLiteral("Dawnell")});
    QCOMPARE(vm.statusLine(), QStringLiteral("Your picks. Waiting on Jill, Clint, Dawnell."));

    // Last-good + offline keeps last-good and names the state.
    vm.setOffline(true);
    QCOMPARE(vm.statusLine(),
             QStringLiteral("Your picks. Waiting on Jill, Clint, Dawnell. Offline."));
}

void TstInTownChrome::openPlaceBuildsThePackShortlist()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());

    QVERIFY(!vm.shortlistReady());
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 990, 510);
    QVERIFY(vm.shortlistReady());
    QCOMPARE(vm.placeHeading(), QStringLiteral("Halifax, Canada"));
    QCOMPARE(vm.cards().size(), 5); // the pack's Halifax rows, never invented

    // A place the pack does not know stays the empty plate.
    InTownViewModel stranger(dir.path());
    stranger.setPackPath(packPath());
    stranger.openPlace(QStringLiteral("Nagasaki"), QStringLiteral("Japan"), 990, 510);
    QVERIFY(!stranger.shortlistReady());
    QVERIFY(stranger.isEmpty());
}

void TstInTownChrome::cardFieldsComeFromThePack()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 990, 510);

    const QVariantList cards = vm.cards();
    const QVariantMap citadel = cards.first().toMap();
    QCOMPARE(citadel.value(QStringLiteral("optionId")).toString(), QStringLiteral("halifax-citadel"));
    QCOMPARE(citadel.value(QStringLiteral("name")).toString(), QStringLiteral("Halifax Citadel"));
    QCOMPARE(citadel.value(QStringLiteral("glyph")).toString(), QStringLiteral("A"));
    QCOMPARE(citadel.value(QStringLiteral("durationLine")).toString(), QStringLiteral("90 min"));
    QCOMPARE(citadel.value(QStringLiteral("costLine")).toString(), QStringLiteral("15 CAD"));
    QCOMPARE(citadel.value(QStringLiteral("rank")).toInt(), 0);
    QCOMPARE(citadel.value(QStringLiteral("mark")).toString(), QString());

    const QVariantMap dining = cards.at(3).toMap();
    QCOMPARE(dining.value(QStringLiteral("optionId")).toString(), QStringLiteral("halifax-bicycle-thief"));
    QCOMPARE(dining.value(QStringLiteral("glyph")).toString(), QStringLiteral("D"));
    QCOMPARE(dining.value(QStringLiteral("costLine")).toString(), QStringLiteral("35 CAD"));
}

void TstInTownChrome::rankTapCyclesThroughTheViewModel()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 990, 510);

    // K24 through the ViewModel: empty -> 1 -> 2 -> 3 -> empty.
    vm.tapCard(QStringLiteral("halifax-citadel"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 1);
    vm.tapCard(QStringLiteral("halifax-citadel"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 2);
    vm.tapCard(QStringLiteral("halifax-citadel"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 3);
    vm.tapCard(QStringLiteral("halifax-citadel"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 0);

    // A second card set to 1 demotes the previous 1.
    vm.tapCard(QStringLiteral("halifax-citadel"));
    vm.tapCard(QStringLiteral("halifax-waterfront"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-waterfront")), 1);
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 0);

    // Three cards can stand at ranks 3/2/1; the fourth up is refused (K24).
    vm.tapCard(QStringLiteral("halifax-citadel"));
    vm.tapCard(QStringLiteral("halifax-citadel"));
    vm.tapCard(QStringLiteral("halifax-citadel")); // citadel cycles 1 -> 2 -> 3
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 3);
    vm.tapCard(QStringLiteral("halifax-waterfront"));
    vm.tapCard(QStringLiteral("halifax-waterfront")); // waterfront cycles 1 -> 2
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-waterfront")), 2);
    vm.tapCard(QStringLiteral("halifax-maritime-museum")); // takes 1
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-maritime-museum")), 1);

    vm.tapCard(QStringLiteral("halifax-dockside-cafe"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-dockside-cafe")), 0);
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 3);
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-waterfront")), 2);
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-maritime-museum")), 1);

    // Three are standing, so no fourth can join by demotion either (K24).
    vm.tapCard(QStringLiteral("halifax-bicycle-thief"));
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-bicycle-thief")), 0);
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-maritime-museum")), 1);
}

void TstInTownChrome::cantAndSkipMarksLand()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 990, 510);

    vm.cantCard(QStringLiteral("halifax-citadel"));
    QCOMPARE(vm.markFor(QStringLiteral("halifax-citadel")), QStringLiteral("cant"));
    vm.skipCard(QStringLiteral("halifax-waterfront"));
    QCOMPARE(vm.markFor(QStringLiteral("halifax-waterfront")), QStringLiteral("skip"));
    // K6: the wire mark carries no reason; the rank stays untouched.
    QCOMPARE(vm.rankFor(QStringLiteral("halifax-citadel")), 0);
}

void TstInTownChrome::hardConflictAutoCantsOnOpen()
{
    // K41: local T4 hard_* ∩ card tags -> T2 cant, before any tap.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TasteProfileService taste(dir.path());
    TasteProfile profile;
    profile.travelerId = QStringLiteral("kelby");
    profile.hardFood = QStringList{QStringLiteral("fish")};
    QVERIFY(taste.saveProfile(profile));

    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());
    vm.setCurrentTraveler(QStringLiteral("kelby"));
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 990, 510);
    QCOMPARE(vm.markFor(QStringLiteral("halifax-bicycle-thief")), QStringLiteral("cant"));
    QCOMPARE(vm.markFor(QStringLiteral("halifax-citadel")), QString());
}

void TstInTownChrome::cardFitsUsesTheKitDeadlinePhysics()
{
    // K19 budgeted duration max(catalog+20, catalog x 1.2) + return travel,
    // through kit - never a Leave-by call. A far card on a short call is too far.
    InTownOption near;
    near.id = QStringLiteral("near");
    near.durationMin = 60;
    near.lat = 44.6465;
    near.lon = -63.5698;
    QVERIFY(InTownViewModel::cardFits(near, 44.6488, -63.5752, 990, 510, false));

    InTownOption far;
    far.id = QStringLiteral("far");
    far.durationMin = 360; // inland half-day, the Motril shape (K31 M)
    far.lat = 36.7431;
    far.lon = -3.5216;
    QVERIFY(!InTownViewModel::cardFits(far, 36.7500, -3.5200, 990, 510, false));
    // The same far card is legal on a stay day with its 12 h and 30 min margin.
    QVERIFY(InTownViewModel::cardFits(far, 36.7500, -3.5200, 1260, 540, true));
}

void TstInTownChrome::heroDeadlineAndUnknownPlace()
{
    InTownViewModel vm{QString()};
    QCOMPARE(vm.heroLine(), QString());
    vm.setAshore(QStringLiteral("7 h 41 m"), QStringLiteral("ashore"));
    QCOMPARE(vm.heroLine(), QStringLiteral("7 h 41 m ashore"));

    InTownOption any;
    any.durationMin = 30;
    QVERIFY(!InTownViewModel::cardFits(any, 44.6, -63.5, 0, 0, false));
    QVERIFY(!InTownViewModel::cardFits(any, 44.6, -63.5, -1, 0, true));

    QVERIFY(vm.cards().isEmpty());
    vm.setPackPath(packPath());
    vm.openPlace(QStringLiteral("Halifax"), QStringLiteral("Canada"), 0, 0);
    const QVariantMap citadel = vm.cards().first().toMap();
    QCOMPARE(citadel.value(QStringLiteral("fitLine")).toString(), QString());
    vm.setPlaceName(QStringLiteral("Nowhere"));
    QVERIFY(vm.shortlistReady());
    QVERIFY(vm.cards().isEmpty());
}

void TstInTownChrome::interviewMutatorsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    InTownViewModel vm(dir.path());
    vm.setPackPath(packPath());

    vm.toggleInterviewChip(QStringLiteral("museum"));
    vm.setInterviewChoice(QStringLiteral("love it"));
    vm.setInterviewNumber(10);
    vm.setInterviewText(QStringLiteral("x"));
    vm.nextInterviewQuestion();
    vm.backInterviewQuestion();
    vm.finishInterview();
    QVERIFY(!vm.hasProfile());
    QVERIFY(!vm.interviewActive());

    vm.retakeInterview();
    QVERIFY(vm.interviewActive());
    QCOMPARE(vm.interviewType(), QStringLiteral("chips"));
    QCOMPARE(vm.progressLine(), QStringLiteral("1 of 14"));
    QCOMPARE(vm.interviewQuestionNumber(), 1);

    vm.toggleInterviewChip(QStringLiteral("museum"));
    vm.toggleInterviewChip(QStringLiteral("beach"));
    bool museumOn = false;
    for (const QVariant &row : vm.interviewChips()) {
        const QVariantMap chip = row.toMap();
        if (chip.value(QStringLiteral("label")).toString() == QStringLiteral("museum")) {
            museumOn = chip.value(QStringLiteral("selected")).toBool();
            QCOMPARE(chip.value(QStringLiteral("badge")).toString(), QString());
        }
    }
    QVERIFY(museumOn);
    vm.toggleInterviewChip(QStringLiteral("museum"));

    vm.nextInterviewQuestion();
    QCOMPARE(vm.interviewType(), QStringLiteral("rank"));
    vm.toggleInterviewChip(QStringLiteral("beach"));
    vm.toggleInterviewChip(QStringLiteral("cafe"));
    vm.toggleInterviewChip(QStringLiteral("market"));
    vm.toggleInterviewChip(QStringLiteral("hike"));
    const QVariantList ranked = vm.interviewChips();
    QCOMPARE(ranked.size(), 3);
    QCOMPARE(ranked.at(0).toMap().value(QStringLiteral("badge")).toString(), QStringLiteral("1"));
    QCOMPARE(ranked.at(0).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("beach"));
    QCOMPARE(ranked.at(1).toMap().value(QStringLiteral("badge")).toString(), QStringLiteral("2"));
    QCOMPARE(ranked.at(2).toMap().value(QStringLiteral("badge")).toString(), QStringLiteral("3"));
    QVERIFY(ranked.at(0).toMap().value(QStringLiteral("selected")).toBool());
    vm.toggleInterviewChip(QStringLiteral("cafe"));
    QCOMPARE(vm.interviewChips().size(), 2);
    QCOMPARE(vm.interviewChips().at(1).toMap().value(QStringLiteral("label")).toString(),
             QStringLiteral("market"));
    QCOMPARE(vm.interviewChips().at(1).toMap().value(QStringLiteral("badge")).toString(),
             QStringLiteral("2"));

    vm.nextInterviewQuestion();
    QCOMPARE(vm.interviewType(), QStringLiteral("choice"));
    vm.setInterviewChoice(QStringLiteral("not-a-choice"));
    vm.setInterviewNumber(12);
    vm.setInterviewText(QStringLiteral("nope"));
    vm.setInterviewChoice(QStringLiteral("love it"));

    vm.nextInterviewQuestion();
    vm.setInterviewChoice(QStringLiteral("quiet"));
    vm.nextInterviewQuestion();
    vm.toggleInterviewChip(QStringLiteral("fish"));
    while (vm.interviewType() != QLatin1String("number"))
        vm.nextInterviewQuestion();
    QCOMPARE(vm.interviewNumberValue(), 20);
    vm.setInterviewNumber(3);
    QCOMPARE(vm.interviewNumberValue(), 5);
    vm.backInterviewQuestion();
    QCOMPARE(vm.interviewType(), QStringLiteral("chips"));
    vm.nextInterviewQuestion();
    while (vm.interviewType() != QLatin1String("text"))
        vm.nextInterviewQuestion();
    vm.setInterviewText(QStringLiteral("Jill"));
    vm.nextInterviewQuestion();
    vm.setInterviewText(QStringLiteral("Shade."));
    vm.nextInterviewQuestion();
    QCOMPARE(vm.interviewQuestionNumber(), 14);

    vm.finishInterview();
    QVERIFY(vm.hasProfile());
    QVERIFY(!vm.interviewActive());
    const TasteProfile saved = TasteProfileService(dir.path()).loadProfile(QStringLiteral("kelby"));
    QCOMPARE(saved.mobility, QStringLiteral("high"));
    QVERIFY(saved.softFood.contains(QStringLiteral("fish")));
    QCOMPARE(saved.maxWalkMin, 5);
    QCOMPARE(saved.pairWith, QStringLiteral("Jill"));
    QCOMPARE(saved.notes, QStringLiteral("Shade."));
    QVERIFY(saved.interestTags.contains(QStringLiteral("beach")));
    QVERIFY(saved.interestTags.contains(QStringLiteral("quiet")));

    vm.retakeInterview();
    QVERIFY(vm.interviewActive());
    QCOMPARE(vm.interviewQuestionNumber(), 1);
}

void TstInTownChrome::chromeWordsArePinned()
{
    // K26: bound chrome is a C++ pin; word_budget_check.py holds the bind names.
    InTownViewModel vm{QString()};
    QCOMPARE(vm.beginLabel(), QStringLiteral("Begin"));
    QCOMPARE(vm.interviewNextLabel(), QStringLiteral("Next"));
    QCOMPARE(vm.interviewBackLabel(), QStringLiteral("Back"));
    QCOMPARE(vm.interviewDoneLabel(), QStringLiteral("Done"));
    QCOMPARE(vm.interviewMinusLabel(), QStringLiteral("-"));
    QCOMPARE(vm.interviewPlusLabel(), QStringLiteral("+"));
    QCOMPARE(vm.cantLabel(), QStringLiteral("Can't"));
    QCOMPARE(vm.skipLabel(), QStringLiteral("Skip"));
    QCOMPARE(vm.retakeLabel(), QStringLiteral("Retake"));
    QCOMPARE(vm.offlineNote(), QStringLiteral("Offline"));
}

QTEST_MAIN(TstInTownChrome)
#include "tst_intown_chrome.moc"

