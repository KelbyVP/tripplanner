#include "CaptureIndex.h"

#include "IPlatformServices.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>

namespace {

const QString kIndexName = QStringLiteral("index.json");
const QString kTmpName = QStringLiteral("index.json.tmp");
const QRegularExpression kDayFolder(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));

QString hexSha(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString dtOut(const QDateTime &dt)
{
    return dt.isValid() ? dt.toString(Qt::ISODate) : QString();
}

QDateTime dtIn(const QJsonValue &value)
{
    const QString text = value.toString();
    if (text.isEmpty())
        return {};
    return QDateTime::fromString(text, Qt::ISODate);
}

QString mimeForKind(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral("audio/mp4");
    if (kind == QLatin1String("video"))
        return QStringLiteral("video/mp4");
    return QStringLiteral("image/jpeg");
}

QString extForKind(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral(".m4a");
    if (kind == QLatin1String("video"))
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

QString kindForSuffix(const QString &suffix)
{
    if (suffix == QLatin1String("m4a"))
        return QStringLiteral("voice");
    if (suffix == QLatin1String("mp4"))
        return QStringLiteral("video");
    if (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg")
        || suffix == QLatin1String("png") || suffix == QLatin1String("webp")
        || suffix == QLatin1String("heic"))
        return QStringLiteral("photo");
    return {};
}

QJsonObject recordToJson(const CaptureRecord &row)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), row.id);
    o.insert(QStringLiteral("kind"), row.kind);
    o.insert(QStringLiteral("source"), row.source);
    o.insert(QStringLiteral("import_filename"), row.importFilename);
    o.insert(QStringLiteral("import_captured_at"), row.importCapturedAt);
    o.insert(QStringLiteral("import_device"), row.importDevice);
    o.insert(QStringLiteral("path"), row.path);
    o.insert(QStringLiteral("poster"), row.poster);
    o.insert(QStringLiteral("duration_ms"), static_cast<int>(row.durationMs));
    o.insert(QStringLiteral("sha256"), row.sha256);
    o.insert(QStringLiteral("bytes"), static_cast<double>(row.bytes));
    o.insert(QStringLiteral("mime"), row.mime);
    o.insert(QStringLiteral("wall_at"), dtOut(row.wallAt));
    o.insert(QStringLiteral("ship_at"), dtOut(row.shipAt));
    o.insert(QStringLiteral("port_at"), row.portAt);
    o.insert(QStringLiteral("day_date"), row.dayDate);
    o.insert(QStringLiteral("day_id"), row.dayId);
    o.insert(QStringLiteral("occasion_id"), row.occasionId);
    if (row.hasCoords) {
        QJsonObject coords;
        coords.insert(QStringLiteral("lat"), row.lat);
        coords.insert(QStringLiteral("lon"), row.lon);
        o.insert(QStringLiteral("coords"), coords);
    } else {
        o.insert(QStringLiteral("coords"), QJsonValue::Null);
    }
    o.insert(QStringLiteral("fix_accuracy_m"), row.fixAccuracyM);
    o.insert(QStringLiteral("place_name"), row.placeName);
    o.insert(QStringLiteral("ship_offset_min"), row.shipOffsetMin);
    o.insert(QStringLiteral("clock_confidence"), row.clockConfidence);
    o.insert(QStringLiteral("offset_source"), row.offsetSource);
    o.insert(QStringLiteral("device_local_id"), row.deviceLocalId);
    o.insert(QStringLiteral("scope_kind"), row.scopeKind);
    o.insert(QStringLiteral("scope_id"), row.scopeId);
    o.insert(QStringLiteral("caption"), row.caption);
    o.insert(QStringLiteral("transcript"), row.transcript);
    o.insert(QStringLiteral("screened"), row.screened);
    o.insert(QStringLiteral("screen_state"), row.screenState);
    o.insert(QStringLiteral("import_route"), row.importRoute);
    o.insert(QStringLiteral("generation_added"), static_cast<double>(row.generationAdded));
    o.insert(QStringLiteral("folder_root"), row.folderRoot);
    o.insert(QStringLiteral("review_state"), row.reviewState);
    o.insert(QStringLiteral("trash_after"), dtOut(row.trashAfter));
    o.insert(QStringLiteral("backup"), row.backup);
    o.insert(QStringLiteral("remote_id"), row.remoteId);
    return o;
}

CaptureRecord recordFromJson(const QJsonObject &o)
{
    CaptureRecord row;
    row.id = o.value(QStringLiteral("id")).toString();
    row.kind = o.value(QStringLiteral("kind")).toString();
    row.source = o.value(QStringLiteral("source")).toString();
    if (row.source.isEmpty())
        row.source = QStringLiteral("app_capture");
    row.importFilename = o.value(QStringLiteral("import_filename")).toString();
    row.importCapturedAt = o.value(QStringLiteral("import_captured_at")).toString();
    row.importDevice = o.value(QStringLiteral("import_device")).toString();
    row.path = o.value(QStringLiteral("path")).toString();
    row.poster = o.value(QStringLiteral("poster")).toString();
    row.durationMs = static_cast<qint64>(o.value(QStringLiteral("duration_ms")).toDouble());
    row.sha256 = o.value(QStringLiteral("sha256")).toString();
    row.bytes = static_cast<qint64>(o.value(QStringLiteral("bytes")).toDouble());
    row.mime = o.value(QStringLiteral("mime")).toString();
    row.wallAt = dtIn(o.value(QStringLiteral("wall_at")));
    row.shipAt = dtIn(o.value(QStringLiteral("ship_at")));
    row.portAt = o.value(QStringLiteral("port_at")).toString();
    row.dayDate = o.value(QStringLiteral("day_date")).toString();
    row.dayId = o.value(QStringLiteral("day_id")).toString();
    row.occasionId = o.value(QStringLiteral("occasion_id")).toString();
    const QJsonValue coords = o.value(QStringLiteral("coords"));
    if (coords.isObject()) {
        row.hasCoords = true;
        row.lat = coords.toObject().value(QStringLiteral("lat")).toDouble();
        row.lon = coords.toObject().value(QStringLiteral("lon")).toDouble();
    }
    row.fixAccuracyM = o.value(QStringLiteral("fix_accuracy_m")).toDouble();
    row.placeName = o.value(QStringLiteral("place_name")).toString();
    row.shipOffsetMin = o.value(QStringLiteral("ship_offset_min")).toInt();
    row.clockConfidence = o.value(QStringLiteral("clock_confidence")).toDouble();
    row.offsetSource = o.value(QStringLiteral("offset_source")).toString();
    row.deviceLocalId = o.value(QStringLiteral("device_local_id")).toString();
    row.scopeKind = o.value(QStringLiteral("scope_kind")).toString();
    row.scopeId = o.value(QStringLiteral("scope_id")).toString();
    row.caption = o.value(QStringLiteral("caption")).toString();
    row.transcript = o.value(QStringLiteral("transcript")).toString();
    row.screened = o.value(QStringLiteral("screened")).toBool();
    row.screenState = o.value(QStringLiteral("screen_state")).toString();
    if (row.screenState.isEmpty())
        row.screenState = QStringLiteral("unscreened");
    row.importRoute = o.value(QStringLiteral("import_route")).toString();
    row.generationAdded = static_cast<qint64>(o.value(QStringLiteral("generation_added")).toDouble());
    row.folderRoot = o.value(QStringLiteral("folder_root")).toString();
    row.reviewState = o.value(QStringLiteral("review_state")).toString();
    if (row.reviewState.isEmpty())
        row.reviewState = QStringLiteral("kept");
    row.trashAfter = dtIn(o.value(QStringLiteral("trash_after")));
    row.backup = o.value(QStringLiteral("backup")).toString();
    row.remoteId = o.value(QStringLiteral("remote_id")).toString();
    return row;
}

QJsonObject anchorToJson(const ClockAnchor &anchor)
{
    QJsonObject o;
    o.insert(QStringLiteral("row_kind"), QStringLiteral("anchor"));
    o.insert(QStringLiteral("id"), anchor.id);
    o.insert(QStringLiteral("boot_id"), anchor.bootId);
    o.insert(QStringLiteral("mono_ms"), static_cast<double>(anchor.monoMs));
    o.insert(QStringLiteral("wall_ms"), static_cast<double>(anchor.wallMs));
    o.insert(QStringLiteral("trusted_ms"), static_cast<double>(anchor.trustedMs));
    o.insert(QStringLiteral("trusted_source"), anchor.trustedSource);
    o.insert(QStringLiteral("uncertainty_ms"), static_cast<double>(anchor.uncertaintyMs));
    o.insert(QStringLiteral("tz_offset_min"), anchor.tzOffsetMin);
    if (anchor.hasShipOffset)
        o.insert(QStringLiteral("ship_offset_min"), anchor.shipOffsetMin);
    return o;
}

ClockAnchor anchorFromJson(const QJsonObject &o)
{
    ClockAnchor a;
    a.id = o.value(QStringLiteral("id")).toString();
    a.bootId = o.value(QStringLiteral("boot_id")).toString();
    a.monoMs = static_cast<qint64>(o.value(QStringLiteral("mono_ms")).toDouble());
    a.wallMs = static_cast<qint64>(o.value(QStringLiteral("wall_ms")).toDouble());
    a.trustedMs = static_cast<qint64>(o.value(QStringLiteral("trusted_ms")).toDouble());
    a.trustedSource = o.value(QStringLiteral("trusted_source")).toString();
    a.uncertaintyMs = static_cast<qint64>(o.value(QStringLiteral("uncertainty_ms")).toDouble());
    a.tzOffsetMin = o.value(QStringLiteral("tz_offset_min")).toInt();
    if (o.contains(QStringLiteral("ship_offset_min"))) {
        a.hasShipOffset = true;
        a.shipOffsetMin = o.value(QStringLiteral("ship_offset_min")).toInt();
    }
    return a;
}

QJsonObject clockToJson(const ClockObservation &obs)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), obs.id);
    o.insert(QStringLiteral("entry_id"), obs.entryId);
    o.insert(QStringLiteral("device_local_id"), obs.deviceLocalId);
    o.insert(QStringLiteral("segment_id"), obs.segmentId);
    o.insert(QStringLiteral("day_date"), obs.dayDate);
    o.insert(QStringLiteral("detected_offset_min"), obs.detectedOffsetMin);
    o.insert(QStringLiteral("confidence"), obs.confidence);
    o.insert(QStringLiteral("source"), obs.source);
    o.insert(QStringLiteral("observed_at"), dtOut(obs.observedAt));
    return o;
}

ClockObservation clockFromJson(const QJsonObject &o)
{
    ClockObservation obs;
    obs.id = o.value(QStringLiteral("id")).toString();
    obs.entryId = o.value(QStringLiteral("entry_id")).toString();
    obs.deviceLocalId = o.value(QStringLiteral("device_local_id")).toString();
    obs.segmentId = o.value(QStringLiteral("segment_id")).toString();
    obs.dayDate = o.value(QStringLiteral("day_date")).toString();
    obs.detectedOffsetMin = o.value(QStringLiteral("detected_offset_min")).toInt();
    obs.confidence = o.value(QStringLiteral("confidence")).toDouble();
    obs.source = o.value(QStringLiteral("source")).toString();
    obs.observedAt = dtIn(o.value(QStringLiteral("observed_at")));
    return obs;
}

bool isIndexedPath(const QVector<CaptureRecord> &entries, const QString &rel)
{
    for (const CaptureRecord &row : entries) {
        if (QDir::fromNativeSeparators(row.path) == rel)
            return true;
    }
    return false;
}

bool writeFileFully(const QString &path, const QByteArray &data)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = f.write(data) == data.size() && f.flush();
    f.close();
    if (!ok)
        QFile::remove(path);
    return ok;
}

} // namespace

CaptureIndex::~CaptureIndex() = default;

FileCaptureIndex::FileCaptureIndex(const QString &root, const IPlatformServices &platform)
    : m_root(QDir::cleanPath(QFileInfo(root).absoluteFilePath()))
    , m_deviceId(platform.deviceId())
{
    load();
}

QString FileCaptureIndex::defaultRoot()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("captures"));
}

QString FileCaptureIndex::lastEvent() const
{
    return m_lastEvent;
}

QVector<ClockObservation> FileCaptureIndex::clocks() const
{
    return m_clocks;
}

void FileCaptureIndex::setNow(const QDateTime &now)
{
    m_now = now;
}

bool FileCaptureIndex::append(const CaptureRecord &row)
{
    if (!row.id.isEmpty() && indexOfId(row.id) >= 0)
        return false;
    CaptureRecord copy = row;
    applyWriteDefaults(&copy);
    m_entries.append(copy);
    if (!save()) {
        m_entries.removeLast();
        return false;
    }
    return true;
}

bool FileCaptureIndex::appendClock(const ClockObservation &obs)
{
    ClockObservation copy = obs;
    if (copy.id.isEmpty())
        copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (copy.deviceLocalId.isEmpty())
        copy.deviceLocalId = m_deviceId;
    m_clocks.append(copy);
    if (!save()) {
        m_clocks.removeLast();
        return false;
    }
    return true;
}

QVector<CaptureRecord> FileCaptureIndex::listVisible() const
{
    QVector<CaptureRecord> out;
    for (const CaptureRecord &row : m_entries) {
        if (row.reviewState != QLatin1String("trash"))
            out.append(row);
    }
    return out;
}

QVector<CaptureRecord> FileCaptureIndex::listTrash() const
{
    QVector<CaptureRecord> out;
    for (const CaptureRecord &row : m_entries) {
        if (row.reviewState == QLatin1String("trash"))
            out.append(row);
    }
    return out;
}

CaptureRecord FileCaptureIndex::get(const QString &id) const
{
    const int i = indexOfId(id);
    return i >= 0 ? m_entries.at(i) : CaptureRecord{};
}

bool FileCaptureIndex::setCaption(const QString &id, const QString &text)
{
    const int i = indexOfId(id);
    if (i < 0)
        return false;
    const QString trimmed = text.trimmed();
    if (trimmed.size() > 500)
        return false;
    const QString old = m_entries[i].caption;
    m_entries[i].caption = trimmed;
    if (!save()) {
        m_entries[i].caption = old;
        return false;
    }
    return true;
}

bool FileCaptureIndex::confirmTrash(const QString &id)
{
    const int i = indexOfId(id);
    if (i < 0)
        return false;
    const QString oldState = m_entries[i].reviewState;
    const QDateTime oldAfter = m_entries[i].trashAfter;
    m_entries[i].reviewState = QStringLiteral("trash");
    m_entries[i].trashAfter = now().addDays(7);
    if (!save()) {
        m_entries[i].reviewState = oldState;
        m_entries[i].trashAfter = oldAfter;
        return false;
    }
    return true;
}

bool FileCaptureIndex::restore(const QString &id)
{
    const int i = indexOfId(id);
    if (i < 0)
        return false;
    if (m_entries[i].reviewState != QLatin1String("trash"))
        return false;
    const QDateTime oldAfter = m_entries[i].trashAfter;
    m_entries[i].reviewState = QStringLiteral("kept");
    m_entries[i].trashAfter = QDateTime();
    if (!save()) {
        m_entries[i].reviewState = QStringLiteral("trash");
        m_entries[i].trashAfter = oldAfter;
        return false;
    }
    return true;
}

int FileCaptureIndex::purgeExpired()
{
    const QDateTime t = now();
    const QVector<CaptureRecord> keepEntries = m_entries;
    const QVector<ClockObservation> keepClocks = m_clocks;
    QStringList files;
    int n = 0;
    for (int i = m_entries.size() - 1; i >= 0; --i) {
        const CaptureRecord &row = m_entries.at(i);
        if (row.reviewState != QLatin1String("trash") || !row.trashAfter.isValid()
            || row.trashAfter > t) {
            continue;
        }
        if (!row.path.isEmpty())
            files.append(QDir(m_root).filePath(row.path));
        if (!row.poster.isEmpty())
            files.append(QDir(m_root).filePath(row.poster));
        const QString entryId = row.id;
        m_entries.removeAt(i);
        for (int c = m_clocks.size() - 1; c >= 0; --c) {
            if (m_clocks.at(c).entryId == entryId)
                m_clocks.removeAt(c);
        }
        ++n;
    }
    if (n == 0)
        return 0;
    if (!save()) {
        m_entries = keepEntries;
        m_clocks = keepClocks;
        return 0;
    }
    for (const QString &path : files)
        QFile::remove(path);
    return n;
}

bool FileCaptureIndex::ingestRemote(const CaptureRecord &row, const QByteArray &bytes)
{
    if (bytes.isEmpty())
        return false;
    int i = -1;
    if (!row.remoteId.isEmpty())
        i = indexOfRemote(row.remoteId);
    if (i < 0 && !row.id.isEmpty())
        i = indexOfId(row.id);
    if (i >= 0 && m_entries.at(i).reviewState == QLatin1String("trash"))
        return false;

    CaptureRecord copy = row;
    CaptureRecord previous;
    if (i >= 0) {
        previous = m_entries.at(i);
        const QString localCaption = previous.caption;
        copy.id = previous.id;
        if (!localCaption.isEmpty() && copy.caption.isEmpty())
            copy.caption = localCaption;
        if (copy.deviceLocalId.isEmpty())
            copy.deviceLocalId = previous.deviceLocalId;
    }
    applyWriteDefaults(&copy);
    copy.screened = false;
    copy.screenState = QStringLiteral("unscreened");
    const QString path = writeMediaTemp(copy, bytes);
    if (path.isEmpty())
        return false;
    copy.path = path;
    copy.bytes = bytes.size();
    copy.sha256 = hexSha(bytes);

    if (i >= 0)
        m_entries[i] = copy;
    else
        m_entries.append(copy);
    if (!save()) {
        if (i >= 0)
            m_entries[i] = previous;
        else
            m_entries.removeLast();
        abortMedia(path);
        return false;
    }
    if (!commitMedia(path))
        return false;
    if (i >= 0) {
        if (!previous.path.isEmpty() && previous.path != path)
            removeRel(previous.path);
        if (!previous.poster.isEmpty() && previous.poster != copy.poster)
            removeRel(previous.poster);
    }
    return true;
}

CaptureRecord FileCaptureIndex::findBySha256(const QString &sha256) const
{
    if (sha256.isEmpty())
        return {};
    for (const CaptureRecord &row : m_entries) {
        if (row.sha256.compare(sha256, Qt::CaseInsensitive) == 0)
            return row;
    }
    return {};
}

bool FileCaptureIndex::setTranscript(const QString &id, const QString &text)
{
    const int i = indexOfId(id);
    if (i < 0)
        return false;
    const QString trimmed = text.trimmed();
    const QString old = m_entries[i].transcript;
    m_entries[i].transcript = trimmed;
    if (!save()) {
        m_entries[i].transcript = old;
        return false;
    }
    return true;
}

bool FileCaptureIndex::appendAnchor(const ClockAnchor &anchor)
{
    ClockAnchor copy = anchor;
    if (copy.id.isEmpty())
        copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_anchors.append(copy);
    if (!save()) {
        m_anchors.removeLast();
        return false;
    }
    return true;
}

QVector<ClockAnchor> FileCaptureIndex::anchors() const
{
    return m_anchors;
}

bool FileCaptureIndex::load()
{
    m_lastEvent.clear();
    m_entries.clear();
    m_clocks.clear();
    m_anchors.clear();
    const QString path = QDir(m_root).filePath(kIndexName);
    if (QFile::exists(path)) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            m_lastEvent = QStringLiteral("index_corrupt");
            qWarning() << "index_corrupt";
            recoverUnmatched();
            return false;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) {
            // Last-good file stays on disk; media is never deleted because parse failed.
            m_lastEvent = QStringLiteral("index_corrupt");
            qWarning() << "index_corrupt";
            recoverUnmatched();
            return false;
        }
        const QJsonObject obj = doc.object();
        const int version = obj.value(QStringLiteral("version")).toInt();
        if (version > 1) {
            m_lastEvent = QStringLiteral("unsupported_version");
            recoverUnmatched();
            return false;
        }
        const QJsonArray entries = obj.value(QStringLiteral("entries")).toArray();
        for (const QJsonValue &value : entries) {
            if (value.isObject())
                m_entries.append(recordFromJson(value.toObject()));
        }
        const QJsonArray clocks = obj.value(QStringLiteral("clocks")).toArray();
        for (const QJsonValue &value : clocks) {
            if (!value.isObject())
                continue;
            const QJsonObject row = value.toObject();
            if (row.value(QStringLiteral("row_kind")).toString() == QLatin1String("anchor"))
                m_anchors.append(anchorFromJson(row));
            else
                m_clocks.append(clockFromJson(row));
        }
    }
    recoverUnmatched();
    return true;
}

bool FileCaptureIndex::save()
{
    if (!QDir().mkpath(m_root))
        return false;
    QJsonObject body;
    body.insert(QStringLiteral("device_local_id"), m_deviceId);
    QJsonArray entries;
    for (const CaptureRecord &row : m_entries)
        entries.append(recordToJson(row));
    body.insert(QStringLiteral("entries"), entries);
    QJsonArray clocks;
    for (const ClockObservation &obs : m_clocks)
        clocks.append(clockToJson(obs));
    for (const ClockAnchor &anchor : m_anchors)
        clocks.append(anchorToJson(anchor));
    body.insert(QStringLiteral("clocks"), clocks);

    const QString dest = QDir(m_root).filePath(kIndexName);
    const QString tmp = QDir(m_root).filePath(kTmpName);
    // QJsonObject key order is not insertion order; the file must start with version.
    const QByteArray bodyJson = QJsonDocument(body).toJson(QJsonDocument::Indented);
    const int brace = bodyJson.indexOf('{');
    QByteArray json = QByteArrayLiteral("{\n    \"version\": 1,");
    json += bodyJson.mid(brace + 1);
    if (!writeFileFully(tmp, json))
        return false;
    const bool replaced = (!QFile::exists(dest) || QFile::remove(dest))
        && QFile::rename(tmp, dest);
    if (!replaced) {
        QFile::remove(tmp);
        return false;
    }
    return true;
}

void FileCaptureIndex::recoverUnmatched()
{
    if (!QFileInfo::exists(m_root) || !QFileInfo(m_root).isDir())
        return;
    QDirIterator it(m_root, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString abs = it.next();
        const QFileInfo info(abs);
        const QString name = info.fileName();
        if (name.compare(kIndexName, Qt::CaseInsensitive) == 0)
            continue;
        if (name.compare(kTmpName, Qt::CaseInsensitive) == 0)
            continue;
        if (name.endsWith(QLatin1String(".json"), Qt::CaseInsensitive))
            continue;
        if (name.endsWith(QLatin1String(".tmp"), Qt::CaseInsensitive))
            continue;
        if (name.endsWith(QLatin1String(".poster.jpg"), Qt::CaseInsensitive))
            continue;
        const QString kind = kindForSuffix(info.suffix().toLower());
        if (kind.isEmpty())
            continue;
        const QString rel = QDir::fromNativeSeparators(QDir(m_root).relativeFilePath(abs));
        if (isIndexedPath(m_entries, rel))
            continue;
        const QUuid parsedId = QUuid::fromString(info.completeBaseName());
        if (!parsedId.isNull()
            && indexOfId(parsedId.toString(QUuid::WithoutBraces)) >= 0) {
            continue;
        }
        QFile f(abs);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QByteArray bytes = f.readAll();
        f.close();
        CaptureRecord row;
        row.id = parsedId.isNull() ? QUuid::createUuid().toString(QUuid::WithoutBraces)
                                   : parsedId.toString(QUuid::WithoutBraces);
        row.kind = kind;
        row.path = rel;
        row.sha256 = hexSha(bytes);
        row.bytes = bytes.size();
        row.mime = mimeForKind(kind);
        applyWriteDefaults(&row);
        row.offsetSource = QStringLiteral("unknown");
        row.clockConfidence = 0.0;
        row.shipOffsetMin = 0;
        const QString folder = info.dir().dirName();
        if (kDayFolder.match(folder).hasMatch())
            row.dayDate = folder;
        row.wallAt = info.lastModified();
        m_entries.append(row);
    }
}

QDateTime FileCaptureIndex::now() const
{
    return m_now.isValid() ? m_now : QDateTime::currentDateTimeUtc();
}

int FileCaptureIndex::indexOfId(const QString &id) const
{
    if (id.isEmpty())
        return -1;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).id == id)
            return i;
    }
    return -1;
}

int FileCaptureIndex::indexOfRemote(const QString &remoteId) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).remoteId == remoteId)
            return i;
    }
    return -1;
}

void FileCaptureIndex::applyWriteDefaults(CaptureRecord *row) const
{
    if (row->id.isEmpty())
        row->id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (row->source.isEmpty())
        row->source = QStringLiteral("app_capture");
    if (row->reviewState.isEmpty())
        row->reviewState = QStringLiteral("kept");
    if (row->scopeKind.isEmpty())
        row->scopeKind = QStringLiteral("personal");
    if (row->backup.isEmpty())
        row->backup = QStringLiteral("local_only");
    if (row->screenState.isEmpty())
        row->screenState = QStringLiteral("unscreened");
    if (row->deviceLocalId.isEmpty())
        row->deviceLocalId = m_deviceId;
    if (row->mime.isEmpty() && !row->kind.isEmpty())
        row->mime = mimeForKind(row->kind);
}

QString FileCaptureIndex::plannedMediaRel(const CaptureRecord &row) const
{
    QString folder = row.dayDate;
    if (!kDayFolder.match(folder).hasMatch()) {
        if (row.wallAt.isValid())
            folder = row.wallAt.date().toString(QStringLiteral("yyyy-MM-dd"));
        else
            folder = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    }
    return folder + QLatin1Char('/') + row.id + extForKind(row.kind);
}

QString FileCaptureIndex::writeMediaTemp(const CaptureRecord &row, const QByteArray &bytes) const
{
    const QString rel = plannedMediaRel(row);
    const QString abs = QDir(m_root).filePath(rel);
    if (QFileInfo(abs).isDir())
        return {};
    if (!QDir().mkpath(QFileInfo(abs).absolutePath()))
        return {};
    const QString tmp = abs + QStringLiteral(".tmp");
    if (!writeFileFully(tmp, bytes))
        return {};
    return rel;
}

bool FileCaptureIndex::commitMedia(const QString &rel) const
{
    const QString abs = QDir(m_root).filePath(rel);
    const QString tmp = abs + QStringLiteral(".tmp");
    QFile::remove(abs);
    return QFile::rename(tmp, abs);
}

void FileCaptureIndex::abortMedia(const QString &rel) const
{
    QFile::remove(QDir(m_root).filePath(rel) + QStringLiteral(".tmp"));
}

void FileCaptureIndex::removeRel(const QString &rel) const
{
    QFile::remove(QDir(m_root).filePath(rel));
}

