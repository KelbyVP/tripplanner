#include "FixtureTrip.h"

#include "FixtureTripLoader.h"
#include "TripDataParser.h"

#include <QFile>
#include <QJsonObject>
#include <QMetaObject>
#include <QThreadPool>
#include <QtGlobal>

namespace {

const char *const kFixturePath =
    ":/qt/qml/TripPlanner/fixtures/escape_day6.json";

const char *const kManifestPath =
    ":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json";

const char *const kCaptionsManifestPath =
    ":/qt/qml/TripPlanner/assets/captions/captions_manifest.json";

} // namespace

FixtureTrip::FixtureTrip(QObject *parent)
    : QObject(parent)
{
}

void FixtureTrip::setClock(IClock &clock)
{
    m_clock = &clock;
}

FixtureTrip *FixtureTrip::instance()
{
    // Lives for the process. Destroying a QObject during static teardown races Qt shutdown.
    static FixtureTrip *const trip = [] {
        auto *loaded = new FixtureTrip(nullptr);
        const QString path = QString::fromLatin1(kFixturePath);
        if (!loaded->load(path))
            qWarning("FixtureTrip: failed to load %s", qUtf8Printable(path));
        loaded->loadManifest(QString::fromLatin1(kManifestPath));
        loaded->loadCaptionsManifest(QString::fromLatin1(kCaptionsManifestPath));
        return loaded;
    }();
    return trip;
}

bool FixtureTrip::load(const QString &path)
{
    const std::optional<QJsonObject> object = FixtureTripLoader::readObject(path);
    if (!object)
        return false;
    m_lastFixturePath = path;
    m_synthesized = false;
    apply(*object);
    return true;
}

void FixtureTrip::loadAsync(const QString &path)
{
    m_lastFixturePath = path;
    QThreadPool::globalInstance()->start([this, path]() {
        const std::optional<QJsonObject> object = FixtureTripLoader::readObject(path);
        if (!object)
            return;
        const ParsedTripPayload payload = FixtureTripLoader::parse(*object);
        QMetaObject::invokeMethod(this, [this, payload]() {
            m_synthesized = false;
            applyParsedPayload(payload);
        }, Qt::QueuedConnection);
    });
}

void FixtureTrip::applyCatalogTrip(const QString &id, const QString &name, const QString &kind,
                                   const QDate &start, const QDate &end,
                                   const QString &fixtureKey, const QString &vehicleName)
{
    Q_UNUSED(id);
    const QString key = fixtureKey.trimmed();
    if (!key.isEmpty()) {
        const QString exact = QStringLiteral(":/qt/qml/TripPlanner/fixtures/") + key + QStringLiteral(".json");
        const QString fileSuffix = QLatin1Char('/') + key + QStringLiteral(".json");
        const QString winSuffix = QLatin1Char('\\') + key + QStringLiteral(".json");
        const bool alreadyThisFile = !m_synthesized && !m_days.isEmpty()
            && (m_lastFixturePath == exact
                || m_lastFixturePath.endsWith(fileSuffix)
                || m_lastFixturePath.endsWith(winSuffix));
        if (alreadyThisFile)
            return;
        if (QFile::exists(exact) && load(exact))
            return;
        if (!m_lastFixturePath.isEmpty()
            && (m_lastFixturePath.endsWith(fileSuffix) || m_lastFixturePath.endsWith(winSuffix))
            && QFile::exists(m_lastFixturePath) && load(m_lastFixturePath))
            return;
        load(QString::fromLatin1(kFixturePath));
        return;
    }

    const QString displayName = name.trimmed().isEmpty() ? QStringLiteral("Trip") : name.trimmed();
    const QString shortVehicle = vehicleName.trimmed().isEmpty() ? displayName : vehicleName.trimmed();
    const QDate today = m_clock->utcNow().date();
    const QDate first = start.isValid() ? start : today;
    QDate last = (end.isValid() && end >= first) ? end : first;
    if (first.daysTo(last) > 364)
        last = first.addDays(364);
    const int count = int(first.daysTo(last)) + 1;

    QString baseDayKind = QStringLiteral("rest");
    if (kind == QLatin1String("cruise"))
        baseDayKind = QStringLiteral("sea");
    else if (kind == QLatin1String("road"))
        baseDayKind = QStringLiteral("drive");
    else if (kind == QLatin1String("rail"))
        baseDayKind = QStringLiteral("rail");
    else if (kind == QLatin1String("flight_hotel"))
        baseDayKind = QStringLiteral("stay");

    ParsedTripPayload payload;
    payload.valid = true;
    payload.header.label = displayName;
    payload.header.shipShortName = shortVehicle;
    payload.header.dayCount = count;
    payload.header.liveDate = (today >= first && today <= last) ? today : first;
    payload.days.reserve(count);

    for (int i = 0; i < count; ++i) {
        TripData day;
        day.date = first.addDays(i);
        day.liveDate = payload.header.liveDate;
        day.dayNumber = i + 1;
        day.dayCount = count;
        day.label = displayName;
        day.shipShortName = shortVehicle;
        if (kind == QLatin1String("flight_hotel") && count > 1 && (i == 0 || i == count - 1))
            day.dayKind = QStringLiteral("travel");
        else
            day.dayKind = baseDayKind;
        day.portTitle = displayName;
        day.locationTitle = displayName;
        day.segmentTimeOffsetMin = 0;
        day.journeyProgress = count > 1 ? double(i) / double(count - 1) : 1.0;
        payload.days.append(day);
    }

    applyParsedPayload(payload);
    m_synthesized = true;
}

void FixtureTrip::applyParsedPayload(const ParsedTripPayload &payload)
{
    if (!payload.valid)
        return;
    m_header = payload.header;
    if (!payload.days.isEmpty()) {
        m_days = payload.days;
    }
    m_packingPlans = payload.packingPlans;
    m_cursor.setIndex(DayCursor::indexOfLiveDate(m_days, m_header.liveDate, *m_clock));
    project();
    emit tripChanged();
}

void FixtureTrip::apply(const QJsonObject &object)
{
    m_header = parseTripHeader(object, m_header);

    // Replace the day list only when days is a JSON array. A missing key
    // keeps the single-object read of the root. An unreadable value keeps
    // the previous list.
    QVector<TripData> parsed;
    if (parseDays(object, &parsed)) {
        m_days = parsed;
        m_header.dayCount = m_days.size();
    } else if (!object.contains(QLatin1String("days"))) {
        const TripData fallback = m_days.isEmpty() ? TripData{} : m_data;
        m_days = {parseTripData(object, fallback)};
        if (!object.contains(QLatin1String("dayCount")))
            m_header.dayCount = 1;
    }

    m_packingPlans = object.value(QStringLiteral("packingPlans")).toArray();

    m_cursor.setIndex(DayCursor::indexOfLiveDate(m_days, m_header.liveDate, *m_clock));
    project();
    emit tripChanged();
}

void FixtureTrip::project()
{
    if (m_days.isEmpty()) {
        m_cursor.setIndex(0);
        m_data = TripData{};
    } else {
        m_cursor.setIndex(DayCursor::clamped(m_cursor.index(), m_days.size()));
        m_data = m_days.at(m_cursor.index());
    }
    m_data.label = m_header.label;
    m_data.shipShortName = m_header.shipShortName;
    m_data.dayCount = m_header.dayCount;
    m_data.liveDate = m_header.liveDate;
}

bool FixtureTrip::selectDate(QDate date)
{
    const int before = m_cursor.index();
    if (!m_cursor.selectDate(m_days, date))
        return false;
    if (m_cursor.index() == before)
        return true;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::selectPrevDay()
{
    if (!m_cursor.selectPrev(m_days.size()))
        return false;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::selectNextDay()
{
    if (!m_cursor.selectNext(m_days.size()))
        return false;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::selectLiveDay()
{
    if (!m_cursor.selectLive(m_days, m_header.liveDate, *m_clock))
        return false;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::canGoPrev() const
{
    return m_cursor.canGoPrev();
}

bool FixtureTrip::canGoNext() const
{
    return m_cursor.canGoNext(m_days.size());
}

bool FixtureTrip::isLiveDay() const
{
    return m_cursor.isLiveDay(m_days, m_header.liveDate);
}

bool FixtureTrip::loadManifest(const QString &path)
{
    const bool loaded = m_artwork.load(path);
    emit tripChanged();
    return loaded;
}

ArtworkEntry FixtureTrip::manifestEntry(const QString &key) const
{
    return m_artwork.entry(key);
}

bool FixtureTrip::loadCaptionsManifest(const QString &path)
{
    const bool loaded = m_captions.load(path);
    emit tripChanged();
    return loaded;
}

CaptionEntry FixtureTrip::captionEntry(const QDate &date) const
{
    return m_captions.entry(date);
}
