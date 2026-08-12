#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class FixtureTrip;

// Leave-by design fixture ViewModel — no Qt UI types in logic (K7).
class LeaveByViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString leaveBy READ leaveBy NOTIFY changed)
    Q_PROPERTY(QString slackLabel READ slackLabel NOTIFY changed)
    Q_PROPERTY(int slackMinutes READ slackMinutes NOTIFY changed)
    Q_PROPERTY(QString allAboard READ allAboard NOTIFY changed)
    Q_PROPERTY(double distanceKm READ distanceKm NOTIFY changed)
    Q_PROPERTY(QString shipTimeLabel READ shipTimeLabel NOTIFY changed)
    Q_PROPERTY(QVariantList subtraction READ subtraction NOTIFY changed)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner CONSTANT)
    Q_PROPERTY(QString primaryAction READ primaryAction NOTIFY alertChanged)
    Q_PROPERTY(QString borderState READ borderState NOTIFY alertChanged)
    Q_PROPERTY(int demoOffsetMinutes READ demoOffsetMinutes WRITE setDemoOffsetMinutes NOTIFY alertChanged)

public:
    explicit LeaveByViewModel(QObject *parent = nullptr);

    void setFixture(FixtureTrip *fixture);

    QString leaveBy() const;
    QString slackLabel() const;
    int slackMinutes() const;
    QString allAboard() const;
    double distanceKm() const;
    QString shipTimeLabel() const;
    QVariantList subtraction() const;
    QString fixtureBanner() const { return QStringLiteral("design fixture - not sync"); }
    QString primaryAction() const;
    QString borderState() const; // ok | warn | alert
    int demoOffsetMinutes() const { return m_demoOffsetMinutes; }
    void setDemoOffsetMinutes(int minutes);

    Q_INVOKABLE void setDemoState(const QString &state);

signals:
    void changed();
    void alertChanged();

private:
    int effectiveSlack() const;

    FixtureTrip *m_fixture{nullptr};
    int m_demoOffsetMinutes{0}; // positive = less slack (clock advanced)
};
