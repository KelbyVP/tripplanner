#include "FixtureTripLoader.h"

#include "TripDataParser.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

std::optional<QJsonObject> FixtureTripLoader::readObject(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return std::nullopt;
    return document.object();
}

ParsedTripPayload FixtureTripLoader::parse(const QJsonObject &object)
{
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
    return payload;
}
