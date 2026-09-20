#pragma once

#include <QDate>
#include <QString>
#include <QVector>
#include <optional>

// Brief 20: In Town pure kit physics and data types.
// Kit invariant: zero QObject, zero Qt6::Network, zero PocketBase dependencies.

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
