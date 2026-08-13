#include "FixtureTrip.h"

#include "TripDataParser.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {

const char *const kFixturePath =
    ":/qt/qml/TripPlanner/fixtures/escape_day6.json";

const char *const kManifestPath =
    ":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json";

} // namespace

FixtureTrip::FixtureTrip(QObject *parent)
    : QObject(parent)
{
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

void FixtureTrip::apply(const QJsonObject &object)
{
    m_data = parseTripData(object, m_data);
    emit tripChanged();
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
