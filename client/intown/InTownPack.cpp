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

namespace {

QString canonicalPlaceKey(const QString &name)
{
    const QString n = name.trimmed().toLower();
    if (n == QLatin1String("sydney"))
        return QStringLiteral("sydney ns");
    if (n == QLatin1String("funchal"))
        return QStringLiteral("madeira");
    if (n == QLatin1String("palma"))
        return QStringLiteral("palma de mallorca");
    return n;
}

bool countryMatches(const QString &packCountry, const QString &askedCountry)
{
    const QString a = packCountry.trimmed().toLower();
    const QString b = askedCountry.trimmed().toLower();
    if (b.isEmpty() || a == b)
        return true;
    if ((a == QLatin1String("uk territory") || a == QLatin1String("gibraltar")
         || a == QLatin1String("united kingdom"))
        && (b == QLatin1String("uk territory") || b == QLatin1String("gibraltar")
            || b == QLatin1String("united kingdom"))) {
        return true;
    }
    if ((a == QLatin1String("usa") || a == QLatin1String("united states"))
        && (b == QLatin1String("usa") || b == QLatin1String("united states"))) {
        return true;
    }
    return false;
}

QString currencyForCountry(const QString &country)
{
    const QString c = country.trimmed().toLower();
    if (c == QLatin1String("canada"))
        return QStringLiteral("CAD");
    if (c == QLatin1String("uk territory") || c == QLatin1String("gibraltar")
        || c == QLatin1String("united kingdom"))
        return QStringLiteral("GBP");
    if (c == QLatin1String("spain") || c == QLatin1String("portugal")
        || c == QLatin1String("france") || c == QLatin1String("italy"))
        return QStringLiteral("EUR");
    return QStringLiteral("USD");
}

} // namespace

const InTownPlace *InTownPack::findPlace(const QString &placeName, const QString &country) const
{
    for (const InTownPlace &place : places) {
        if (place.placeName == placeName && place.country == country)
            return &place;
    }
    const QString wanted = canonicalPlaceKey(placeName);
    if (wanted.isEmpty())
        return nullptr;
    for (const InTownPlace &place : places) {
        if (canonicalPlaceKey(place.placeName) == wanted
            && countryMatches(place.country, country)) {
            return &place;
        }
    }
    return nullptr;
}

InTownPlace InTownPack::buildGenericFallbackPlace(const QString &placeName,
                                                  const QString &country)
{
    InTownPlace place;
    place.placeName = placeName.trimmed();
    place.country = country.trimmed();
    place.townLat = 0.0;
    place.townLon = 0.0;
    const QString slug = place.placeName.toLower().simplified().replace(QLatin1Char(' '), QLatin1Char('-'));
    const QString ccy = currencyForCountry(country);

    auto makeOpt = [&](const QString &suffix, const QString &title, const QString &kind,
                       int durMin, double cost, const QString &level, const QStringList &tags) {
        InTownOption opt;
        opt.id = slug + QLatin1Char('-') + suffix;
        opt.title = title;
        opt.kind = kind;
        opt.durationMin = durMin;
        opt.costAmount = cost;
        opt.costCurrency = ccy;
        opt.activityLevel = level;
        opt.lat = 0.0;
        opt.lon = 0.0;
        opt.tags = tags;
        return opt;
    };

    place.options.append(makeOpt(QStringLiteral("historic-walk"),
                                 place.placeName + QStringLiteral(" Historic Quarter Walk"),
                                 QStringLiteral("activity"), 75, 0.0, QStringLiteral("moderate"),
                                 {QStringLiteral("town"), QStringLiteral("outdoor"), QStringLiteral("lively")}));
    place.options.append(makeOpt(QStringLiteral("city-museum"),
                                 place.placeName + QStringLiteral(" Local Heritage Museum"),
                                 QStringLiteral("activity"), 75, 14.0, QStringLiteral("low"),
                                 {QStringLiteral("museum"), QStringLiteral("indoor"), QStringLiteral("quiet")}));
    place.options.append(makeOpt(QStringLiteral("central-market"),
                                 place.placeName + QStringLiteral(" Central Market"),
                                 QStringLiteral("activity"), 60, 0.0, QStringLiteral("low"),
                                 {QStringLiteral("market"), QStringLiteral("town"), QStringLiteral("lively")}));
    place.options.append(makeOpt(QStringLiteral("local-bistro"),
                                 place.placeName + QStringLiteral(" Regional Table"),
                                 QStringLiteral("dining"), 60, 28.0, QStringLiteral("low"),
                                 {QStringLiteral("sitdown_lunch"), QStringLiteral("fish"), QStringLiteral("meat")}));
    place.options.append(makeOpt(QStringLiteral("corner-cafe"),
                                 place.placeName + QStringLiteral(" Corner Cafe"),
                                 QStringLiteral("dining"), 35, 12.0, QStringLiteral("low"),
                                 {QStringLiteral("quick_lunch"), QStringLiteral("cafe"), QStringLiteral("vegetarian")}));
    return place;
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
