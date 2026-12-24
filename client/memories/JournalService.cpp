#include "memories/JournalService.h"

#include "JsonFileStore.h"
#include "RecordId.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimeZone>

#include <algorithm>
#include <cmath>

namespace {

QString countNoun(int count, const QString &singular, const QString &plural)
{
    return QString::number(count) + QLatin1Char(' ')
        + (count == 1 ? singular : plural);
}

QString joinPlainList(const QStringList &items)
{
    if (items.isEmpty())
        return {};
    if (items.size() == 1)
        return items.first();
    if (items.size() == 2)
        return items.at(0) + QStringLiteral(" and ") + items.at(1);
    QStringList head = items.mid(0, items.size() - 1);
    return head.join(QStringLiteral(", "))
        + QStringLiteral(", and ") + items.last();
}

QString formatOffsetText(int offsetMinutes)
{
    const QString sign = offsetMinutes >= 0 ? QStringLiteral("+") : QStringLiteral("-");
    const int absMin = std::abs(offsetMinutes);
    const int hrs = absMin / 60;
    const int mins = absMin % 60;
    if (mins == 0)
        return QStringLiteral("UTC") + sign + QString::number(hrs);
    return QStringLiteral("UTC") + sign + QString::number(hrs)
        + QStringLiteral("h") + QString::number(mins) + QStringLiteral("m");
}

QString confidenceWordFor(const QString &source, double confidence)
{
    if (source == QLatin1String("manual"))
        return QStringLiteral("Manual offset");
    if (confidence >= 0.85)
        return QStringLiteral("High confidence");
    if (confidence >= 0.5)
        return QStringLiteral("Solved offset");
    if (confidence > 0.0)
        return QStringLiteral("Low confidence");
    return QStringLiteral("Unsolved clock");
}

const DayRow *findDayRow(const QVector<DayRow> &days, const QDate &target, DayRow &scratch)
{
    for (const DayRow &row : days) {
        if (row.date == target) {
            scratch = row;
            return &scratch;
        }
    }
    return nullptr;
}

QStringList occasionNamesForDay(const ITripRepository *repo,
                                const QDate &target,
                                const QString &dayId)
{
    QStringList names;
    if (!repo)
        return names;

    const TripSnapshot &snap = repo->snapshot();
    for (const TripData &td : snap.days) {
        if (td.date != target)
            continue;
        for (const Occasion &occ : td.occasions) {
            const QString trimmed = occ.name.trimmed();
            if (!trimmed.isEmpty() && !names.contains(trimmed))
                names.append(trimmed);
        }
    }
    if (!names.isEmpty())
        return names;

    const DayRow *vis = repo->visibleDay();
    const bool matchesVisible = (vis && vis->date == target) || snap.days.isEmpty();
    for (const Occasion &occ : repo->occasions()) {
        if (!dayId.isEmpty() && !occ.dayId.isEmpty() && occ.dayId != dayId)
            continue;
        if (dayId.isEmpty() && !occ.dayId.isEmpty() && !matchesVisible)
            continue;
        if (!dayId.isEmpty() && occ.dayId.isEmpty() && !matchesVisible)
            continue;
        const QString trimmed = occ.name.trimmed();
        if (!trimmed.isEmpty() && !names.contains(trimmed))
            names.append(trimmed);
    }
    return names;
}

} // namespace

JournalService::JournalService(const QString &storageRoot)
    : m_storageRoot(storageRoot)
{
}

void JournalService::setStorageRoot(const QString &storageRoot)
{
    if (m_storageRoot == storageRoot)
        return;
    m_storageRoot = storageRoot;
    m_loaded = false;
    m_entries.clear();
    m_occasionByCapture.clear();
    m_manualClockOffsets.clear();
}

QString JournalService::filePath() const
{
    if (m_storageRoot.isEmpty())
        return {};
    return QDir(m_storageRoot).filePath(QStringLiteral("journals.json"));
}

void JournalService::ensureLoaded() const
{
    if (m_loaded)
        return;
    m_loaded = true;
    const QString path = filePath();
    if (path.isEmpty())
        return;

    QJsonObject root;
    if (!JsonFileStore::read(path, &root))
        return;

    const QJsonObject entriesObj = root.value(QStringLiteral("entries")).toObject();
    for (auto it = entriesObj.begin(); it != entriesObj.end(); ++it) {
        if (!it.value().isObject())
            continue;
        const QJsonObject obj = it.value().toObject();
        JournalEntry entry;
        entry.dayDate = it.key();
        entry.text = obj.value(QStringLiteral("text")).toString();
        entry.isDraft = obj.value(QStringLiteral("is_draft")).toBool(false);
        entry.updatedAt = obj.value(QStringLiteral("updated_at")).toString();
        if (!entry.dayDate.isEmpty())
            m_entries.insert(entry.dayDate, entry);
    }

    const QJsonObject linksObj = root.value(QStringLiteral("occasion_links")).toObject();
    for (auto it = linksObj.begin(); it != linksObj.end(); ++it) {
        const QString occId = it.value().toString().trimmed();
        if (!it.key().isEmpty() && !occId.isEmpty())
            m_occasionByCapture.insert(it.key(), occId);
    }

    const QJsonObject clocksObj = root.value(QStringLiteral("clock_adjustments")).toObject();
    for (auto it = clocksObj.begin(); it != clocksObj.end(); ++it) {
        if (!it.key().isEmpty())
            m_manualClockOffsets.insert(it.key(), it.value().toInt());
    }
}

bool JournalService::persist() const
{
    const QString path = filePath();
    if (path.isEmpty())
        return true;

    QJsonObject entriesObj;
    QStringList entryKeys = m_entries.keys();
    entryKeys.sort();
    for (const QString &key : entryKeys) {
        const JournalEntry &e = m_entries.value(key);
        QJsonObject obj;
        obj.insert(QStringLiteral("text"), e.text);
        obj.insert(QStringLiteral("is_draft"), e.isDraft);
        obj.insert(QStringLiteral("updated_at"), e.updatedAt);
        entriesObj.insert(key, obj);
    }

    QJsonObject linksObj;
    QStringList linkKeys = m_occasionByCapture.keys();
    linkKeys.sort();
    for (const QString &capId : linkKeys)
        linksObj.insert(capId, m_occasionByCapture.value(capId));

    QJsonObject clocksObj;
    QStringList clockKeys = m_manualClockOffsets.keys();
    clockKeys.sort();
    for (const QString &dayKey : clockKeys)
        clocksObj.insert(dayKey, m_manualClockOffsets.value(dayKey));

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("entries"), entriesObj);
    root.insert(QStringLiteral("occasion_links"), linksObj);
    root.insert(QStringLiteral("clock_adjustments"), clocksObj);
    return JsonFileStore::write(path, root);
}

QString JournalService::composeDraft(const QString &dayDate,
                                     const ITripRepository *repo,
                                     const CaptureIndex *index) const
{
    const QString iso = dayDate.trimmed();
    if (iso.isEmpty())
        return {};

    const QDate parsedDate = QDate::fromString(iso, Qt::ISODate);
    DayRow matchedRow;
    const DayRow *dayPtr = nullptr;
    if (repo && parsedDate.isValid())
        dayPtr = findDayRow(repo->days(), parsedDate, matchedRow);

    int photoCount = 0;
    int videoCount = 0;
    int voiceCount = 0;
    int noteCount = 0;
    QString fallbackPlace;
    QStringList transcripts;

    if (index) {
        QVector<CaptureRecord> rows = index->listVisible();
        std::sort(rows.begin(), rows.end(), [](const CaptureRecord &a, const CaptureRecord &b) {
            const QString ta = a.shipAt.isEmpty() ? a.wallAt : a.shipAt;
            const QString tb = b.shipAt.isEmpty() ? b.wallAt : b.shipAt;
            if (ta != tb)
                return ta < tb;
            return a.id < b.id;
        });
        for (const CaptureRecord &rec : rows) {
            if (rec.dayDate != iso)
                continue;
            if (fallbackPlace.isEmpty() && !rec.placeName.trimmed().isEmpty())
                fallbackPlace = rec.placeName.trimmed();
            if (rec.kind == QLatin1String("photo")) {
                ++photoCount;
            } else if (rec.kind == QLatin1String("video")) {
                ++videoCount;
            } else if (rec.kind == QLatin1String("voice")) {
                ++voiceCount;
                const QString tr = rec.transcript.trimmed();
                if (!tr.isEmpty())
                    transcripts.append(tr);
            } else if (rec.kind == QLatin1String("note")) {
                ++noteCount;
                const QString noteText = rec.transcript.trimmed().isEmpty()
                    ? rec.caption.trimmed()
                    : rec.transcript.trimmed();
                if (!noteText.isEmpty())
                    transcripts.append(noteText);
            }
        }
    }

    QString place;
    QString kind;
    QString dayId;
    if (dayPtr) {
        kind = dayPtr->kind.trimmed();
        dayId = dayPtr->id;
        place = !dayPtr->portTitle.trimmed().isEmpty()
            ? dayPtr->portTitle.trimmed()
            : dayPtr->portName.trimmed();
        if (place.isEmpty() && !dayPtr->country.trimmed().isEmpty())
            place = dayPtr->country.trimmed();
    }
    if (place.isEmpty())
        place = fallbackPlace;

    QStringList sentences;
    if (kind == QLatin1String("sea")) {
        if (dayPtr && !dayPtr->vehicleName.trimmed().isEmpty()) {
            sentences.append(QStringLiteral("Sea day aboard %1 on %2.")
                                 .arg(dayPtr->vehicleName.trimmed(), iso));
        } else {
            sentences.append(QStringLiteral("Sea day on %1.").arg(iso));
        }
    } else if (kind == QLatin1String("drive")) {
        sentences.append(place.isEmpty()
                             ? QStringLiteral("Drive day on %1.").arg(iso)
                             : QStringLiteral("Drive day through %1.").arg(place));
    } else if (kind == QLatin1String("rest")) {
        sentences.append(place.isEmpty()
                             ? QStringLiteral("Rest day on %1.").arg(iso)
                             : QStringLiteral("Rest day in %1.").arg(place));
    } else if (kind == QLatin1String("embark")) {
        sentences.append(place.isEmpty()
                             ? QStringLiteral("Embarkation day on %1.").arg(iso)
                             : QStringLiteral("Embarkation day in %1.").arg(place));
    } else if (kind == QLatin1String("disembark")) {
        sentences.append(place.isEmpty()
                             ? QStringLiteral("Disembarkation day on %1.").arg(iso)
                             : QStringLiteral("Disembarkation day in %1.").arg(place));
    } else if (!place.isEmpty()) {
        sentences.append(QStringLiteral("Port day in %1.").arg(place));
    } else {
        sentences.append(QStringLiteral("Trip day on %1.").arg(iso));
    }

    const QStringList occasions = parsedDate.isValid()
        ? occasionNamesForDay(repo, parsedDate, dayId)
        : QStringList{};
    if (!occasions.isEmpty()) {
        sentences.append(QStringLiteral("Planned stops include %1.")
                             .arg(joinPlainList(occasions)));
    }

    QStringList countParts;
    if (photoCount > 0)
        countParts.append(countNoun(photoCount, QStringLiteral("photo"), QStringLiteral("photos")));
    if (videoCount > 0)
        countParts.append(countNoun(videoCount, QStringLiteral("video"), QStringLiteral("videos")));
    if (voiceCount > 0) {
        countParts.append(countNoun(voiceCount,
                                    QStringLiteral("voice note"),
                                    QStringLiteral("voice notes")));
    }
    if (noteCount > 0)
        countParts.append(countNoun(noteCount, QStringLiteral("note"), QStringLiteral("notes")));

    if (countParts.isEmpty()) {
        sentences.append(QStringLiteral("No media captured yet."));
    } else {
        sentences.append(QStringLiteral("Captured %1.").arg(joinPlainList(countParts)));
    }

    for (const QString &tr : transcripts) {
        QString cleaned = tr;
        if (!cleaned.endsWith(QLatin1Char('.'))
            && !cleaned.endsWith(QLatin1Char('!'))
            && !cleaned.endsWith(QLatin1Char('?'))) {
            cleaned.append(QLatin1Char('.'));
        }
        sentences.append(QStringLiteral("Voice note records \"%1\"").arg(cleaned));
    }

    return sentences.join(QLatin1Char(' '));
}

QString JournalService::draftJournalForDay(const QString &dayDate,
                                           const ITripRepository *repo,
                                           const CaptureIndex *index)
{
    ensureLoaded();
    const QString iso = dayDate.trimmed();
    if (iso.isEmpty())
        return {};
    const QString draft = composeDraft(iso, repo, index);
    JournalEntry entry;
    entry.dayDate = iso;
    entry.text = draft;
    entry.isDraft = true;
    entry.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    m_entries.insert(iso, entry);
    persist();
    return draft;
}

bool JournalService::saveJournalForDay(const QString &dayDate, const QString &text)
{
    ensureLoaded();
    const QString iso = dayDate.trimmed();
    if (iso.isEmpty())
        return false;
    JournalEntry entry;
    entry.dayDate = iso;
    entry.text = text.trimmed();
    entry.isDraft = false;
    entry.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    m_entries.insert(iso, entry);
    return persist();
}

JournalEntry JournalService::entryForDay(const QString &dayDate) const
{
    ensureLoaded();
    return m_entries.value(dayDate.trimmed());
}

QString JournalService::journalTextForDay(const QString &dayDate) const
{
    ensureLoaded();
    return m_entries.value(dayDate.trimmed()).text;
}

QVector<JournalEntry> JournalService::allEntries() const
{
    ensureLoaded();
    QStringList keys = m_entries.keys();
    keys.sort();
    QVector<JournalEntry> out;
    out.reserve(keys.size());
    for (const QString &k : keys)
        out.append(m_entries.value(k));
    return out;
}

bool JournalService::attachMemoryToOccasion(const QString &captureId, const QString &occasionId)
{
    ensureLoaded();
    const QString cap = captureId.trimmed();
    if (cap.isEmpty())
        return false;
    const QString occ = occasionId.trimmed();
    if (occ.isEmpty())
        m_occasionByCapture.remove(cap);
    else
        m_occasionByCapture.insert(cap, occ);
    return persist();
}

QString JournalService::occasionForMemory(const QString &captureId) const
{
    ensureLoaded();
    return m_occasionByCapture.value(captureId.trimmed());
}

QStringList JournalService::memoriesForOccasion(const QString &occasionId) const
{
    ensureLoaded();
    const QString occ = occasionId.trimmed();
    if (occ.isEmpty())
        return {};
    QStringList ids;
    for (auto it = m_occasionByCapture.begin(); it != m_occasionByCapture.end(); ++it) {
        if (it.value() == occ)
            ids.append(it.key());
    }
    ids.sort();
    return ids;
}

DayClockStatus JournalService::clockStatusForDay(const QString &dayDate,
                                                 const ITripRepository *repo,
                                                 const CaptureIndex *index) const
{
    ensureLoaded();
    DayClockStatus status;
    status.dayDate = dayDate.trimmed();
    if (status.dayDate.isEmpty())
        return status;

    bool found = false;
    if (m_manualClockOffsets.contains(status.dayDate)) {
        status.offsetMinutes = m_manualClockOffsets.value(status.dayDate);
        status.confidence = 1.0;
        status.source = QStringLiteral("manual");
        found = true;
    }

    if (!found && index) {
        const QVector<ClockObservation> clocks = index->listClocks();
        for (int i = clocks.size() - 1; i >= 0; --i) {
            const ClockObservation &obs = clocks.at(i);
            if (obs.rowKind == QLatin1String("anchor"))
                continue;
            if (obs.dayDate != status.dayDate)
                continue;
            status.offsetMinutes = obs.detectedOffsetMin;
            status.confidence = obs.confidence;
            status.source = obs.source.isEmpty() ? QStringLiteral("solved") : obs.source;
            found = true;
            break;
        }
    }

    if (!found && index) {
        for (const CaptureRecord &rec : index->listVisible()) {
            if (rec.dayDate != status.dayDate || !rec.shipOffsetMin.has_value())
                continue;
            status.offsetMinutes = *rec.shipOffsetMin;
            status.confidence = rec.clockConfidence;
            status.source = rec.offsetSource.isEmpty() ? QStringLiteral("capture") : rec.offsetSource;
            found = true;
            break;
        }
    }

    if (!found && repo) {
        const QDate parsed = QDate::fromString(status.dayDate, Qt::ISODate);
        DayRow scratch;
        if (parsed.isValid()) {
            const DayRow *row = findDayRow(repo->days(), parsed, scratch);
            if (row && row->segmentTimeOffsetMin.has_value()) {
                status.offsetMinutes = *row->segmentTimeOffsetMin;
                status.confidence = 0.85;
                status.source = QStringLiteral("segment");
                found = true;
            }
        }
    }

    status.confidenceLabel = confidenceWordFor(status.source, status.confidence);
    status.summaryLine = formatOffsetText(status.offsetMinutes)
        + QStringLiteral(" \u00B7 ")
        + status.confidenceLabel;
    return status;
}

DayClockStatus JournalService::adjustDayClockOffset(const QString &dayDate,
                                                    int deltaMinutes,
                                                    const ITripRepository *repo,
                                                    CaptureIndex *index)
{
    ensureLoaded();
    const QString iso = dayDate.trimmed();
    if (iso.isEmpty())
        return {};

    const DayClockStatus current = clockStatusForDay(iso, repo, index);
    const int nextOffset = current.offsetMinutes + deltaMinutes;
    m_manualClockOffsets.insert(iso, nextOffset);
    persist();

    if (index) {
        ClockObservation obs;
        obs.id = newRecordId();
        obs.dayDate = iso;
        obs.detectedOffsetMin = nextOffset;
        obs.confidence = 1.0;
        obs.source = QStringLiteral("manual");
        obs.observedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        index->appendClock(obs);
    }

    return clockStatusForDay(iso, repo, index);
}
