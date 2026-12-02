#include "InTownFit.h"
#include "Geo.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr double EARTH_RADIUS_KM = 6371.0088;
constexpr double ROUTE_FACTOR = 1.3;
constexpr double WALK_SPEED_KMH = 4.5;
constexpr double TAXI_SPEED_KMH = 25.0;
constexpr int TAXI_OVERHEAD_MIN = 4;

} // namespace

QVector<PlaceWindow> groupInTownWindows(const QVector<InTownDay> &days)
{
    QVector<PlaceWindow> windows;
    PlaceWindow currentWindow;

    for (const auto &day : days) {
        const bool eligible = (!day.isMoving && day.spendsLocalCash && !day.placeName.isEmpty());

        if (eligible) {
            if (currentWindow.days.isEmpty()) {
                currentWindow.placeName = day.placeName;
                currentWindow.country = day.country;
                currentWindow.days.append(day);
            } else if (currentWindow.placeName == day.placeName && currentWindow.country == day.country) {
                currentWindow.days.append(day);
            } else {
                // Different place or country: finish previous window and start new
                currentWindow.id = currentWindow.placeName + QStringLiteral("_") + currentWindow.country + QStringLiteral("_") + currentWindow.days.first().date.toString(QStringLiteral("yyyyMMdd"));
                windows.append(currentWindow);

                currentWindow = PlaceWindow();
                currentWindow.placeName = day.placeName;
                currentWindow.country = day.country;
                currentWindow.days.append(day);
            }
        } else {
            // Sea day or transit day breaks the run (K23)
            if (!currentWindow.days.isEmpty()) {
                currentWindow.id = currentWindow.placeName + QStringLiteral("_") + currentWindow.country + QStringLiteral("_") + currentWindow.days.first().date.toString(QStringLiteral("yyyyMMdd"));
                windows.append(currentWindow);
                currentWindow = PlaceWindow();
            }
        }
    }

    if (!currentWindow.days.isEmpty()) {
        currentWindow.id = currentWindow.placeName + QStringLiteral("_") + currentWindow.country + QStringLiteral("_") + currentWindow.days.first().date.toString(QStringLiteral("yyyyMMdd"));
        windows.append(currentWindow);
    }

    return windows;
}

std::pair<int, int> inTownWalkAndTaxiMin(double fromLat, double fromLon, double toLat, double toLon)
{
    if (std::abs(fromLat - toLat) < 1e-6 && std::abs(fromLon - toLon) < 1e-6) {
        return {0, 0};
    }

    const double greatCircleKm = haversineKm(fromLat, fromLon, toLat, toLon, EARTH_RADIUS_KM);
    // K18: route_km = round(great_circle_km * 1.3, 2)
    const double routeKm = std::round(greatCircleKm * ROUTE_FACTOR * 100.0) / 100.0;

    const int walkMin = static_cast<int>(std::ceil(routeKm / WALK_SPEED_KMH * 60.0));
    const int taxiMin = static_cast<int>(std::ceil(routeKm / TAXI_SPEED_KMH * 60.0)) + TAXI_OVERHEAD_MIN;

    return {walkMin, taxiMin};
}

int inTownTravelMin(double fromLat, double fromLon, double toLat, double toLon)
{
    const auto [walkMin, taxiMin] = inTownWalkAndTaxiMin(fromLat, fromLon, toLat, toLon);
    // Mode switch: walk if walk minutes <= 15, else taxi
    return (walkMin <= 15) ? walkMin : taxiMin;
}

InTownFitResult inTownFitsDeadline(const InTownFitInput &input)
{
    InTownFitResult res;
    if (input.overrideReturnTravelMin.has_value()) {
        res.returnTravelMin = input.overrideReturnTravelMin.value();
    } else {
        res.returnTravelMin = inTownTravelMin(input.fromLat, input.fromLon, input.originLat, input.originLon);
    }

    const int tenderCost = input.tender ? input.tenderBackMin : 0;
    res.backMin = input.lastEndMin + res.returnTravelMin + tenderCost + input.gangwayQueueMin + input.bufferMin + input.planningMarginMin;
    res.fits = (res.backMin <= input.deadlineMin);
    res.slackMin = input.deadlineMin - res.backMin;
    return res;
}


bool inTownCardFits(const InTownOption &option, double townLat, double townLon,
                    int deadlineMin, int earliestStartMin, bool stayDay)
{
    // K19: budgeted duration max(catalog + 20, catalog x 1.2), return travel
    // from the option's coords, buffer 15, planning margin 20/30.
    if (deadlineMin <= 0)
        return false;
    const int budget = std::max(option.durationMin + 20,
                                static_cast<int>(std::ceil(option.durationMin * 1.2)));
    InTownFitInput in;
    in.deadlineMin = deadlineMin;
    in.planningMarginMin = stayDay ? 30 : 20;
    in.bufferMin = 15;
    in.lastEndMin = earliestStartMin + budget;
    in.fromLat = option.lat;
    in.fromLon = option.lon;
    in.originLat = townLat;
    in.originLon = townLon;
    return inTownFitsDeadline(in).fits;
}

bool inTownMealEligible(int walkMin, int taxiMin)
{
    // K42: Eligible iff walk <= 12 min OR taxi <= 8 min (Finding 4 resolution)
    return (walkMin <= 12) || (taxiMin <= 8);
}

QString inTownAshore(const PlaceWindow &w, std::optional<int> townWalkMin, int bufferMin)
{
    if (w.days.isEmpty()) {
        return {};
    }

    if (w.days.size() > 1) {
        return QString::number(w.days.size()) + QStringLiteral(" days");
    }

    const auto &day = w.days.first();
    if (day.hasDepartureDeadline) {
        // Port-call day: missing townWalkMin -> no numeral (K43a)
        if (!townWalkMin.has_value()) {
            return {};
        }

        const int durationMin = day.allAboardMin - day.arrivalMin - (2 * townWalkMin.value()) - bufferMin;
        if (durationMin <= 0) {
            return {};
        }

        const int hours = durationMin / 60;
        const int mins = durationMin % 60;
        if (mins == 0) {
            return QString::number(hours) + QStringLiteral(" h");
        }
        return QString::number(hours) + QStringLiteral(" h ") + QString::number(mins) + QStringLiteral(" m");
    }

    // Single-day stay: stayEnd - stayStart (default 12 h)
    const int stayMin = w.stayEndMin - w.stayStartMin;
    const int hours = stayMin / 60;
    return QString::number(hours) + QStringLiteral(" h");
}

namespace {

struct ScoredOption
{
    InTownOption option;
    int score{0};
    bool hasUp{false};
};

std::pair<bool, int> scoreForSubset(const QString &optionId,
                                    const QStringList &subset,
                                    const QVector<InTownVoteInfo> &votes)
{
    int total = 0;
    for (const auto &travelerId : subset) {
        for (const auto &v : votes) {
            if (v.travelerId == travelerId) {
                QString m = v.markTypes.value(optionId, QStringLiteral("unmarked"));
                if (m == QStringLiteral("cant")) {
                    return {false, -9999};
                }
                int r = v.ranks.value(optionId, 0);
                if (r == 1) total += 5;
                else if (r == 2) total += 3;
                else if (r == 3) total += 1;
                else if (m == QStringLiteral("skip")) total -= 2;
                break;
            }
        }
    }
    return {true, total};
}

bool hasAnyUp(const QString &optionId,
              const QStringList &subset,
              const QVector<InTownVoteInfo> &votes)
{
    for (const auto &travelerId : subset) {
        for (const auto &v : votes) {
            if (v.travelerId == travelerId) {
                int r = v.ranks.value(optionId, 0);
                if (r >= 1 && r <= 3) return true;
                if (v.markTypes.value(optionId) == QStringLiteral("up")) return true;
                break;
            }
        }
    }
    return false;
}

QVector<ScoredOption> scoreOutings(const QVector<InTownOption> &options,
                                   const QStringList &party,
                                   const QVector<InTownVoteInfo> &votes)
{
        // 1. Score outings for this party
        QVector<ScoredOption> scoredOutings;
        for (const auto &opt : options) {
            if (opt.kind != QStringLiteral("activity")) continue;
            if (!hasAnyUp(opt.id, party, votes)) continue;

            auto [legal, sc] = scoreForSubset(opt.id, party, votes);
            if (legal) {
                scoredOutings.append(ScoredOption{opt, sc, true});
            }
        }

        std::sort(scoredOutings.begin(), scoredOutings.end(), [](const ScoredOption &a, const ScoredOption &b) {
            if (a.score != b.score) return a.score > b.score;
            return a.option.id < b.option.id;
        });

    return scoredOutings;
}

void placeOutings(InTownWindowPlan &plan,
                  const PlaceWindow &window,
                  const QStringList &party,
                  const QVector<ScoredOption> &scoredOutings,
                  const QVector<InTownOption> &options,
                  double townLat,
                  double townLon)
{
        // 2. Place outings across days for this party with K46 energy spread
        QSet<QString> placedOptionIds;
        for (const auto &so : scoredOutings) {
            bool isHighEnergy = (so.option.activityLevel == QStringLiteral("high"));
            bool placed = false;

            // Pass 1: obey K46 (no two high-energy outings on same day)
            // Pass 2: only if Pass 1 fails, permit second high-energy outing on a day
            for (int pass = 1; pass <= (isHighEnergy ? 2 : 1) && !placed; ++pass) {
                for (int dIdx = 0; dIdx < plan.days.size() && !placed; ++dIdx) {
                    auto &dp = plan.days[dIdx];
                    const auto &day = window.days[dIdx];

                    bool partyHasHigh = false;
                    bool partyHasMorning = false;
                    bool partyHasAfternoon = false;
                    for (const auto &stop : dp.stops) {
                        if (stop.party == party) {
                            if (stop.slot == QStringLiteral("morning")) partyHasMorning = true;
                            if (stop.slot == QStringLiteral("afternoon")) partyHasAfternoon = true;
                            for (const auto &opt : options) {
                                if (opt.id == stop.optionId && opt.activityLevel == QStringLiteral("high")) {
                                    partyHasHigh = true;
                                }
                            }
                        }
                    }

                    if (pass == 1 && isHighEnergy && partyHasHigh) {
                        continue; // K46: defer placing second high-energy activity on this day
                    }

                    // Morning slot
                    if (!partyHasMorning) {
                        InTownFitInput fit;
                        fit.deadlineMin = day.hasDepartureDeadline ? day.allAboardMin : window.stayEndMin;
                        fit.planningMarginMin = day.hasDepartureDeadline ? 20 : 30;
                        fit.lastEndMin = 12 * 60;
                        fit.fromLat = so.option.lat;
                        fit.fromLon = so.option.lon;
                        fit.originLat = townLat;
                        fit.originLon = townLon;

                        if (inTownFitsDeadline(fit).fits) {
                            InTownPlannedStop stop;
                            stop.optionId = so.option.id;
                            stop.slot = QStringLiteral("morning");
                            stop.startMin = 10 * 60;
                            stop.endMin = 10 * 60 + so.option.durationMin;
                            stop.party = party;
                            dp.stops.append(stop);
                            placedOptionIds.insert(so.option.id);
                            plan.totalScore += so.score;
                            placed = true;
                            break;
                        }
                    }

                    // Afternoon slot
                    if (!placed && !partyHasAfternoon) {
                        InTownFitInput fit;
                        fit.deadlineMin = day.hasDepartureDeadline ? day.allAboardMin : window.stayEndMin;
                        fit.planningMarginMin = day.hasDepartureDeadline ? 20 : 30;
                        fit.lastEndMin = 16 * 60;
                        fit.fromLat = so.option.lat;
                        fit.fromLon = so.option.lon;
                        fit.originLat = townLat;
                        fit.originLon = townLon;

                        if (inTownFitsDeadline(fit).fits) {
                            InTownPlannedStop stop;
                            stop.optionId = so.option.id;
                            stop.slot = QStringLiteral("afternoon");
                            stop.startMin = 14 * 60;
                            stop.endMin = 14 * 60 + so.option.durationMin;
                            stop.party = party;
                            dp.stops.append(stop);
                            placedOptionIds.insert(so.option.id);
                            plan.totalScore += so.score;
                            placed = true;
                            break;
                        }
                    }
                }
            }
        }

}

void placeDining(InTownWindowPlan &plan,
                 const QStringList &party,
                 const QVector<InTownOption> &diningOptions,
                 const QVector<InTownOption> &options,
                 const QVector<InTownVoteInfo> &votes,
                 double townLat,
                 double townLon)
{
        // 3. Place dining for this party (K17 step 3, K42)
        for (int dIdx = 0; dIdx < plan.days.size(); ++dIdx) {
            auto &dp = plan.days[dIdx];

            double lunchPriorLat = townLat;
            double lunchPriorLon = townLon;
            for (const auto &stop : dp.stops) {
                if (stop.party == party && stop.slot == QStringLiteral("morning")) {
                    for (const auto &opt : options) {
                        if (opt.id == stop.optionId) {
                            lunchPriorLat = opt.lat;
                            lunchPriorLon = opt.lon;
                            break;
                        }
                    }
                    break;
                }
            }

            int bestLunchScore = 0;
            InTownOption bestLunch;
            bool foundLunch = false;

            for (const auto &dOpt : diningOptions) {
                auto [legal, sc] = scoreForSubset(dOpt.id, party, votes);
                if (!legal) continue;

                // K42: derive walk and taxi minutes using canonical kit travel physics
                auto [walkMin, taxiMin] = inTownWalkAndTaxiMin(lunchPriorLat, lunchPriorLon, dOpt.lat, dOpt.lon);
                if (!inTownMealEligible(walkMin, taxiMin)) continue;

                if (sc >= 0) {
                    if (!foundLunch || sc > bestLunchScore || (sc == bestLunchScore && dOpt.id < bestLunch.id)) {
                        bestLunchScore = sc;
                        bestLunch = dOpt;
                        foundLunch = true;
                    }
                }
            }

            if (foundLunch) {
                InTownPlannedStop stop;
                stop.optionId = bestLunch.id;
                stop.slot = QStringLiteral("lunch");
                stop.startMin = 12 * 60 + 30;
                stop.endMin = stop.startMin + bestLunch.durationMin;
                stop.party = party;
                dp.stops.append(stop);
                plan.totalScore += bestLunchScore;
            }
        }
}

void seedDays(InTownWindowPlan &plan, const PlaceWindow &window)
{
    for (const auto &day : window.days) {
        InTownDayPlan dp;
        dp.date = day.date;
        plan.days.append(dp);
    }
}

InTownWindowPlan buildPlanForParties(const PlaceWindow &window,
                                    const QVector<InTownOption> &options,
                                    const QVector<InTownVoteInfo> &votes,
                                    const QVector<QStringList> &parties,
                                    double townLat,
                                    double townLon)
{
    InTownWindowPlan plan;
    plan.windowId = window.id;
    plan.isSplit = (parties.size() > 1);
    seedDays(plan, window);

    QVector<InTownOption> diningOptions;
    for (const auto &opt : options) {
        if (opt.kind == QStringLiteral("dining")) {
            diningOptions.append(opt);
        }
    }

    for (const auto &party : parties) {
        const QVector<ScoredOption> scoredOutings = scoreOutings(options, party, votes);
        placeOutings(plan, window, party, scoredOutings, options, townLat, townLon);
        placeDining(plan, party, diningOptions, options, votes, townLat, townLon);
    }

    return plan;
}

} // namespace

InTownAssemblyResult assembleInTown(const PlaceWindow &window,
                                   const QVector<InTownOption> &options,
                                   const QVector<InTownVoteInfo> &votes,
                                   const QStringList &allTravelers,
                                   double townLat,
                                   double townLon)
{
    InTownAssemblyResult res;

    // Together plan: all travelers in one party
    QVector<QStringList> togetherParties = {allTravelers};
    res.togetherPlan = buildPlanForParties(window, options, votes, togetherParties, townLat, townLon);

    // K17 Split: one 2-2 (or 1-3 iff every singleton has split_ok)
    auto travelerAllowsSplit = [&](const QString &tid) -> bool {
        for (const auto &v : votes) {
            if (v.travelerId == tid) return v.splitOk;
        }
        return true;
    };

    QVector<QStringList> splitParties;
    bool canSplit = false;

    if (allTravelers.size() == 4) {
        // 2-2 partition does not contain singletons (K17: "2-2 (or 1-3 iff every singleton has split_ok)")
        splitParties = {{allTravelers[0], allTravelers[1]}, {allTravelers[2], allTravelers[3]}};
        canSplit = true;
    } else if (allTravelers.size() == 3) {
        // 1-3 partition: requires every singleton to have split_ok == true (K17)
        if (travelerAllowsSplit(allTravelers[0])) {
            splitParties = {{allTravelers[0]}, {allTravelers[1], allTravelers[2]}};
            canSplit = true;
        }
    } else if (allTravelers.size() == 2) {
        if (travelerAllowsSplit(allTravelers[0]) && travelerAllowsSplit(allTravelers[1])) {
            splitParties = {{allTravelers[0]}, {allTravelers[1]}};
            canSplit = true;
        }
    }

    if (canSplit) {
        res.splitPlan = buildPlanForParties(window, options, votes, splitParties, townLat, townLon);
    } else {
        res.splitPlan = res.togetherPlan;
    }

    // K17 step (4): compare window totals with split * 4 > together * 5 (strictly greater, ties prefer together)
    if (!canSplit || (res.splitPlan.totalScore == 0 && res.togetherPlan.totalScore == 0)) {
        res.preferSplit = false; // Together wins on 0-0 tie
    } else if (res.splitPlan.totalScore * 4 > res.togetherPlan.totalScore * 5) {
        res.preferSplit = true;
    } else {
        res.preferSplit = false; // Ties prefer together
    }

    return res;
}

