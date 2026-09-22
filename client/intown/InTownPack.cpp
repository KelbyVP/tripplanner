#include "InTownPack.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

QString minutesToHhmm(int minutes)
{
    if (minutes <= 0 || minutes >= 1440)
        return QString();
    return QStringLiteral("%1:%2")
        .arg(minutes / 60, 2, 10, QLatin1Char('0'))
        .arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

// Chips questions draw from the pack vocabulary named by their target
// (K34). The profile-field targets (soft_food, hard_activity, ...) all draw
// from one of the three closed lists.
QStringList chipChoicesFor(const QString &target,
                           const QStringList &interestTags,
                           const QStringList &cuisineTags,
                           const QStringList &activityTags)
{
    if (target == QLatin1String("interest_tags"))
        return interestTags;
    if (target == QLatin1String("cuisine_tags") || target == QLatin1String("soft_food")
        || target == QLatin1String("hard_food"))
        return cuisineTags;
    if (target == QLatin1String("soft_activity") || target == QLatin1String("hard_activity"))
        return activityTags;
    return {};
}

InterviewQuestion readQuestion(const QJsonObject &obj,
                               const QStringList &interestTags,
                               const QStringList &cuisineTags,
                               const QStringList &activityTags)
{
    InterviewQuestion q;
    q.id = obj.value(QStringLiteral("id")).toInt();
    q.prompt = obj.value(QStringLiteral("prompt")).toString();
    q.type = obj.value(QStringLiteral("type")).toString();
    q.target = obj.value(QStringLiteral("target")).toString();
    q.rankMax = obj.value(QStringLiteral("max")).toInt();
    q.numberMin = obj.value(QStringLiteral("min")).toInt();
    q.numberMax = obj.value(QStringLiteral("max")).toInt();
    q.numberDefault = obj.value(QStringLiteral("default")).toInt();
    q.chips = chipChoicesFor(q.target, interestTags, cuisineTags, activityTags);

    const QJsonObject options = obj.value(QStringLiteral("options")).toObject();
    for (auto it = options.constBegin(); it != options.constEnd(); ++it) {
        q.optionLabels.append(it.key());
        const QJsonValue value = it.value();
        q.optionValues.insert(it.key(),
                              value.isBool() ? (value.toBool() ? QStringLiteral("true")
                                                               : QStringLiteral("false"))
                                             : value.toString());
    }
    return q;
}

InTownOption readOption(const QJsonObject &obj)
{
    InTownOption option;
    option.id = obj.value(QStringLiteral("id")).toString();
    option.title = obj.value(QStringLiteral("name")).toString();
    option.kind = obj.value(QStringLiteral("kind")).toString();
    option.durationMin = obj.value(QStringLiteral("duration_min")).toInt(60);
    option.activityLevel = obj.value(QStringLiteral("activity_level")).toString();
    const QJsonObject coords = obj.value(QStringLiteral("coords")).toObject();
    option.lat = coords.value(QStringLiteral("lat")).toDouble();
    option.lon = coords.value(QStringLiteral("lon")).toDouble();
    option.hoursOpen = minutesToHhmm(obj.value(QStringLiteral("hours_open")).toInt());
    option.hoursClose = minutesToHhmm(obj.value(QStringLiteral("hours_close")).toInt());
    option.costAmount = obj.value(QStringLiteral("cost_amount")).toDouble();
    option.costCurrency = obj.value(QStringLiteral("cost_currency")).toString();
    // K32: the pack holds facts, never prose blurbs. The reason line is the
    // model's job on the host, so the pack row leaves it empty.
    for (const QJsonValue &tag : obj.value(QStringLiteral("tags")).toArray())
        option.tags.append(tag.toString());
    return option;
}

InTownPlace readPlace(const QJsonObject &obj)
{
    InTownPlace place;
    place.placeName = obj.value(QStringLiteral("place_name")).toString();
    place.country = obj.value(QStringLiteral("country")).toString();
    const QJsonObject town = obj.value(QStringLiteral("town")).toObject();
    place.townLat = town.value(QStringLiteral("lat")).toDouble();
    place.townLon = town.value(QStringLiteral("lon")).toDouble();
    for (const QJsonValue &row : obj.value(QStringLiteral("options")).toArray())
        place.options.append(readOption(row.toObject()));
    return place;
}

} // namespace

const InTownPlace *InTownPack::findPlace(const QString &placeName, const QString &country) const
{
    for (const InTownPlace &place : places) {
        if (place.placeName == placeName && place.country == country)
            return &place;
    }
    return nullptr;
}

InTownPack InTownPack::load(const QString &path)
{
    InTownPack pack;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return pack;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return pack;
    const QJsonObject root = doc.object();

    const QJsonObject interview = root.value(QStringLiteral("interview")).toObject();
    for (const QJsonValue &tag : interview.value(QStringLiteral("interest_tags")).toArray())
        pack.interview.interestTags.append(tag.toString());
    for (const QJsonValue &tag : interview.value(QStringLiteral("cuisine_tags")).toArray())
        pack.interview.cuisineTags.append(tag.toString());
    for (const QJsonValue &tag : interview.value(QStringLiteral("activity_tags")).toArray())
        pack.interview.activityTags.append(tag.toString());
    const QJsonObject veto = interview.value(QStringLiteral("veto_on_cant")).toObject();
    for (auto it = veto.constBegin(); it != veto.constEnd(); ++it)
        pack.interview.vetoOnCant.insert(it.key(), it.value().toBool());
    for (const QJsonValue &row : interview.value(QStringLiteral("questions")).toArray())
        pack.interview.questions.append(readQuestion(row.toObject(), pack.interview.interestTags,
                                                      pack.interview.cuisineTags,
                                                      pack.interview.activityTags));

    for (const QJsonValue &row : root.value(QStringLiteral("places")).toArray())
        pack.places.append(readPlace(row.toObject()));

    return pack;
}
