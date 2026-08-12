#include "TodayViewModel.h"
#include "FixtureTrip.h"

TodayViewModel::TodayViewModel(QObject *parent)
    : QObject(parent)
{
}

void TodayViewModel::setFixture(FixtureTrip *fixture)
{
    m_fixture = fixture;
    emit changed();
}

QString TodayViewModel::tripLabel() const
{
    return m_fixture ? m_fixture->tripLabel() : QString();
}

QString TodayViewModel::scopeLabel() const
{
    return m_fixture ? m_fixture->scopeLabel() : QString();
}

QString TodayViewModel::scopeAccent() const
{
    return m_fixture ? m_fixture->scopeAccent() : QStringLiteral("#0d7377");
}

int TodayViewModel::dayNumber() const
{
    return m_fixture ? m_fixture->dayNumber() : 0;
}

QString TodayViewModel::portTitle() const
{
    return m_fixture ? m_fixture->portTitle() : QString();
}

QString TodayViewModel::weather() const
{
    return m_fixture ? m_fixture->weather() : QString();
}

QString TodayViewModel::ashoreMeta() const
{
    return m_fixture ? m_fixture->ashoreMeta() : QString();
}

QString TodayViewModel::needsLookTitle() const
{
    return m_fixture ? m_fixture->needsLookTitle() : QString();
}

QString TodayViewModel::needsLookMeta() const
{
    return m_fixture ? m_fixture->needsLookMeta() : QString();
}

QString TodayViewModel::cashTitle() const
{
    return m_fixture ? m_fixture->cashTitle() : QString();
}

QString TodayViewModel::cashMeta() const
{
    return m_fixture ? m_fixture->cashMeta() : QString();
}

int TodayViewModel::unreadCount() const
{
    return m_fixture ? m_fixture->unreadCount() : 0;
}

int TodayViewModel::offlinePending() const
{
    return m_fixture ? m_fixture->offlinePending() : 0;
}

int TodayViewModel::medDueCount() const
{
    return m_fixture ? m_fixture->medDueCount() : 0;
}

QString TodayViewModel::leaveBy() const
{
    return m_fixture ? m_fixture->leaveBy() : QString();
}

QString TodayViewModel::slackLabel() const
{
    return m_fixture ? m_fixture->slackLabel() : QString();
}

int TodayViewModel::slackMinutes() const
{
    return m_fixture ? m_fixture->slackMinutes() : 0;
}

QVariantList TodayViewModel::occasions() const
{
    return m_fixture ? m_fixture->occasions() : QVariantList{};
}

QVariantList TodayViewModel::eveningRows() const
{
    return m_fixture ? m_fixture->eveningRows() : QVariantList{};
}

void TodayViewModel::occasionTapped(int)
{
}
