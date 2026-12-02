#pragma once

#include <QDate>
#include <QString>
#include <QVector>
#include <optional>

// Brief 20: In Town pure kit physics and data types.
// Kit invariant: zero QObject, zero Qt Network link, zero host dependencies.

struct InTownDay
{
    QString id;
    QDate date;
    QString placeName;
    QString country;
    QString scope;
    bool isMoving{false};
    bool spendsLocalCash{true};
    bool hasDepartureDeadline{false};
    int allAboardMin{0}; // Minutes from midnight
    int arrivalMin{0};
    bool tender{false};
    int tenderOutMin{0};
    int tenderBackMin{0};
    int gangwayQueueMin{0};
    int segmentTimeOffsetMin{0};
};

struct PlaceWindow
{
    QString id;
    QString placeName;
    QString country;
    QVector<InTownDay> days;
    int stayStartMin{540};  // Default 09:00
    int stayEndMin{1260};   // Default 21:00 (12 h)
};

struct InTownFitInput
{
    int deadlineMin{0};
    bool tender{false};
    int tenderBackMin{0};
    int gangwayQueueMin{0};
    int bufferMin{15};
    int planningMarginMin{20}; // 20 for port call, 30 for stay day
    int lastEndMin{0};
    double fromLat{0.0};
    double fromLon{0.0};
    double originLat{0.0};
    double originLon{0.0};
    std::optional<int> overrideReturnTravelMin; // E.g. curated pack walk_min/taxi_min if supplied
};

struct InTownFitResult
{
    bool fits{false};
    int returnTravelMin{0};
    int backMin{0};
    int slackMin{0};
};

// Groups consecutive days sharing non-empty placeName + country with isMoving == false and spendsLocalCash == true.
// Sea/transit days break the run.
QVector<PlaceWindow> groupInTownWindows(const QVector<InTownDay> &days);

// Great-circle travel minutes with route_factor 1.3, walk pace 4.5 km/h, taxi 25 km/h + 4 min overhead.
// Switches to taxi when walk minutes > 15. Result is ceil().
int inTownTravelMin(double fromLat, double fromLon, double toLat, double toLon);
std::pair<int, int> inTownWalkAndTaxiMin(double fromLat, double fromLon, double toLat, double toLon);

// K19: back = lastEnd + returnTravel + (tender ? tenderBackMin : 0) + gangwayQueueMin + bufferMin + planningMargin.
// Fits iff back <= deadlineMin.
InTownFitResult inTownFitsDeadline(const InTownFitInput &input);

// K42: Eligible iff walk <= 12 min OR taxi <= 8 min (Resolves review Finding 4).
bool inTownMealEligible(int walkMin, int taxiMin);

// K43: Ashore duration formatted numeral.
// Port call: allAboard - arrival - 2 * townWalkMin - bufferMin. Missing townWalkMin returns empty string.
// 1-day stay: stayEndMin - stayStartMin (default 12 h).
// Multi-day stay: N days.
QString inTownAshore(const PlaceWindow &w, std::optional<int> townWalkMin, int bufferMin = 15);

// Brief 20 PR 7: Option and Assembly types
struct InTownOption
{
    QString id;
    QString title;
    QString kind; // "activity" | "dining"
    double lat{0.0};
    double lon{0.0};
    int durationMin{60};
    QString activityLevel; // "high" | "moderate" | "low"
    QStringList tags;
    QString hoursOpen;
    QString hoursClose;
    QString reason;
    double costAmount{0.0};
    QString costCurrency;
};

// Budgeted duration max(catalog + 20, catalog x 1.2), then the kit deadline fit.
bool inTownCardFits(const InTownOption &option, double townLat, double townLon,
                    int deadlineMin, int earliestStartMin, bool stayDay);

struct InTownVoteInfo
{
    QString travelerId;
    bool splitOk{true};
    QHash<QString, QString> markTypes; // optionId -> "up" | "skip" | "cant" | "unmarked"
    QHash<QString, int> ranks;          // optionId -> 1..3
};

struct InTownPlannedStop
{
    QString optionId;
    QString slot; // "morning" | "lunch" | "afternoon" | "dinner"
    int startMin{0};
    int endMin{0};
    QStringList party;
};

struct InTownDayPlan
{
    QDate date;
    QVector<InTownPlannedStop> stops;
};

struct InTownWindowPlan
{
    QString windowId;
    bool isSplit{false};
    int totalScore{0};
    QVector<InTownDayPlan> days;
};

struct InTownAssemblyResult
{
    InTownWindowPlan togetherPlan;
    InTownWindowPlan splitPlan;
    bool preferSplit{false};
};

// K17: Assembles together and split itineraries across the place window.
InTownAssemblyResult assembleInTown(const PlaceWindow &window,
                                   const QVector<InTownOption> &options,
                                   const QVector<InTownVoteInfo> &votes,
                                   const QStringList &allTravelers,
                                   double townLat,
                                   double townLon);

