#include "FrameViewModel.h"

#include "ChannelState.h"
#include "SyncChip.h"

namespace {

FrameViewModel::CreateAttach g_createAttach = nullptr;

bool sameRow(const FrameChromeRow &a, const FrameChromeRow &b)
{
    return a.tripLine == b.tripLine && a.tripIsButton == b.tripIsButton
        && a.scopeLabel == b.scopeLabel && a.scopeLocked == b.scopeLocked
        && a.badgeText == b.badgeText && a.statusLine == b.statusLine
        && a.statusVisible == b.statusVisible;
}

} // namespace

FrameViewModel::FrameViewModel(QObject *parent)
    : QObject(parent)
{
}

void FrameViewModel::setCreateAttach(CreateAttach fn)
{
    g_createAttach = fn;
}

FrameViewModel *FrameViewModel::create(QQmlEngine *, QJSEngine *)
{
    // One instance for every engine, on C++ ownership, matching Ports, Pack and
    // Memories: the frame is over every screen, so a second one would be a
    // second answer to the same question.
    static FrameViewModel *instance = nullptr;
    if (!instance) {
        instance = new FrameViewModel(nullptr);
        if (g_createAttach)
            g_createAttach(instance);
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void FrameViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_trips != repo) {
        if (m_trips)
            QObject::disconnect(&m_trips->notifier(), nullptr, this, nullptr);
        m_trips = repo;
        if (m_trips)
            QObject::connect(&m_trips->notifier(), &TripRepositorySignals::changed,
                             this, &FrameViewModel::applySnapshot);
    }
    applySnapshot();
}

void FrameViewModel::setTripCount(int count)
{
    m_tripCount = count;
    applySnapshot();
}

void FrameViewModel::setUnreadCount(int count)
{
    m_unreadCount = count;
    applySnapshot();
}

void FrameViewModel::refresh()
{
    applySnapshot();
}

FrameViewModel::SyncFault FrameViewModel::syncFault() const
{
    if (!m_trips)
        return NoSyncFault;
    switch (ChannelState::faultFor(m_trips->state(), m_trips->occasionState())) {
    case ChannelState::FailedSyncFault:
        return FailedSyncFault;
    case ChannelState::OfflineSyncFault:
        return OfflineSyncFault;
    case ChannelState::NoSyncFault:
        break;
    }
    return NoSyncFault;
}

void FrameViewModel::applySnapshot()
{
    FrameChromeInput in;
    in.tripCount = m_tripCount;
    in.unreadCount = m_unreadCount;
    if (m_trips) {
        const TripData &visible = m_trips->snapshot().visible;
        in.shipShortName = visible.shipShortName;
        in.dayNumber = visible.dayNumber;
        // Brief 13 C4. One body composes app-spec 5.2's strip for every screen
        // that shows it; the frame is now the third caller, not a third copy.
        in.syncLine = SyncChip::compose(m_trips->state(), m_trips->occasionState(),
                                        int(m_trips->pending().size()));

        if (const DayRow *day = m_trips->visibleDay()) {
            in.scopeLabel = day->scope;
        }
    }
    const FrameChromeRow row = composeFrameChrome(in);
    if (sameRow(row, m_row))
        return;

    const bool scopeChanged = (row.scopeLabel != m_row.scopeLabel);
    m_row = row;
    emit frameChanged();
    if (scopeChanged) {
        emit scopeLabelChanged();
    }
}
