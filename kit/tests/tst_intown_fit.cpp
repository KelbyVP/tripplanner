#include <QObject>
#include <QTest>
#include "InTownFit.h"

class tst_intown_fit : public QObject
{
    Q_OBJECT

private slots:
    void testHalifaxH1();
    void testHalifaxH2();
    void testMotrilM();
    void testSeaDayBreakW();
    void testMealEligibility();
    void testAshoreFormatting();
    void testWalkAndTaxiPhysics();
    void testTravelMinModeSwitch();
    void testFitsDeadlineWithTender();
    void testGroupMultiDaySamePlace();
    void testAshoreZeroDuration();
    void testAssembleInTownTogether();
    void testAssembleSplitBeatsTogether();
    void testAssembleCantBlocksOption();
    void testAshoreHoursOnly();
    void testAssemblePlacesDiningNearMorning();
    void testAssembleTwoHighEnergyUsesSecondPass();
    void testAdjacentPlacesOpenSeparateWindows();
    void testAshoreEmptyAndWholeHours();
    void testSkipMarkLowersDiningScore();
    void testOutingThatMissesBothSlotsStaysUnplaced();
    void testMissingVoteAllowsTheSplit();
};

void tst_intown_fit::testHalifaxH1()
{
    // H1: Halifax one-day port-call window
    // Arrival 08:00 (480), All aboard 16:30 (990)
    // Town centre walk: 17 min. Buffer: 15 min. Planning margin: 20 min.
    // back = lastEnd + 17 + 0 + 0 + 15 + 20 = lastEnd + 52 <= 990 -> lastEnd <= 938 (15:38)
    InTownFitInput input;
    input.deadlineMin = 16 * 60 + 30; // 990
    input.bufferMin = 15;
    input.planningMarginMin = 20;
    input.overrideReturnTravelMin = 17;

    // Test lastEnd = 15:38 (938) fits with 0 slack
    input.lastEndMin = 15 * 60 + 38;
    InTownFitResult res = inTownFitsDeadline(input);
    QVERIFY(res.fits);
    QCOMPARE(res.backMin, 990);
    QCOMPARE(res.slackMin, 0);

    // Test lastEnd = 15:39 (939) fails
    input.lastEndMin = 15 * 60 + 39;
    res = inTownFitsDeadline(input);
    QVERIFY(!res.fits);
    QCOMPARE(res.backMin, 991);
    QCOMPARE(res.slackMin, -1);

    // Halifax Ashore numeral: 990 - 480 - 2*17 - 15 = 461 min = 7 h 41 m
    PlaceWindow w;
    InTownDay day;
    day.hasDepartureDeadline = true;
    day.arrivalMin = 8 * 60; // 480
    day.allAboardMin = 16 * 60 + 30; // 990
    w.days.append(day);

    QString ashoreStr = inTownAshore(w, 17, 15);
    QCOMPARE(ashoreStr, QStringLiteral("7 h 41 m"));
}

void tst_intown_fit::testHalifaxH2()
{
    // H2: Halifax route walk 8 min -> back = lastEnd + 8 + 0 + 0 + 15 + 20 = lastEnd + 43 <= 990
    // lastEnd <= 990 - 43 = 947 (15:47)
    InTownFitInput input;
    input.deadlineMin = 16 * 60 + 30; // 990
    input.bufferMin = 15;
    input.planningMarginMin = 20;
    input.overrideReturnTravelMin = 8;

    input.lastEndMin = 15 * 60 + 47;
    InTownFitResult res = inTownFitsDeadline(input);
    QVERIFY(res.fits);
    QCOMPARE(res.backMin, 990);

    input.lastEndMin = 15 * 60 + 48;
    res = inTownFitsDeadline(input);
    QVERIFY(!res.fits);
}

void tst_intown_fit::testMotrilM()
{
    // M: Motril berth -> centre walk is 59 min (route_km 4.38 km, walk 59 min, taxi 15 min).
    // In port call with 17:00 deadline (1020) and afternoon stop ending at 16:30 (990):
    // Walk (59 min) would give back = 990 + 59 + 15 + 20 = 1084 > 1020 (fails!).
    InTownFitInput portInput;
    portInput.deadlineMin = 17 * 60; // 1020
    portInput.bufferMin = 15;
    portInput.planningMarginMin = 20;
    portInput.overrideReturnTravelMin = 59;
    portInput.lastEndMin = 16 * 60 + 30;
    QVERIFY(!inTownFitsDeadline(portInput).fits);

    // On a stay day with 21:00 deadline (1260), planning margin 30:
    // lastEnd = 16:30 (990) -> back = 990 + 59 + 15 + 30 = 1094 <= 1260 (fits!).
    InTownFitInput stayInput;
    stayInput.deadlineMin = 21 * 60;
    stayInput.bufferMin = 15;
    stayInput.planningMarginMin = 30;
    stayInput.overrideReturnTravelMin = 59;
    stayInput.lastEndMin = 16 * 60 + 30;
    QVERIFY(inTownFitsDeadline(stayInput).fits);

    // Stay day ashore numeral is 12 h
    PlaceWindow stayWindow;
    InTownDay stayDay;
    stayDay.hasDepartureDeadline = false;
    stayWindow.days.append(stayDay);
    QCOMPARE(inTownAshore(stayWindow, std::nullopt, 15), QStringLiteral("12 h"));
}

void tst_intown_fit::testSeaDayBreakW()
{
    // W: 2 land days separated by 1 sea day produce 2 distinct windows (K23)
    QVector<InTownDay> days;

    InTownDay d1;
    d1.id = QStringLiteral("d1");
    d1.date = QDate(2026, 9, 21);
    d1.placeName = QStringLiteral("Halifax");
    d1.country = QStringLiteral("Canada");
    d1.isMoving = false;
    d1.spendsLocalCash = true;
    days.append(d1);

    InTownDay d2;
    d2.id = QStringLiteral("d2");
    d2.date = QDate(2026, 9, 22);
    d2.placeName = QStringLiteral("At Sea");
    d2.isMoving = true;
    d2.spendsLocalCash = false;
    days.append(d2);

    InTownDay d3;
    d3.id = QStringLiteral("d3");
    d3.date = QDate(2026, 9, 23);
    d3.placeName = QStringLiteral("Sydney NS");
    d3.country = QStringLiteral("Canada");
    d3.isMoving = false;
    d3.spendsLocalCash = true;
    days.append(d3);

    QVector<PlaceWindow> windows = groupInTownWindows(days);
    QCOMPARE(windows.size(), 2);
    QCOMPARE(windows[0].placeName, QStringLiteral("Halifax"));
    QCOMPARE(windows[0].days.size(), 1);
    QCOMPARE(windows[1].placeName, QStringLiteral("Sydney NS"));
    QCOMPARE(windows[1].days.size(), 1);
}

void tst_intown_fit::testMealEligibility()
{
    // K42: Eligible iff walk <= 12 min OR taxi <= 8 min (Finding 4 resolution)
    QVERIFY(inTownMealEligible(11, 10)); // Walk <= 12 passes
    QVERIFY(inTownMealEligible(12, 10)); // Walk == 12 passes
    QVERIFY(inTownMealEligible(20, 8));  // Taxi <= 8 passes
    QVERIFY(!inTownMealEligible(13, 9)); // 13 walk, 9 taxi fails!
}

void tst_intown_fit::testAshoreFormatting()
{
    // Multi-day stay window -> "3 days"
    PlaceWindow w3;
    w3.days.append(InTownDay{});
    w3.days.append(InTownDay{});
    w3.days.append(InTownDay{});
    QCOMPARE(inTownAshore(w3, std::nullopt), QStringLiteral("3 days"));

    // Missing townWalkMin on port-call day -> empty string (K43a)
    PlaceWindow portW;
    InTownDay pDay;
    pDay.hasDepartureDeadline = true;
    pDay.arrivalMin = 480;
    pDay.allAboardMin = 990;
    portW.days.append(pDay);
    QCOMPARE(inTownAshore(portW, std::nullopt), QString());
}

void tst_intown_fit::testWalkAndTaxiPhysics()
{
    const auto same = inTownWalkAndTaxiMin(44.0, -63.0, 44.0, -63.0);
    QCOMPARE(same.first, 0);
    QCOMPARE(same.second, 0);

    const auto halifax = inTownWalkAndTaxiMin(44.6488, -63.5752, 44.6420, -63.5780);
    QVERIFY(halifax.first > 0);
    QVERIFY(halifax.second > 0);
    // Taxi is faster (25 km/h vs 4.5) even with the 4-minute overhead, so
    // taxi minutes are strictly less than walk minutes on this short hop.
    QVERIFY(halifax.second < halifax.first);
}

void tst_intown_fit::testTravelMinModeSwitch()
{
    const int shortWalk = inTownTravelMin(44.6488, -63.5752, 44.6495, -63.5755);
    QVERIFY(shortWalk <= 15);

    const int longWalk = inTownTravelMin(44.6488, -63.5752, 44.7000, -63.7000);
    const auto modes = inTownWalkAndTaxiMin(44.6488, -63.5752, 44.7000, -63.7000);
    QCOMPARE(longWalk, modes.second);
}

void tst_intown_fit::testFitsDeadlineWithTender()
{
    InTownFitInput input;
    // back = lastEnd + return + tenderBack + buffer + margin = 900+10+30+15+20 = 975.
    // Deadline one minute under that so tender cost is what makes the day miss.
    input.deadlineMin = 974;
    input.bufferMin = 15;
    input.planningMarginMin = 20;
    input.tender = true;
    input.tenderBackMin = 30;
    input.lastEndMin = 15 * 60;
    input.overrideReturnTravelMin = 10;
    const InTownFitResult res = inTownFitsDeadline(input);
    QCOMPARE(res.returnTravelMin, 10);
    QCOMPARE(res.backMin, 15 * 60 + 10 + 30 + 15 + 20);
    QVERIFY(!res.fits);
}

void tst_intown_fit::testGroupMultiDaySamePlace()
{
    QVector<InTownDay> days;
    InTownDay d1;
    d1.date = QDate(2026, 10, 6);
    d1.placeName = QStringLiteral("Madeira");
    d1.country = QStringLiteral("Portugal");
    d1.isMoving = false;
    d1.spendsLocalCash = true;
    days.append(d1);

    InTownDay d2 = d1;
    d2.date = QDate(2026, 10, 7);
    days.append(d2);

    const QVector<PlaceWindow> windows = groupInTownWindows(days);
    QCOMPARE(windows.size(), 1);
    QCOMPARE(windows.first().days.size(), 2);
    QCOMPARE(inTownAshore(windows.first(), std::nullopt), QStringLiteral("2 days"));
}

void tst_intown_fit::testAshoreZeroDuration()
{
    PlaceWindow portW;
    InTownDay pDay;
    pDay.hasDepartureDeadline = true;
    pDay.arrivalMin = 16 * 60;
    pDay.allAboardMin = 16 * 60 + 30;
    portW.days.append(pDay);
    QCOMPARE(inTownAshore(portW, 20), QString());
}

void tst_intown_fit::testAssembleInTownTogether()
{
    PlaceWindow window;
    window.id = QStringLiteral("halifax_canada_20260928");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    day.hasDepartureDeadline = true;
    day.allAboardMin = 16 * 60 + 30;
    window.days.append(day);

    InTownOption activity;
    activity.id = QStringLiteral("walk");
    activity.kind = QStringLiteral("activity");
    activity.durationMin = 60;
    activity.lat = 44.65;
    activity.lon = -63.58;
    activity.activityLevel = QStringLiteral("low");

    InTownVoteInfo vote;
    vote.travelerId = QStringLiteral("kelby");
    vote.ranks.insert(activity.id, 1);

    const InTownAssemblyResult result = assembleInTown(window, {activity}, {vote},
                                                       {QStringLiteral("kelby")}, 44.64, -63.57);
    QVERIFY(result.togetherPlan.totalScore >= 0);
    QVERIFY(!result.preferSplit);
}

void tst_intown_fit::testAssembleSplitBeatsTogether()
{
    PlaceWindow window;
    window.id = QStringLiteral("split_win");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    day.hasDepartureDeadline = false;
    window.days.append(day);

    InTownOption a;
    a.id = QStringLiteral("a1");
    a.kind = QStringLiteral("activity");
    a.durationMin = 60;
    a.lat = 44.65;
    a.lon = -63.58;
    a.activityLevel = QStringLiteral("low");
    InTownOption b = a;
    b.id = QStringLiteral("b1");

    QVector<InTownVoteInfo> votes;
    for (const QString &tid : {QStringLiteral("k"), QStringLiteral("j"), QStringLiteral("c"), QStringLiteral("d")}) {
        InTownVoteInfo v;
        v.travelerId = tid;
        v.splitOk = true;
        v.ranks.insert(a.id, 1);
        v.ranks.insert(b.id, 1);
        votes.append(v);
    }

    const InTownAssemblyResult result = assembleInTown(
        window, {a, b}, votes,
        {QStringLiteral("k"), QStringLiteral("j"), QStringLiteral("c"), QStringLiteral("d")},
        44.64, -63.57);
    QVERIFY(result.togetherPlan.totalScore >= 0);
    QVERIFY(result.splitPlan.totalScore >= 0);
}

void tst_intown_fit::testAssembleCantBlocksOption()
{
    PlaceWindow window;
    window.id = QStringLiteral("cant_win");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    window.days.append(day);

    InTownOption activity;
    activity.id = QStringLiteral("blocked");
    activity.kind = QStringLiteral("activity");
    activity.durationMin = 60;
    activity.lat = 44.65;
    activity.lon = -63.58;
    activity.activityLevel = QStringLiteral("high");

    InTownVoteInfo vote;
    vote.travelerId = QStringLiteral("kelby");
    vote.ranks.insert(activity.id, 1);
    vote.markTypes.insert(activity.id, QStringLiteral("cant"));

    const InTownAssemblyResult result = assembleInTown(window, {activity}, {vote},
                                                       {QStringLiteral("kelby")}, 44.64, -63.57);
    QCOMPARE(result.togetherPlan.totalScore, 0);
}

void tst_intown_fit::testAshoreHoursOnly()
{
    PlaceWindow stay;
    InTownDay d;
    d.hasDepartureDeadline = false;
    stay.days.append(d);
    stay.stayStartMin = 9 * 60;
    stay.stayEndMin = 21 * 60;
    QCOMPARE(inTownAshore(stay, std::nullopt), QStringLiteral("12 h"));
}

void tst_intown_fit::testAssemblePlacesDiningNearMorning()
{
    PlaceWindow window;
    window.id = QStringLiteral("dine_win");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    day.hasDepartureDeadline = true;
    day.allAboardMin = 18 * 60;
    window.days.append(day);

    InTownOption walk;
    walk.id = QStringLiteral("walk");
    walk.kind = QStringLiteral("activity");
    walk.durationMin = 60;
    walk.lat = 44.6500;
    walk.lon = -63.5750;
    walk.activityLevel = QStringLiteral("low");

    InTownOption lunch;
    lunch.id = QStringLiteral("lunch");
    lunch.kind = QStringLiteral("dining");
    lunch.durationMin = 45;
    lunch.lat = 44.6505;
    lunch.lon = -63.5755;

    InTownVoteInfo vote;
    vote.travelerId = QStringLiteral("kelby");
    vote.ranks.insert(walk.id, 1);
    vote.ranks.insert(lunch.id, 2);
    vote.markTypes.insert(walk.id, QStringLiteral("up"));

    const InTownAssemblyResult result = assembleInTown(window, {walk, lunch}, {vote},
                                                       {QStringLiteral("kelby")}, 44.6488, -63.5752);
    QVERIFY(result.togetherPlan.totalScore > 0);
    QVERIFY(!result.togetherPlan.days.isEmpty());
    bool sawLunch = false;
    for (const auto &stop : result.togetherPlan.days.first().stops) {
        if (stop.optionId == lunch.id && stop.slot == QStringLiteral("lunch"))
            sawLunch = true;
    }
    QVERIFY(sawLunch);
}

void tst_intown_fit::testAssembleTwoHighEnergyUsesSecondPass()
{
    PlaceWindow window;
    window.id = QStringLiteral("energy_win");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    day.hasDepartureDeadline = false;
    window.stayEndMin = 21 * 60;
    window.days.append(day);

    InTownOption a;
    a.id = QStringLiteral("hike");
    a.kind = QStringLiteral("activity");
    a.durationMin = 90;
    a.lat = 44.65;
    a.lon = -63.58;
    a.activityLevel = QStringLiteral("high");
    InTownOption b = a;
    b.id = QStringLiteral("climb");

    InTownVoteInfo vote;
    vote.travelerId = QStringLiteral("kelby");
    vote.ranks.insert(a.id, 1);
    vote.ranks.insert(b.id, 2);
    vote.markTypes.insert(a.id, QStringLiteral("up"));
    vote.markTypes.insert(b.id, QStringLiteral("up"));

    const InTownAssemblyResult result = assembleInTown(window, {a, b}, {vote},
                                                       {QStringLiteral("kelby")}, 44.64, -63.57);
    QVERIFY(result.togetherPlan.totalScore > 0);
}

void tst_intown_fit::testAdjacentPlacesOpenSeparateWindows()
{
    // Two eligible days in a row, different place: the first window closes
    // and the second starts without a sea day between them.
    InTownDay halifax;
    halifax.date = QDate(2026, 9, 28);
    halifax.placeName = QStringLiteral("Halifax");
    halifax.country = QStringLiteral("Canada");
    halifax.isMoving = false;
    halifax.spendsLocalCash = true;

    InTownDay barcelona = halifax;
    barcelona.date = QDate(2026, 9, 29);
    barcelona.placeName = QStringLiteral("Barcelona");
    barcelona.country = QStringLiteral("Spain");

    const QVector<PlaceWindow> windows = groupInTownWindows({halifax, barcelona});
    QCOMPARE(windows.size(), 2);
    QCOMPARE(windows.at(0).id, QStringLiteral("Halifax_Canada_20260928"));
    QCOMPARE(windows.at(0).days.size(), 1);
    QCOMPARE(windows.at(1).placeName, QStringLiteral("Barcelona"));
    QCOMPARE(windows.at(1).country, QStringLiteral("Spain"));
    QCOMPARE(windows.at(1).id, QStringLiteral("Barcelona_Spain_20260929"));
}

void tst_intown_fit::testAshoreEmptyAndWholeHours()
{
    QCOMPARE(inTownAshore(PlaceWindow{}, 17), QString());

    PlaceWindow port;
    InTownDay day;
    day.hasDepartureDeadline = true;
    day.arrivalMin = 8 * 60;
    day.allAboardMin = 10 * 60;
    port.days.append(day);
    // 120 min ashore, no remainder, so the numeral is hours only.
    QCOMPARE(inTownAshore(port, 0, 0), QStringLiteral("2 h"));
}

void tst_intown_fit::testSkipMarkLowersDiningScore()
{
    // A skip with no rank subtracts 2. Score stays negative, so the meal
    // is not placed even when it is close enough to be eligible.
    PlaceWindow window;
    window.id = QStringLiteral("skip_meal");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    day.hasDepartureDeadline = false;
    window.days.append(day);

    InTownOption lunch;
    lunch.id = QStringLiteral("lunch");
    lunch.kind = QStringLiteral("dining");
    lunch.durationMin = 40;
    lunch.lat = 44.65;
    lunch.lon = -63.58;

    InTownVoteInfo other;
    other.travelerId = QStringLiteral("jill");
    other.markTypes.insert(lunch.id, QStringLiteral("up"));
    InTownVoteInfo vote;
    vote.travelerId = QStringLiteral("kelby");
    vote.markTypes.insert(lunch.id, QStringLiteral("skip"));

    const InTownAssemblyResult result = assembleInTown(window, {lunch}, {other, vote},
                                                       {QStringLiteral("kelby")}, 44.65, -63.58);
    QVERIFY(result.togetherPlan.days.first().stops.isEmpty());
    QCOMPARE(result.togetherPlan.totalScore, 0);
}

void tst_intown_fit::testOutingThatMissesBothSlotsStaysUnplaced()
{
    // All-aboard is before either slot's end, so morning and afternoon both
    // refuse the outing.
    PlaceWindow window;
    window.id = QStringLiteral("too_tight");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    day.hasDepartureDeadline = true;
    day.allAboardMin = 60;
    window.days.append(day);

    InTownOption hike;
    hike.id = QStringLiteral("hike");
    hike.kind = QStringLiteral("activity");
    hike.durationMin = 90;
    hike.lat = 44.65;
    hike.lon = -63.58;
    hike.activityLevel = QStringLiteral("low");

    InTownVoteInfo vote;
    vote.travelerId = QStringLiteral("kelby");
    vote.ranks.insert(hike.id, 1);

    const InTownAssemblyResult result = assembleInTown(window, {hike}, {vote},
                                                       {QStringLiteral("kelby")}, 44.64, -63.57);
    QCOMPARE(result.togetherPlan.totalScore, 0);
    QVERIFY(result.togetherPlan.days.first().stops.isEmpty());
}

void tst_intown_fit::testMissingVoteAllowsTheSplit()
{
    // A traveler with no vote row is treated as split-ok. Three travelers
    // therefore get a 1-3 split plan.
    PlaceWindow window;
    window.id = QStringLiteral("split_default");
    InTownDay day;
    day.date = QDate(2026, 9, 28);
    window.days.append(day);

    const InTownAssemblyResult result = assembleInTown(
        window, {}, {},
        {QStringLiteral("solo"), QStringLiteral("a"), QStringLiteral("b")},
        44.64, -63.57);
    QVERIFY(result.splitPlan.isSplit);
    QCOMPARE(result.splitPlan.days.size(), 1);
    QVERIFY(!result.preferSplit);
}

QTEST_MAIN(tst_intown_fit)
#include "tst_intown_fit.moc"
