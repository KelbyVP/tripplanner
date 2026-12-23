#include "LeaveByInputs.h"

#include "AppMode.h"
#include "LeaveByWalkPack.h"
#include "PortAgentDirectory.h"
#include "PortPack.h"
#include "RouteMetricsService.h"
#include "capture/LocationSource.h"
#include "core/RepoTypes.h"

LeaveByInputs leaveByInputsFor(const DayRow *day, int bufferMin, const QString &mode,
                               const LeaveByWalkPack &pack,
                               const LocationSource *location)
{
    LeaveByInputs in;
    in.bufferMin = bufferMin;
    in.mode = mode;
    in.contingencyWalkMin = pack.contingencyWalkMin();
    in.contingencyTaxiMin = pack.contingencyTaxiMin();

    // Brief 10 K5. The repository already chose live, last-good or fixture; a
    // null day gives an all-default input, which the engine answers with no
    // leave-by rather than with a guess.
    if (day) {
        in.dayKind = day->kind;
        in.date = day->date;
        in.segmentTimeOffsetMin = day->segmentTimeOffsetMin;
        in.allAboardMin = day->allAboardMin;
        in.arrivalMin = day->arrivalMin;
        in.tender = day->tender;
        in.tenderBackMin = day->tenderBackMin;
        in.gangwayQueueMin = day->gangwayQueueMin;
        const WalkPackEntry entry = pack.lookup(day->portName);
        in.packHit = entry.hit;
        in.walkMin = entry.walkMin;
        in.taxiMin = entry.taxiMin;
        in.portAgent = entry.portAgent;

        const std::optional<PortCoord> portCoord =
            day->portName.isEmpty() ? std::nullopt : PortPack::coordFor(day->portName);

        // Live GPS haversine distance -> dynamic walk (4.5 km/h) / taxi (25 km/h)
        // return minutes when a real device fix and port coordinate exist.
        if (!AppMode::lookLock() && location && portCoord) {
            const std::optional<CaptureCoords> fix = location->coords();
            if (fix) {
                const double km = RouteMetricsService::haversineDistance(
                    fix->lat, fix->lon, portCoord->lat, portCoord->lon);
                in.packHit = true;
                in.walkMin = qMax(1, RouteMetricsService::estimateWalkDuration(km, 4.5));
                in.taxiMin = qMax(1, RouteMetricsService::estimateTaxiDuration(km, 25.0));
            }
        }

        // User-created flight / train / transit departure deadlines carry a
        // sensible transit baseline when no curated port walk entry exists.
        if (!in.packHit && in.allAboardMin.has_value()
            && (day->kind == QLatin1String("flight")
                || day->kind == QLatin1String("train")
                || day->kind == QLatin1String("rail")
                || day->kind == QLatin1String("transit")
                || day->kind == QLatin1String("departure"))) {
            in.packHit = true;
            in.walkMin = 20;
            in.taxiMin = 15;
        }

        // Fallback to PortAgentDirectory when walk_manifest's port_agent is empty
        // and the port is known in port_coordinates (keeping walk_manifest.json
        // SHA-256 hashes untouched).
        if (in.portAgent.isEmpty() && portCoord) {
            const PortAgentContact contact = PortAgentDirectory::contactForPort(day->portName);
            if (!contact.phone.isEmpty() && contact.phone != QLatin1String("Dial 0")) {
                in.portAgent = contact.agencyName.isEmpty()
                    ? contact.phone
                    : (contact.agencyName + QStringLiteral(" ") + QChar(0x00B7)
                       + QStringLiteral(" ") + contact.phone);
            }
        }
    }
    return in;
}
