#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>

/// The shell's tab, overlay stack, and sheet. AppFrame reads and writes this
/// object. Screens keep the names they already had; the values live here.
///
/// One instance for every engine, the same way Chrome is registered. A second
/// object would be a second answer to which tab is showing.
class NavigationState : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(NavigationState)
    QML_SINGLETON

    Q_PROPERTY(QString tab READ tab NOTIFY tabChanged)
    Q_PROPERTY(QStringList stack READ stack NOTIFY stackChanged)
    Q_PROPERTY(QString sheet READ sheet NOTIFY sheetChanged)
    Q_PROPERTY(QString screeningDay READ screeningDay NOTIFY screeningDayChanged)
    Q_PROPERTY(bool leaveByOpen READ leaveByOpen NOTIFY stackChanged)
    Q_PROPERTY(bool captureOpen READ captureOpen NOTIFY stackChanged)
    Q_PROPERTY(bool screeningOpen READ screeningOpen NOTIFY stackChanged)
    Q_PROPERTY(bool readinessOpen READ readinessOpen NOTIFY stackChanged)
    Q_PROPERTY(bool inTownOpen READ inTownOpen NOTIFY stackChanged)
    Q_PROPERTY(bool settingsOpen READ settingsOpen NOTIFY stackChanged)

public:
    explicit NavigationState(QObject *parent);

    static NavigationState *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    QString tab() const { return m_tab; }
    QStringList stack() const { return m_stack; }
    QString sheet() const { return m_sheet; }
    QString screeningDay() const { return m_screeningDay; }

    bool leaveByOpen() const { return overlayOpen(QStringLiteral("leaveby")); }
    bool captureOpen() const { return overlayOpen(QStringLiteral("capture")); }
    bool screeningOpen() const { return overlayOpen(QStringLiteral("screening")); }
    bool readinessOpen() const { return overlayOpen(QStringLiteral("readiness")); }
    bool inTownOpen() const { return overlayOpen(QStringLiteral("intown")); }
    bool settingsOpen() const { return overlayOpen(QStringLiteral("settings")); }

    /// Apply a launch page. A tab clears the stack. An overlay rests on the
    /// tab it covers. An unknown id leaves the tab empty.
    Q_INVOKABLE bool seed(const QString &page);
    Q_INVOKABLE void setTab(const QString &tab);
    /// A tab tap. Closes the overlays a tap closes. Readiness stays, because
    /// that sub-tab is the pack page's own control.
    Q_INVOKABLE void presentTab(const QString &tab);
    Q_INVOKABLE bool overlayOpen(const QString &id) const;
    Q_INVOKABLE void openOverlay(const QString &id);
    Q_INVOKABLE void closeOverlay(const QString &id);
    Q_INVOKABLE void setSheet(const QString &sheet);
    Q_INVOKABLE void setScreeningDay(const QString &day);
    Q_INVOKABLE QString top() const;
    /// Clear the sheet first. With no sheet, pop the top overlay.
    Q_INVOKABLE void back();

signals:
    void tabChanged();
    void stackChanged();
    void sheetChanged();
    void screeningDayChanged();

private:
    void applyTab(const QString &tab);
    void applyStack(const QStringList &stack);
    void applySheet(const QString &sheet);
    void applyScreeningDay(const QString &day);

    QString m_tab;
    QStringList m_stack;
    QString m_sheet;
    QString m_screeningDay;
};
