#include "plan/CabinScorerService.h"

#include "RecordId.h"
#include "plan/PlanTripStore.h"

#include <QJsonArray>
#include <algorithm>

namespace {

QString cabinFileName()
{
    return QStringLiteral("cabin_candidates.json");
}

struct ShipSpatialProfile {
    int minDeck;
    int maxDeck;
    int theaterLowDeck;
    int theaterHighDeck;
    int casinoDeck;
    int promenadeOverhangBalconyDeck; // 9 on Escape (Waterfront on 8), 8 on Epic (lifeboats on 7)
    bool overhangIsWaterfront;        // true = Waterfront promenade roof, false = lifeboat davits
    int quietLowDeck;
    int quietHighDeck;
    int underPoolGalleyDeck;          // 15 on Escape (pool/galley on 16), 14 on Epic (pool/galley on 15)
    int poolGalleyDeck;
    int havenLowDeck;
    int havenHighDeck;
};

ShipSpatialProfile profileForShip(const QString &shipName)
{
    const QString lower = shipName.trimmed().toLower();
    if (lower.contains(QLatin1String("epic"))) {
        // Norwegian Epic (decks 5-18): entertainment/casino 6-7, lifeboat overhang below deck 8,
        // quiet stateroom decks 9-13, Pool/Garden Cafe deck 15 above deck 14, Haven 16-18.
        return {5, 18, 6, 7, 7, 8, false, 9, 13, 14, 15, 16, 18};
    }
    // Norwegian Escape (decks 5-19): Theater fore 6-7, Casino mid 7, Waterfront promenade +
    // bars/dining deck 8 under deck 9, pure stateroom quiet zones 10-14, Pool/Garden Cafe/galley
    // deck 16 above deck 15, Haven 17-19.
    return {5, 19, 6, 7, 7, 9, true, 10, 14, 15, 16, 17, 19};
}

QString normalizeChoice(const QString &raw, const QString &fallback)
{
    const QString clean = raw.trimmed().toLower();
    return clean.isEmpty() ? fallback : clean;
}

bool hasExteriorView(const QString &category)
{
    return category == QLatin1String("oceanview")
        || category == QLatin1String("balcony")
        || category == QLatin1String("club_balcony")
        || category == QLatin1String("haven");
}

} // namespace

QJsonObject CabinCandidateInput::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("shipName"), shipName);
    obj.insert(QStringLiteral("cabinNumber"), cabinNumber);
    obj.insert(QStringLiteral("deck"), deck);
    obj.insert(QStringLiteral("zone"), zone);
    obj.insert(QStringLiteral("side"), side);
    obj.insert(QStringLiteral("category"), category);
    obj.insert(QStringLiteral("connectingDoor"), connectingDoor);
    obj.insert(QStringLiteral("travelingWithAdjoining"), travelingWithAdjoining);
    return obj;
}

CabinCandidateInput CabinCandidateInput::fromJson(const QJsonObject &obj)
{
    CabinCandidateInput c;
    c.id = obj.value(QStringLiteral("id")).toString().trimmed();
    c.shipName = obj.value(QStringLiteral("shipName")).toString().trimmed();
    if (c.shipName.isEmpty())
        c.shipName = QStringLiteral("Norwegian Escape");
    c.cabinNumber = obj.value(QStringLiteral("cabinNumber")).toString().trimmed();
    c.deck = std::clamp(obj.value(QStringLiteral("deck")).toInt(12), 4, 22);
    c.zone = normalizeChoice(obj.value(QStringLiteral("zone")).toString(), QStringLiteral("mid"));
    c.side = normalizeChoice(obj.value(QStringLiteral("side")).toString(), QStringLiteral("port"));
    c.category =
        normalizeChoice(obj.value(QStringLiteral("category")).toString(), QStringLiteral("balcony"));
    c.connectingDoor = obj.value(QStringLiteral("connectingDoor")).toBool(false);
    c.travelingWithAdjoining = obj.value(QStringLiteral("travelingWithAdjoining")).toBool(false);
    return c;
}

void CabinScorerService::setStorageDir(const QString &storageDir)
{
    m_storageDir = storageDir.trimmed();
}

QStringList CabinScorerService::supportedShips()
{
    return {QStringLiteral("Norwegian Escape"), QStringLiteral("Norwegian Epic")};
}

bool CabinScorerService::isKnownZone(const QString &zone)
{
    const QString z = zone.trimmed().toLower();
    return z == QLatin1String("fore") || z == QLatin1String("mid_fore")
        || z == QLatin1String("mid") || z == QLatin1String("mid_aft")
        || z == QLatin1String("aft");
}

bool CabinScorerService::isKnownSide(const QString &side)
{
    const QString s = side.trimmed().toLower();
    return s == QLatin1String("port") || s == QLatin1String("starboard");
}

bool CabinScorerService::isKnownCategory(const QString &category)
{
    const QString c = category.trimmed().toLower();
    return c == QLatin1String("inside") || c == QLatin1String("oceanview")
        || c == QLatin1String("balcony") || c == QLatin1String("club_balcony")
        || c == QLatin1String("haven");
}

CabinScoreReport CabinScorerService::scoreCabin(const CabinCandidateInput &raw)
{
    CabinCandidateInput c = raw;
    if (c.shipName.trimmed().isEmpty())
        c.shipName = QStringLiteral("Norwegian Escape");
    if (!isKnownZone(c.zone))
        c.zone = QStringLiteral("mid");
    if (!isKnownSide(c.side))
        c.side = QStringLiteral("port");
    if (!isKnownCategory(c.category))
        c.category = QStringLiteral("balcony");

    const ShipSpatialProfile p = profileForShip(c.shipName);
    c.deck = std::clamp(c.deck, p.minDeck, p.maxDeck);

    CabinScoreReport rep;
    rep.candidate = c;
    int score = 75;

    // 1) Vertical noise above & below
    if (c.deck >= p.quietLowDeck && c.deck <= p.quietHighDeck) {
        score += 10;
        rep.verticalNoiseNote = QStringLiteral(
            "Pure stateroom sandwich — sleeping cabins sit directly above and below.");
        rep.pros.append(
            QStringLiteral("Quiet stateroom decks sit both above and below Deck %1.").arg(c.deck));
    } else if (c.deck == p.underPoolGalleyDeck) {
        const bool directGalleyOrPool =
            (c.zone == QLatin1String("mid") || c.zone == QLatin1String("mid_aft")
             || c.zone == QLatin1String("aft"));
        score -= directGalleyOrPool ? 24 : 18;
        rep.verticalNoiseNote =
            QStringLiteral(
                "Deck %1 Pool, Garden Cafe, and galley sit directly overhead with early chair and "
                "cart noise.")
                .arg(p.poolGalleyDeck);
        rep.cons.append(rep.verticalNoiseNote);
    } else if (p.overhangIsWaterfront && c.deck == p.promenadeOverhangBalconyDeck) {
        score -= 9;
        rep.verticalNoiseNote = QStringLiteral(
            "Deck 8 Waterfront promenade bars and outdoor dining sit directly below.");
        rep.cons.append(rep.verticalNoiseNote);
    } else if (c.deck == p.casinoDeck + 1
               && (c.zone == QLatin1String("fore") || c.zone == QLatin1String("mid_fore")
                   || c.zone == QLatin1String("mid"))) {
        score -= 13;
        rep.verticalNoiseNote =
            QStringLiteral("Late-night theater or casino sound rises from Deck %1 below.")
                .arg(p.casinoDeck);
        rep.cons.append(rep.verticalNoiseNote);
    } else if (c.deck == p.theaterLowDeck - 1 && c.zone == QLatin1String("fore")) {
        score -= 14;
        rep.verticalNoiseNote =
            QStringLiteral("Main theater stage sits directly overhead on Deck %1.")
                .arg(p.theaterLowDeck);
        rep.cons.append(rep.verticalNoiseNote);
    } else if (c.deck >= p.havenLowDeck && c.deck <= p.havenHighDeck) {
        score += 8;
        rep.verticalNoiseNote =
            QStringLiteral("Keycard-buffered Haven enclave keeps corridor and vertical noise low.");
        rep.pros.append(QStringLiteral("Secluded Haven enclave reduces hallway foot traffic."));
    } else {
        score -= 4;
        rep.verticalNoiseNote =
            QStringLiteral("Mixed public and service spaces border this deck level.");
    }

    // 2) Seasickness / pitch & roll motion stability
    int motionDelta = 0;
    if (c.zone == QLatin1String("mid")) {
        motionDelta += 6;
    } else if (c.zone == QLatin1String("mid_fore") || c.zone == QLatin1String("mid_aft")) {
        motionDelta += 3;
    } else if (c.zone == QLatin1String("fore")) {
        motionDelta -= 9;
    } else {
        motionDelta -= 5;
    }
    if (c.deck >= p.underPoolGalleyDeck)
        motionDelta -= 4;
    else if (c.deck <= p.quietHighDeck - 1)
        motionDelta += 2;
    score += motionDelta;

    if (motionDelta >= 5) {
        rep.motionNote =
            QStringLiteral("Low pitch and roll — central fulcrum stays steady in Atlantic swells.");
        rep.pros.append(QStringLiteral("Midship fulcrum minimizes seasickness pitch and roll."));
    } else if (c.zone == QLatin1String("fore")) {
        rep.motionNote =
            QStringLiteral("Higher bow pitch — forward cabins feel vertical swell movement first.");
        rep.cons.append(QStringLiteral("Forward bow location amplifies pitch in rough seas."));
    } else if (c.deck >= p.havenLowDeck) {
        rep.motionNote =
            QStringLiteral("Upper-deck elevation feels wider lateral roll arcs in beam seas.");
        rep.cons.append(QStringLiteral("High upper deck feels more side-to-side roll in wind."));
    } else {
        rep.motionNote =
            QStringLiteral("Moderate motion stability with gentle wake feel toward the stern.");
    }

    // 3) Sightline / lifeboat & Waterfront roof overhang obstruction
    if (!hasExteriorView(c.category)) {
        rep.sightlineNote =
            QStringLiteral("Interior stateroom — no exterior window or overhang concern.");
    } else if (p.overhangIsWaterfront && c.deck == p.promenadeOverhangBalconyDeck) {
        score -= 10;
        rep.sightlineNote = QStringLiteral(
            "Waterfront promenade roof overhangs below Deck 9, blocking straight-down water views "
            "and facing outdoor walkers.");
        rep.cons.append(
            QStringLiteral("Deck 8 Waterfront roof overhang obstructs straight-down sea views."));
    } else if (!p.overhangIsWaterfront && c.deck == p.promenadeOverhangBalconyDeck) {
        score -= 12;
        rep.sightlineNote = QStringLiteral(
            "Lifeboat davits hang directly below Deck 8 balconies and obstruct straight-down water "
            "sightlines.");
        rep.cons.append(
            QStringLiteral("Lifeboats directly below Deck 8 obstruct downward water sightlines."));
    } else {
        score += 3;
        rep.sightlineNote = QStringLiteral(
            "Unobstructed horizon and straight-down water sightline clear of overhangs.");
        rep.pros.append(QStringLiteral("Clear sea sightlines with no lifeboat or roof overhang."));
    }

    // 4) Proximity to elevators, dining, pool, and theater
    if (c.deck >= p.havenLowDeck && c.deck <= p.havenHighDeck) {
        score += 4;
        rep.proximityNote = QStringLiteral(
            "Immediate private access to Haven Courtyard, lounge, and restaurant.");
        rep.pros.append(QStringLiteral("Steps from private Haven courtyard and dining."));
    } else if (c.zone == QLatin1String("mid_fore") || c.zone == QLatin1String("mid_aft")) {
        score += 4;
        rep.proximityNote = QStringLiteral(
            "Near main stair and elevator tower for quick hops to dining, pool, and theater.");
        rep.pros.append(QStringLiteral("Close to main elevator bank without long corridor walks."));
    } else if (c.zone == QLatin1String("mid")) {
        score += 2;
        rep.proximityNote = QStringLiteral(
            "Balanced walk between forward theater and aft dining and Garden Cafe elevators.");
    } else if (c.zone == QLatin1String("fore")) {
        score -= 2;
        rep.proximityNote = QStringLiteral(
            "Convenient to the forward Theater, with a longer corridor walk to aft dining.");
    } else {
        score += 1;
        rep.proximityNote = QStringLiteral(
            "Quick vertical ride to aft dining rooms and Garden Cafe; longer walk to Theater.");
    }

    // 5) Connecting-door acoustic bleed warning when !travelingWithAdjoining
    if (c.connectingDoor && !c.travelingWithAdjoining) {
        score -= 12;
        rep.acousticBleedNote = QStringLiteral(
            "Warning — interior connecting door leaks TV and conversation sound from strangers "
            "next door.");
        rep.cons.append(
            QStringLiteral("Unshared connecting door risks acoustic bleed from neighbors."));
    } else if (c.connectingDoor && c.travelingWithAdjoining) {
        score += 3;
        rep.acousticBleedNote =
            QStringLiteral("Connecting door opens directly to your party next door.");
        rep.pros.append(QStringLiteral("Connecting door links directly to your traveling group."));
    } else {
        rep.acousticBleedNote =
            QStringLiteral("Solid stateroom bulkhead with no connecting-door sound bleed.");
    }

    rep.overallScore = std::clamp(score, 0, 100);
    return rep;
}

QString CabinScorerService::saveCandidate(const QString &tripId, const CabinCandidateInput &input)
{
    if (tripId.trimmed().isEmpty() || input.cabinNumber.trimmed().isEmpty()
        || m_storageDir.isEmpty()) {
        return {};
    }

    CabinCandidateInput clean = CabinCandidateInput::fromJson(input.toJson());
    clean.id = input.id.trimmed().isEmpty() ? newPbRecordId() : input.id.trimmed();
    clean.cabinNumber = input.cabinNumber.trimmed();

    const QJsonArray existingArr = PlanTripStore::readTripArray(m_storageDir, cabinFileName(), tripId);
    QJsonArray updated;
    bool replaced = false;
    for (const QJsonValue &val : existingArr) {
        const CabinCandidateInput existing = CabinCandidateInput::fromJson(val.toObject());
        if (existing.id == clean.id) {
            updated.append(clean.toJson());
            replaced = true;
        } else if (!existing.cabinNumber.isEmpty()) {
            updated.append(val);
        }
    }
    if (!replaced)
        updated.append(clean.toJson());

    return PlanTripStore::writeTripArray(m_storageDir, cabinFileName(), tripId, updated)
        ? clean.id
        : QString();
}

bool CabinScorerService::removeCandidate(const QString &tripId, const QString &id)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    const QJsonArray arr = PlanTripStore::readTripArray(m_storageDir, cabinFileName(), tripId);
    QJsonArray kept;
    bool removed = false;
    for (const QJsonValue &val : arr) {
        if (val.toObject().value(QStringLiteral("id")).toString().trimmed() == target)
            removed = true;
        else
            kept.append(val);
    }
    if (!removed)
        return false;
    return PlanTripStore::writeTripArray(m_storageDir, cabinFileName(), tripId, kept);
}

QVector<CabinCandidateInput> CabinScorerService::candidates(const QString &tripId) const
{
    QVector<CabinCandidateInput> out;
    const QJsonArray arr = PlanTripStore::readTripArray(m_storageDir, cabinFileName(), tripId);
    out.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const CabinCandidateInput c = CabinCandidateInput::fromJson(val.toObject());
        if (!c.id.isEmpty() && !c.cabinNumber.isEmpty())
            out.append(c);
    }
    return out;
}

QVector<CabinScoreReport> CabinScorerService::rankedReports(const QString &tripId) const
{
    const QVector<CabinCandidateInput> list = candidates(tripId);
    QVector<CabinScoreReport> reports;
    reports.reserve(list.size());
    for (const CabinCandidateInput &c : list)
        reports.append(scoreCabin(c));

    std::sort(reports.begin(), reports.end(),
              [](const CabinScoreReport &a, const CabinScoreReport &b) {
                  if (a.overallScore != b.overallScore)
                      return a.overallScore > b.overallScore;
                  if (a.candidate.deck != b.candidate.deck)
                      return a.candidate.deck < b.candidate.deck;
                  return a.candidate.cabinNumber < b.candidate.cabinNumber;
              });
    return reports;
}

QString CabinScorerService::comparisonSummaryLine(const QString &tripId) const
{
    const QVector<CabinScoreReport> ranked = rankedReports(tripId);
    if (ranked.isEmpty())
        return QStringLiteral("Score candidate cabins to compare quiet zones, motion, and views.");
    const CabinScoreReport &top = ranked.first();
    if (ranked.size() == 1) {
        return QStringLiteral("Cabin %1 (Deck %2, %3) scores %4/100.")
            .arg(top.candidate.cabinNumber)
            .arg(top.candidate.deck)
            .arg(top.candidate.shipName)
            .arg(top.overallScore);
    }
    const CabinScoreReport &second = ranked.at(1);
    const int lead = top.overallScore - second.overallScore;
    return QStringLiteral(
               "Top pick — Cabin %1 (Deck %2, %3/100) leads Cabin %4 (Deck %5, %6/100) by %7 pts.")
        .arg(top.candidate.cabinNumber)
        .arg(top.candidate.deck)
        .arg(top.overallScore)
        .arg(second.candidate.cabinNumber)
        .arg(second.candidate.deck)
        .arg(second.overallScore)
        .arg(lead);
}
