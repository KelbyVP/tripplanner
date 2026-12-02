#pragma once

#include <QDateTime>
#include <QString>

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
