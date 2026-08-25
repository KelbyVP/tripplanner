#pragma once

#include "LeaveByEngine.h"

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QVector>

/// Brief 13 K18, K19, K21, K26, K29, K30. The leave-by escalation, as four
/// time-only local alarms.
///
/// app-spec 11 makes this the one exception to "notification text is always
/// generic": every other notice on this trip is a server push whose title and
/// body are both "Something needs your attention", because push content is not
/// private. A leave-by alarm is raised by the device from its own timer, never
/// leaves the phone, and carries a time and nothing else - no place, no port,
/// no person, no agent, no ship. The four bodies below are locked (K26), and
/// tst_leave_by_notifier asserts that over every generated body rather than by
/// eye.
///
/// This class formats no clock. The two live bodies read {h12} straight off
/// snapshot.leaveByText, which is why Guard A's formatShip12 call-site list
/// does not move in this PR: a second format call here would be the copy that
/// guard exists to stop.
///
/// The Android half is deliberately absent (7b). IPlatformServices
/// (tdd-01 6.4.5) does not exist under client/src and the exact-alarm API is
/// unnamed, so declaring a stub with no implementation would be the "authored
/// but nothing imports it" shape. What ships here is the arithmetic, the
/// bodies, the record, and the seam - with the desktop no-op behind it.

/// One alarm: which of K26's four it is, the ship-clock minute it belongs to,
/// and the sentence it carries.
struct LeaveByTrigger
{
    QString id;
    int shipMin{0};
    QString body;
};

/// The operating system's alarm surface, as the four questions this client has
/// to ask it.
///
/// `supported` and `permitted` are two different facts and the page paints them
/// differently: a Windows build has no alarm surface at all and says
/// "not-scheduled" (K19), while an Android build whose permission was denied
/// says "off-no-permission" (K18) because the traveller can do something about
/// that one. Collapsing them would make Windows claim a permission it was never
/// offered.
class INotifierPlatform
{
public:
    virtual ~INotifierPlatform() = default;

    /// Can this build raise an operating-system alarm at all?
    virtual bool supported() const = 0;
    /// Has the traveller granted it?
    virtual bool permitted() const = 0;
    /// True only when the alarm is actually standing. A false answer must never
    /// be painted as "on" - a traveller who believes an alarm will fire, and
    /// gets none, is worse off than one who never expected it.
    virtual bool schedule(const QString &id, const QDateTime &whenUtc,
                          const QString &body) = 0;
    virtual void cancelAll() = 0;
};

/// K19. The process-wide desktop platform: Windows runs the engine and paints
/// the page, and schedules nothing. It is the default every LeaveByNotifier
/// starts with, so an un-wired notifier is silent rather than undefined.
INotifierPlatform *desktopNotifierPlatform();

/// The UTC instant a ship-clock minute names on `date`, given the offset the
/// snapshot was computed with. Invalid in, invalid out. A minute before ship
/// midnight belongs to the previous UTC day and says so rather than clamping.
///
/// Plain QDateTime arithmetic, never a clock body: no twelve-hour wrap, no pad,
/// no parse and no separator, so it is none of the shapes the Brief 12 guard
/// sweeps for and it puts no TimeDomain:: token in this file.
QDateTime triggerUtc(const QDate &date, int shipMin, int offsetMin);

class LeaveByNotifier
{
public:
    LeaveByNotifier();

    /// Pure. K26's four triggers for one snapshot, earliest first, or none at
    /// all for a day with no leave-by or no numeral to print.
    static QVector<LeaveByTrigger> triggersFor(const LeaveBySnapshot &snapshot);

    /// Where the fired record lives. Production passes the same directory the
    /// last-good snapshot uses; an empty root is a notifier that remembers
    /// nothing and writes nothing.
    void setRoot(const QString &root);
    /// A null platform is the desktop no-op, so no call site can null the seam.
    void setPlatform(INotifierPlatform *platform);

    /// <root>/yyyy-MM-dd.alarms.json, absolute. Empty for an empty root or an
    /// unusable date.
    QString filePath(const QDate &date) const;

    /// Brings the operating system in line with one snapshot and answers with
    /// the state the page paints: "on", "off-no-permission", or "not-scheduled".
    ///
    /// Cancels rather than schedules when there is no leave-by or the slack is
    /// not live (K18, K30). Drops every trigger at or before `nowUtc`, so a
    /// launch in the afternoon cannot burst the morning's alarms. Never
    /// schedules an id this date already fired.
    QString sync(const LeaveBySnapshot &snapshot, const LeaveByInputs &inputs,
                 const QDateTime &nowUtc);

private:
    QString m_root;
    INotifierPlatform *m_platform;
};
