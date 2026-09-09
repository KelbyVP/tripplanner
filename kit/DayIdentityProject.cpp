#include "DayIdentityProject.h"

#include <QJsonValue>
#include <QLatin1Char>

#include <algorithm>
#include <optional>

namespace {

/// The JSON tolerance the two call-time coercions below share, and which
/// neither of them owns: a `days` number column that a hand-edited cache file
/// or a text body may spell as a string. It answers only "is there a number
/// here" - nullopt for absent, null, a bool, or an unparseable string. What an
/// absent value *means* is deliberately not decided here, because the two
/// callers decide it differently.
std::optional<int> numberFrom(const QJsonValue &value)
{
    if (value.isDouble())
        return qRound(value.toDouble());
    bool ok = false;
    const int parsed = value.toString().trimmed().toInt(&ok);
    if (!ok)
        return std::nullopt;
    return parsed;
}

/// days.segment_time_offset_min. Absent is nullopt, never 0: 0 is the ship running
/// on UTC, and C13 (tdd-01 6.4.3) forbids spending that value on "the server
/// never said".
std::optional<int> offsetMinutesFrom(const QJsonValue &value)
{
    return numberFrom(value);
}

/// Brief 12 K9. A duration's absent value genuinely is 0 - no tender ride, no
/// queue - so this answers 0 where offsetMinutesFrom answers nullopt. It reads
/// numberFrom directly and never offsetMinutesFrom: written the other way, a
/// later tightening of the offset rule would silently become a duration rule,
/// and the two would agree right up until the day one of them was meant not to.
int durationMinutesFrom(const QJsonValue &value)
{
    return numberFrom(value).value_or(0);
}

/// days.tender is a bool column, but a hand-edited cache file may spell it as a
/// string. A bool has no third answer, so anything that is not a bool and not
/// "true" is no tender - never a dropped row.
bool tenderFrom(const QJsonValue &value)
{
    if (value.isBool())
        return value.toBool();
    return value.toString().trimmed().compare(QStringLiteral("true"),
                                              Qt::CaseInsensitive) == 0;
}

/// One stored clock, as every client reader must see it. A non-string is not a
/// clock and reads as absent; a string keeps its FORMAT and loses only its
/// surrounding whitespace, which the server's own validating parse ignored and
/// so let into the column. See the call site for why the trim lives here.
QString clockOf(const QJsonValue &value)
{
    return value.toString().trimmed();
}

bool earlierDay(const DayIdentityRow &a, const DayIdentityRow &b)
{
    if (a.date != b.date)
        return a.date < b.date;
    return a.id < b.id; // total order: two rows on one date never tie
}

/// The one segment kind that is not a conveyance (product-spec 3.1 lists
/// sail | flight | drive | stay). A hotel night is a real leg of a trip and
/// really does cover its dates, but it carries no vehicle - so it must not
/// answer the question "what is this day's vehicle".
///
/// It would, and silently. A pre-cruise hotel night starts the day BEFORE the
/// sailing it overlaps, so it wins the earlier-start tiebreak on embarkation
/// day and hands back its own empty name: a 200, no error, a blank journal
/// token, which is the failure K-12 exists to remove. Nor is the presence of a
/// name a safe test instead - migration 021 copies the trip's one `trips.ship`
/// onto EVERY segment of that trip, stays included, because it cannot know
/// which leg the name belonged to, so on a migrated server the stay carries a
/// ship's name over a hotel night.
///
/// A DENY-list, and only this one kind. D14 makes new trip vocabulary a pack
/// row, so a train or a ferry added later is a conveyance and must be named
/// without this file being edited; an allow-list would silence every one of
/// them on the day it arrived. Only a kind known to carry no vehicle is
/// refused.
bool isConveyance(const TripSegment &segment)
{
    return segment.kind.trimmed().compare(QLatin1String("stay"), Qt::CaseInsensitive) != 0;
}

/// K-12's tiebreak between two segments that both cover one date. Earlier start
/// wins; the id breaks a shared start, so the answer never depends on the order
/// the server happened to list them in.
bool earlierSegment(const TripSegment &a, const TripSegment &b)
{
    if (a.start != b.start)
        return a.start < b.start;
    return a.id < b.id;
}

} // namespace

namespace DayIdentityProject {

QDate parsePbDate(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.size() < 10)
        return {};
    return QDate::fromString(trimmed.left(10), Qt::ISODate);
}

QString composePortTitle(const QString &portName, const QString &country)
{
    const QString port = portName.trimmed();
    if (port.isEmpty())
        return {}; // K11: country is never the title on its own
    const QString region = country.trimmed();
    if (region.isEmpty())
        return port;
    return port + QStringLiteral(", ") + region;
}

int dayNumber(const QDate &tripStart, const QDate &date)
{
    if (!tripStart.isValid() || !date.isValid())
        return 0;
    return static_cast<int>(tripStart.daysTo(date)) + 1;
}

int dayCount(const QDate &tripStart, const QDate &tripEnd)
{
    if (!tripStart.isValid() || !tripEnd.isValid())
        return 0;
    const qint64 span = tripStart.daysTo(tripEnd) + 1;
    return span > 0 ? static_cast<int>(span) : 0;
}

QVector<TripSegment> projectSegments(const QJsonArray &segmentItems)
{
    QVector<TripSegment> segments;
    segments.reserve(static_cast<int>(segmentItems.size()));
    for (const QJsonValue &item : segmentItems) {
        if (!item.isObject())
            continue;
        const QJsonObject json = item.toObject();
        TripSegment segment;
        segment.id = json.value(QStringLiteral("id")).toString();
        segment.kind = json.value(QStringLiteral("kind")).toString();
        segment.start = parsePbDate(json.value(QStringLiteral("start")).toString());
        segment.end = parsePbDate(json.value(QStringLiteral("end")).toString());
        segment.vehicleName = json.value(QStringLiteral("vehicle_name")).toString();
        segments.append(segment);
    }
    return segments;
}

QString vehicleNameFor(const QVector<TripSegment> &segments, const QDate &date)
{
    if (!date.isValid())
        return {};
    const TripSegment *winner = nullptr;
    for (const TripSegment &segment : segments) {
        // A stay is a leg, not a conveyance: it covers its dates and still
        // answers nothing. See isConveyance for why refusing it by KIND is not
        // the same as refusing it for having no name.
        if (!isConveyance(segment))
            continue;
        // Both ends, or no cover. D2: an absent end is a missing fact, not an
        // open-ended leg.
        if (!segment.start.isValid() || !segment.end.isValid())
            continue;
        if (date < segment.start || date > segment.end)
            continue;
        if (!winner || earlierSegment(segment, *winner))
            winner = &segment;
    }
    return winner ? winner->vehicleName : QString();
}

DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson,
                          const QVector<TripSegment> &segments)
{
    DayIdentityRow row;
    row.id = dayJson.value(QStringLiteral("id")).toString();
    row.date = parsePbDate(dayJson.value(QStringLiteral("date")).toString());
    row.kind = dayJson.value(QStringLiteral("kind")).toString();
    row.portName = dayJson.value(QStringLiteral("place_name")).toString();
    if (row.portName.isEmpty())
        row.portName = dayJson.value(QStringLiteral("port_name")).toString();
    row.country = dayJson.value(QStringLiteral("country")).toString();
    row.scope = dayJson.value(QStringLiteral("scope")).toString();
    row.segmentTimeOffsetMin =
        offsetMinutesFrom(dayJson.value(QStringLiteral("segment_time_offset_min")));
    if (!row.segmentTimeOffsetMin.has_value())
        row.segmentTimeOffsetMin =
            offsetMinutesFrom(dayJson.value(QStringLiteral("ship_time_offset_min")));
    // Brief 12 K9, the seven call-time columns, under the locked server names.
    // The clock FORMAT is copied verbatim: normalizing "8:00" here would erase
    // the K5 hide one layer down. Absent reads exactly like empty (K9 rule 2) -
    // a Brief 10 cache file, or a server that has not run 013, is a day with no
    // window, not a fault.
    //
    // Surrounding whitespace is the one thing that does not survive, and it is
    // not a format: the server validates these columns through a parse that
    // trims, so " 16:30" was a legal stored value, and the client has two
    // readers of it that disagree - the diary trims and paints the
    // gangway-close row red, TimeDomain::parseShipHhmm is strict and no-trim
    // and hides the leave-by chip on that same day. This projection is the one
    // wire seam every reader comes through, so the trim belongs here and
    // nowhere else. Padding is untouched: " 8:00 " is still "8:00".
    row.arrival = clockOf(dayJson.value(QStringLiteral("arrival")));
    row.gangwayOpen = clockOf(dayJson.value(QStringLiteral("gangway_open")));
    row.allAboardHhmm = clockOf(dayJson.value(QStringLiteral("all_aboard")));
    row.tender = tenderFrom(dayJson.value(QStringLiteral("tender")));
    row.tenderOutMin = durationMinutesFrom(dayJson.value(QStringLiteral("tender_out_min")));
    row.tenderBackMin = durationMinutesFrom(dayJson.value(QStringLiteral("tender_back_min")));
    row.gangwayQueueMin =
        durationMinutesFrom(dayJson.value(QStringLiteral("gangway_queue_min")));
    row.portTitle = composePortTitle(row.portName, row.country);
    row.dayNumber = dayNumber(trip.start, row.date);
    row.vehicleName = vehicleNameFor(segments, row.date);
    return row;
}

DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QJsonArray &segmentItems,
                                    const QDate &liveDate)
{
    DayIdentitySnapshot snapshot;
    snapshot.trip.id = tripJson.value(QStringLiteral("id")).toString();
    snapshot.trip.name = tripJson.value(QStringLiteral("name")).toString();
    // 021 G.5 dropped trips.ship. Nothing reads it here, deliberately: a server
    // that still carries the column must not be able to paint a vehicle name
    // no segment agreed to.
    snapshot.trip.reservation = tripJson.value(QStringLiteral("reservation")).toString();
    snapshot.trip.start = parsePbDate(tripJson.value(QStringLiteral("start")).toString());
    snapshot.trip.end = parsePbDate(tripJson.value(QStringLiteral("end")).toString());

    snapshot.segments = projectSegments(segmentItems);

    for (const QJsonValue &item : dayItems) {
        if (!item.isObject())
            continue;
        const DayIdentityRow row =
            projectRow(snapshot.trip, item.toObject(), snapshot.segments);
        if (!row.date.isValid())
            continue; // a row the calendar cannot place is not a day
        snapshot.days.append(row);
    }
    std::sort(snapshot.days.begin(), snapshot.days.end(), earlierDay);

    snapshot.trip.dayCount = dayCount(snapshot.trip.start, snapshot.trip.end);
    if (snapshot.trip.dayCount == 0)
        snapshot.trip.dayCount = static_cast<int>(snapshot.days.size());

    snapshot.liveDate = liveDate;
    if (!snapshot.liveDate.isValid() && !snapshot.days.isEmpty())
        snapshot.liveDate = snapshot.days.first().date; // K8, last leg
    return snapshot;
}

} // namespace DayIdentityProject
