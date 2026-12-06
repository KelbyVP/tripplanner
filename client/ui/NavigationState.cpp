#include "ui/NavigationState.h"

#include "QmlSingleton.h"

#include "DestinationCatalogue.h"

NavigationState::NavigationState(QObject *parent)
    : QObject(parent)
{
}

NavigationState *NavigationState::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<NavigationState>(engine, [] {
        return new NavigationState(nullptr);
    });
}

bool NavigationState::seed(const QString &page)
{
    const QString nextTab = DestinationCatalogue::tabUnder(page);
    QStringList nextStack;
    if (DestinationCatalogue::hasOverlay(page))
        nextStack.append(page);
    const bool same = nextTab == m_tab && nextStack == m_stack && m_sheet.isEmpty()
        && m_screeningDay.isEmpty();
    if (same)
        return true;
    applyTab(nextTab);
    applyStack(nextStack);
    applySheet(QString());
    applyScreeningDay(QString());
    return true;
}

void NavigationState::setTab(const QString &tab)
{
    applyTab(tab);
}

void NavigationState::presentTab(const QString &tab)
{
    applyTab(tab);
    QStringList next = m_stack;
    const QStringList drop{
        QStringLiteral("leaveby"),
        QStringLiteral("capture"),
        QStringLiteral("screening"),
        QStringLiteral("intown"),
        QStringLiteral("settings"),
    };
    for (const QString &id : drop)
        next.removeAll(id);
    applyStack(next);
    applyScreeningDay(QString());
}

bool NavigationState::overlayOpen(const QString &id) const
{
    return m_stack.contains(id);
}

void NavigationState::openOverlay(const QString &id)
{
    if (id.isEmpty() || m_stack.contains(id))
        return;
    QStringList next = m_stack;
    next.append(id);
    applyStack(next);
}

void NavigationState::closeOverlay(const QString &requested)
{
    // back() hands in a reference into m_stack. applyStack replaces m_stack
    // and frees that string, so the id is copied before anything is applied.
    const QString id = requested;
    if (m_stack.contains(id)) {
        QStringList next = m_stack;
        next.removeAll(id);
        applyStack(next);
    }
    if (id == QLatin1String("screening"))
        applyScreeningDay(QString());
}

void NavigationState::setSheet(const QString &sheet)
{
    applySheet(sheet);
}

void NavigationState::setScreeningDay(const QString &day)
{
    applyScreeningDay(day);
}

QString NavigationState::top() const
{
    return m_stack.isEmpty() ? QString() : m_stack.constLast();
}

void NavigationState::back()
{
    if (!m_sheet.isEmpty()) {
        applySheet(QString());
        return;
    }
    if (m_stack.isEmpty())
        return;
    closeOverlay(m_stack.constLast());
}

void NavigationState::applyTab(const QString &tab)
{
    if (m_tab == tab)
        return;
    m_tab = tab;
    emit tabChanged();
}

void NavigationState::applyStack(const QStringList &stack)
{
    if (m_stack == stack)
        return;
    m_stack = stack;
    emit stackChanged();
}

void NavigationState::applySheet(const QString &sheet)
{
    if (m_sheet == sheet)
        return;
    m_sheet = sheet;
    emit sheetChanged();
}

void NavigationState::applyScreeningDay(const QString &day)
{
    if (m_screeningDay == day)
        return;
    m_screeningDay = day;
    emit screeningDayChanged();
}
