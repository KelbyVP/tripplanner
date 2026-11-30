#include "LeaveByNotifier.h"

#include "JsonFileStore.h"
#include "platform/INotifierPlatform.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <QStringList>
#include <QTime>
#include <QTimeZone>

namespace {

const QString kOn = QStringLiteral("on");
const QString kOffNoPermission = QStringLiteral("off-no-permission");
const QString kNotScheduled = QStringLiteral("not-scheduled");

const QString kDateKey = QStringLiteral("date");
const QString kLeaveByMinKey = QStringLiteral("leave_by_min");
const QString kFiredKey = QStringLiteral("fired");

/// K19. Windows runs the engine and paints the page. It raises no alarm, shows
/// no desktop toast, and - because it has no alarm surface at all - reports
/// itself unsupported rather than unpermitted, so the page says "not-scheduled"
/// instead of blaming a permission the traveller was never asked for.
///
/// It lives in this file rather than in one of its own on purpose: a file
/// holding four one-line bodies would sit at the bottom of the coverage report
/// and drag the floor down for no reader. Its own test case constructs this
/// object and drives all four methods, because dead code in a shared file is
/// still dead.
class DesktopNotifierPlatform : public INotifierPlatform
{
public:
    bool supported() const override { return false; }
    bool permitted() const override { return false; }

    bool schedule(const QString &, const QDateTime &, const QString &) override
    {
        return false;
    }

    void cancelAll() override {}
};

} // namespace

INotifierPlatform *desktopNotifierPlatform()
{
    static DesktopNotifierPlatform platform;
    return &platform;
}

QDateTime triggerUtc(const QDate &date, int shipMin, int offsetMin)
{
    if (!date.isValid())
        return {};
    // Ship midnight, expressed as a UTC-spec instant so the device zone cannot
    // reach the answer, then walked forward by the ship minute and back by the
    // offset that ship clock runs at. A minute before ship midnight lands on
    // the previous UTC day, which is the truth rather than a clamp.
    const QDateTime shipMidnight(date, QTime(0, 0), QTimeZone::UTC);
    return shipMidnight.addSecs(static_cast<qint64>(shipMin - offsetMin) * 60);
}

LeaveByNotifier::LeaveByNotifier()
    : m_platform(desktopNotifierPlatform())
{
}

QVector<LeaveByTrigger> LeaveByNotifier::triggersFor(const LeaveBySnapshot &snapshot)
{
    // A snapshot with no numeral would compose "Start back. Leave-by ." - a
    // sentence with a hole in it - so it yields no triggers at all instead.
    if (!snapshot.hasLeaveBy || snapshot.leaveByText.isEmpty())
        return {};

    const int leaveByMin = snapshot.leaveByMin;
    const QString h12 = snapshot.leaveByText;
    // K26, locked. {h12} is the snapshot's own numeral, never a second format
    // call: this file spells no clock, so Guard A's formatShip12 list does not
    // move for it. The last trigger is the first minute the slack is below
    // zero, so "Behind." lands once the leave-by has gone by rather than on it.
    return {
        {QStringLiteral("120"), leaveByMin - 120,
         QStringLiteral("Start back in 2 hours.")},
        {QStringLiteral("30"), leaveByMin - 30,
         QStringLiteral("Start back in 30 minutes.")},
        {QStringLiteral("0"), leaveByMin,
         QStringLiteral("Start back. Leave-by %1.").arg(h12)},
        {QStringLiteral("neg"), leaveByMin + 1,
         QStringLiteral("Behind. Leave-by was %1.").arg(h12)},
    };
}

void LeaveByNotifier::setRoot(const QString &root)
{
    m_root = root.isEmpty() ? QString()
                            : QDir::cleanPath(QFileInfo(root).absoluteFilePath());
}

void LeaveByNotifier::setPlatform(INotifierPlatform *platform)
{
    m_platform = platform ? platform : desktopNotifierPlatform();
}

QString LeaveByNotifier::filePath(const QDate &date) const
{
    if (m_root.isEmpty() || !date.isValid())
        return QString();
    // Qt::ISODate is an enum, so the date key carries no format literal and no
    // time part - this file spells no clock (Brief 12 Guard B).
    return QDir(m_root).filePath(date.toString(Qt::ISODate)
                                 + QStringLiteral(".alarms.json"));
}

QString LeaveByNotifier::sync(const LeaveBySnapshot &snapshot,
                              const LeaveByInputs &inputs,
                              const QDateTime &nowUtc)
{
    // K19. A build with no alarm surface never touches the seam. It cancels
    // nothing either, because it has never set anything.
    if (!m_platform->supported())
        return kNotScheduled;

    const QVector<LeaveByTrigger> triggers = triggersFor(snapshot);
    // K18, K30. No leave-by, no live ship clock, or no offset to convert with:
    // whatever is standing belongs to a day this screen can no longer speak
    // for, so it goes. slackLive is what keeps an August desktop from firing
    // "Behind." the moment the app opens.
    if (triggers.isEmpty() || !snapshot.slackLive || !inputs.segmentTimeOffsetMin) {
        m_platform->cancelAll();
        return kNotScheduled;
    }

    // A denied permission is a painted state, not a log line, and it is not
    // the same state as a build that cannot raise alarms at all.
    if (!m_platform->permitted())
        return kOffNoPermission;

    const int offsetMin = *inputs.segmentTimeOffsetMin;
    const QString path = filePath(inputs.date);

    QSet<QString> fired;
    QJsonObject stored;
    if (!path.isEmpty() && JsonFileStore::read(path, &stored)) {
        if (stored.value(kDateKey).toString() == inputs.date.toString(Qt::ISODate)
            && stored.value(kLeaveByMinKey).toInt(-1) == snapshot.leaveByMin) {
            const QJsonArray ids = stored.value(kFiredKey).toArray();
            for (const QJsonValue &value : ids)
                fired.insert(value.toString());
        } else {
            // The record names another answer, so the alarms standing against
            // it are for a leave-by this build no longer gives. Clear them
            // before setting the new ones, rather than letting both ring.
            m_platform->cancelAll();
        }
    }

    bool changed = false;
    int standing = 0;
    for (const LeaveByTrigger &trigger : triggers) {
        // slackLive above already proved the date and the offset, so every
        // instant here is a real one.
        const QDateTime whenUtc = triggerUtc(inputs.date, trigger.shipMin, offsetMin);
        // At or before now is gone. An alarm set for the instant it is being
        // set never rings, and a morning trigger replayed at teatime is the
        // catch-up burst K30 forbids.
        if (whenUtc <= nowUtc)
            continue;
        if (!fired.contains(trigger.id)) {
            // "on" only after the platform confirms. A refused schedule leaves
            // the id unrecorded, so the next run tries it again and the page
            // does not claim an alarm nobody set.
            if (!m_platform->schedule(trigger.id, whenUtc, trigger.body))
                continue;
            fired.insert(trigger.id);
            changed = true;
        }
        ++standing;
    }

    if (changed && !path.isEmpty()) {
        QStringList ids(fired.constBegin(), fired.constEnd());
        ids.sort();
        QJsonObject body;
        body.insert(kDateKey, inputs.date.toString(Qt::ISODate));
        body.insert(kLeaveByMinKey, snapshot.leaveByMin);
        body.insert(kFiredKey, QJsonArray::fromStringList(ids));
        JsonFileStore::write(path, body);
    }

    return standing > 0 ? kOn : kNotScheduled;
}
