#include "memories/RetrospectiveService.h"

#include "JsonFileStore.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>

namespace {

QJsonObject retroToJson(const TripRetrospective &retro)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("trip_key"), retro.tripKey);
    obj.insert(QStringLiteral("spend_reflection"), retro.spendReflection);
    obj.insert(QStringLiteral("unworn_items_note"), retro.unwornItemsNote);
    obj.insert(QStringLiteral("top_excursions"), retro.topExcursions);
    obj.insert(QStringLiteral("cabin_verdict"), retro.cabinVerdict);
    obj.insert(QStringLiteral("cash_note"), retro.cashNote);
    obj.insert(QStringLiteral("lessons_learned"), retro.lessonsLearned);
    obj.insert(QStringLiteral("updated_at"), retro.updatedAt);
    return obj;
}

TripRetrospective retroFromJson(const QJsonObject &obj, const QString &fallbackKey = {})
{
    TripRetrospective r;
    r.tripKey = obj.value(QStringLiteral("trip_key")).toString(fallbackKey);
    r.spendReflection = obj.value(QStringLiteral("spend_reflection")).toString();
    r.unwornItemsNote = obj.value(QStringLiteral("unworn_items_note")).toString();
    r.topExcursions = obj.value(QStringLiteral("top_excursions")).toString();
    r.cabinVerdict = obj.value(QStringLiteral("cabin_verdict")).toString();
    r.cashNote = obj.value(QStringLiteral("cash_note")).toString();
    r.lessonsLearned = obj.value(QStringLiteral("lessons_learned")).toString();
    r.updatedAt = obj.value(QStringLiteral("updated_at")).toString();
    return r;
}

QString firstLineSnippet(const QString &text)
{
    const QString simplified = text.simplified();
    if (simplified.isEmpty())
        return {};
    const int dot = simplified.indexOf(QLatin1Char('.'));
    if (dot > 0 && dot < 140)
        return simplified.left(dot + 1);
    return simplified.size() <= 140
        ? simplified
        : (simplified.left(137).trimmed() + QStringLiteral("..."));
}

} // namespace

RetrospectiveService::RetrospectiveService(const QString &storageRoot)
    : m_storageRoot(storageRoot)
{
}

void RetrospectiveService::setStorageRoot(const QString &storageRoot)
{
    if (m_storageRoot == storageRoot)
        return;
    m_storageRoot = storageRoot;
    m_loaded = false;
    m_byTrip.clear();
    m_inMemoryDefaults = {};
    m_hasInMemoryDefaults = false;
}

QString RetrospectiveService::retrospectiveFilePath() const
{
    if (m_storageRoot.isEmpty())
        return {};
    return QDir(m_storageRoot).filePath(QStringLiteral("retrospective.json"));
}

QString RetrospectiveService::defaultsFilePath() const
{
    if (m_storageRoot.isEmpty())
        return {};
    return QDir(m_storageRoot).filePath(QStringLiteral("retrospective_defaults.json"));
}

void RetrospectiveService::ensureLoaded() const
{
    if (m_loaded)
        return;
    m_loaded = true;
    const QString path = retrospectiveFilePath();
    if (path.isEmpty())
        return;

    QJsonObject root;
    if (!JsonFileStore::read(path, &root))
        return;
    const QJsonObject trips = root.value(QStringLiteral("trips")).toObject();
    for (auto it = trips.begin(); it != trips.end(); ++it) {
        if (it.value().isObject())
            m_byTrip.insert(it.key(), retroFromJson(it.value().toObject(), it.key()));
    }
}

bool RetrospectiveService::persist() const
{
    const QString path = retrospectiveFilePath();
    if (path.isEmpty())
        return true;

    QJsonObject trips;
    QStringList keys = m_byTrip.keys();
    keys.sort();
    for (const QString &k : keys)
        trips.insert(k, retroToJson(m_byTrip.value(k)));

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("trips"), trips);
    return JsonFileStore::write(path, root);
}

ResurfacedMemory RetrospectiveService::resurface(const QDate &today,
                                                 const CaptureIndex *index,
                                                 const ITripRepository *repo,
                                                 const JournalService *journals,
                                                 bool previewWhenCurrent) const
{
    ResurfacedMemory out;
    if (!today.isValid())
        return out;

    const QDate anniversaryDate = today.addYears(-1);
    const QString anniversaryIso = anniversaryDate.toString(Qt::ISODate);

    const QVector<CaptureRecord> visible = index ? index->listVisible() : QVector<CaptureRecord>{};
    const QVector<DayRow> repoDays = repo ? repo->days() : QVector<DayRow>{};

    auto tryBuildForIso = [&](const QString &iso, bool preview) -> ResurfacedMemory {
        ResurfacedMemory candidate;
        if (iso.isEmpty())
            return candidate;

        QVector<CaptureRecord> dayCaptures;
        for (const CaptureRecord &rec : visible) {
            if (rec.dayDate == iso)
                dayCaptures.append(rec);
        }

        QString journalText = journals ? journals->journalTextForDay(iso) : QString();
        const DayRow *matchedDay = nullptr;
        const QDate parsed = QDate::fromString(iso, Qt::ISODate);
        for (const DayRow &dr : repoDays) {
            if (parsed.isValid() && dr.date == parsed) {
                matchedDay = &dr;
                break;
            }
        }

        if (dayCaptures.isEmpty() && journalText.trimmed().isEmpty() && !matchedDay)
            return candidate;

        candidate.available = true;
        candidate.isPreview = preview;
        candidate.dayDate = iso;
        candidate.matchCount = dayCaptures.size();

        if (matchedDay) {
            candidate.placeName = !matchedDay->portName.trimmed().isEmpty()
                ? matchedDay->portName.trimmed()
                : matchedDay->portTitle.trimmed();
        }
        for (const CaptureRecord &rec : dayCaptures) {
            if (candidate.placeName.isEmpty() && !rec.placeName.trimmed().isEmpty())
                candidate.placeName = rec.placeName.trimmed();
            if (candidate.heroCaptureId.isEmpty()
                && (rec.kind == QLatin1String("photo") || !rec.poster.isEmpty())) {
                candidate.heroCaptureId = rec.id;
                candidate.heroRelativePath = rec.kind == QLatin1String("photo")
                    ? rec.path
                    : rec.poster;
            }
        }
        if (candidate.heroCaptureId.isEmpty() && !dayCaptures.isEmpty())
            candidate.heroCaptureId = dayCaptures.first().id;
        if (candidate.placeName.isEmpty())
            candidate.placeName = iso;

        candidate.headline = QStringLiteral("One year ago today, you were in %1.")
            .arg(candidate.placeName);

        if (!journalText.trimmed().isEmpty()) {
            candidate.journalSnippet = firstLineSnippet(journalText);
        } else {
            for (const CaptureRecord &rec : dayCaptures) {
                const QString text = !rec.caption.trimmed().isEmpty()
                    ? rec.caption.trimmed()
                    : rec.transcript.trimmed();
                if (!text.isEmpty()) {
                    candidate.journalSnippet = firstLineSnippet(text);
                    break;
                }
            }
            if (candidate.journalSnippet.isEmpty() && journals)
                candidate.journalSnippet = firstLineSnippet(journals->composeDraft(iso, repo, index));
        }
        return candidate;
    };

    out = tryBuildForIso(anniversaryIso, false);
    if (out.available || !previewWhenCurrent)
        return out;

    // Sample anniversary preview when the active trip is current rather than 1 year old.
    QString previewIso;
    for (const CaptureRecord &rec : visible) {
        if (!rec.dayDate.isEmpty()) {
            previewIso = rec.dayDate;
            if (rec.kind == QLatin1String("photo"))
                break;
        }
    }
    if (previewIso.isEmpty() && journals) {
        const QVector<JournalEntry> entries = journals->allEntries();
        if (!entries.isEmpty())
            previewIso = entries.first().dayDate;
    }
    if (previewIso.isEmpty() && !repoDays.isEmpty() && repoDays.first().date.isValid())
        previewIso = repoDays.first().date.toString(Qt::ISODate);

    return tryBuildForIso(previewIso, true);
}

TripRetrospective RetrospectiveService::retrospectiveForTrip(const QString &tripKey) const
{
    ensureLoaded();
    const QString key = tripKey.trimmed().isEmpty() ? QStringLiteral("active") : tripKey.trimmed();
    if (m_byTrip.contains(key))
        return m_byTrip.value(key);

    TripRetrospective blank = loadNextTripDefaults();
    blank.tripKey = key;
    return blank;
}

bool RetrospectiveService::saveRetrospective(const TripRetrospective &retro)
{
    ensureLoaded();
    TripRetrospective stored = retro;
    if (stored.tripKey.trimmed().isEmpty())
        stored.tripKey = QStringLiteral("active");
    else
        stored.tripKey = stored.tripKey.trimmed();
    stored.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    m_byTrip.insert(stored.tripKey, stored);
    return persist();
}

bool RetrospectiveService::saveNextTripDefaults(const TripRetrospective &retro)
{
    TripRetrospective defaults = retro;
    if (defaults.tripKey.trimmed().isEmpty())
        defaults.tripKey = QStringLiteral("defaults");
    defaults.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    saveRetrospective(retro);

    m_inMemoryDefaults = defaults;
    m_hasInMemoryDefaults = true;
    const QString path = defaultsFilePath();
    if (path.isEmpty())
        return true;

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("defaults"), retroToJson(defaults));
    return JsonFileStore::write(path, root);
}

TripRetrospective RetrospectiveService::loadNextTripDefaults() const
{
    const QString path = defaultsFilePath();
    if (!path.isEmpty()) {
        QJsonObject root;
        if (JsonFileStore::read(path, &root)
            && root.value(QStringLiteral("defaults")).isObject()) {
            return retroFromJson(root.value(QStringLiteral("defaults")).toObject(),
                                 QStringLiteral("defaults"));
        }
    }
    return m_hasInMemoryDefaults ? m_inMemoryDefaults : TripRetrospective{};
}

bool RetrospectiveService::hasNextTripDefaults() const
{
    const QString path = defaultsFilePath();
    if (!path.isEmpty()
        && (QFileInfo::exists(path) || QFileInfo::exists(JsonFileStore::tempPathFor(path)))) {
        QJsonObject root;
        return JsonFileStore::read(path, &root)
            && root.value(QStringLiteral("defaults")).isObject();
    }
    return m_hasInMemoryDefaults;
}
