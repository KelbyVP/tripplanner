#include "LeaveByCache.h"

#include "store/DeviceSchema.h"

#include <QJsonArray>
#include <QJsonValue>

namespace {

const QString kSnapshot = QStringLiteral("snapshot");
const QString kInputs = QStringLiteral("inputs");
const QString kEngineVersionKey = QStringLiteral("engine_version");
const QString kInputsHash = QStringLiteral("inputs_hash");
const QString kHasLeaveBy = QStringLiteral("has_leave_by");

/// An absent optional writes JSON null under the same key rather than dropping
/// it, so the key set never varies with the data and a read takes the null
/// straight back as nullopt. Same rule as DayIdentityCache's day object.
QJsonValue optionalMinutes(const std::optional<int> &value)
{
    return value ? QJsonValue(*value) : QJsonValue();
}

std::optional<int> optionalFrom(const QJsonValue &value)
{
    if (!value.isDouble())
        return std::nullopt;
    return value.toInt();
}

QJsonObject rowObject(const SubtractionRow &row)
{
    QJsonObject json;
    json.insert(QStringLiteral("label"), row.label);
    json.insert(QStringLiteral("minutes"), row.minutes);
    json.insert(QStringLiteral("text"), row.text);
    return json;
}

QJsonObject snapshotObject(const LeaveBySnapshot &snapshot)
{
    QJsonArray rows;
    for (const SubtractionRow &row : snapshot.rows)
        rows.append(rowObject(row));

    QJsonObject json;
    json.insert(kHasLeaveBy, snapshot.hasLeaveBy);
    json.insert(QStringLiteral("slack_live"), snapshot.slackLive);
    json.insert(QStringLiteral("unavailable_reason"), snapshot.unavailableReason);
    json.insert(QStringLiteral("leave_by_min"), snapshot.leaveByMin);
    json.insert(QStringLiteral("slack_min"), snapshot.slackMin);
    json.insert(QStringLiteral("ladder"), snapshot.ladder);
    json.insert(QStringLiteral("leave_by_text"), snapshot.leaveByText);
    json.insert(QStringLiteral("all_aboard_text"), snapshot.allAboardText);
    json.insert(QStringLiteral("travel_meta"), snapshot.travelMeta);
    json.insert(QStringLiteral("location_title"), snapshot.locationTitle);
    json.insert(QStringLiteral("location_meta"), snapshot.locationMeta);
    json.insert(QStringLiteral("slack_line"), snapshot.slackLine);
    json.insert(QStringLiteral("clock_line"), snapshot.clockLine);
    json.insert(QStringLiteral("device_clock_line"), snapshot.deviceClockLine);
    json.insert(QStringLiteral("position_label"), snapshot.positionLabel);
    json.insert(QStringLiteral("primary_action"), snapshot.primaryAction);
    json.insert(QStringLiteral("port_agent"), snapshot.portAgent);
    json.insert(QStringLiteral("journey_progress"), snapshot.journeyProgress);
    json.insert(QStringLiteral("rows"), rows);
    // inputsHash is deliberately not here: it is the body's own inputs_hash,
    // spelled once. Two spellings of one fact is the defect this brief keeps
    // taking out, not one it adds.
    return json;
}

QJsonObject inputsObject(const LeaveByInputs &inputs)
{
    QJsonObject json;
    json.insert(QStringLiteral("day_kind"), inputs.dayKind);
    json.insert(QStringLiteral("date"), inputs.date.toString(Qt::ISODate));
    json.insert(QStringLiteral("segment_time_offset_min"),
                optionalMinutes(inputs.segmentTimeOffsetMin));
    json.insert(QStringLiteral("all_aboard_min"), optionalMinutes(inputs.allAboardMin));
    json.insert(QStringLiteral("arrival_min"), optionalMinutes(inputs.arrivalMin));
    json.insert(QStringLiteral("tender"), inputs.tender);
    json.insert(QStringLiteral("tender_back_min"), inputs.tenderBackMin);
    json.insert(QStringLiteral("gangway_queue_min"), inputs.gangwayQueueMin);
    json.insert(QStringLiteral("pack_hit"), inputs.packHit);
    json.insert(QStringLiteral("walk_min"), inputs.walkMin);
    json.insert(QStringLiteral("taxi_min"), inputs.taxiMin);
    json.insert(QStringLiteral("contingency_walk_min"), inputs.contingencyWalkMin);
    json.insert(QStringLiteral("contingency_taxi_min"), inputs.contingencyTaxiMin);
    json.insert(QStringLiteral("port_agent"), inputs.portAgent);
    json.insert(QStringLiteral("buffer_min"), inputs.bufferMin);
    json.insert(QStringLiteral("mode"), inputs.mode);
    return json;
}

LeaveBySnapshot snapshotFrom(const QJsonObject &json, const QString &hash)
{
    LeaveBySnapshot snapshot;
    snapshot.hasLeaveBy = json.value(kHasLeaveBy).toBool();
    snapshot.slackLive = json.value(QStringLiteral("slack_live")).toBool();
    snapshot.unavailableReason =
        json.value(QStringLiteral("unavailable_reason")).toString();
    snapshot.leaveByMin = json.value(QStringLiteral("leave_by_min")).toInt();
    snapshot.slackMin = json.value(QStringLiteral("slack_min")).toInt();
    snapshot.ladder = json.value(QStringLiteral("ladder")).toString();
    snapshot.leaveByText = json.value(QStringLiteral("leave_by_text")).toString();
    snapshot.allAboardText = json.value(QStringLiteral("all_aboard_text")).toString();
    snapshot.travelMeta = json.value(QStringLiteral("travel_meta")).toString();
    snapshot.locationTitle = json.value(QStringLiteral("location_title")).toString();
    snapshot.locationMeta = json.value(QStringLiteral("location_meta")).toString();
    snapshot.slackLine = json.value(QStringLiteral("slack_line")).toString();
    snapshot.clockLine = json.value(QStringLiteral("clock_line")).toString();
    snapshot.deviceClockLine =
        json.value(QStringLiteral("device_clock_line")).toString();
    snapshot.positionLabel = json.value(QStringLiteral("position_label")).toString();
    snapshot.primaryAction = json.value(QStringLiteral("primary_action")).toString();
    snapshot.portAgent = json.value(QStringLiteral("port_agent")).toString();
    snapshot.journeyProgress = json.value(QStringLiteral("journey_progress")).toDouble();
    snapshot.inputsHash = hash;
    const QJsonArray rows = json.value(QStringLiteral("rows")).toArray();
    for (const QJsonValue &value : rows) {
        const QJsonObject row = value.toObject();
        snapshot.rows.append({row.value(QStringLiteral("label")).toString(),
                              row.value(QStringLiteral("minutes")).toInt(),
                              row.value(QStringLiteral("text")).toString()});
    }
    return snapshot;
}

LeaveByInputs inputsFrom(const QJsonObject &json)
{
    LeaveByInputs inputs;
    inputs.dayKind = json.value(QStringLiteral("day_kind")).toString();
    inputs.date = QDate::fromString(json.value(QStringLiteral("date")).toString(),
                                    Qt::ISODate);
    inputs.segmentTimeOffsetMin =
        optionalFrom(json.value(QStringLiteral("segment_time_offset_min")));
    inputs.allAboardMin = optionalFrom(json.value(QStringLiteral("all_aboard_min")));
    inputs.arrivalMin = optionalFrom(json.value(QStringLiteral("arrival_min")));
    inputs.tender = json.value(QStringLiteral("tender")).toBool();
    inputs.tenderBackMin = json.value(QStringLiteral("tender_back_min")).toInt();
    inputs.gangwayQueueMin = json.value(QStringLiteral("gangway_queue_min")).toInt();
    inputs.packHit = json.value(QStringLiteral("pack_hit")).toBool();
    inputs.walkMin = json.value(QStringLiteral("walk_min")).toInt();
    inputs.taxiMin = json.value(QStringLiteral("taxi_min")).toInt();
    inputs.contingencyWalkMin =
        json.value(QStringLiteral("contingency_walk_min")).toInt();
    inputs.contingencyTaxiMin =
        json.value(QStringLiteral("contingency_taxi_min")).toInt();
    inputs.portAgent = json.value(QStringLiteral("port_agent")).toString();
    inputs.bufferMin = json.value(QStringLiteral("buffer_min")).toInt();
    inputs.mode = json.value(QStringLiteral("mode")).toString();
    return inputs;
}

} // namespace

LeaveByCache::LeaveByCache(const QString &root)
    : m_store(root)
{
}

void LeaveByCache::setRoot(const QString &root)
{
    m_store.setRoot(root);
}

QString LeaveByCache::filePath() const
{
    return m_store.pathFor(DeviceSchema::leaveByAnswers());
}

namespace {

/// The record key. Qt::ISODate is an enum, so the date key carries no format
/// literal and no time part - this file spells no clock (Brief 12 Guard B).
QString keyFor(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

} // namespace

bool LeaveByCache::write(const QDate &date, const LeaveBySnapshot &snapshot,
                         const LeaveByInputs &inputs)
{
    const QString key = keyFor(date);
    if (key.isEmpty() || !snapshot.hasLeaveBy)
        return false;

    QJsonObject record;
    record.insert(QStringLiteral("date"), key);
    record.insert(kEngineVersionKey, kEngineVersion);
    record.insert(kInputsHash, snapshot.inputsHash);
    record.insert(kSnapshot, snapshotObject(snapshot));
    record.insert(kInputs, inputsObject(inputs));
    return m_store.records().upsert(DeviceSchema::leaveByAnswers(), record).ok();
}

bool LeaveByCache::read(const QDate &date, LeaveBySnapshot *outSnapshot,
                        LeaveByInputs *outInputs) const
{
    const QString key = keyFor(date);
    if (key.isEmpty() || !outSnapshot || !outInputs)
        return false;

    const kvp::Result<QJsonObject> stored =
        m_store.records().get(DeviceSchema::leaveByAnswers(), key);
    if (!stored.ok())
        return false;
    const QJsonObject body = stored.value();
    if (body.value(kEngineVersionKey).toInt(-1) != kEngineVersion)
        return false;
    const QJsonValue snapshotValue = body.value(kSnapshot);
    if (!snapshotValue.isObject())
        return false;
    const QJsonObject snapshotJson = snapshotValue.toObject();
    // The one required key. Without it the record is some other answer that
    // happens to carry this build's version number, and a blank paint would
    // follow.
    if (!snapshotJson.contains(kHasLeaveBy))
        return false;

    *outSnapshot = snapshotFrom(snapshotJson, body.value(kInputsHash).toString());
    *outInputs = inputsFrom(body.value(kInputs).toObject());
    return true;
}
