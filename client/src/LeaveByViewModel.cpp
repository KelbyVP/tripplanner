#include "LeaveByViewModel.h"
#include "FixtureTrip.h"

LeaveByViewModel::LeaveByViewModel(QObject *parent)
    : QObject(parent)
{
}

void LeaveByViewModel::setFixture(FixtureTrip *fixture)
{
    m_fixture = fixture;
    emit changed();
    emit alertChanged();
}

QString LeaveByViewModel::leaveBy() const
{
    return m_fixture ? m_fixture->leaveBy() : QString();
}

QString LeaveByViewModel::leaveByMeta() const
{
    return m_fixture ? m_fixture->leaveByMeta() : QString();
}

QString LeaveByViewModel::locationTitle() const
{
    return m_fixture ? m_fixture->locationTitle() : QString();
}

QString LeaveByViewModel::locationMeta() const
{
    return m_fixture ? m_fixture->locationMeta() : QString();
}

QString LeaveByViewModel::slackLine() const
{
    return m_fixture ? m_fixture->slackLine() : QString();
}

QString LeaveByViewModel::slackLabel() const
{
    const int m = effectiveSlack();
    if (m <= 0)
        return QStringLiteral("0m");
    const int h = m / 60;
    const int r = m % 60;
    if (h > 0)
        return QStringLiteral("%1h %2m").arg(h).arg(r);
    return QStringLiteral("%1m").arg(r);
}

int LeaveByViewModel::slackMinutes() const
{
    return effectiveSlack();
}

QString LeaveByViewModel::allAboard() const
{
    return m_fixture ? m_fixture->allAboard() : QString();
}

double LeaveByViewModel::distanceKm() const
{
    return m_fixture ? m_fixture->distanceKm() : 0.0;
}

QString LeaveByViewModel::shipTimeLabel() const
{
    return m_fixture ? m_fixture->shipTimeLabel() : QStringLiteral("ship time");
}

QVariantList LeaveByViewModel::subtraction() const
{
    return m_fixture ? m_fixture->subtraction() : QVariantList{};
}

QVariantList LeaveByViewModel::groupRows() const
{
    return m_fixture ? m_fixture->groupRows() : QVariantList{};
}

int LeaveByViewModel::effectiveSlack() const
{
    const int base = m_fixture ? m_fixture->slackMinutes() : 0;
    return base - m_demoOffsetMinutes;
}

QString LeaveByViewModel::borderState() const
{
    const int m = effectiveSlack();
    if (m < 0)
        return QStringLiteral("alert");
    if (m < 30)
        return QStringLiteral("warn");
    return QStringLiteral("ok");
}

QString LeaveByViewModel::primaryAction() const
{
    if (borderState() == QLatin1String("alert"))
        return QStringLiteral("Take a taxi");
    return QStringLiteral("Start back");
}

void LeaveByViewModel::setDemoOffsetMinutes(int minutes)
{
    if (m_demoOffsetMinutes == minutes)
        return;
    m_demoOffsetMinutes = minutes;
    emit alertChanged();
    emit changed();
}

void LeaveByViewModel::setDemoState(const QString &state)
{
    if (state == QLatin1String("ok"))
        setDemoOffsetMinutes(0);
    else if (state == QLatin1String("warn"))
        setDemoOffsetMinutes(m_fixture ? m_fixture->slackMinutes() - 20 : 60);
    else if (state == QLatin1String("alert"))
        setDemoOffsetMinutes(m_fixture ? m_fixture->slackMinutes() + 5 : 85);
}
