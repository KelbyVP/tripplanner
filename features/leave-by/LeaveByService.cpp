#include "LeaveByService.h"

#include "ITripRepository.h"
#include "LeaveByCache.h"
#include "LeaveByEngine.h"
#include "LeaveByInputs.h"
#include "LeaveByNotifier.h"
#include "LeaveByWalkPack.h"
#include "SkinController.h"
#include "capture/LocationSource.h"

#include <QLatin1Char>
#include <QtGlobal>

namespace {

QString joinAuthoredClock(const QString &clock, const QString &ship)
{
    if (clock.isEmpty())
        return ship;
    if (ship.isEmpty())
        return clock;
    return clock + QLatin1Char(' ') + ship;
}

/// K29. Look-lock binds the authored strings so the screenshots under
/// client/docs/look-lock do not move. Only the painted strings are replaced -
/// hasLeaveBy stays the engine's answer to K6's rule, which is why look-lock
/// needs no exception of its own (C6).
void applyLookLock(LeaveBySnapshot &out, const TripData &trip)
{
    out.leaveByText = trip.leaveBy;
    out.allAboardText = trip.allAboard;
    out.travelMeta = trip.travelMeta;
    out.locationTitle = trip.locationTitle;
    out.locationMeta = trip.locationMeta;
    out.slackLine = trip.slackLine;
    out.positionLabel = trip.positionLabel;
    out.clockLine = joinAuthoredClock(trip.clockLabel, trip.shipTimeLabel);
    out.slackMin = trip.slackMinutes;
    out.ladder = ladderOf(trip.slackMinutes);
    // The control reads the authored slack for the same reason the border does:
    // a mockup whose primary action flipped to the taxi on the day of sailing
    // would not be a still frame. One decision, the engine's (R5).
    out.primaryAction = primaryActionFor(out.ladder);
    out.journeyProgress = qBound(0.0, trip.journeyProgress, 1.0);
    // A subtraction column opened over the mockup would contradict the numeral
    // above it - the authored "3:05" is Jill's, and the working ends at "3:57" -
    // and a live phone clock would make every screenshot differ from the last.
    // Both are absent under look-lock, which is why no screenshot moves here.
    out.rows.clear();
    out.deviceClockLine.clear();
}

bool cacheEligible(ITripRepository *repo, bool demoActive)
{
    return repo && repo->source() != Source::Fixture && !demoActive
        && !SkinController::lookLock();
}

bool noticesEligible(bool demoActive)
{
    return !demoActive && !SkinController::lookLock();
}

} // namespace

LeaveBySnapshot LeaveByService::compute(ITripRepository *repo,
                                        LeaveByCache &cache,
                                        LeaveByNotifier &notifier,
                                        int bufferMin,
                                        const QString &mode,
                                        bool demoActive,
                                        const QDateTime &nowUtc,
                                        const QDateTime &nowLocal,
                                        QString &lastWrittenHash,
                                        const LocationSource *location)
{
    const LeaveByWalkPack &pack = LeaveByWalkPack::shipped();
    const DayRow *day = repo ? repo->visibleDay() : nullptr;
    const LeaveByInputs in = leaveByInputsFor(day, bufferMin, mode, pack, location);

    LeaveBySnapshot out = computeLeaveBy(in, nowUtc, nowLocal);
    if (!SkinController::lookLock() && location && location->coords().has_value()
        && out.hasLeaveBy) {
        out.positionLabel = QStringLiteral("GPS");
    }
    if (SkinController::lookLock() && repo)
        applyLookLock(out, repo->snapshot().visible);
    // K18. The operating system is brought in line with the answer that was
    // just computed, and it answers back with the state the page paints. Under
    // a demo lever or a look-locked frame it is not asked at all, and the
    // snapshot keeps its honest default.
    if (noticesEligible(demoActive))
        out.alarmState = notifier.sync(out, in, nowUtc);
    if (!cacheEligible(repo, demoActive))
        return out;

    const QDate date = day ? day->date : QDate();
    if (out.hasLeaveBy) {
        // F3.2. The hash is the write-skip key: the tick recomputes every
        // second and the answer moves only when an input does.
        if (out.inputsHash != lastWrittenHash && cache.write(date, out, in))
            lastWrittenHash = out.inputsHash;
        return out;
    }

    // K14. A day the repository can no longer answer for repaints from the last
    // good answer for that same date. Per-date keys are what make this safe: a
    // sea day has no file to fall through to, so its miss stays a miss.
    LeaveBySnapshot stored;
    LeaveByInputs storedInputs;
    if (cache.read(date, &stored, &storedInputs))
        return stored;
    return out;
}
