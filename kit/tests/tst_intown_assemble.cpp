#include <QObject>
#include <QTest>
#include "InTownFit.h"

class tst_intown_assemble : public QObject
{
    Q_OBJECT

private slots:
    void testS3WindowAssembly();
    void testCantMealVeto();
    void testDegenerateCases();
    void testSplitRatio();
    void testK46EnergySpread();
    void testSplitOkSingletonGating();
    void testRatioStrictGreaterThanTie();
    void testMealEligibilityDistance();
};

void tst_intown_assemble::testS3WindowAssembly()
{
    // 3-day stay window in Halifax (44.6488, -63.5752)
    PlaceWindow window;
    window.id = QStringLiteral("win_halifax");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 21 * 60;

    for (int d = 1; d <= 3; ++d) {
        InTownDay day;
        day.date = QDate(2026, 8, 10 + d);
        day.hasDepartureDeadline = false;
        window.days.append(day);
    }

    double townLat = 44.6488;
    double townLon = -63.5752;

    // 3 activity options (close to town)
    InTownOption o1;
    o1.id = QStringLiteral("opt_citadel");
    o1.title = QStringLiteral("Halifax Citadel");
    o1.kind = QStringLiteral("activity");
    o1.lat = 44.6475;
    o1.lon = -63.5805;
    o1.durationMin = 90;

    InTownOption o2;
    o2.id = QStringLiteral("opt_maritime");
    o2.title = QStringLiteral("Maritime Museum");
    o2.kind = QStringLiteral("activity");
    o2.lat = 44.6476;
    o2.lon = -63.5714;
    o2.durationMin = 75;

    InTownOption o3;
    o3.id = QStringLiteral("opt_gardens");
    o3.title = QStringLiteral("Public Gardens");
    o3.kind = QStringLiteral("activity");
    o3.lat = 44.6425;
    o3.lon = -63.5820;
    o3.durationMin = 60;

    // 1 dining option
    InTownOption d1;
    d1.id = QStringLiteral("dine_bicycle");
    d1.title = QStringLiteral("The Bicycle Thief");
    d1.kind = QStringLiteral("dining");
    d1.lat = 44.6455;
    d1.lon = -63.5700;
    d1.durationMin = 60;

    QVector<InTownOption> options = {o1, o2, o3, d1};

    // Voters: Alice and Bob
    QStringList travelers = {QStringLiteral("alice"), QStringLiteral("bob")};

    InTownVoteInfo vAlice;
    vAlice.travelerId = QStringLiteral("alice");
    vAlice.markTypes[o1.id] = QStringLiteral("up");
    vAlice.ranks[o1.id] = 1; // 5 pts
    vAlice.markTypes[o2.id] = QStringLiteral("up");
    vAlice.ranks[o2.id] = 2; // 3 pts
    vAlice.markTypes[o3.id] = QStringLiteral("up");
    vAlice.ranks[o3.id] = 3; // 1 pt
    vAlice.markTypes[d1.id] = QStringLiteral("up");
    vAlice.ranks[d1.id] = 1;

    InTownVoteInfo vBob;
    vBob.travelerId = QStringLiteral("bob");
    vBob.markTypes[o1.id] = QStringLiteral("up");
    vBob.ranks[o1.id] = 1; // 5 pts (total o1 = 10)
    vBob.markTypes[o2.id] = QStringLiteral("up");
    vBob.ranks[o2.id] = 2; // 3 pts (total o2 = 6)
    vBob.markTypes[o3.id] = QStringLiteral("up");
    vBob.ranks[o3.id] = 3; // 1 pt (total o3 = 2)
    vBob.markTypes[d1.id] = QStringLiteral("up");
    vBob.ranks[d1.id] = 2;

    QVector<InTownVoteInfo> votes = {vAlice, vBob};

    InTownAssemblyResult result = assembleInTown(window, options, votes, travelers, townLat, townLon);

    // Verify Together Plan
    QCOMPARE(result.togetherPlan.days.size(), 3);

    // Day 1: o1 (morning) + d1 (lunch) + o2 (afternoon)
    const auto &d1Stops = result.togetherPlan.days[0].stops;
    QVERIFY(d1Stops.size() >= 2);
    QCOMPARE(d1Stops[0].optionId, QStringLiteral("opt_citadel"));
    QCOMPARE(d1Stops[0].slot, QStringLiteral("morning"));

    // Day 2: o3 (morning) + d1 (lunch)
    const auto &d2Stops = result.togetherPlan.days[1].stops;
    QVERIFY(d2Stops.size() >= 1);
    QCOMPARE(d2Stops[0].optionId, QStringLiteral("opt_gardens"));
    QCOMPARE(d2Stops[0].slot, QStringLiteral("morning"));

    // Day 3: no outings left (zero unmarked fill) -> only lunch
    const auto &d3Stops = result.togetherPlan.days[2].stops;
    for (const auto &s : d3Stops) {
        QVERIFY(s.slot != QStringLiteral("morning") && s.slot != QStringLiteral("afternoon"));
    }
}

void tst_intown_assemble::testCantMealVeto()
{
    PlaceWindow window;
    window.id = QStringLiteral("win_veto");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;

    InTownDay day;
    day.date = QDate(2026, 8, 12);
    day.hasDepartureDeadline = false;
    window.days.append(day);

    double townLat = 44.6488;
    double townLon = -63.5752;

    InTownOption dTop;
    dTop.id = QStringLiteral("dine_top");
    dTop.title = QStringLiteral("Top Oyster Bar");
    dTop.kind = QStringLiteral("dining");
    dTop.lat = 44.6489;
    dTop.lon = -63.5750;
    dTop.durationMin = 60;

    InTownOption dSecond;
    dSecond.id = QStringLiteral("dine_second");
    dSecond.title = QStringLiteral("Second Choice Bistro");
    dSecond.kind = QStringLiteral("dining");
    dSecond.lat = 44.6490;
    dSecond.lon = -63.5755;
    dSecond.durationMin = 60;

    QVector<InTownOption> options = {dTop, dSecond};
    QStringList travelers = {QStringLiteral("alice"), QStringLiteral("bob")};

    // Alice ranks dTop 1 (5 pts), Bob marks dTop as 'cant' (disqualified)
    // Alice ranks dSecond 2 (3 pts), Bob ranks dSecond 1 (5 pts) -> total 8 pts
    InTownVoteInfo vAlice;
    vAlice.travelerId = QStringLiteral("alice");
    vAlice.markTypes[dTop.id] = QStringLiteral("up");
    vAlice.ranks[dTop.id] = 1;
    vAlice.markTypes[dSecond.id] = QStringLiteral("up");
    vAlice.ranks[dSecond.id] = 2;

    InTownVoteInfo vBob;
    vBob.travelerId = QStringLiteral("bob");
    vBob.markTypes[dTop.id] = QStringLiteral("cant");
    vBob.markTypes[dSecond.id] = QStringLiteral("up");
    vBob.ranks[dSecond.id] = 1;

    QVector<InTownVoteInfo> votes = {vAlice, vBob};

    InTownAssemblyResult res = assembleInTown(window, options, votes, travelers, townLat, townLon);

    // Together plan must exclude dTop due to Bob's cant veto, picking dSecond
    const auto &stops = res.togetherPlan.days[0].stops;
    QCOMPARE(stops.size(), 1);
    QCOMPARE(stops[0].optionId, QStringLiteral("dine_second"));
    QCOMPARE(stops[0].slot, QStringLiteral("lunch"));

    // Now test if all dining cards have cant
    vBob.markTypes[dSecond.id] = QStringLiteral("cant");
    votes = {vAlice, vBob};

    InTownAssemblyResult resAllVeto = assembleInTown(window, options, votes, travelers, townLat, townLon);
    // Meal slot must remain empty without crashing
    QCOMPARE(resAllVeto.togetherPlan.days[0].stops.size(), 0);
}

void tst_intown_assemble::testDegenerateCases()
{
    PlaceWindow window;
    window.id = QStringLiteral("win_degen");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;

    InTownDay day;
    day.date = QDate(2026, 8, 12);
    day.hasDepartureDeadline = false;
    window.days.append(day);

    double townLat = 44.6488;
    double townLon = -63.5752;

    // 1. No up outings: all outing slots empty
    InTownOption o1;
    o1.id = QStringLiteral("opt_kayak");
    o1.kind = QStringLiteral("activity");
    o1.lat = 44.6488;
    o1.lon = -63.5752;
    o1.durationMin = 60;

    QVector<InTownOption> options = {o1};
    QStringList travelers = {QStringLiteral("alice")};

    InTownVoteInfo vAlice;
    vAlice.travelerId = QStringLiteral("alice");
    vAlice.markTypes[o1.id] = QStringLiteral("unmarked"); // no up
    QVector<InTownVoteInfo> votes = {vAlice};

    InTownAssemblyResult res = assembleInTown(window, options, votes, travelers, townLat, townLon);
    QCOMPARE(res.togetherPlan.days[0].stops.size(), 0);
    QCOMPARE(res.preferSplit, false); // zero-zero tie prefers together

    // 2. All dining skips: all meal slots remain empty
    InTownOption d1;
    d1.id = QStringLiteral("dine_pub");
    d1.kind = QStringLiteral("dining");
    d1.lat = 44.6488;
    d1.lon = -63.5752;
    d1.durationMin = 60;

    options = {d1};
    vAlice.markTypes[d1.id] = QStringLiteral("skip");
    votes = {vAlice};

    InTownAssemblyResult resSkip = assembleInTown(window, options, votes, travelers, townLat, townLon);
    QCOMPARE(resSkip.togetherPlan.days[0].stops.size(), 0);

    // 3. Group score ties: deterministic tie-break by option id
    InTownOption aA;
    aA.id = QStringLiteral("opt_a");
    aA.kind = QStringLiteral("activity");
    aA.lat = 44.6488;
    aA.lon = -63.5752;
    aA.durationMin = 60;

    InTownOption aB;
    aB.id = QStringLiteral("opt_b");
    aB.kind = QStringLiteral("activity");
    aB.lat = 44.6488;
    aB.lon = -63.5752;
    aB.durationMin = 60;

    options = {aB, aA}; // note order in vector
    vAlice.markTypes[aA.id] = QStringLiteral("up");
    vAlice.ranks[aA.id] = 1; // 5 pts
    vAlice.markTypes[aB.id] = QStringLiteral("up");
    vAlice.ranks[aB.id] = 1; // 5 pts
    votes = {vAlice};

    InTownAssemblyResult resTie = assembleInTown(window, options, votes, travelers, townLat, townLon);
    // opt_a must be sorted before opt_b and placed in morning
    QCOMPARE(resTie.togetherPlan.days[0].stops[0].optionId, QStringLiteral("opt_a"));
}

void tst_intown_assemble::testSplitRatio()
{
    PlaceWindow window;
    window.id = QStringLiteral("win_split");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;

    InTownDay day;
    day.date = QDate(2026, 8, 12);
    day.hasDepartureDeadline = false;
    window.days.append(day);

    double townLat = 44.6488;
    double townLon = -63.5752;

    // Alice & Bob want Art Gallery, Charlie & David want Climbing Gym
    InTownOption oArt;
    oArt.id = QStringLiteral("opt_art");
    oArt.kind = QStringLiteral("activity");
    oArt.lat = 44.6488;
    oArt.lon = -63.5752;
    oArt.durationMin = 60;

    InTownOption oClimb;
    oClimb.id = QStringLiteral("opt_climb");
    oClimb.kind = QStringLiteral("activity");
    oClimb.lat = 44.6488;
    oClimb.lon = -63.5752;
    oClimb.durationMin = 60;

    QVector<InTownOption> options = {oArt, oClimb};
    QStringList travelers = {QStringLiteral("alice"), QStringLiteral("bob"), QStringLiteral("charlie"), QStringLiteral("david")};

    // Alice & Bob up Art (rank 1), skip Climb
    InTownVoteInfo vA, vB, vC, vD;
    vA.travelerId = QStringLiteral("alice");
    vA.markTypes[oArt.id] = QStringLiteral("up");
    vA.ranks[oArt.id] = 1;
    vA.markTypes[oClimb.id] = QStringLiteral("skip");

    vB.travelerId = QStringLiteral("bob");
    vB.markTypes[oArt.id] = QStringLiteral("up");
    vB.ranks[oArt.id] = 1;
    vB.markTypes[oClimb.id] = QStringLiteral("skip");

    // Charlie & David up Climb (rank 1), skip Art
    vC.travelerId = QStringLiteral("charlie");
    vC.markTypes[oClimb.id] = QStringLiteral("up");
    vC.ranks[oClimb.id] = 1;
    vC.markTypes[oArt.id] = QStringLiteral("skip");

    vD.travelerId = QStringLiteral("david");
    vD.markTypes[oClimb.id] = QStringLiteral("up");
    vD.ranks[oClimb.id] = 1;
    vD.markTypes[oArt.id] = QStringLiteral("skip");

    QVector<InTownVoteInfo> votes = {vA, vB, vC, vD};

    InTownAssemblyResult res = assembleInTown(window, options, votes, travelers, townLat, townLon);

    // In Together: Party is all 4.
    // For oArt: Alice(5)+Bob(5)+Charlie(-2)+David(-2) = 6 pts
    // For oClimb: Charlie(5)+David(5)+Alice(-2)+Bob(-2) = 6 pts
    // Together total score = 6 + 6 = 12 pts (or 6 if only morning filled).
    // In Split: Party 1 is {alice, bob}, Party 2 is {charlie, david}.
    // Party 1 scores oArt: 5+5 = 10 pts.
    // Party 2 scores oClimb: 5+5 = 10 pts.
    // Split total score = 20 pts.
    // 20 * 4 = 80 >= 12 * 5 = 60.
    QVERIFY(res.preferSplit);
}

void tst_intown_assemble::testK46EnergySpread()
{
    // Window with 2 days
    PlaceWindow window;
    window.id = QStringLiteral("win_k46");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;

    InTownDay d1;
    d1.date = QDate(2026, 8, 12);
    d1.hasDepartureDeadline = false;
    InTownDay d2;
    d2.date = QDate(2026, 8, 13);
    d2.hasDepartureDeadline = false;
    window.days = {d1, d2};

    double townLat = 44.6488;
    double townLon = -63.5752;

    InTownOption o1;
    o1.id = QStringLiteral("act_run");
    o1.kind = QStringLiteral("activity");
    o1.activityLevel = QStringLiteral("high");
    o1.lat = townLat;
    o1.lon = townLon;
    o1.durationMin = 60;

    InTownOption o2;
    o2.id = QStringLiteral("act_hike");
    o2.kind = QStringLiteral("activity");
    o2.activityLevel = QStringLiteral("high");
    o2.lat = townLat;
    o2.lon = townLon;
    o2.durationMin = 60;

    QVector<InTownOption> options = {o1, o2};
    QStringList travelers = {QStringLiteral("alice")};

    InTownVoteInfo vAlice;
    vAlice.travelerId = QStringLiteral("alice");
    vAlice.markTypes[o1.id] = QStringLiteral("up");
    vAlice.ranks[o1.id] = 1;
    vAlice.markTypes[o2.id] = QStringLiteral("up");
    vAlice.ranks[o2.id] = 2;

    // 2-day window: K46 spreads high energy outings to distinct days (Pass 1)
    InTownAssemblyResult res = assembleInTown(window, options, {vAlice}, travelers, townLat, townLon);
    QCOMPARE(res.togetherPlan.days.size(), 2);
    QCOMPARE(res.togetherPlan.days[0].stops.size(), 1);
    QCOMPARE(res.togetherPlan.days[0].stops[0].slot, QStringLiteral("morning"));
    QCOMPARE(res.togetherPlan.days[0].stops[0].optionId, QStringLiteral("act_run"));

    QCOMPARE(res.togetherPlan.days[1].stops.size(), 1);
    QCOMPARE(res.togetherPlan.days[1].stops[0].slot, QStringLiteral("morning"));
    QCOMPARE(res.togetherPlan.days[1].stops[0].optionId, QStringLiteral("act_hike"));

    // 1-day window: Pass 2 fallback allows second high energy outing when no other day is available
    PlaceWindow window1Day = window;
    window1Day.days = {d1};
    InTownAssemblyResult res1Day = assembleInTown(window1Day, options, {vAlice}, travelers, townLat, townLon);
    QCOMPARE(res1Day.togetherPlan.days.size(), 1);
    QCOMPARE(res1Day.togetherPlan.days[0].stops.size(), 2);
    QCOMPARE(res1Day.togetherPlan.days[0].stops[0].slot, QStringLiteral("morning"));
    QCOMPARE(res1Day.togetherPlan.days[0].stops[1].slot, QStringLiteral("afternoon"));
}

void tst_intown_assemble::testSplitOkSingletonGating()
{
    PlaceWindow window;
    window.id = QStringLiteral("win_split_ok");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;
    InTownDay d1;
    d1.date = QDate(2026, 8, 12);
    d1.hasDepartureDeadline = false;
    window.days = {d1};

    double townLat = 44.6488;
    double townLon = -63.5752;

    InTownOption o1;
    o1.id = QStringLiteral("act_museum");
    o1.kind = QStringLiteral("activity");
    o1.lat = townLat;
    o1.lon = townLon;
    o1.durationMin = 60;

    InTownOption o2;
    o2.id = QStringLiteral("act_walk");
    o2.kind = QStringLiteral("activity");
    o2.lat = townLat;
    o2.lon = townLon;
    o2.durationMin = 60;

    QVector<InTownOption> options = {o1, o2};
    QStringList travelers = {QStringLiteral("alice"), QStringLiteral("bob"), QStringLiteral("charlie")};

    InTownVoteInfo vAlice, vBob, vCharlie;
    vAlice.travelerId = QStringLiteral("alice");
    vAlice.markTypes[o1.id] = QStringLiteral("up");
    vAlice.ranks[o1.id] = 1;
    vAlice.splitOk = false; // Alice vetos being singleton

    vBob.travelerId = QStringLiteral("bob");
    vBob.markTypes[o2.id] = QStringLiteral("up");
    vBob.ranks[o2.id] = 1;

    vCharlie.travelerId = QStringLiteral("charlie");
    vCharlie.markTypes[o2.id] = QStringLiteral("up");
    vCharlie.ranks[o2.id] = 1;

    QVector<InTownVoteInfo> votes = {vAlice, vBob, vCharlie};
    InTownAssemblyResult res = assembleInTown(window, options, votes, travelers, townLat, townLon);

    // Because Alice has splitOk = false, singleton partition is blocked
    QCOMPARE(res.preferSplit, false);
    QCOMPARE(res.splitPlan.isSplit, false);

    // If Alice permits split, split can happen
    votes[0].splitOk = true;
    InTownAssemblyResult resOk = assembleInTown(window, options, votes, travelers, townLat, townLon);
    QCOMPARE(resOk.splitPlan.isSplit, true);

    // 4-traveler 2-2 partition has NO singletons (K17: "2-2 (or 1-3 iff every singleton has split_ok)")
    // A traveler in a pair having splitOk = false does NOT block the 2-2 split
    QStringList travelers4 = {QStringLiteral("alice"), QStringLiteral("bob"), QStringLiteral("charlie"), QStringLiteral("david")};
    InTownVoteInfo vDavid;
    vDavid.travelerId = QStringLiteral("david");
    vDavid.markTypes[o2.id] = QStringLiteral("up");
    vDavid.ranks[o2.id] = 1;

    vAlice.splitOk = false; // Alice is paired with Bob in 2-2, not a singleton
    QVector<InTownVoteInfo> votes4 = {vAlice, vBob, vCharlie, vDavid};
    InTownAssemblyResult res4 = assembleInTown(window, options, votes4, travelers4, townLat, townLon);
    QCOMPARE(res4.splitPlan.isSplit, true);
}

void tst_intown_assemble::testRatioStrictGreaterThanTie()
{
    PlaceWindow window;
    window.id = QStringLiteral("win_ratio");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;
    InTownDay d1;
    d1.date = QDate(2026, 8, 12);
    d1.hasDepartureDeadline = false;
    window.days = {d1};

    double townLat = 44.6488;
    double townLon = -63.5752;

    // Construct an exact ratio tie: split * 4 == together * 5
    // Split score = 10, Together score = 8 -> 10 * 4 = 40, 8 * 5 = 40
    // Strict > requires preferSplit == false (ties prefer together)
    InTownOption o1;
    o1.id = QStringLiteral("act_o1");
    o1.kind = QStringLiteral("activity");
    o1.lat = townLat;
    o1.lon = townLon;
    o1.durationMin = 60;

    QStringList travelers = {QStringLiteral("alice"), QStringLiteral("bob"), QStringLiteral("charlie"), QStringLiteral("david")};

    // In together: Party is {alice, bob, charlie, david}.
    // Alice (+5) + Bob (+5) + Charlie (-2) + David (0) = 8.
    // In split: Party 1 is {alice, bob}, Party 2 is {charlie, david}.
    // Party 1 scores o1: Alice (+5) + Bob (+5) = 10.
    // Party 2 has no up for o1: 0.
    // Split score = 10 + 0 = 10.
    // 10 * 4 = 40 == 8 * 5 = 40 -> tie -> preferSplit must be false!
    InTownVoteInfo vA, vB, vC, vD;
    vA.travelerId = QStringLiteral("alice");
    vA.markTypes[o1.id] = QStringLiteral("up");
    vA.ranks[o1.id] = 1; // +5

    vB.travelerId = QStringLiteral("bob");
    vB.markTypes[o1.id] = QStringLiteral("up");
    vB.ranks[o1.id] = 1; // +5

    vC.travelerId = QStringLiteral("charlie");
    vC.markTypes[o1.id] = QStringLiteral("skip"); // -2

    vD.travelerId = QStringLiteral("david");
    vD.markTypes[o1.id] = QStringLiteral("unmarked"); // 0

    QVector<InTownVoteInfo> votes = {vA, vB, vC, vD};
    InTownAssemblyResult res = assembleInTown(window, {o1}, votes, travelers, townLat, townLon);

    QCOMPARE(res.togetherPlan.totalScore, 8);
    QCOMPARE(res.splitPlan.totalScore, 10);
    QCOMPARE(res.preferSplit, false);
}

void tst_intown_assemble::testMealEligibilityDistance()
{
    PlaceWindow window;
    window.id = QStringLiteral("win_dist");
    window.stayStartMin = 9 * 60;
    window.stayEndMin = 18 * 60;
    InTownDay d1;
    d1.date = QDate(2026, 8, 12);
    d1.hasDepartureDeadline = false;
    window.days = {d1};

    double townLat = 44.6488;
    double townLon = -63.5752;

    // Dining 1: close (~0.5 km) -> walkMin ~6 <= 12 -> eligible
    InTownOption dClose;
    dClose.id = QStringLiteral("dine_close");
    dClose.kind = QStringLiteral("dining");
    dClose.lat = 44.6520;
    dClose.lon = -63.5752;
    dClose.durationMin = 60;

    // Dining 2: far (~15 km) -> walkMin ~180 > 12, taxiMin = 3 + 30 = 33 > 8 -> ineligible
    InTownOption dFar;
    dFar.id = QStringLiteral("dine_far");
    dFar.kind = QStringLiteral("dining");
    dFar.lat = 44.7800;
    dFar.lon = -63.5752;
    dFar.durationMin = 60;

    QStringList travelers = {QStringLiteral("alice")};

    InTownVoteInfo vAlice;
    vAlice.travelerId = QStringLiteral("alice");
    vAlice.markTypes[dFar.id] = QStringLiteral("up");
    vAlice.ranks[dFar.id] = 1; // ranked higher
    vAlice.markTypes[dClose.id] = QStringLiteral("up");
    vAlice.ranks[dClose.id] = 2; // ranked lower

    QVector<InTownVoteInfo> votes = {vAlice};
    InTownAssemblyResult res = assembleInTown(window, {dClose, dFar}, votes, travelers, townLat, townLon);

    // Far dining must be excluded by inTownMealEligible despite higher rank; close dining chosen
    QCOMPARE(res.togetherPlan.days[0].stops.size(), 1);
    QCOMPARE(res.togetherPlan.days[0].stops[0].optionId, QStringLiteral("dine_close"));
}

QTEST_MAIN(tst_intown_assemble)
#include "tst_intown_assemble.moc"

