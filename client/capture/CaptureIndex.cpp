#include "capture/CaptureIndex.h"

#include "JsonFileStore.h"
#include "capture/CaptureHash.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageWriter>
#include <QTransform>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QUuid>

namespace {

const QString kVersion = QStringLiteral("version");
const QString kDeviceLocalId = QStringLiteral("device_local_id");
const QString kEntries = QStringLiteral("entries");
const QString kClocks = QStringLiteral("clocks");
const QString kTombstones = QStringLiteral("tombstones");
const QString kConflicts = QStringLiteral("conflicts");
const QString kKept = QStringLiteral("kept");
const QString kTrash = QStringLiteral("trash");
const QString kPersonal = QStringLiteral("personal");
const QString kLocalOnly = QStringLiteral("local_only");
const QString kAppCapture = QStringLiteral("app_capture");
const QString kUnknown = QStringLiteral("unknown");

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

bool relocateFile(const QString &from, const QString &to)
{
    return QFile::rename(from, to)
        || (QFile::copy(from, to) && QFile::remove(from));
}

/// Brief 19 K10. The verdict as it sits on this device's index.json. The reason
/// is not stored: it is the worst category, derived on load, so the file cannot
/// carry a reason that disagrees with the categories beside it.
QJsonObject verdictToJson(const ScreenVerdict &verdict)
{
    QJsonObject json;
    json.insert(QStringLiteral("outcome"), screenOutcomeToken(verdict.outcome));
    json.insert(QStringLiteral("classified"), verdict.classified);
    QJsonArray categories;
    for (ScreenCategory category : verdict.categories)
        categories.append(screenCategoryToken(category));
    json.insert(QStringLiteral("categories"), categories);
    // Brief 19 PR 6. Which classifier said so. Absent or partial on the way back
    // in means the row cannot be matched against any live backend, so it is
    // re-screened rather than trusted.
    QJsonObject model;
    model.insert(QStringLiteral("model_id"), verdict.model.modelId);
    model.insert(QStringLiteral("model_sha256"), verdict.model.modelSha256);
    model.insert(QStringLiteral("prompts_version"), verdict.model.promptsVersion);
    json.insert(QStringLiteral("model"), model);
    return json;
}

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

/// The one place a verdict becomes fields on a row, so the single write, the
/// batch write and the read cannot come to disagree about what a screened row
/// looks like. It runs on the way in as well as on the way out: the loader can
/// refuse a verdict the file claimed, and a `screen_state` left saying
/// `screened` beside a verdict that was just refused is a row that reads as
/// held back and promotable at once.
void applyVerdict(CaptureRecord &row, const ScreenVerdict &verdict)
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

QJsonObject recordToJson(const CaptureRecord &row)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), row.id);
    json.insert(QStringLiteral("kind"), row.kind);
    json.insert(QStringLiteral("source"), row.source);
    json.insert(QStringLiteral("import_filename"), row.importFilename);
    json.insert(QStringLiteral("import_captured_at"), row.importCapturedAt);
    json.insert(QStringLiteral("import_device"), row.importDevice);
    json.insert(QStringLiteral("path"), row.path);
    json.insert(QStringLiteral("poster"), row.poster);
    json.insert(QStringLiteral("duration_ms"), row.durationMs);
    json.insert(QStringLiteral("sha256"), row.sha256);
    json.insert(QStringLiteral("bytes"), row.bytes);
    json.insert(QStringLiteral("mime"), row.mime);
    json.insert(QStringLiteral("wall_at"), row.wallAt);
    json.insert(QStringLiteral("ship_at"), row.shipAt);
    json.insert(QStringLiteral("port_at"), row.portAt);
    json.insert(QStringLiteral("day_date"), row.dayDate);
    json.insert(QStringLiteral("day_id"), row.dayId);
    json.insert(QStringLiteral("occasion_id"), row.occasionId);
    if (row.coords.has_value()) {
        QJsonObject coords;
        coords.insert(QStringLiteral("lat"), row.coords->lat);
        coords.insert(QStringLiteral("lon"), row.coords->lon);
        json.insert(QStringLiteral("coords"), coords);
    } else {
        json.insert(QStringLiteral("coords"), QJsonValue());
    }
    json.insert(QStringLiteral("fix_accuracy_m"), row.fixAccuracyM);
    json.insert(QStringLiteral("place_name"), row.placeName);
    json.insert(QStringLiteral("pixels_upright"), row.pixelsUpright);
    json.insert(QStringLiteral("hold_baked"), row.holdBaked);
    json.insert(QStringLiteral("hold_degrees"), row.holdDegrees);
    if (row.shipOffsetMin.has_value())
        json.insert(QStringLiteral("ship_offset_min"), *row.shipOffsetMin);
    json.insert(QStringLiteral("clock_confidence"), row.clockConfidence);
    json.insert(QStringLiteral("offset_source"), row.offsetSource);
    json.insert(QStringLiteral("device_local_id"), row.deviceLocalId);
    json.insert(QStringLiteral("scope_kind"), row.scopeKind);
    json.insert(QStringLiteral("scope_id"), row.scopeId);
    json.insert(QStringLiteral("caption"), row.caption);
    json.insert(QStringLiteral("transcript"), row.transcript);
    json.insert(QStringLiteral("screened"), row.screened);
    json.insert(QStringLiteral("screen_state"), row.screenState);
    if (row.screen.has_value())
        json.insert(QStringLiteral("screen"), verdictToJson(*row.screen));
    json.insert(QStringLiteral("import_route"), row.importRoute);
    json.insert(QStringLiteral("review_state"), row.reviewState);
    json.insert(QStringLiteral("trash_after"), row.trashAfter);
    json.insert(QStringLiteral("backup"), row.backup);
    json.insert(QStringLiteral("remote_id"), row.remoteId);
    return json;
}

CaptureRecord recordFromJson(const QJsonObject &json)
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
        applyVerdict(row, verdictFromJson(json.value(QStringLiteral("screen")).toObject()));
    }
    row.importRoute = json.value(QStringLiteral("import_route")).toString();
    row.reviewState = json.value(QStringLiteral("review_state")).toString();
    row.trashAfter = json.value(QStringLiteral("trash_after")).toString();
    row.backup = json.value(QStringLiteral("backup")).toString();
    row.remoteId = json.value(QStringLiteral("remote_id")).toString();
    return row;
}



QJsonObject clockToJson(const ClockObservation &obs, const QString &deviceId)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), obs.id);
    if (obs.rowKind == QLatin1String("anchor")) {
        json.insert(QStringLiteral("row_kind"), obs.rowKind);
        json.insert(QStringLiteral("boot_id"), obs.bootId);
        json.insert(QStringLiteral("mono_ms"), obs.monoMs);
        json.insert(QStringLiteral("wall_ms"), double(obs.wallMs));
        json.insert(QStringLiteral("trusted_ms"), double(obs.trustedMs));
        json.insert(QStringLiteral("trusted_source"), obs.trustedSource);
        json.insert(QStringLiteral("uncertainty_ms"), obs.uncertaintyMs);
        json.insert(QStringLiteral("tz_offset_min"), obs.tzOffsetMin);
        if (obs.shipOffsetMin.has_value())
            json.insert(QStringLiteral("ship_offset_min"), *obs.shipOffsetMin);
        return json;
    }
    json.insert(QStringLiteral("entry_id"), obs.entryId);
    json.insert(QStringLiteral("device_local_id"),
                obs.deviceLocalId.isEmpty() ? deviceId : obs.deviceLocalId);
    json.insert(QStringLiteral("segment_id"), obs.segmentId);
    json.insert(QStringLiteral("day_date"), obs.dayDate);
    json.insert(QStringLiteral("detected_offset_min"), obs.detectedOffsetMin);
    json.insert(QStringLiteral("confidence"), obs.confidence);
    json.insert(QStringLiteral("source"), obs.source);
    json.insert(QStringLiteral("observed_at"), obs.observedAt);
    if (!obs.rowKind.isEmpty())
        json.insert(QStringLiteral("row_kind"), obs.rowKind);
    return json;
}

ClockObservation clockFromJson(const QJsonObject &json)
{
    ClockObservation obs;
    obs.id = json.value(QStringLiteral("id")).toString();
    obs.rowKind = json.value(QStringLiteral("row_kind")).toString();
    obs.entryId = json.value(QStringLiteral("entry_id")).toString();
    obs.deviceLocalId = json.value(QStringLiteral("device_local_id")).toString();
    obs.segmentId = json.value(QStringLiteral("segment_id")).toString();
    obs.dayDate = json.value(QStringLiteral("day_date")).toString();
    obs.detectedOffsetMin = json.value(QStringLiteral("detected_offset_min")).toInt();
    obs.confidence = json.value(QStringLiteral("confidence")).toDouble();
    obs.source = json.value(QStringLiteral("source")).toString();
    obs.observedAt = json.value(QStringLiteral("observed_at")).toString();
    obs.bootId = json.value(QStringLiteral("boot_id")).toString();
    obs.monoMs = qint64(json.value(QStringLiteral("mono_ms")).toDouble());
    obs.wallMs = qint64(json.value(QStringLiteral("wall_ms")).toDouble());
    obs.trustedMs = qint64(json.value(QStringLiteral("trusted_ms")).toDouble());
    obs.trustedSource = json.value(QStringLiteral("trusted_source")).toString();
    obs.uncertaintyMs = qint64(json.value(QStringLiteral("uncertainty_ms")).toDouble());
    obs.tzOffsetMin = json.value(QStringLiteral("tz_offset_min")).toInt();
    if (json.contains(QStringLiteral("ship_offset_min")))
        obs.shipOffsetMin = json.value(QStringLiteral("ship_offset_min")).toInt();
    return obs;
}

QByteArray jsonValue(const QJsonValue &value)
{
    if (value.isArray())
        return QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact);
    const QByteArray wrapped =
        QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return wrapped.mid(1, wrapped.size() - 2);
}

/// QJsonObject::toJson is not insertion-ordered under this Qt, so the ledger
/// names its keys in source order instead of splicing after the first newline.
QByteArray ledgerDocument(const QString &deviceId, const QJsonArray &entries,
                          const QJsonArray &clocks, const QJsonArray &tombstones,
                          const QJsonArray &conflicts)
{
    QByteArray out;
    out += QByteArrayLiteral("{\n    \"version\": 1,\n    \"device_local_id\": ");
    out += jsonValue(deviceId);
    out += QByteArrayLiteral(",\n    \"entries\": ");
    out += jsonValue(entries);
    out += QByteArrayLiteral(",\n    \"clocks\": ");
    out += jsonValue(clocks);
    out += QByteArrayLiteral(",\n    \"tombstones\": ");
    out += jsonValue(tombstones);
    out += QByteArrayLiteral(",\n    \"conflicts\": ");
    out += jsonValue(conflicts);
    out += QByteArrayLiteral("\n}\n");
    return out;
}

QString extFor(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral(".m4a");
    if (kind == QLatin1String("video"))
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

int indexOfId(const QVector<CaptureRecord> &entries, const QString &id)
{
    for (int i = 0; i < entries.size(); ++i) {
        if (entries.at(i).id == id)
            return i;
    }
    return -1;
}

int indexOfRemote(const QVector<CaptureRecord> &entries, const QString &remoteId)
{
    if (remoteId.isEmpty())
        return -1;
    for (int i = 0; i < entries.size(); ++i) {
        if (entries.at(i).remoteId == remoteId)
            return i;
    }
    return -1;
}

bool arrayOrAbsent(const QJsonObject &body, const QString &key)
{
    return !body.contains(key) || body.value(key).isArray();
}

} // namespace

QStringList captureWireAllowList()
{
    return {
        QStringLiteral("id"),
        QStringLiteral("kind"),
        QStringLiteral("source"),
        QStringLiteral("import_filename"),
        QStringLiteral("import_captured_at"),
        QStringLiteral("import_device"),
        QStringLiteral("path"),
        QStringLiteral("poster"),
        QStringLiteral("duration_ms"),
        QStringLiteral("sha256"),
        QStringLiteral("bytes"),
        QStringLiteral("mime"),
        QStringLiteral("wall_at"),
        QStringLiteral("ship_at"),
        QStringLiteral("port_at"),
        QStringLiteral("day_date"),
        QStringLiteral("day_id"),
        QStringLiteral("occasion_id"),
        QStringLiteral("coords"),
        QStringLiteral("fix_accuracy_m"),
        QStringLiteral("place_name"),
        QStringLiteral("pixels_upright"),
        QStringLiteral("hold_baked"),
        QStringLiteral("hold_degrees"),
        QStringLiteral("ship_offset_min"),
        QStringLiteral("clock_confidence"),
        QStringLiteral("offset_source"),
        QStringLiteral("device_local_id"),
        QStringLiteral("scope_kind"),
        QStringLiteral("scope_id"),
        QStringLiteral("caption"),
        QStringLiteral("transcript"),
        QStringLiteral("import_route"),
        QStringLiteral("review_state"),
        QStringLiteral("trash_after"),
        QStringLiteral("backup"),
        QStringLiteral("remote_id"),
    };
}

std::optional<QJsonValue> captureWireField(const CaptureRecord &row, const QString &name)
{
    if (name == QLatin1String("id"))
        return row.id;
    if (name == QLatin1String("kind"))
        return row.kind;
    if (name == QLatin1String("source"))
        return row.source;
    if (name == QLatin1String("import_filename"))
        return row.importFilename;
    if (name == QLatin1String("import_captured_at"))
        return row.importCapturedAt;
    if (name == QLatin1String("import_device"))
        return row.importDevice;
    if (name == QLatin1String("path"))
        return row.path;
    if (name == QLatin1String("poster"))
        return row.poster;
    if (name == QLatin1String("duration_ms"))
        return row.durationMs;
    if (name == QLatin1String("sha256"))
        return row.sha256;
    if (name == QLatin1String("bytes"))
        return row.bytes;
    if (name == QLatin1String("mime"))
        return row.mime;
    if (name == QLatin1String("wall_at"))
        return row.wallAt;
    if (name == QLatin1String("ship_at"))
        return row.shipAt;
    if (name == QLatin1String("port_at"))
        return row.portAt;
    if (name == QLatin1String("day_date"))
        return row.dayDate;
    if (name == QLatin1String("day_id"))
        return row.dayId;
    if (name == QLatin1String("occasion_id"))
        return row.occasionId;
    if (name == QLatin1String("coords")) {
        // Null when the row has no fix, the same shape the ledger writes, so
        // the receiving side reads one spelling of "no coords".
        if (!row.coords.has_value())
            return QJsonValue(QJsonValue::Null);
        QJsonObject coords;
        coords.insert(QStringLiteral("lat"), row.coords->lat);
        coords.insert(QStringLiteral("lon"), row.coords->lon);
        return coords;
    }
    if (name == QLatin1String("fix_accuracy_m"))
        return row.fixAccuracyM;
    if (name == QLatin1String("place_name"))
        return row.placeName;
    if (name == QLatin1String("pixels_upright"))
        return row.pixelsUpright;
    if (name == QLatin1String("hold_baked"))
        return row.holdBaked;
    if (name == QLatin1String("hold_degrees"))
        return row.holdDegrees;
    if (name == QLatin1String("ship_offset_min")) {
        // Undefined, not null: an absent offset must read as absent on the
        // far side, and `recordFromJson` reads any present key as an int,
        // which would turn an unset offset into a real zero.
        if (row.shipOffsetMin.has_value())
            return *row.shipOffsetMin;
        return QJsonValue(QJsonValue::Undefined);
    }
    if (name == QLatin1String("clock_confidence"))
        return row.clockConfidence;
    if (name == QLatin1String("offset_source"))
        return row.offsetSource;
    if (name == QLatin1String("device_local_id"))
        return row.deviceLocalId;
    if (name == QLatin1String("scope_kind"))
        return row.scopeKind;
    if (name == QLatin1String("scope_id"))
        return row.scopeId;
    if (name == QLatin1String("caption"))
        return row.caption;
    if (name == QLatin1String("transcript"))
        return row.transcript;
    if (name == QLatin1String("import_route"))
        return row.importRoute;
    if (name == QLatin1String("review_state"))
        return row.reviewState;
    if (name == QLatin1String("trash_after"))
        return row.trashAfter;
    if (name == QLatin1String("backup"))
        return row.backup;
    if (name == QLatin1String("remote_id"))
        return row.remoteId;
    // Fail closed. `screen`, `screen_state`, `screened`, a `screens[]` array
    // and any name this build has never heard of all land here: nothing is
    // emitted for them, and the document below refuses outright rather than
    // carry a hole or pass the field through.
    return std::nullopt;
}

std::optional<QJsonObject> captureWireJson(const CaptureRecord &row)
{
    QJsonObject json;
    for (const QString &name : captureWireAllowList()) {
        const std::optional<QJsonValue> value = captureWireField(row, name);
        if (!value.has_value())
            return std::nullopt;
        if (value->isUndefined())
            continue;
        json.insert(name, *value);
    }
    return json;
}



FileCaptureIndex::FileCaptureIndex(const QString &root, IPlatformServices &platform)
    : m_root(root)
    , m_platform(platform)
{
}

void FileCaptureIndex::setNowForTest(const QDateTime &now)
{
    m_nowOverride = now;
}

QString FileCaptureIndex::indexPath() const
{
    return QDir(m_root).filePath(QStringLiteral("index.json"));
}

QDateTime FileCaptureIndex::now() const
{
    return m_nowOverride.isValid() ? m_nowOverride : QDateTime::currentDateTimeUtc();
}

QString FileCaptureIndex::mediaAbsolute(const QString &relative) const
{
    return QDir(m_root).filePath(relative);
}

bool FileCaptureIndex::save() const
{
    if (m_root.isEmpty())
        return false;
    QJsonArray entries;
    for (const CaptureRecord &row : m_entries)
        entries.append(recordToJson(row));
    QJsonArray clocks;
    for (const QJsonObject &clock : m_clocks)
        clocks.append(clock);
    QJsonArray tombstones;
    for (const QJsonObject &row : m_tombstones)
        tombstones.append(row);
    QJsonArray conflicts;
    for (const QJsonObject &row : m_conflicts)
        conflicts.append(row);
    return JsonFileStore::writeBytes(
        indexPath(), ledgerDocument(m_platform.deviceId(), entries, clocks, tombstones,
                                    conflicts));
}

void FileCaptureIndex::recoverUnmatched() const
{
    QDir root(m_root);
    if (!root.exists())
        return;
    const QFileInfoList days = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &day : days) {
        const QString dateName = day.fileName();
        QDir dir(day.absoluteFilePath());
        const QFileInfoList files = dir.entryInfoList(QDir::Files);
        for (const QFileInfo &file : files) {
            const QString name = file.fileName();
            if (name.endsWith(QStringLiteral(".poster.jpg"), Qt::CaseInsensitive))
                continue;
            const QString rel = dateName + QLatin1Char('/') + name;
            const QString stem = file.completeBaseName();
            bool matched = false;
            for (const CaptureRecord &row : m_entries) {
                if (row.path == rel || row.id == stem) {
                    matched = true;
                    break;
                }
            }
            for (const QJsonObject &stone : m_tombstones) {
                if (stone.value(QStringLiteral("id")).toString() == stem)
                    matched = true;
            }
            if (matched)
                continue;
            const QString ext = file.suffix().toLower();
            QString kind;
            QString mime;
            if (ext == QLatin1String("jpg")) {
                kind = QStringLiteral("photo");
                mime = QStringLiteral("image/jpeg");
            } else if (ext == QLatin1String("m4a")) {
                kind = QStringLiteral("voice");
                mime = QStringLiteral("audio/mp4");
            } else if (ext == QLatin1String("mp4")) {
                kind = QStringLiteral("video");
                mime = QStringLiteral("video/mp4");
            } else {
                continue;
            }
            CaptureRecord row;
            const QUuid parsed = QUuid::fromString(stem);
            row.id = parsed.isNull() ? newId() : stem;
            row.kind = kind;
            row.mime = mime;
            row.source = kAppCapture;
            row.path = rel;
            row.scopeKind = kPersonal;
            row.backup = kLocalOnly;
            row.reviewState = kKept;
            row.offsetSource = kUnknown;
            row.clockConfidence = 0;
            row.deviceLocalId = m_platform.deviceId();
            row.dayDate = dateName;
            row.bytes = file.size();
            if (kind == QLatin1String("video")) {
                const QString posterName = stem + QStringLiteral(".poster.jpg");
                if (QFileInfo::exists(dir.filePath(posterName)))
                    row.poster = dateName + QLatin1Char('/') + posterName;
            }
            m_entries.append(row);
        }
    }
}

void FileCaptureIndex::ensureLoaded() const
{
    if (m_loaded)
        return;
    m_loaded = true;
    if (m_root.isEmpty())
        return;

    const QString path = indexPath();
    if (!QFileInfo::exists(path)
        && !QFileInfo::exists(JsonFileStore::tempPathFor(path))) {
        recoverUnmatched();
        if (!m_entries.isEmpty())
            save();
        return;
    }

    QJsonObject body;
    if (!JsonFileStore::read(path, &body)) {
        qWarning("index_corrupt");
        m_blocked = true;
        return;
    }
    if (body.value(kVersion).toInt() != 1) {
        m_blocked = true;
        return;
    }
    if (!arrayOrAbsent(body, kEntries) || !arrayOrAbsent(body, kClocks)
        || !arrayOrAbsent(body, kTombstones) || !arrayOrAbsent(body, kConflicts)) {
        qWarning("index_corrupt");
        m_blocked = true;
        return;
    }
    for (const QJsonValue &value : body.value(kEntries).toArray()) {
        if (value.isObject())
            m_entries.append(recordFromJson(value.toObject()));
    }
    for (const QJsonValue &value : body.value(kClocks).toArray()) {
        if (value.isObject())
            m_clocks.append(value.toObject());
    }
    for (const QJsonValue &value : body.value(kTombstones).toArray()) {
        if (value.isObject())
            m_tombstones.append(value.toObject());
    }
    for (const QJsonValue &value : body.value(kConflicts).toArray()) {
        if (value.isObject())
            m_conflicts.append(value.toObject());
    }
    const int before = m_entries.size();
    recoverUnmatched();
    if (m_entries.size() != before)
        save();
}

bool FileCaptureIndex::append(const CaptureRecord &row)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    CaptureRecord stored = row;
    if (stored.id.isEmpty())
        stored.id = newId();
    stored.deviceLocalId = m_platform.deviceId();
    stored.scopeKind = kPersonal;
    stored.backup = kLocalOnly;
    if (stored.reviewState.isEmpty())
        stored.reviewState = kKept;
    m_entries.append(stored);
    return save();
}

bool FileCaptureIndex::appendClock(const ClockObservation &obs)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    ClockObservation stored = obs;
    if (stored.id.isEmpty())
        stored.id = newId();
    if (stored.deviceLocalId.isEmpty())
        stored.deviceLocalId = m_platform.deviceId();
    m_clocks.append(clockToJson(stored, m_platform.deviceId()));
    return save();
}

bool FileCaptureIndex::commitFile(CaptureRecord row,
                                  const QByteArray &bytes,
                                  const QByteArray &poster,
                                  const QString &srcPath,
                                  const ClockObservation &clock)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty()) {
        qWarning("commitFile refused: index blocked or root empty");
        return false;
    }
    if (bytes.isEmpty() && srcPath.isEmpty()) {
        qWarning("commitFile refused: empty payload");
        return false;
    }

    CaptureRecord stored = row;
    if (stored.id.isEmpty())
        stored.id = newId();
    stored.deviceLocalId = m_platform.deviceId();
    stored.scopeKind = kPersonal;
    stored.backup = kLocalOnly;
    if (stored.reviewState.isEmpty())
        stored.reviewState = kKept;
    stored.pixelsUpright = true;
    stored.holdBaked = true;

    const QString mediaAbs = mediaAbsolute(stored.path);
    QString posterAbs;
    if (!poster.isEmpty() && !stored.poster.isEmpty()) {
        posterAbs = mediaAbsolute(stored.poster);
        if (!JsonFileStore::writeBytes(posterAbs, poster)) {
            qWarning("commitFile failed: poster write %s", qPrintable(posterAbs));
            return false;
        }
    }

    bool placed = false;
    if (!srcPath.isEmpty()) {
        const QString parent = QFileInfo(mediaAbs).absolutePath();
        if (!QDir(parent).exists() && !QDir().mkpath(parent)) {
            qWarning("commitFile failed: media dir %s", qPrintable(parent));
            if (!posterAbs.isEmpty())
                QFile::remove(posterAbs);
            return false;
        }
        placed = relocateFile(srcPath, mediaAbs);
    } else {
        placed = JsonFileStore::writeBytes(mediaAbs, bytes);
    }
    if (!placed) {
        qWarning("commitFile failed: media write %s", qPrintable(mediaAbs));
        if (!posterAbs.isEmpty())
            QFile::remove(posterAbs);
        return false;
    }

    ClockObservation storedClock = clock;
    if (storedClock.id.isEmpty())
        storedClock.id = newId();
    if (storedClock.deviceLocalId.isEmpty())
        storedClock.deviceLocalId = m_platform.deviceId();
    if (storedClock.entryId.isEmpty())
        storedClock.entryId = stored.id;

    m_entries.append(stored);
    m_clocks.append(clockToJson(storedClock, m_platform.deviceId()));
    if (save())
        return true;
    m_entries.removeLast();
    m_clocks.removeLast();
    if (!srcPath.isEmpty())
        relocateFile(mediaAbs, srcPath);
    else
        QFile::remove(mediaAbs);
    if (!posterAbs.isEmpty())
        QFile::remove(posterAbs);
    qWarning("commitFile rollback %s", qPrintable(mediaAbs));
    return false;
}

QVector<ClockObservation> FileCaptureIndex::listClocks() const
{
    ensureLoaded();
    QVector<ClockObservation> out;
    out.reserve(m_clocks.size());
    for (const QJsonObject &json : m_clocks)
        out.append(clockFromJson(json));
    return out;
}

QVector<CaptureRecord> FileCaptureIndex::listVisible() const
{
    ensureLoaded();
    QVector<CaptureRecord> out;
    for (const CaptureRecord &row : m_entries) {
        if (row.reviewState != kTrash)
            out.append(row);
    }
    return out;
}

QVector<CaptureRecord> FileCaptureIndex::listTrash() const
{
    ensureLoaded();
    QVector<CaptureRecord> out;
    for (const CaptureRecord &row : m_entries) {
        if (row.reviewState == kTrash)
            out.append(row);
    }
    return out;
}

CaptureRecord FileCaptureIndex::get(const QString &id) const
{
    ensureLoaded();
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return {};
    return m_entries.at(at);
}

int FileCaptureIndex::repairSidewaysLandscapes()
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return 0;
    int turned = 0;
    bool dirty = false;
    for (CaptureRecord &row : m_entries) {
        if (row.holdBaked || row.kind != QLatin1String("photo") || row.path.isEmpty())
            continue;
        if (row.source != kAppCapture) {
            row.pixelsUpright = true;
            row.holdBaked = true;
            dirty = true;
            continue;
        }
        const QString abs = mediaAbsolute(row.path);
        QImage image(abs);
        if (image.isNull())
            continue;
        // Display 0 (portrait hold) adds nothing, so an upright portrait is
        // already taller than wide. A sideways landscape hold is the same
        // shape, and the ledger does not record which. Turning on height
        // rotates upright portraits. Only a wide unmarked file is rewritten.
        const bool wide = image.width() > image.height();
        if (wide && !row.pixelsUpright) {
            image = image.transformed(QTransform().rotate(270));
            QByteArray jpeg;
            QBuffer buf(&jpeg);
            if (!buf.open(QIODevice::WriteOnly))
                continue;
            QImageWriter writer(&buf, "jpeg");
            writer.setQuality(92);
            if (!writer.write(image))
                continue;
            buf.close();
            if (!JsonFileStore::writeBytes(abs, jpeg))
                continue;
            row.bytes = jpeg.size();
            row.sha256 = sha256Hex(jpeg);
            ++turned;
        }
        row.pixelsUpright = true;
        row.holdBaked = true;
        dirty = true;
    }
    if (dirty)
        save();
    return turned;
}

int FileCaptureIndex::fillEmptyPlaces(double lat, double lon, const QString &place)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return 0;
    const QString named = place.trimmed();
    int filled = 0;
    for (CaptureRecord &row : m_entries) {
        if (row.coords.has_value())
            continue;
        if (row.kind != QLatin1String("photo") && row.kind != QLatin1String("video"))
            continue;
        CaptureCoords coords;
        coords.lat = lat;
        coords.lon = lon;
        row.coords = coords;
        if (row.placeName.trimmed().isEmpty())
            row.placeName = named;
        ++filled;
    }
    if (filled > 0)
        save();
    return filled;
}

bool FileCaptureIndex::setCaption(const QString &id, const QString &text)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    const QString trimmed = text.trimmed();
    if (trimmed.size() > 500)
        return false;
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return false;
    m_entries[at].caption = trimmed;
    return save();
}

int CaptureIndex::setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts)
{
    int written = 0;
    for (const QPair<QString, ScreenVerdict> &pair : verdicts) {
        if (setScreenVerdict(pair.first, pair.second))
            ++written;
    }
    return written;
}

int CaptureIndex::setBackupStates(const QVector<QPair<QString, QString>> &states)
{
    int written = 0;
    for (const QPair<QString, QString> &pair : states) {
        if (setBackupState(pair.first, pair.second))
            ++written;
    }
    return written;
}

bool FileCaptureIndex::setScreenVerdict(const QString &id, const ScreenVerdict &verdict)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return false;
    applyVerdict(m_entries[at], verdict);
    return save();
}

int FileCaptureIndex::setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return 0;
    int written = 0;
    for (const QPair<QString, ScreenVerdict> &pair : verdicts) {
        const int at = indexOfId(m_entries, pair.first);
        if (at < 0)
            continue;
        applyVerdict(m_entries[at], pair.second);
        ++written;
    }
    // One write for the whole pass, and none at all when the pass changed
    // nothing. A failed save is no rows written: the file on disk is what a
    // later run reads back, so reporting a count the disk does not carry would
    // be the same lie the verdict key exists to prevent.
    if (written < 1)
        return 0;
    return save() ? written : 0;
}

bool FileCaptureIndex::setBackupState(const QString &id, const QString &state)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return false;
    // Copy, save, restore: a refused save leaves the row local_only in memory
    // and on disk, exactly as it was before the pass.
    const QVector<CaptureRecord> before = m_entries;
    m_entries[at].backup = state;
    if (save())
        return true;
    m_entries = before;
    return false;
}

int FileCaptureIndex::setBackupStates(const QVector<QPair<QString, QString>> &states)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return 0;
    const QVector<CaptureRecord> before = m_entries;
    int written = 0;
    for (const QPair<QString, QString> &pair : states) {
        const int at = indexOfId(m_entries, pair.first);
        if (at < 0)
            continue;
        m_entries[at].backup = pair.second;
        ++written;
    }
    // One write for the whole pass, and none at all when the pass changed
    // nothing. A failed save restores every row: the file on disk is what a
    // later run reads back, so claiming a count the disk does not carry would
    // be the same lie the backup key exists to prevent.
    if (written < 1)
        return 0;
    if (save())
        return written;
    m_entries = before;
    return 0;
}

bool FileCaptureIndex::setTranscript(const QString &id, const QString &text)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return false;
    m_entries[at].transcript = text.trimmed();
    return save();
}

bool FileCaptureIndex::confirmTrash(const QString &id)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return false;
    m_entries[at].reviewState = kTrash;
    m_entries[at].trashAfter = now().addDays(7).toString(Qt::ISODate);
    return save();
}

bool FileCaptureIndex::restore(const QString &id)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    const int at = indexOfId(m_entries, id);
    if (at < 0)
        return false;
    if (m_entries.at(at).reviewState != kTrash)
        return false;
    m_entries[at].reviewState = kKept;
    m_entries[at].trashAfter.clear();
    return save();
}

int FileCaptureIndex::purgeExpired()
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return 0;
    const QDateTime t = now();
    int removed = 0;
    for (int i = m_entries.size() - 1; i >= 0; --i) {
        if (m_entries.at(i).reviewState != kTrash)
            continue;
        const QDateTime after =
            QDateTime::fromString(m_entries.at(i).trashAfter, Qt::ISODate);
        if (!after.isValid() || after > t)
            continue;
        QFile::remove(mediaAbsolute(m_entries.at(i).path));
        QFile::remove(mediaAbsolute(m_entries.at(i).poster));
        QJsonObject stone;
        stone.insert(QStringLiteral("id"), m_entries.at(i).id);
        stone.insert(QStringLiteral("remote_id"), m_entries.at(i).remoteId);
        stone.insert(QStringLiteral("deleted_at"), t.toString(Qt::ISODate));
        stone.insert(QStringLiteral("device_local_id"), m_entries.at(i).deviceLocalId);
        m_tombstones.append(stone);
        m_entries.removeAt(i);
        ++removed;
    }
    if (removed > 0)
        save();
    return removed;
}

bool FileCaptureIndex::canPromote(const QString &id) const
{
    const CaptureRecord row = get(id);
    if (row.id.isEmpty())
        return false;
    return row.screenState == QLatin1String("screened");
}

bool FileCaptureIndex::ingestRemote(const CaptureRecord &row, const QByteArray &bytes)
{
    ensureLoaded();
    if (m_blocked || m_root.isEmpty())
        return false;
    if (bytes.isEmpty())
        return false;
    if (row.remoteId.isEmpty())
        return false;
    if (!m_authedUserId.isEmpty() && row.createdBy != m_authedUserId)
        return false;

    auto tombstoned = [&](const QString &id, const QString &remoteId) {
        for (const QJsonObject &stone : m_tombstones) {
            if ((!id.isEmpty() && stone.value(QStringLiteral("id")).toString() == id)
                || (!remoteId.isEmpty()
                    && stone.value(QStringLiteral("remote_id")).toString() == remoteId
                    && !remoteId.isEmpty()))
                return true;
        }
        return false;
    };
    if (tombstoned(row.id, row.remoteId))
        return false;

    const int at = indexOfRemote(m_entries, row.remoteId);
    if (at < 0)
        return false;
    if (m_entries.at(at).reviewState == kTrash)
        return false;

    CaptureRecord stored = row;
    stored.screened = false;
    stored.screenState.clear();
    // Brief 19 K10. A screening label is a derived artifact of the device that
    // made it. Whatever a remote row claims, this device has screened nothing.
    stored.screen.reset();
    stored.backup = kLocalOnly;
    stored.scopeKind = kPersonal;
    stored.id = m_entries.at(at).id;
    const QString localCaption = m_entries.at(at).caption;
    const QString remoteCaption = stored.caption.trimmed();
    if (!localCaption.isEmpty() && remoteCaption.isEmpty()) {
        stored.caption = localCaption;
    } else if (!localCaption.isEmpty() && !remoteCaption.isEmpty()
               && localCaption != remoteCaption) {
        stored.caption = localCaption;
        QJsonObject versions;
        QJsonArray both;
        QJsonObject local;
        local.insert(QStringLiteral("origin"), QStringLiteral("local"));
        local.insert(QStringLiteral("text"), localCaption);
        QJsonObject remote;
        remote.insert(QStringLiteral("origin"), QStringLiteral("remote"));
        remote.insert(QStringLiteral("text"), remoteCaption);
        both.append(local);
        both.append(remote);
        QJsonObject conflict;
        conflict.insert(QStringLiteral("entity_ref"), stored.id);
        conflict.insert(QStringLiteral("field"), QStringLiteral("caption"));
        conflict.insert(QStringLiteral("versions"), both);
        m_conflicts.append(conflict);
    }

    if (stored.reviewState.isEmpty())
        stored.reviewState = kKept;
    if (stored.deviceLocalId.isEmpty())
        stored.deviceLocalId = m_platform.deviceId();

    QString folder = stored.dayDate;
    if (folder.isEmpty()) {
        const QDateTime wall = QDateTime::fromString(stored.wallAt, Qt::ISODate);
        if (wall.isValid())
            folder = wall.date().toString(Qt::ISODate);
        else
            folder = now().date().toString(Qt::ISODate);
    }
    stored.path = folder + QLatin1Char('/') + stored.id + extFor(stored.kind);

    if (!JsonFileStore::writeBytes(mediaAbsolute(stored.path), bytes))
        return false;
    stored.bytes = bytes.size();
    m_entries[at] = stored;
    return save();
}

QString FileCaptureIndex::mediaRoot() const
{
    return m_root;
}

bool FileCaptureIndex::isProtected(const QString &) const
{
    return false;
}

QVector<QJsonObject> FileCaptureIndex::tombstones() const
{
    ensureLoaded();
    return m_tombstones;
}

QVector<QJsonObject> FileCaptureIndex::conflicts() const
{
    ensureLoaded();
    return m_conflicts;
}

void FileCaptureIndex::setAuthedUserId(const QString &userId)
{
    m_authedUserId = userId;
}
