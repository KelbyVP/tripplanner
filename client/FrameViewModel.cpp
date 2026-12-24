#include "FrameViewModel.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "ChannelState.h"
#include "SyncChip.h"

#include <QVariantMap>

namespace {

FrameViewModel::SyncFlushHook &syncFlushHook()
{
    static FrameViewModel::SyncFlushHook hook;
    return hook;
}

const char *const kScopeAccents[] = {
    "#1F5C8B",
    "#8A5A17",
    "#2F6B4F",
    "#6B3D6E",
    "#8A3324",
    "#3E5C4B",
};
constexpr int kScopeAccentCount = 6;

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

FrameViewModel *FrameViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<FrameViewModel>(engine, [] {
        auto *instance = new FrameViewModel(nullptr);
        SessionInstall::fire(instance);
        return instance;
    });
}

void FrameViewModel::setSyncFlushHook(SyncFlushHook hook)
{
    syncFlushHook() = std::move(hook);
}

void FrameViewModel::requestSyncFlush()
{
    if (syncFlushHook())
        syncFlushHook()();
    emit syncFlushRequested();
}

QColor FrameViewModel::defaultScopeAccent(int index)
{
    const int safeIndex = (index < 0 ? 0 : index) % kScopeAccentCount;
    return QColor::fromString(QLatin1String(kScopeAccents[safeIndex]));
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

int FrameViewModel::activeScopeIndex() const
{
    for (int i = 0; i < m_scopes.size(); ++i) {
        if (m_scopes.at(i).id == m_activeWriteScopeId)
            return i;
    }
    return m_scopes.isEmpty() ? -1 : 0;
}

QVariantList FrameViewModel::scopes() const
{
    QVariantList out;
    for (int i = 0; i < m_scopes.size(); ++i) {
        const WriteScopeOption &opt = m_scopes.at(i);
        QVariantMap row;
        row.insert(QStringLiteral("id"), opt.id);
        row.insert(QStringLiteral("label"), opt.label);
        row.insert(QStringLiteral("accentColor"), opt.accentColor.name(QColor::HexRgb));
        row.insert(QStringLiteral("active"), opt.id == m_activeWriteScopeId);
        out.append(row);
    }
    return out;
}

QString FrameViewModel::scopeConfirmationLine() const
{
    const int idx = activeScopeIndex();
    if (idx < 0 || idx >= m_scopes.size())
        return {};
    const QString label = m_scopes.at(idx).label.trimmed();
    if (label.isEmpty())
        return {};
    return QStringLiteral("Writing to ") + label;
}

QColor FrameViewModel::scopeAccentColor() const
{
    const int idx = activeScopeIndex();
    if (idx >= 0 && idx < m_scopes.size() && m_scopes.at(idx).accentColor.isValid())
        return m_scopes.at(idx).accentColor;
    return defaultScopeAccent(0);
}

void FrameViewModel::setAvailableScopes(const QVariantList &scopes)
{
    QVector<WriteScopeOption> parsed;
    parsed.reserve(scopes.size());
    for (int i = 0; i < scopes.size(); ++i) {
        const QVariant &item = scopes.at(i);
        WriteScopeOption opt;
        if (item.typeId() == QMetaType::QVariantMap) {
            const QVariantMap map = item.toMap();
            opt.id = map.value(QStringLiteral("id")).toString().trimmed();
            opt.label = map.value(QStringLiteral("label")).toString().trimmed();
            if (opt.label.isEmpty())
                opt.label = map.value(QStringLiteral("name")).toString().trimmed();
            if (opt.id.isEmpty())
                opt.id = opt.label;
            const QString rawColor = map.value(QStringLiteral("accentColor")).toString().trimmed();
            if (!rawColor.isEmpty())
                opt.accentColor = QColor::fromString(rawColor);
        } else {
            opt.id = item.toString().trimmed();
            opt.label = opt.id;
        }
        if (opt.id.isEmpty() || opt.label.isEmpty())
            continue;
        if (!opt.accentColor.isValid())
            opt.accentColor = defaultScopeAccent(parsed.size());
        parsed.append(opt);
    }

    m_scopes = parsed;
    if (m_scopes.isEmpty()) {
        m_activeWriteScopeId.clear();
    } else if (activeScopeIndex() < 0
               || m_scopes.at(activeScopeIndex()).id != m_activeWriteScopeId) {
        m_activeWriteScopeId = m_scopes.first().id;
    }

    emit writeScopeChanged();
    applySnapshot();
}

bool FrameViewModel::selectWriteScope(const QString &scopeId)
{
    const QString target = scopeId.trimmed();
    if (target.isEmpty())
        return false;
    bool found = false;
    for (const WriteScopeOption &opt : m_scopes) {
        if (opt.id == target) {
            found = true;
            break;
        }
    }
    if (!found)
        return false;
    const bool changed = (m_activeWriteScopeId != target);
    m_activeWriteScopeId = target;
    if (changed) {
        emit writeScopeChanged();
        emit writeScopeSelected(m_activeWriteScopeId);
        applySnapshot();
    }
    return true;
}

QString FrameViewModel::cycleWriteScope()
{
    if (m_scopes.isEmpty())
        return {};
    const int current = activeScopeIndex();
    const int next = (current < 0) ? 0 : ((current + 1) % m_scopes.size());
    const QString nextId = m_scopes.at(next).id;
    selectWriteScope(nextId);
    return m_activeWriteScopeId;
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
        in.syncLine = SyncChip::compose(m_trips->state(), m_trips->occasionState(),
                                        int(m_trips->pending().size()));

        if (const DayRow *day = m_trips->visibleDay()) {
            in.scopeLabel = day->scope;
        }
    }
    const int scopeIdx = activeScopeIndex();
    if (scopeIdx >= 0 && scopeIdx < m_scopes.size())
        in.scopeLabel = m_scopes.at(scopeIdx).label;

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
