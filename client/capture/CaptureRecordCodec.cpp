#include "capture/CaptureRecordCodec.h"

#include <QJsonArray>

namespace {

ScreenVerdict verdictFromJson(const QJsonObject &json)
{
    ScreenVerdict verdict;
    verdict.outcome = screenOutcomeFromToken(json.value(QStringLiteral("outcome")).toString());
    verdict.classified = json.value(QStringLiteral("classified")).toBool();
    bool unknown = false;
    const QJsonArray categories = json.value(QStringLiteral("categories")).toArray();
    for (const QJsonValue &value : categories) {
        const std::optional<ScreenCategory> parsed = screenCategoryFromToken(value.toString());
        if (!parsed.has_value()) {
            unknown = true;
            continue;
        }
        if (!verdict.categories.contains(*parsed))
            verdict.categories.append(*parsed);
    }
    const QJsonObject model = json.value(QStringLiteral("model")).toObject();
    verdict.model.modelId = model.value(QStringLiteral("model_id")).toString();
    verdict.model.modelSha256 = model.value(QStringLiteral("model_sha256")).toString();
    verdict.model.promptsVersion = model.value(QStringLiteral("prompts_version")).toString();
    screenApplyWorstWins(verdict);
    // A category this build cannot name means a newer build wrote the file; a
    // Proposed row that also carries a category contradicts itself; and so does
    // a Proposed row that says nothing classified it, because the only path to
    // Proposed runs through `classified`. None of the three is safe to read as
    // clean (K3).
    if (unknown || !verdict.categories.isEmpty() || !verdict.classified)
        verdict.outcome = ScreenOutcome::HeldBack;
    return verdict;
}

} // namespace

namespace CaptureRecordCodec {

void apply(CaptureRecord &row, const ScreenVerdict &verdict)
{
    row.screen = verdict;
    row.screened = true;
    // Only a proposed item is promotable. `held_back` is a screened row too -
    // this device looked at it and said no - so `screened` is true either way,
    // and the difference lives in the state canPromote() reads.
    row.screenState = verdict.outcome == ScreenOutcome::Proposed
        ? QStringLiteral("screened")
        : QStringLiteral("held_back");
}

CaptureRecord fromJson(const QJsonObject &json)
{
    CaptureRecord row;
    row.id = json.value(QStringLiteral("id")).toString();
    row.kind = json.value(QStringLiteral("kind")).toString();
    row.source = json.value(QStringLiteral("source")).toString();
    row.importFilename = json.value(QStringLiteral("import_filename")).toString();
    row.importCapturedAt = json.value(QStringLiteral("import_captured_at")).toString();
    row.importDevice = json.value(QStringLiteral("import_device")).toString();
    row.path = json.value(QStringLiteral("path")).toString();
    row.poster = json.value(QStringLiteral("poster")).toString();
    row.durationMs = json.value(QStringLiteral("duration_ms")).toInt();
    row.sha256 = json.value(QStringLiteral("sha256")).toString();
    row.bytes = static_cast<qint64>(json.value(QStringLiteral("bytes")).toDouble());
    row.mime = json.value(QStringLiteral("mime")).toString();
    row.wallAt = json.value(QStringLiteral("wall_at")).toString();
    row.shipAt = json.value(QStringLiteral("ship_at")).toString();
    row.portAt = json.value(QStringLiteral("port_at")).toString();
    row.dayDate = json.value(QStringLiteral("day_date")).toString();
    row.dayId = json.value(QStringLiteral("day_id")).toString();
    row.occasionId = json.value(QStringLiteral("occasion_id")).toString();
    const QJsonValue coords = json.value(QStringLiteral("coords"));
    if (coords.isObject()) {
        const QJsonObject obj = coords.toObject();
        CaptureCoords cc;
        cc.lat = obj.value(QStringLiteral("lat")).toDouble();
        cc.lon = obj.value(QStringLiteral("lon")).toDouble();
        row.coords = cc;
    }
    row.fixAccuracyM = json.value(QStringLiteral("fix_accuracy_m")).toDouble();
    row.placeName = json.value(QStringLiteral("place_name")).toString();
    row.pixelsUpright = json.value(QStringLiteral("pixels_upright")).toBool(false);
    row.holdBaked = json.value(QStringLiteral("hold_baked")).toBool(false);
    row.holdDegrees = json.value(QStringLiteral("hold_degrees")).toInt(0);
    if (json.contains(QStringLiteral("ship_offset_min")))
        row.shipOffsetMin = json.value(QStringLiteral("ship_offset_min")).toInt();
    row.clockConfidence = json.value(QStringLiteral("clock_confidence")).toDouble();
    row.offsetSource = json.value(QStringLiteral("offset_source")).toString();
    row.deviceLocalId = json.value(QStringLiteral("device_local_id")).toString();
    row.scopeKind = json.value(QStringLiteral("scope_kind")).toString();
    row.scopeId = json.value(QStringLiteral("scope_id")).toString();
    row.caption = json.value(QStringLiteral("caption")).toString();
    row.transcript = json.value(QStringLiteral("transcript")).toString();
    row.screened = json.value(QStringLiteral("screened")).toBool();
    row.screenState = json.value(QStringLiteral("screen_state")).toString();
    if (json.value(QStringLiteral("screen")).isObject()) {
        // The verdict decides the Brief 15 pair, here as at every write site. A
        // file that carries a verdict this build refuses must not also carry
        // the state that says the item may be shared.
        apply(row, verdictFromJson(json.value(QStringLiteral("screen")).toObject()));
    }
    row.importRoute = json.value(QStringLiteral("import_route")).toString();
    row.reviewState = json.value(QStringLiteral("review_state")).toString();
    row.trashAfter = json.value(QStringLiteral("trash_after")).toString();
    row.backup = json.value(QStringLiteral("backup")).toString();
    row.remoteId = json.value(QStringLiteral("remote_id")).toString();
    return row;
}

} // namespace CaptureRecordCodec
