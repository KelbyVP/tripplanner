#include "FixtureTrip.h"

#include "TripDataParser.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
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
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return false;
    apply(document.object());
    return true;
}

void FixtureTrip::loadAsync(const QString &path)
{
    QThreadPool::globalInstance()->start([this, path]() {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return;
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        if (!document.isObject())
            return;
        const QJsonObject object = document.object();

        ParsedTripPayload payload;
        payload.header = parseTripHeader(object, TripHeader{});
        QVector<TripData> parsed;
        if (parseDays(object, &parsed)) {
            payload.days = parsed;
            payload.header.dayCount = payload.days.size();
        } else if (!object.contains(QLatin1String("days"))) {
            payload.days = {parseTripData(object, TripData{})};
            if (!object.contains(QLatin1String("dayCount")))
                payload.header.dayCount = 1;
        }
        payload.packingPlans = object.value(QStringLiteral("packingPlans")).toArray();
        payload.valid = true;

        QMetaObject::invokeMethod(this, [this, payload]() {
            applyParsedPayload(payload);
        }, Qt::QueuedConnection);
    });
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
    m_selected = indexOfLiveDate();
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

    m_selected = indexOfLiveDate();
    project();
    emit tripChanged();
}

void FixtureTrip::project()
{
    if (m_days.isEmpty()) {
        m_selected = 0;
        m_data = TripData{};
    } else {
        m_selected = qBound(0, m_selected, m_days.size() - 1);
        m_data = m_days.at(m_selected);
    }
    m_data.label = m_header.label;
    m_data.shipShortName = m_header.shipShortName;
    m_data.dayCount = m_header.dayCount;
    m_data.liveDate = m_header.liveDate;
}

int FixtureTrip::indexOfLiveDate() const
{
    if (m_header.liveDate.isValid()) {
        for (int i = 0; i < m_days.size(); ++i) {
            if (m_days.at(i).date == m_header.liveDate)
                return i;
        }
    }
    const QDate today = m_clock->wallNow().date();
    for (int i = 0; i < m_days.size(); ++i) {
        if (m_days.at(i).date == today)
            return i;
    }
    if (!m_days.isEmpty()) {
        if (today > m_days.last().date)
            return m_days.size() - 1;
        return 0;
    }
    return 0;
}

bool FixtureTrip::selectDate(QDate date)
{
    if (!date.isValid())
        return false;
    for (int i = 0; i < m_days.size(); ++i) {
        if (m_days.at(i).date != date)
            continue;
        if (i == m_selected)
            return true;
        m_selected = i;
        project();
        emit tripChanged();
        return true;
    }
    return false;
}

bool FixtureTrip::selectPrevDay()
{
    if (!canGoPrev())
        return false;
    --m_selected;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::selectNextDay()
{
    if (!canGoNext())
        return false;
    ++m_selected;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::selectLiveDay()
{
    const int live = indexOfLiveDate();
    if (live == m_selected)
        return false;
    m_selected = live;
    project();
    emit tripChanged();
    return true;
}

bool FixtureTrip::canGoPrev() const
{
    return m_selected > 0;
}

bool FixtureTrip::canGoNext() const
{
    return m_selected + 1 < m_days.size();
}

bool FixtureTrip::isLiveDay() const
{
    return m_header.liveDate.isValid() && !m_days.isEmpty()
        && m_days.at(m_selected).date == m_header.liveDate;
}

bool FixtureTrip::loadManifest(const QString &path)
{
    m_manifest.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit tripChanged();
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        emit tripChanged();
        return false;
    }
    const QJsonObject entries = document.object().value(QStringLiteral("entries")).toObject();
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        const QJsonObject obj = it.value().toObject();
        ArtworkEntry entry;
        entry.file = obj.value(QStringLiteral("file")).toString();
        entry.w = obj.value(QStringLiteral("w")).toInt();
        entry.h = obj.value(QStringLiteral("h")).toInt();
        entry.sha256 = obj.value(QStringLiteral("sha256")).toString();
        m_manifest.insert(it.key(), entry);
    }
    emit tripChanged();
    return true;
}

ArtworkEntry FixtureTrip::manifestEntry(const QString &key) const
{
    return m_manifest.value(key);
}

bool FixtureTrip::loadCaptionsManifest(const QString &path)
{
    m_captions.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit tripChanged();
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        emit tripChanged();
        return false;
    }
    const QJsonObject entries = document.object().value(QStringLiteral("entries")).toObject();
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        const QJsonObject obj = it.value().toObject();
        CaptionEntry entry;
        entry.text = obj.value(QStringLiteral("text")).toString();
        entry.sha256 = obj.value(QStringLiteral("sha256")).toString();
        entry.subjectKey = obj.value(QStringLiteral("subject_key")).toString();
        m_captions.insert(it.key(), entry);
    }
    emit tripChanged();
    return true;
}

CaptionEntry FixtureTrip::captionEntry(const QDate &date) const
{
    if (!date.isValid())
        return {};
    return m_captions.value(date.toString(QStringLiteral("yyyy-MM-dd")));
}
