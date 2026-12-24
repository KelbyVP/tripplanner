#include "TpNoModalDialogs.h"

#include "JsonFileStore.h"
#include "PlanViewModel.h"
#include "SegmentCatalogStore.h"
#include "plan/CabinScorerService.h"
#include "plan/FlightSandboxService.h"
#include "plan/GroupCoordinationService.h"
#include "plan/PlanMapListModel.h"
#include "plan/PlanTripStore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class TstPlanModules : public QObject
{
    Q_OBJECT

private slots:
    void planTripStoreIsolatesTripsAndRejectsEmptyPaths();
    void planMapListModelExposesRolesAndGuardsBounds();
    void groupCabinsMeetingsAndTasksPersistPerTrip();
    void groupExcursionVotesReadIntownJsonAndFlagSplitParty();
    void flightSandboxEvaluatesEmbarkDayEarlyTightLayoverAndDisembark();
    void flightSandboxRecommendsDayEarlyWithHotelVsSameDay();
    void cabinScorerEvaluatesEscapeSpatialDeckTable();
    void cabinScorerEvaluatesEpicLifeboatsAndRanksCandidates();
    void planViewModelWiresAllThreeModulesAndSegmentDetails();
};

void TstPlanModules::planTripStoreIsolatesTripsAndRejectsEmptyPaths()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QJsonObject emptyCheck;
    emptyCheck.insert(QStringLiteral("k"), QStringLiteral("v"));
    QVERIFY(!PlanTripStore::writeTripSection(QString(), QStringLiteral("x.json"),
                                             QStringLiteral("t1"), emptyCheck));
    QVERIFY(!PlanTripStore::writeTripSection(dir.path(), QString(),
                                             QStringLiteral("t1"), emptyCheck));
    QVERIFY(!PlanTripStore::writeTripSection(dir.path(), QStringLiteral("x.json"),
                                             QString(), emptyCheck));
    QVERIFY(PlanTripStore::readTripSection(QString(), QStringLiteral("x.json"),
                                           QStringLiteral("t1"))
                .isEmpty());
    QVERIFY(PlanTripStore::readTripSection(dir.path(), QStringLiteral("missing.json"),
                                           QStringLiteral("t1"))
                .isEmpty());

    QJsonArray arrA;
    arrA.append(QStringLiteral("alpha"));
    QJsonArray arrB;
    arrB.append(QStringLiteral("beta"));
    QVERIFY(PlanTripStore::writeTripArray(dir.path(), QStringLiteral("arr.json"),
                                          QStringLiteral("trip-a"), arrA));
    QVERIFY(PlanTripStore::writeTripArray(dir.path(), QStringLiteral("arr.json"),
                                          QStringLiteral("trip-b"), arrB));

    QCOMPARE(PlanTripStore::readTripArray(dir.path(), QStringLiteral("arr.json"),
                                          QStringLiteral("trip-a"))
                 .size(),
             1);
    QCOMPARE(PlanTripStore::readTripArray(dir.path(), QStringLiteral("arr.json"),
                                          QStringLiteral("trip-b"))
                 .first()
                 .toString(),
             QStringLiteral("beta"));
}

void TstPlanModules::planMapListModelExposesRolesAndGuardsBounds()
{
    PlanMapListModel model({"alpha", "beta"});
    QCOMPARE(model.rowCount(), 0);

    QVariantMap row;
    row.insert(QStringLiteral("alpha"), QStringLiteral("one"));
    row.insert(QStringLiteral("beta"), 42);
    model.setRows({row});

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.rowCount(model.index(0, 0)), 0);
    QCOMPARE(model.data(QModelIndex(), Qt::UserRole + 1), QVariant());
    QCOMPARE(model.data(model.index(-1, 0), Qt::UserRole + 1), QVariant());
    QCOMPARE(model.data(model.index(5, 0), Qt::UserRole + 1), QVariant());
    QCOMPARE(model.data(model.index(0, 0), Qt::UserRole + 99), QVariant());
    QCOMPARE(model.data(model.index(0, 0), Qt::UserRole + 1).toString(), QStringLiteral("one"));
    QCOMPARE(model.data(model.index(0, 0), Qt::UserRole + 2).toInt(), 42);

    const auto roles = model.roleNames();
    QCOMPARE(roles.value(Qt::UserRole + 1), QByteArray("alpha"));
    QCOMPARE(roles.value(Qt::UserRole + 2), QByteArray("beta"));
}

void TstPlanModules::groupCabinsMeetingsAndTasksPersistPerTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    GroupCoordinationService svc;
    QCOMPARE(GroupCoordinationService::splitTravelersCsv(QStringLiteral(" Kelby, Sam , Kelby , ")),
             (QStringList{QStringLiteral("Kelby"), QStringLiteral("Sam")}));

    // Refuses writes when storageDir or required fields are missing
    GroupCabinAssignment cab;
    cab.cabinNumber = QStringLiteral("12418");
    QVERIFY(svc.saveCabinAssignment(QStringLiteral("t1"), cab).isEmpty());

    svc.setStorageDir(dir.path());
    QCOMPARE(svc.storageDir(), dir.path());
    QVERIFY(svc.saveCabinAssignment(QString(), cab).isEmpty());
    QVERIFY(svc.saveCabinAssignment(QStringLiteral("t1"), GroupCabinAssignment{}).isEmpty());

    cab.deck = QStringLiteral("12");
    cab.shipName = QStringLiteral("Norwegian Escape");
    cab.travelers = {QStringLiteral("Kelby"), QStringLiteral("Sam")};
    cab.notes = QStringLiteral("Starboard midship");
    const QString cabId = svc.saveCabinAssignment(QStringLiteral("t1"), cab);
    QVERIFY(!cabId.isEmpty());

    // Update in place + add second cabin + verify trip isolation
    cab.id = cabId;
    cab.notes = QStringLiteral("Updated note");
    QCOMPARE(svc.saveCabinAssignment(QStringLiteral("t1"), cab), cabId);

    GroupCabinAssignment cab2;
    cab2.cabinNumber = QStringLiteral("12420");
    cab2.deck = QStringLiteral("12");
    cab2.shipName = QStringLiteral("Norwegian Escape");
    cab2.travelers = {QStringLiteral("Alex")};
    const QString cab2Id = svc.saveCabinAssignment(QStringLiteral("t1"), cab2);
    QVERIFY(!cab2Id.isEmpty());

    QCOMPARE(svc.cabinAssignments(QStringLiteral("t1")).size(), 2);
    QCOMPARE(svc.cabinAssignments(QStringLiteral("t1")).first().notes,
             QStringLiteral("Updated note"));
    QCOMPARE(svc.cabinAssignments(QStringLiteral("other-trip")).size(), 0);
    QVERIFY(!svc.removeCabinAssignment(QStringLiteral("t1"), QStringLiteral("missing")));
    QVERIFY(!svc.removeCabinAssignment(QString(), cab2Id));
    QVERIFY(svc.removeCabinAssignment(QStringLiteral("t1"), cab2Id));
    QCOMPARE(svc.cabinAssignments(QStringLiteral("t1")).size(), 1);

    // Offline meeting points sorted by dayIso, then timeHhmm
    QVERIFY(svc.saveMeetingPoint(QStringLiteral("t1"), GroupMeetingPoint{}).isEmpty());
    GroupMeetingPoint mLate;
    mLate.dayIso = QStringLiteral("2026-09-28");
    mLate.timeHhmm = QStringLiteral("1530");
    mLate.place = QStringLiteral("Pier 21 Clock Tower");
    mLate.fallbackNote = QStringLiteral("Head straight to gangway if late");
    const QString mLateId = svc.saveMeetingPoint(QStringLiteral("t1"), mLate);
    QVERIFY(!mLateId.isEmpty());

    GroupMeetingPoint mEarly;
    mEarly.dayIso = QStringLiteral("2026-09-28");
    mEarly.timeHhmm = QStringLiteral("0830");
    mEarly.place = QStringLiteral("Deck 6 Atrium");
    const QString mEarlyId = svc.saveMeetingPoint(QStringLiteral("t1"), mEarly);
    QVERIFY(!mEarlyId.isEmpty());

    mEarly.id = mEarlyId;
    mEarly.fallbackNote = QStringLiteral("Wait 10 minutes");
    QCOMPARE(svc.saveMeetingPoint(QStringLiteral("t1"), mEarly), mEarlyId);

    const QVector<GroupMeetingPoint> meetings = svc.meetingPoints(QStringLiteral("t1"));
    QCOMPARE(meetings.size(), 2);
    QCOMPARE(meetings.at(0).place, QStringLiteral("Deck 6 Atrium"));
    QCOMPARE(meetings.at(0).fallbackNote, QStringLiteral("Wait 10 minutes"));
    QCOMPARE(meetings.at(1).place, QStringLiteral("Pier 21 Clock Tower"));
    QVERIFY(!svc.removeMeetingPoint(QStringLiteral("t1"), QStringLiteral("missing")));
    QVERIFY(svc.removeMeetingPoint(QStringLiteral("t1"), mLateId));
    QCOMPARE(svc.meetingPoints(QStringLiteral("t1")).size(), 1);

    // Shared party packing & task assignments
    QVERIFY(svc.savePartyTask(QStringLiteral("t1"), GroupPartyTask{}).isEmpty());
    GroupPartyTask t1;
    t1.item = QStringLiteral("First-aid kit & seasickness bands");
    t1.assignedTo = QStringLiteral("Kelby");
    const QString taskId = svc.savePartyTask(QStringLiteral("t1"), t1);
    QVERIFY(!taskId.isEmpty());

    t1.id = taskId;
    t1.assignedTo = QStringLiteral("Sam");
    QCOMPARE(svc.savePartyTask(QStringLiteral("t1"), t1), taskId);
    QCOMPARE(svc.partyTasks(QStringLiteral("t1")).first().assignedTo, QStringLiteral("Sam"));
    QVERIFY(!svc.partyTasks(QStringLiteral("t1")).first().done);

    QVERIFY(svc.togglePartyTaskDone(QStringLiteral("t1"), taskId));
    QVERIFY(svc.partyTasks(QStringLiteral("t1")).first().done);
    QVERIFY(svc.togglePartyTaskDone(QStringLiteral("t1"), taskId));
    QVERIFY(!svc.partyTasks(QStringLiteral("t1")).first().done);
    QVERIFY(!svc.togglePartyTaskDone(QStringLiteral("t1"), QStringLiteral("missing")));
    QVERIFY(!svc.setPartyTaskDone(QStringLiteral("t1"), QStringLiteral("missing"), true));

    // Reload across fresh service instance to prove JsonFileStore persistence
    GroupCoordinationService reloaded;
    reloaded.setStorageDir(dir.path());
    QCOMPARE(reloaded.cabinAssignments(QStringLiteral("t1")).size(), 1);
    QCOMPARE(reloaded.meetingPoints(QStringLiteral("t1")).size(), 1);
    QCOMPARE(reloaded.partyTasks(QStringLiteral("t1")).size(), 1);

    QVERIFY(!reloaded.removePartyTask(QStringLiteral("t1"), QStringLiteral("missing")));
    QVERIFY(reloaded.removePartyTask(QStringLiteral("t1"), taskId));
    QCOMPARE(reloaded.partyTasks(QStringLiteral("t1")).size(), 0);
}

void TstPlanModules::groupExcursionVotesReadIntownJsonAndFlagSplitParty()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    GroupCoordinationService svc;
    svc.setStorageDir(dir.path());
    const QString votesPath = dir.filePath(QStringLiteral("intown_votes.json"));
    svc.setVotesFilePath(votesPath);
    QCOMPARE(svc.resolvedVotesFilePath(), votesPath);
    QVERIFY(svc.splitPartyOverview(QStringLiteral("t1")).contains(QStringLiteral("No excursion")));

    // Write intown_votes.json with:
    // - halifax: Kelby #1 Citadel, Sam #1 Peggy's Cove -> SPLIT PARTY!
    // - gibraltar: Kelby #1 Rock Cable Car, Sam #1 Rock Cable Car -> TOGETHER!
    // - sydney_ns: Kelby numeric shorthand 1 -> SINGLE VOTER!
    QJsonObject kelbyMarks;
    kelbyMarks.insert(QStringLiteral("halifax-citadel"),
                      QJsonObject{{QStringLiteral("mark"), QStringLiteral("up")},
                                  {QStringLiteral("rank"), 1},
                                  {QStringLiteral("title"), QStringLiteral("Halifax Citadel")}});
    kelbyMarks.insert(QStringLiteral("halifax-peggys-cove"),
                      QJsonObject{{QStringLiteral("mark"), QStringLiteral("up")},
                                  {QStringLiteral("rank"), 2},
                                  {QStringLiteral("title"), QStringLiteral("Peggy's Cove")}});
    kelbyMarks.insert(QStringLiteral("halifax-oysters"),
                      QJsonObject{{QStringLiteral("mark"), QStringLiteral("cant")},
                                  {QStringLiteral("rank"), 0}});
    kelbyMarks.insert(QStringLiteral("gibraltar-cable-car"),
                      QJsonObject{{QStringLiteral("mark"), QStringLiteral("up")},
                                  {QStringLiteral("rank"), 1}});
    kelbyMarks.insert(QStringLiteral("sydney_fortress"), 1);

    QJsonObject samMarks;
    samMarks.insert(QStringLiteral("halifax-peggys-cove"),
                    QJsonObject{{QStringLiteral("mark"), QStringLiteral("up")},
                                {QStringLiteral("rank"), 1},
                                {QStringLiteral("title"), QStringLiteral("Peggy's Cove")}});
    samMarks.insert(QStringLiteral("gibraltar-cable-car"),
                    QJsonObject{{QStringLiteral("mark"), QStringLiteral("up")},
                                {QStringLiteral("rank"), 1}});

    QJsonObject travelers;
    travelers.insert(QStringLiteral("Kelby"), kelbyMarks);
    travelers.insert(QStringLiteral("Sam"), samMarks);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("travelers"), travelers);
    QVERIFY(JsonFileStore::write(votesPath, root));

    // Auto-discovery when explicit votes path is cleared
    svc.setVotesFilePath(QString());
    QCOMPARE(svc.resolvedVotesFilePath(), votesPath);

    const QVector<GroupExcursionDayTally> tallies = svc.excursionTallies(QStringLiteral("t1"));
    QCOMPARE(tallies.size(), 3);

    bool sawHalifaxSplit = false;
    bool sawGibraltarTogether = false;
    for (const GroupExcursionDayTally &t : tallies) {
        if (t.dayKey == QLatin1String("halifax")) {
            QVERIFY(t.splitParty);
            // Peggy's Cove has 3 (Sam #1) + 2 (Kelby #2) = 5 pts; Citadel has 3 pts
            QCOMPARE(t.topActivity, QStringLiteral("Peggy's Cove"));
            QVERIFY(t.splitSummaryLine.contains(QStringLiteral("Split party")));
            sawHalifaxSplit = true;
        } else if (t.dayKey == QLatin1String("gibraltar")) {
            QVERIFY(!t.splitParty);
            QCOMPARE(t.voterCount, 2);
            QVERIFY(t.splitSummaryLine.contains(QStringLiteral("Together")));
            sawGibraltarTogether = true;
        }
    }
    QVERIFY(sawHalifaxSplit);
    QVERIFY(sawGibraltarTogether);
    QVERIFY(svc.splitPartyOverview(QStringLiteral("t1"))
                .contains(QStringLiteral("1 split-party day(s)")));

    // Explicit recorded party ballots (create, update, remove, consensus overview)
    QVERIFY(svc.recordExcursionBallot(QStringLiteral("t1"), QString(), QStringLiteral("Kelby"),
                                      QStringLiteral("Walk"))
                .isEmpty());
    GroupCoordinationService isolated;
    isolated.setStorageDir(dir.path());
    isolated.setVotesFilePath(dir.filePath(QStringLiteral("nonexistent_votes.json")));
    const QString b1 = isolated.recordExcursionBallot(
        QStringLiteral("t2"), QStringLiteral("2026-10-04"), QStringLiteral("Kelby"),
        QStringLiteral("Sete Cidades Crater"), 1);
    QVERIFY(!b1.isEmpty());
    // Update same (dayKey, traveler, rank)
    QCOMPARE(isolated.recordExcursionBallot(
                 QStringLiteral("t2"), QStringLiteral("2026-10-04"), QStringLiteral("Kelby"),
                 QStringLiteral("Furnas Hot Springs"), 1),
             b1);
    const QString b2 = isolated.recordExcursionBallot(
        QStringLiteral("t2"), QStringLiteral("2026-10-04"), QStringLiteral("Sam"),
        QStringLiteral("Furnas Hot Springs"), 1);
    QVERIFY(!b2.isEmpty());
    QVERIFY(isolated.splitPartyOverview(QStringLiteral("t2"))
                .contains(QStringLiteral("Party agrees")));
    QVERIFY(!isolated.removeExcursionBallot(QStringLiteral("t2"), QStringLiteral("missing")));
    QVERIFY(isolated.removeExcursionBallot(QStringLiteral("t2"), b2));
    QCOMPARE(isolated.excursionBallots(QStringLiteral("t2")).size(), 1);
}

void TstPlanModules::flightSandboxEvaluatesEmbarkDayEarlyTightLayoverAndDisembark()
{
    // 1) Same-day tight arrival (< 4h before all-aboard) -> High missed-ship risk
    FlightSandboxOption tightSameDay;
    tightSameDay.label = QStringLiteral("Late Same-Day");
    tightSameDay.priceUsd = 390.0;
    tightSameDay.arrivalDaysBeforeEmbark = 0;
    tightSameDay.arrivalHour = 13.0;
    tightSameDay.allAboardHour = 16.0;
    const FlightOptionEvaluation evalTight = FlightSandboxService::evaluate(tightSameDay);
    QCOMPARE(evalTight.effectiveCostUsd, 390.0);
    QCOMPARE(evalTight.bufferHours, 3.0);
    QCOMPARE(evalTight.riskLevel, QStringLiteral("High missed-ship risk"));

    // 2) Same-day adequate arrival hour BUT tight 50m layover (< 75m) -> High missed-ship risk
    FlightSandboxOption tightLayoverSameDay;
    tightLayoverSameDay.label = QStringLiteral("Tight Layover Same-Day");
    tightLayoverSameDay.priceUsd = 340.0;
    tightLayoverSameDay.stops = 1;
    tightLayoverSameDay.shortestLayoverMin = 50;
    tightLayoverSameDay.arrivalDaysBeforeEmbark = 0;
    tightLayoverSameDay.arrivalHour = 9.5;
    tightLayoverSameDay.allAboardHour = 16.0;
    const FlightOptionEvaluation evalConn = FlightSandboxService::evaluate(tightLayoverSameDay);
    QVERIFY(evalConn.tightConnection);
    QCOMPARE(evalConn.riskLevel, QStringLiteral("High missed-ship risk"));
    QVERIFY(evalConn.riskDetailLine.contains(QStringLiteral("50m")));

    // 3) Same-day morning nonstop (6.5h buffer) -> Moderate risk
    FlightSandboxOption morningSameDay;
    morningSameDay.label = QStringLiteral("Morning Nonstop Same-Day");
    morningSameDay.priceUsd = 460.0;
    morningSameDay.stops = 0;
    morningSameDay.arrivalDaysBeforeEmbark = 0;
    morningSameDay.arrivalHour = 9.5;
    morningSameDay.allAboardHour = 16.0;
    const FlightOptionEvaluation evalMorning = FlightSandboxService::evaluate(morningSameDay);
    QVERIFY(!evalMorning.tightConnection);
    QCOMPARE(evalMorning.riskLevel, QStringLiteral("Moderate risk"));

    // 4) Fly-in-a-day-early with hotel & 95m connection -> Low risk
    FlightSandboxOption dayEarly;
    dayEarly.label = QStringLiteral("Day-Early 1-Stop");
    dayEarly.priceUsd = 370.0;
    dayEarly.hotelCostUsd = 180.0;
    dayEarly.arrivalDaysBeforeEmbark = 1;
    dayEarly.stops = 1;
    dayEarly.shortestLayoverMin = 95;
    dayEarly.arrivalHour = 18.0;
    dayEarly.allAboardHour = 16.0;
    const FlightOptionEvaluation evalEarly = FlightSandboxService::evaluate(dayEarly);
    QCOMPARE(evalEarly.effectiveCostUsd, 550.0);
    QCOMPARE(evalEarly.bufferHours, 22.0);
    QVERIFY(!evalEarly.tightConnection);
    QCOMPARE(evalEarly.riskLevel, QStringLiteral("Low risk"));

    // 5) Two-days-early hotel math -> price + 2 * hotel
    FlightSandboxOption twoDaysEarly = dayEarly;
    twoDaysEarly.arrivalDaysBeforeEmbark = 2;
    const FlightOptionEvaluation evalTwo = FlightSandboxService::evaluate(twoDaysEarly);
    QCOMPARE(evalTwo.effectiveCostUsd, 730.0);
    QCOMPARE(evalTwo.riskLevel, QStringLiteral("Low risk"));

    // 6) Disembarkation return flights (gangwayOpenHour = 7.0 -> airport ready at 10.0)
    FlightSandboxOption earlyReturn;
    earlyReturn.label = QStringLiteral("9:45 Return");
    earlyReturn.isDisembarkReturn = true;
    earlyReturn.gangwayOpenHour = 7.0;
    earlyReturn.departureHour = 9.75;
    earlyReturn.priceUsd = 310.0;
    QCOMPARE(FlightSandboxService::evaluate(earlyReturn).riskLevel,
             QStringLiteral("High missed-ship risk"));

    FlightSandboxOption midMorningReturn = earlyReturn;
    midMorningReturn.departureHour = 11.25;
    QCOMPARE(FlightSandboxService::evaluate(midMorningReturn).riskLevel,
             QStringLiteral("Moderate risk"));

    FlightSandboxOption safeReturn = earlyReturn;
    safeReturn.departureHour = 13.5;
    const FlightOptionEvaluation evalSafeReturn = FlightSandboxService::evaluate(safeReturn);
    QCOMPARE(evalSafeReturn.riskLevel, QStringLiteral("Low risk"));
    QCOMPARE(evalSafeReturn.bufferHours, 3.5);
}

void TstPlanModules::flightSandboxRecommendsDayEarlyWithHotelVsSameDay()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    FlightSandboxService svc;
    QVERIFY(svc.saveOption(QStringLiteral("t1"), FlightSandboxOption{}).isEmpty());
    svc.setStorageDir(dir.path());
    QCOMPARE(svc.storageDir(), dir.path());
    QVERIFY(svc.bestOptionSummaryLine(QStringLiteral("t1")).contains(QStringLiteral("Add flight")));

    FlightSandboxOption sameDay;
    sameDay.label = QStringLiteral("Same-Day Nonstop");
    sameDay.airline = QStringLiteral("Delta");
    sameDay.route = QStringLiteral("SEA to JFK");
    sameDay.priceUsd = 440.0;
    sameDay.arrivalDaysBeforeEmbark = 0;
    sameDay.arrivalHour = 10.0;
    sameDay.allAboardHour = 16.0;
    const QString sameId = svc.saveOption(QStringLiteral("t1"), sameDay);
    QVERIFY(!sameId.isEmpty());
    QVERIFY(svc.bestOptionSummaryLine(QStringLiteral("t1")).contains(QStringLiteral("$440")));

    // Add Day-Early ($360 air + $180 hotel = $540 -> adds $100 over same-day to buy 22h buffer)
    FlightSandboxOption dayEarly;
    dayEarly.label = QStringLiteral("Day-Early + Hotel");
    dayEarly.airline = QStringLiteral("JetBlue");
    dayEarly.route = QStringLiteral("SEA to JFK");
    dayEarly.priceUsd = 360.0;
    dayEarly.hotelCostUsd = 180.0;
    dayEarly.arrivalDaysBeforeEmbark = 1;
    dayEarly.arrivalHour = 18.0;
    dayEarly.allAboardHour = 16.0;
    const QString earlyId = svc.saveOption(QStringLiteral("t1"), dayEarly);
    QVERIFY(!earlyId.isEmpty());

    const QString recAdds = svc.bestOptionSummaryLine(QStringLiteral("t1"));
    QVERIFY(recAdds.contains(QStringLiteral("Day-Early + Hotel")));
    QVERIFY(recAdds.contains(QStringLiteral("adds $100")));
    QVERIFY(recAdds.contains(QStringLiteral("Low risk")));

    // Update Day-Early airfare down to $220 ($220 + $180 = $400 -> saves $40 over same-day!)
    dayEarly.id = earlyId;
    dayEarly.priceUsd = 220.0;
    QCOMPARE(svc.saveOption(QStringLiteral("t1"), dayEarly), earlyId);
    const QString recSaves = svc.bestOptionSummaryLine(QStringLiteral("t1"));
    QVERIFY(recSaves.contains(QStringLiteral("saves $40")));

    // Pure return-leg trip comparison exercises general recommendation branch
    FlightSandboxOption retA;
    retA.label = QStringLiteral("Afternoon Return");
    retA.isDisembarkReturn = true;
    retA.priceUsd = 290.0;
    retA.gangwayOpenHour = 7.0;
    retA.departureHour = 14.0;
    FlightSandboxOption retB = retA;
    retB.label = QStringLiteral("Early Return");
    retB.departureHour = 9.5;
    QVERIFY(!svc.saveOption(QStringLiteral("ret-trip"), retA).isEmpty());
    QVERIFY(!svc.saveOption(QStringLiteral("ret-trip"), retB).isEmpty());
    QVERIFY(svc.bestOptionSummaryLine(QStringLiteral("ret-trip"))
                .contains(QStringLiteral("Afternoon Return")));

    QVERIFY(!svc.removeOption(QStringLiteral("t1"), QStringLiteral("missing")));
    QVERIFY(svc.removeOption(QStringLiteral("t1"), sameId));
    QCOMPARE(svc.options(QStringLiteral("t1")).size(), 1);
}

void TstPlanModules::cabinScorerEvaluatesEscapeSpatialDeckTable()
{
    QCOMPARE(CabinScorerService::supportedShips().size(), 2);
    QVERIFY(CabinScorerService::isKnownZone(QStringLiteral("mid_aft")));
    QVERIFY(!CabinScorerService::isKnownZone(QStringLiteral("bridge")));
    QVERIFY(CabinScorerService::isKnownSide(QStringLiteral("starboard")));
    QVERIFY(!CabinScorerService::isKnownSide(QStringLiteral("center")));
    QVERIFY(CabinScorerService::isKnownCategory(QStringLiteral("club_balcony")));
    QVERIFY(!CabinScorerService::isKnownCategory(QStringLiteral("steerage")));

    // 1) Escape Deck 12 Midship Balcony (pure stateroom sandwich 10-14)
    CabinCandidateInput deck12Mid;
    deck12Mid.shipName = QStringLiteral("Norwegian Escape");
    deck12Mid.cabinNumber = QStringLiteral("12418");
    deck12Mid.deck = 12;
    deck12Mid.zone = QStringLiteral("mid");
    deck12Mid.side = QStringLiteral("starboard");
    deck12Mid.category = QStringLiteral("balcony");
    const CabinScoreReport rep12 = CabinScorerService::scoreCabin(deck12Mid);
    QVERIFY(rep12.overallScore >= 90);
    QVERIFY(rep12.cons.isEmpty());
    QVERIFY(rep12.verticalNoiseNote.contains(QStringLiteral("Pure stateroom sandwich")));

    // 2) Escape Deck 15 Mid-Aft Balcony (under Deck 16 Pool / Garden Cafe / galley)
    CabinCandidateInput deck15UnderGalley = deck12Mid;
    deck15UnderGalley.cabinNumber = QStringLiteral("15820");
    deck15UnderGalley.deck = 15;
    deck15UnderGalley.zone = QStringLiteral("mid_aft");
    const CabinScoreReport rep15 = CabinScorerService::scoreCabin(deck15UnderGalley);
    QVERIFY(rep15.overallScore < 75);
    QVERIFY(rep12.overallScore - rep15.overallScore >= 20);
    QVERIFY(rep15.verticalNoiseNote.contains(QStringLiteral("Deck 16 Pool, Garden Cafe, and galley")));

    // 3) Escape Deck 9 Midship Balcony (over Deck 8 Waterfront promenade overhang & bars)
    CabinCandidateInput deck9Waterfront = deck12Mid;
    deck9Waterfront.cabinNumber = QStringLiteral("9740");
    deck9Waterfront.deck = 9;
    const CabinScoreReport rep9 = CabinScorerService::scoreCabin(deck9Waterfront);
    QVERIFY(rep9.overallScore < rep12.overallScore);
    QVERIFY(rep9.sightlineNote.contains(QStringLiteral("Waterfront")));
    QVERIFY(rep9.verticalNoiseNote.contains(QStringLiteral("Waterfront")));

    // 4) Connecting door penalty vs traveling with adjoining group bonus
    CabinCandidateInput deck12ConnectingStranger = deck12Mid;
    deck12ConnectingStranger.connectingDoor = true;
    deck12ConnectingStranger.travelingWithAdjoining = false;
    const CabinScoreReport repConnStranger = CabinScorerService::scoreCabin(deck12ConnectingStranger);
    QCOMPARE(rep12.overallScore - repConnStranger.overallScore, 12);
    QVERIFY(repConnStranger.acousticBleedNote.contains(QStringLiteral("Warning")));

    CabinCandidateInput deck12ConnectingParty = deck12Mid;
    deck12ConnectingParty.connectingDoor = true;
    deck12ConnectingParty.travelingWithAdjoining = true;
    const CabinScoreReport repConnParty = CabinScorerService::scoreCabin(deck12ConnectingParty);
    QVERIFY(repConnParty.overallScore > rep12.overallScore);
    QVERIFY(repConnParty.acousticBleedNote.contains(QStringLiteral("party")));

    // 5) Escape Theater fore (Deck 5 under Deck 6, Deck 8 over Deck 7 Casino), Inside & Haven
    CabinCandidateInput deck5ForeInside;
    deck5ForeInside.shipName = QStringLiteral("Norwegian Escape");
    deck5ForeInside.cabinNumber = QStringLiteral("5110");
    deck5ForeInside.deck = 5;
    deck5ForeInside.zone = QStringLiteral("fore");
    deck5ForeInside.category = QStringLiteral("inside");
    const CabinScoreReport rep5 = CabinScorerService::scoreCabin(deck5ForeInside);
    QVERIFY(rep5.verticalNoiseNote.contains(QStringLiteral("theater")));
    QVERIFY(rep5.sightlineNote.contains(QStringLiteral("Interior")));
    QVERIFY(rep5.motionNote.contains(QStringLiteral("bow pitch")));

    CabinCandidateInput deck8Casino = deck12Mid;
    deck8Casino.cabinNumber = QStringLiteral("8412");
    deck8Casino.deck = 8;
    const CabinScoreReport rep8 = CabinScorerService::scoreCabin(deck8Casino);
    QVERIFY(rep8.verticalNoiseNote.contains(QStringLiteral("casino")));

    CabinCandidateInput deck18Haven = deck12Mid;
    deck18Haven.cabinNumber = QStringLiteral("18106");
    deck18Haven.deck = 18;
    deck18Haven.zone = QStringLiteral("aft");
    deck18Haven.category = QStringLiteral("haven");
    const CabinScoreReport repHaven = CabinScorerService::scoreCabin(deck18Haven);
    QVERIFY(repHaven.verticalNoiseNote.contains(QStringLiteral("Haven")));
    QVERIFY(repHaven.proximityNote.contains(QStringLiteral("Haven Courtyard")));
}

void TstPlanModules::cabinScorerEvaluatesEpicLifeboatsAndRanksCandidates()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    CabinScorerService svc;
    QVERIFY(svc.saveCandidate(QStringLiteral("epic-trip"), CabinCandidateInput{}).isEmpty());
    svc.setStorageDir(dir.path());
    QCOMPARE(svc.storageDir(), dir.path());
    QVERIFY(svc.comparisonSummaryLine(QStringLiteral("epic-trip"))
                .contains(QStringLiteral("Score candidate")));

    // Norwegian Epic Deck 8 Balcony -> lifeboat overhang sightline note + Deck 7 casino noise
    CabinCandidateInput epicDeck8;
    epicDeck8.shipName = QStringLiteral("Norwegian Epic");
    epicDeck8.cabinNumber = QStringLiteral("8140");
    epicDeck8.deck = 8;
    epicDeck8.zone = QStringLiteral("mid");
    epicDeck8.side = QStringLiteral("port");
    epicDeck8.category = QStringLiteral("balcony");
    const QString id8 = svc.saveCandidate(QStringLiteral("epic-trip"), epicDeck8);
    QVERIFY(!id8.isEmpty());
    QVERIFY(svc.comparisonSummaryLine(QStringLiteral("epic-trip")).contains(QStringLiteral("8140")));

    // Norwegian Epic Deck 14 Balcony -> under Deck 15 Pool / Garden Cafe
    CabinCandidateInput epicDeck14 = epicDeck8;
    epicDeck14.cabinNumber = QStringLiteral("14088");
    epicDeck14.deck = 14;
    const QString id14 = svc.saveCandidate(QStringLiteral("epic-trip"), epicDeck14);
    QVERIFY(!id14.isEmpty());

    // Norwegian Epic Deck 11 Mid-Fore Balcony -> pure quiet zone (9-13) + elevator proximity
    CabinCandidateInput epicDeck11 = epicDeck8;
    epicDeck11.cabinNumber = QStringLiteral("11062");
    epicDeck11.deck = 11;
    epicDeck11.zone = QStringLiteral("mid_fore");
    const QString id11 = svc.saveCandidate(QStringLiteral("epic-trip"), epicDeck11);
    QVERIFY(!id11.isEmpty());

    // Update id11 in place
    epicDeck11.id = id11;
    epicDeck11.side = QStringLiteral("starboard");
    QCOMPARE(svc.saveCandidate(QStringLiteral("epic-trip"), epicDeck11), id11);

    const QVector<CabinScoreReport> ranked = svc.rankedReports(QStringLiteral("epic-trip"));
    QCOMPARE(ranked.size(), 3);
    QCOMPARE(ranked.at(0).candidate.cabinNumber, QStringLiteral("11062"));
    QVERIFY(ranked.at(0).overallScore > ranked.at(1).overallScore);

    bool foundLifeboatNote = false;
    bool foundDeck15PoolNote = false;
    for (const CabinScoreReport &r : ranked) {
        if (r.candidate.cabinNumber == QLatin1String("8140"))
            foundLifeboatNote = r.sightlineNote.contains(QStringLiteral("Lifeboat"));
        if (r.candidate.cabinNumber == QLatin1String("14088"))
            foundDeck15PoolNote = r.verticalNoiseNote.contains(QStringLiteral("Deck 15 Pool"));
    }
    QVERIFY(foundLifeboatNote);
    QVERIFY(foundDeck15PoolNote);
    QVERIFY(svc.comparisonSummaryLine(QStringLiteral("epic-trip"))
                .contains(QStringLiteral("Top pick — Cabin 11062")));

    QVERIFY(!svc.removeCandidate(QStringLiteral("epic-trip"), QStringLiteral("missing")));
    QVERIFY(svc.removeCandidate(QStringLiteral("epic-trip"), id14));
    QCOMPARE(svc.candidates(QStringLiteral("epic-trip")).size(), 2);
}

void TstPlanModules::planViewModelWiresAllThreeModulesAndSegmentDetails()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    SegmentCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    store.clear();

    PlanViewModel vm(&store);
    vm.setPlanStorageDir(dir.path());
    vm.setVotesFilePath(dir.filePath(QStringLiteral("intown_votes.json")));
    vm.setActiveTrip(QStringLiteral("escape-2026"), QStringLiteral("Norwegian Escape"),
                     QStringLiteral("cruise"), QStringLiteral("2026-09-26"),
                     QStringLiteral("2026-10-12"));

    // Verify chrome getters & option lists
    QCOMPARE(vm.subTabPortsLabel(), QStringLiteral("Plan"));
    QCOMPARE(vm.subTabGroupLabel(), QStringLiteral("Group"));
    QCOMPARE(vm.subTabFlightsLabel(), QStringLiteral("Flights"));
    QCOMPARE(vm.subTabCabinsLabel(), QStringLiteral("Cabins"));
    QCOMPARE(vm.supportedCruiseShips().size(), 2);
    QCOMPARE(vm.cabinZoneOptions().size(), 5);
    QCOMPARE(vm.cabinSideOptions().size(), 2);
    QCOMPARE(vm.cabinCategoryOptions().size(), 5);
    QCOMPARE(vm.segmentKindOptions().size(), 4);
    QVERIFY(!vm.groupCabinsTitle().isEmpty());
    QVERIFY(!vm.flightSandboxTitle().isEmpty());
    QVERIFY(!vm.cabinScorerTitle().isEmpty());

    // Segment details & clock offset formatting
    QCOMPARE(vm.formatClockOffset(0), QStringLiteral("UTC+0"));
    QCOMPARE(vm.formatClockOffset(120), QStringLiteral("UTC+2"));
    QCOMPARE(vm.formatClockOffset(-210), QStringLiteral("UTC-3:30"));

    QSignalSpy openFlightSpy(&vm, &PlanViewModel::openFlightSheet);
    QSignalSpy openHotelSpy(&vm, &PlanViewModel::openHotelSheet);
    vm.requestFlightSheet();
    vm.requestHotelSheet();
    QCOMPARE(openFlightSpy.count(), 1);
    QCOMPARE(openHotelSpy.count(), 1);

    const QString segId = vm.saveSegmentDetails(
        QString(), QStringLiteral("sail"), QStringLiteral("NCL"),
        QStringLiteral("Norwegian Escape"), QStringLiteral("2026-10-12"),
        QStringLiteral("2026-09-26"), -180);
    QVERIFY(!segId.isEmpty());
    QCOMPARE(vm.segmentCount(), 1);
    // Update existing segment & remove
    QCOMPARE(vm.saveSegmentDetails(segId, QStringLiteral("sail"), QStringLiteral("NCL"),
                                   QStringLiteral("Norwegian Escape"), QStringLiteral("2026-09-26"),
                                   QStringLiteral("2026-10-12"), 60),
             segId);
    QVERIFY(vm.removeSegment(segId));
    QVERIFY(!vm.removeSegment(QStringLiteral("missing")));

    // Group coordination wiring
    QSignalSpy groupSpy(&vm, &PlanViewModel::groupChanged);
    const QString cabId = vm.saveGroupCabin(
        QString(), QStringLiteral("12418"), QStringLiteral("12"),
        QStringLiteral("Norwegian Escape"), QStringLiteral("Kelby, Sam"),
        QStringLiteral("Quiet midship"));
    QVERIFY(!cabId.isEmpty());
    QCOMPARE(vm.groupCabinsCount(), 1);
    QVERIFY(vm.groupCabins()->rowCount() == 1);

    const QString meetId = vm.saveMeetingPoint(
        QString(), QStringLiteral("2026-09-28"), QStringLiteral("0830"),
        QStringLiteral("Atrium"), QStringLiteral("Pier 21 fallback"));
    QVERIFY(!meetId.isEmpty());
    QCOMPARE(vm.meetingPointsCount(), 1);

    QVERIFY(!vm.recordGroupVote(QStringLiteral("2026-09-28"), QStringLiteral("Kelby"),
                                QStringLiteral("Citadel"), 1)
                 .isEmpty());
    QVERIFY(!vm.recordGroupVote(QStringLiteral("2026-09-28"), QStringLiteral("Sam"),
                                QStringLiteral("Peggy's Cove"), 1)
                 .isEmpty());
    QCOMPARE(vm.excursionTalliesCount(), 1);
    QVERIFY(vm.splitPartyOverview().contains(QStringLiteral("1 split-party")));

    const QString taskId =
        vm.savePartyTask(QString(), QStringLiteral("Pack power bank"), QStringLiteral("Kelby"));
    QVERIFY(!taskId.isEmpty());
    QCOMPARE(vm.partyTasksCount(), 1);
    QVERIFY(vm.togglePartyTask(taskId));
    QVERIFY(groupSpy.count() >= 4);
    QVERIFY(!vm.removeGroupCabin(QStringLiteral("missing")));
    QVERIFY(vm.removeGroupCabin(cabId));
    QVERIFY(!vm.removeMeetingPoint(QStringLiteral("missing")));
    QVERIFY(vm.removeMeetingPoint(meetId));
    QVERIFY(!vm.togglePartyTask(QStringLiteral("missing")));
    QVERIFY(!vm.removePartyTask(QStringLiteral("missing")));
    QVERIFY(vm.removePartyTask(taskId));

    // Flight sandbox wiring
    QSignalSpy flightSpy(&vm, &PlanViewModel::flightsChanged);
    const QString flt1 = vm.saveFlightOption(
        QString(), QStringLiteral("Same-Day"), QStringLiteral("Delta"),
        QStringLiteral("SEA to JFK"), 420.0, 1, 55, 0, 13.0, 16.0, 0.0, false, 13.0, 7.0);
    const QString flt2 = vm.saveFlightOption(
        QString(), QStringLiteral("Day-Early"), QStringLiteral("Alaska"),
        QStringLiteral("SEA to EWR"), 360.0, 0, 0, 1, 17.0, 16.0, 175.0, false, 13.0, 7.0);
    QVERIFY(!flt1.isEmpty() && !flt2.isEmpty());
    QCOMPARE(vm.flightOptionsCount(), 2);
    QVERIFY(vm.bestOptionSummaryLine().contains(QStringLiteral("Day-Early")));
    QVERIFY(flightSpy.count() >= 2);
    QVERIFY(vm.removeFlightOption(flt1));
    QCOMPARE(vm.flightOptionsCount(), 1);

    // Cabin scorer wiring
    QSignalSpy cabinSpy(&vm, &PlanViewModel::cabinsChanged);
    const QVariantMap preview = vm.previewCabinScore(
        QStringLiteral("Norwegian Escape"), QStringLiteral("12418"), 12,
        QStringLiteral("mid"), QStringLiteral("port"), QStringLiteral("balcony"), false, false);
    QVERIFY(preview.value(QStringLiteral("score")).toInt() >= 90);

    const QString c15 = vm.saveCabinCandidate(
        QString(), QStringLiteral("Norwegian Escape"), QStringLiteral("15800"), 15,
        QStringLiteral("mid_aft"), QStringLiteral("port"), QStringLiteral("balcony"), false, false);
    const QString c12 = vm.saveCabinCandidate(
        QString(), QStringLiteral("Norwegian Escape"), QStringLiteral("12418"), 12,
        QStringLiteral("mid"), QStringLiteral("starboard"), QStringLiteral("balcony"), false, false);
    QVERIFY(!c15.isEmpty() && !c12.isEmpty());
    QCOMPARE(vm.cabinCandidatesCount(), 2);
    // Highest score (12418) sorts first in cabinCandidates model
    const QModelIndex topIdx = vm.cabinCandidates()->index(0, 0);
    QCOMPARE(vm.cabinCandidates()->data(topIdx, Qt::UserRole + 3).toString(),
             QStringLiteral("12418"));
    QVERIFY(vm.cabinComparisonSummaryLine().contains(QStringLiteral("12418")));
    QVERIFY(cabinSpy.count() >= 2);
    QVERIFY(vm.removeCabinCandidate(c15));
    QCOMPARE(vm.cabinCandidatesCount(), 1);
}

QTEST_MAIN(TstPlanModules)
#include "tst_plan_modules.moc"
