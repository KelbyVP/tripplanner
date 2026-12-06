#include "PortPack.h"

#include "PackReader.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_portcoordinates();
int qInitResources_portphrases();

namespace {

const QJsonObject &coordinatePack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_portcoordinates();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/port_coordinates/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

const QJsonObject &phrasePack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_portphrases();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/port_phrases/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

bool containsToken(const QString &portName, const QString &token)
{
    return !token.isEmpty() && portName.contains(token, Qt::CaseInsensitive);
}

QJsonObject coordinateRow(const QString &portName, bool contained)
{
    const QJsonArray ports = coordinatePack().value(QStringLiteral("ports")).toArray();
    for (const QJsonValue &row : ports) {
        const QJsonObject port = row.toObject();
        const QString name = port.value(QStringLiteral("port_name")).toString();
        if (contained) {
            if (containsToken(portName, name))
                return port;
            const QJsonArray aliases = port.value(QStringLiteral("aliases")).toArray();
            for (const QJsonValue &alias : aliases) {
                if (containsToken(portName, alias.toString()))
                    return port;
            }
        } else if (name == portName) {
            return port;
        }
    }
    return {};
}

QJsonObject languageRow(const QString &code)
{
    const QJsonArray languages = phrasePack().value(QStringLiteral("languages")).toArray();
    for (const QJsonValue &row : languages) {
        const QJsonObject language = row.toObject();
        if (language.value(QStringLiteral("code")).toString() == code)
            return language;
    }
    return {};
}

PortAgentContact contactFrom(const QJsonObject &row)
{
    return {
        row.value(QStringLiteral("agency_name")).toString(),
        row.value(QStringLiteral("phone")).toString(),
        row.value(QStringLiteral("emergency_phone")).toString(),
        row.value(QStringLiteral("address")).toString(),
        row.value(QStringLiteral("local_emergency_number")).toString(),
    };
}

} // namespace

std::optional<PortCoord> PortPack::coordFor(const QString &portName)
{
    const QJsonObject row = coordinateRow(portName, true);
    if (row.isEmpty())
        return std::nullopt;
    return PortCoord{row.value(QStringLiteral("lat")).toDouble(), row.value(QStringLiteral("lon")).toDouble()};
}

PortAgentContact PortPack::contactFor(const QString &portName)
{
    const QJsonObject row = coordinateRow(portName, false);
    if (row.isEmpty())
        return contactFrom(coordinatePack().value(QStringLiteral("fallback")).toObject());
    return contactFrom(row);
}

QString PortPack::countryFor(const QString &portName)
{
    const QJsonArray ports = coordinatePack().value(QStringLiteral("ports")).toArray();
    for (const QJsonValue &row : ports) {
        const QJsonObject port = row.toObject();
        if (port.value(QStringLiteral("port_name")).toString().compare(portName, Qt::CaseInsensitive) == 0)
            return port.value(QStringLiteral("country_name")).toString();
    }
    return {};
}

QString PortPack::languageFor(const QString &portName)
{
    const QJsonArray languages = phrasePack().value(QStringLiteral("languages")).toArray();
    for (const QJsonValue &row : languages) {
        const QJsonObject language = row.toObject();
        const QJsonArray tokens = language.value(QStringLiteral("match")).toArray();
        for (const QJsonValue &token : tokens) {
            if (containsToken(portName, token.toString()))
                return language.value(QStringLiteral("code")).toString();
        }
    }
    return phrasePack().value(QStringLiteral("default_language")).toString(QStringLiteral("en"));
}

QList<PhraseEntry> PortPack::phrasesFor(const QString &portName, const QString &category)
{
    const QJsonObject language = languageRow(languageFor(portName));
    QList<PhraseEntry> phrases;
    const QJsonArray rows = language.value(QStringLiteral("phrases")).toArray();
    for (const QJsonValue &row : rows) {
        const QJsonObject phrase = row.toObject();
        const QString phraseCategory = phrase.value(QStringLiteral("category")).toString();
        if (!category.isEmpty() && phraseCategory != category)
            continue;
        phrases.append(PhraseEntry{
            phraseCategory,
            phrase.value(QStringLiteral("english")).toString(),
            phrase.value(QStringLiteral("translated")).toString(),
            phrase.value(QStringLiteral("phonetic")).toString(),
        });
    }
    return phrases;
}
