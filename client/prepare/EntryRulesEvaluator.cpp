#include "EntryRulesEvaluator.h"

#include "PackReader.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_entryrules();

namespace {

const QJsonObject &entryPack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_entryrules();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/entry_rules/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

QJsonObject displayOf(const QJsonObject &regime, const QString &nationality)
{
    const QJsonObject byNationality = regime.value(QStringLiteral("by_nationality")).toObject();
    if (byNationality.contains(nationality))
        return byNationality.value(nationality).toObject();
    if (nationality != QLatin1String("US") && regime.contains(QStringLiteral("non_us_eta")))
        return regime.value(QStringLiteral("non_us_eta")).toObject();
    return regime.value(QStringLiteral("default")).toObject();
}

QJsonObject regimeFor(const QJsonArray &regimes, const QString &country)
{
    for (const QJsonValue &row : regimes) {
        const QJsonObject regime = row.toObject();
        const QJsonArray matches = regime.value(QStringLiteral("match_countries")).toArray();
        for (const QJsonValue &name : matches) {
            if (name.toString() == country)
                return regime;
        }
    }
    return {};
}

} // namespace

QVector<PrepareDisplayRow> EntryRulesEvaluator::evaluate(const QDate &tripEnd,
                                                         const QDate &passportExpiry,
                                                         const QString &nationality,
                                                         const QStringList &countries)
{
    const QJsonObject display = entryPack().value(QStringLiteral("prepare_display")).toObject();
    const QJsonObject passport = display.value(QStringLiteral("passport")).toObject();
    const int months = passport.value(QStringLiteral("months_after_trip_end")).toInt();
    const QDate required = tripEnd.isValid() ? tripEnd.addMonths(months) : QDate();
    const bool passportOk = passportExpiry.isValid() && required.isValid() && passportExpiry >= required;
    const QString detail = passport.value(QStringLiteral("detail_template")).toString().replace(
        QStringLiteral("{date}"),
        required.isValid() ? required.toString(Qt::ISODate) : QString());

    QVector<PrepareDisplayRow> rows;
    rows.append(PrepareDisplayRow{
        passport.value(QStringLiteral("country_label")).toString(),
        passport.value(QStringLiteral("requirement_type")).toString(),
        passportOk ? passport.value(QStringLiteral("valid_status")).toString()
                   : passport.value(QStringLiteral("needed_status")).toString(),
        passport.value(QStringLiteral("chip_label")).toString(),
        detail,
    });

    QStringList hidden;
    const QJsonArray skip = display.value(QStringLiteral("non_regime_countries")).toArray();
    for (const QJsonValue &name : skip)
        hidden.append(name.toString());
    const QJsonArray regimes = display.value(QStringLiteral("regimes")).toArray();
    const QJsonObject fallback = display.value(QStringLiteral("fallback")).toObject();
    QStringList seen;
    for (const QString &raw : countries) {
        const QString country = raw.trimmed();
        if (country.isEmpty() || hidden.contains(country) || seen.contains(country))
            continue;
        seen.append(country);
        const QJsonObject regime = regimeFor(regimes, country);
        const QJsonObject chosen = regime.isEmpty() ? QJsonObject() : displayOf(regime, nationality);
        if (chosen.isEmpty()) {
            rows.append(PrepareDisplayRow{
                country,
                fallback.value(QStringLiteral("requirement_type")).toString(),
                fallback.value(QStringLiteral("status")).toString(),
                fallback.value(QStringLiteral("chip_label")).toString(),
                fallback.value(QStringLiteral("details")).toString(),
            });
            continue;
        }
        rows.append(PrepareDisplayRow{
            country,
            regime.value(QStringLiteral("requirement_type")).toString(),
            chosen.value(QStringLiteral("status")).toString(),
            chosen.value(QStringLiteral("chip_label")).toString(),
            chosen.value(QStringLiteral("details")).toString(),
        });
    }
    return rows;
}
