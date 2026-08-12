#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QJsonObject>

// design fixture - not sync. Brief 06 Jill look-lock paint only.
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
    Q_PROPERTY(QString ashoreMeta READ ashoreMeta CONSTANT)
    Q_PROPERTY(QString needsLookTitle READ needsLookTitle CONSTANT)
    Q_PROPERTY(QString needsLookMeta READ needsLookMeta CONSTANT)
    Q_PROPERTY(QString cashTitle READ cashTitle CONSTANT)
    Q_PROPERTY(QString cashMeta READ cashMeta CONSTANT)
    Q_PROPERTY(int unreadCount READ unreadCount CONSTANT)
    Q_PROPERTY(int offlinePending READ offlinePending CONSTANT)
    Q_PROPERTY(int medDueCount READ medDueCount CONSTANT)
    Q_PROPERTY(QString leaveBy READ leaveBy CONSTANT)
    Q_PROPERTY(QString leaveByMeta READ leaveByMeta CONSTANT)
    Q_PROPERTY(QString locationTitle READ locationTitle CONSTANT)
    Q_PROPERTY(QString locationMeta READ locationMeta CONSTANT)
    Q_PROPERTY(QString slackLine READ slackLine CONSTANT)
    Q_PROPERTY(QString slackLabel READ slackLabel CONSTANT)
    Q_PROPERTY(int slackMinutes READ slackMinutes CONSTANT)
    Q_PROPERTY(QString allAboard READ allAboard CONSTANT)
    Q_PROPERTY(double distanceKm READ distanceKm CONSTANT)
    Q_PROPERTY(QString shipTimeLabel READ shipTimeLabel CONSTANT)
    Q_PROPERTY(QVariantList occasions READ occasions CONSTANT)
    Q_PROPERTY(QVariantList eveningRows READ eveningRows CONSTANT)
    Q_PROPERTY(QVariantList groupRows READ groupRows CONSTANT)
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
    QString ashoreMeta() const { return m_ashoreMeta; }
    QString needsLookTitle() const { return m_needsLookTitle; }
    QString needsLookMeta() const { return m_needsLookMeta; }
    QString cashTitle() const { return m_cashTitle; }
    QString cashMeta() const { return m_cashMeta; }
    int unreadCount() const { return m_unreadCount; }
    int offlinePending() const { return m_offlinePending; }
    int medDueCount() const { return m_medDueCount; }
    QString leaveBy() const { return m_leaveBy; }
    QString leaveByMeta() const { return m_leaveByMeta; }
    QString locationTitle() const { return m_locationTitle; }
    QString locationMeta() const { return m_locationMeta; }
    QString slackLine() const { return m_slackLine; }
    QString slackLabel() const { return m_slackLabel; }
    int slackMinutes() const { return m_slackMinutes; }
    QString allAboard() const { return m_allAboard; }
    double distanceKm() const { return m_distanceKm; }
    QString shipTimeLabel() const { return m_shipTimeLabel; }
    QVariantList occasions() const { return m_occasions; }
    QVariantList eveningRows() const { return m_eveningRows; }
    QVariantList groupRows() const { return m_groupRows; }
    QVariantList subtraction() const { return m_subtraction; }

private:
    void apply(const QJsonObject &obj);

    QString m_label{QStringLiteral("design fixture - not sync")};
    QString m_tripLabel{QStringLiteral("Norwegian Escape · Day 4")};
    QString m_scopeLabel{QStringLiteral("Trip")};
    QString m_scopeAccent{QStringLiteral("#0d7377")};
    int m_dayNumber{4};
    QString m_portTitle{QStringLiteral("Halifax, Canada")};
    QString m_weather{QStringLiteral("58°F · Light rain")};
    QString m_ashoreMeta{QStringLiteral("Ashore 8:00a – All aboard 4:30p\nAbout 6½ useful hours after the tender")};
    QString m_needsLookTitle{QStringLiteral("Passport check still open")};
    QString m_needsLookMeta{QStringLiteral("We ask early so there is time to renew if needed.")};
    QString m_cashTitle{QStringLiteral("You still need ~$80 CAD")};
    QString m_cashMeta{QStringLiteral("Small bills for taxis & market stalls")};
    int m_unreadCount{0};
    int m_offlinePending{0};
    int m_medDueCount{0};
    QString m_leaveBy{QStringLiteral("3:05")};
    QString m_leaveByMeta{QStringLiteral("All aboard 4:30 · 18 min walk + buffer")};
    QString m_locationTitle{QStringLiteral("You're near the Citadel")};
    QString m_locationMeta{QStringLiteral("Suggested: walk to pier · taxi if rain picks up")};
    QString m_slackLine{QStringLiteral("Plenty of time if you leave soon")};
    QString m_slackLabel{QStringLiteral("plenty")};
    int m_slackMinutes{80};
    QString m_allAboard{QStringLiteral("4:30")};
    double m_distanceKm{1.2};
    QString m_shipTimeLabel{QStringLiteral("ship time")};
    QVariantList m_occasions;
    QVariantList m_eveningRows;
    QVariantList m_groupRows;
    QVariantList m_subtraction;
};
