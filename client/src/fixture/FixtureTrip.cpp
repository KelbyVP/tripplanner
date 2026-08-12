#include "FixtureTrip.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

FixtureTrip::FixtureTrip(QObject *parent)
    : QObject(parent)
{
}

bool FixtureTrip::loadFromResource(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;
    apply(doc.object());
    return true;
}

bool FixtureTrip::loadFromFile(const QString &path)
{
    return loadFromResource(path);
}

void FixtureTrip::apply(const QJsonObject &obj)
{
    m_label = obj.value(QStringLiteral("label")).toString(m_label);
    m_tripLabel = obj.value(QStringLiteral("tripLabel")).toString(m_tripLabel);
    m_scopeLabel = obj.value(QStringLiteral("scopeLabel")).toString(m_scopeLabel);
    m_scopeAccent = obj.value(QStringLiteral("scopeAccent")).toString(m_scopeAccent);
    m_dayNumber = obj.value(QStringLiteral("dayNumber")).toInt(m_dayNumber);
    m_portTitle = obj.value(QStringLiteral("portTitle")).toString(m_portTitle);
    m_weather = obj.value(QStringLiteral("weather")).toString(m_weather);
    m_unreadCount = obj.value(QStringLiteral("unreadCount")).toInt(m_unreadCount);
    m_offlinePending = obj.value(QStringLiteral("offlinePending")).toInt(m_offlinePending);
    m_medDueCount = obj.value(QStringLiteral("medDueCount")).toInt(m_medDueCount);
    m_leaveBy = obj.value(QStringLiteral("leaveBy")).toString(m_leaveBy);
    m_slackLabel = obj.value(QStringLiteral("slackLabel")).toString(m_slackLabel);
    m_slackMinutes = obj.value(QStringLiteral("slackMinutes")).toInt(m_slackMinutes);
    m_allAboard = obj.value(QStringLiteral("allAboard")).toString(m_allAboard);
    m_distanceKm = obj.value(QStringLiteral("distanceKm")).toDouble(m_distanceKm);
    m_shipTimeLabel = obj.value(QStringLiteral("shipTimeLabel")).toString(m_shipTimeLabel);

    m_occasions.clear();
    for (const auto &v : obj.value(QStringLiteral("occasions")).toArray()) {
        const auto o = v.toObject();
        m_occasions.push_back(QVariantMap{
            {QStringLiteral("time"), o.value(QStringLiteral("time")).toString()},
            {QStringLiteral("name"), o.value(QStringLiteral("name")).toString()},
            {QStringLiteral("outfit"), o.value(QStringLiteral("outfit")).toString()},
            {QStringLiteral("image"), o.value(QStringLiteral("image")).toString()},
        });
    }

    m_subtraction.clear();
    for (const auto &v : obj.value(QStringLiteral("subtraction")).toArray()) {
        const auto o = v.toObject();
        m_subtraction.push_back(QVariantMap{
            {QStringLiteral("label"), o.value(QStringLiteral("label")).toString()},
            {QStringLiteral("value"), o.value(QStringLiteral("value")).toString()},
        });
    }
}
