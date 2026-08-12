#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class FixtureTrip;

// ViewModel: C++ properties only — no Qt UI types in logic (Brief 06 K7).
class TodayViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString tripLabel READ tripLabel NOTIFY changed)
    Q_PROPERTY(QString scopeLabel READ scopeLabel NOTIFY changed)
    Q_PROPERTY(QString scopeAccent READ scopeAccent NOTIFY changed)
    Q_PROPERTY(int dayNumber READ dayNumber NOTIFY changed)
    Q_PROPERTY(QString portTitle READ portTitle NOTIFY changed)
    Q_PROPERTY(QString weather READ weather NOTIFY changed)
    Q_PROPERTY(QString ashoreMeta READ ashoreMeta NOTIFY changed)
    Q_PROPERTY(QString needsLookTitle READ needsLookTitle NOTIFY changed)
    Q_PROPERTY(QString needsLookMeta READ needsLookMeta NOTIFY changed)
    Q_PROPERTY(QString cashTitle READ cashTitle NOTIFY changed)
    Q_PROPERTY(QString cashMeta READ cashMeta NOTIFY changed)
    Q_PROPERTY(int unreadCount READ unreadCount NOTIFY changed)
    Q_PROPERTY(int offlinePending READ offlinePending NOTIFY changed)
    Q_PROPERTY(int medDueCount READ medDueCount NOTIFY changed)
    Q_PROPERTY(QString leaveBy READ leaveBy NOTIFY changed)
    Q_PROPERTY(QString slackLabel READ slackLabel NOTIFY changed)
    Q_PROPERTY(int slackMinutes READ slackMinutes NOTIFY changed)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner CONSTANT)
    Q_PROPERTY(QVariantList occasions READ occasions NOTIFY changed)
    Q_PROPERTY(QVariantList eveningRows READ eveningRows NOTIFY changed)
    Q_PROPERTY(bool captureVisible READ captureVisible CONSTANT)

public:
    explicit TodayViewModel(QObject *parent = nullptr);

    void setFixture(FixtureTrip *fixture);

    QString tripLabel() const;
    QString scopeLabel() const;
    QString scopeAccent() const;
    int dayNumber() const;
    QString portTitle() const;
    QString weather() const;
    QString ashoreMeta() const;
    QString needsLookTitle() const;
    QString needsLookMeta() const;
    QString cashTitle() const;
    QString cashMeta() const;
    int unreadCount() const;
    int offlinePending() const;
    int medDueCount() const;
    QString leaveBy() const;
    QString slackLabel() const;
    int slackMinutes() const;
    QString fixtureBanner() const { return QStringLiteral("design fixture - not sync"); }
    QVariantList occasions() const;
    QVariantList eveningRows() const;
    bool captureVisible() const { return false; }

    Q_INVOKABLE void occasionTapped(int index);

signals:
    void changed();
    void openLeaveByRequested();

private:
    FixtureTrip *m_fixture{nullptr};
};
