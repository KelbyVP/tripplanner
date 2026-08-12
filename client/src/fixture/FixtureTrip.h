#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QJsonObject>

// design fixture - not sync. Brief 06 look-lock paint only.
class FixtureTrip : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString label READ label CONSTANT)
    Q_PROPERTY(QString tripLabel READ tripLabel CONSTANT)
    Q_PROPERTY(QString scopeLabel READ scopeLabel CONSTANT)
    Q_PROPERTY(QString scopeAccent READ scopeAccent CONSTANT)
    Q_PROPERTY(int dayNumber READ dayNumber CONSTANT)
    Q_PROPERTY(QString portTitle READ portTitle CONSTANT)
    Q_PROPERTY(QString weather READ weather CONSTANT)
    Q_PROPERTY(int unreadCount READ unreadCount CONSTANT)
    Q_PROPERTY(int offlinePending READ offlinePending CONSTANT)
    Q_PROPERTY(int medDueCount READ medDueCount CONSTANT)
    Q_PROPERTY(QString leaveBy READ leaveBy CONSTANT)
    Q_PROPERTY(QString slackLabel READ slackLabel CONSTANT)
    Q_PROPERTY(int slackMinutes READ slackMinutes CONSTANT)
    Q_PROPERTY(QString allAboard READ allAboard CONSTANT)
    Q_PROPERTY(double distanceKm READ distanceKm CONSTANT)
    Q_PROPERTY(QString shipTimeLabel READ shipTimeLabel CONSTANT)
    Q_PROPERTY(QVariantList occasions READ occasions CONSTANT)
    Q_PROPERTY(QVariantList subtraction READ subtraction CONSTANT)

public:
    explicit FixtureTrip(QObject *parent = nullptr);

    bool loadFromResource(const QString &path);
    bool loadFromFile(const QString &path);

    QString label() const { return m_label; }
    QString tripLabel() const { return m_tripLabel; }
    QString scopeLabel() const { return m_scopeLabel; }
    QString scopeAccent() const { return m_scopeAccent; }
    int dayNumber() const { return m_dayNumber; }
    QString portTitle() const { return m_portTitle; }
    QString weather() const { return m_weather; }
    int unreadCount() const { return m_unreadCount; }
    int offlinePending() const { return m_offlinePending; }
    int medDueCount() const { return m_medDueCount; }
    QString leaveBy() const { return m_leaveBy; }
    QString slackLabel() const { return m_slackLabel; }
    int slackMinutes() const { return m_slackMinutes; }
    QString allAboard() const { return m_allAboard; }
    double distanceKm() const { return m_distanceKm; }
    QString shipTimeLabel() const { return m_shipTimeLabel; }
    QVariantList occasions() const { return m_occasions; }
    QVariantList subtraction() const { return m_subtraction; }

private:
    void apply(const QJsonObject &obj);

    QString m_label{QStringLiteral("design fixture - not sync")};
    QString m_tripLabel{QStringLiteral("Escape")};
    QString m_scopeLabel{QStringLiteral("Trip")};
    QString m_scopeAccent{QStringLiteral("#1F5C8B")};
    int m_dayNumber{6};
    QString m_portTitle{QStringLiteral("PONTA DELGADA")};
    QString m_weather{QStringLiteral("20°")};
    int m_unreadCount{3};
    int m_offlinePending{3};
    int m_medDueCount{2};
    QString m_leaveBy{QStringLiteral("14:35")};
    QString m_slackLabel{QStringLiteral("2h 41m")};
    int m_slackMinutes{161};
    QString m_allAboard{QStringLiteral("17:00")};
    double m_distanceKm{1.4};
    QString m_shipTimeLabel{QStringLiteral("ship time")};
    QVariantList m_occasions;
    QVariantList m_subtraction;
};
