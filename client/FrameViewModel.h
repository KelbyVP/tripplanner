#pragma once

#include "FrameChrome.h"
#include "ITripRepository.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>

/// TDD 01 6.4.13, step 3.10, gap S22. The QML singleton `Chrome`, owner of the
/// app-spec 4.2 chrome: the trip line, the scope chip, the bell, and the status
/// strip. Navigation is the fourth part and the shell already draws it.
///
/// The class is `FrameViewModel`; the QML element is `Chrome`, because
/// QtQuick.Controls already exports a type called `Frame` and a screen that
/// imported both would get whichever the resolver preferred.
///
/// Painter only. The repository answers the trip and the sync state,
/// kit/FrameChrome composes every string, and this class holds no rule of its
/// own - not even the one that decides an empty value paints nothing.
///
/// What the frame does NOT paint today, and why: the scope chip stays absent
/// because no scope row reaches the client until the adopted store lands
/// (steps 3.5 / 5.1), and inventing a chip would state a privacy boundary that
/// does not exist. The bell stays silent because there is no inbox yet;
/// `setUnreadCount` is the seam the inbox will push through, and the Memories
/// review count keeps its own badge on the nav bar, per app-spec 4.2's rule
/// that exactly one destination carries one.
class FrameViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Chrome)
    QML_SINGLETON

public:
    enum SyncFault { NoSyncFault, OfflineSyncFault, FailedSyncFault };
    Q_ENUM(SyncFault)

    Q_PROPERTY(QString tripLine READ tripLine NOTIFY frameChanged)
    Q_PROPERTY(bool tripIsButton READ tripIsButton NOTIFY frameChanged)
    Q_PROPERTY(QString scopeLabel READ scopeLabel NOTIFY scopeLabelChanged)
    Q_PROPERTY(bool scopeLocked READ scopeLocked NOTIFY frameChanged)
    Q_PROPERTY(QString badgeText READ badgeText NOTIFY frameChanged)
    Q_PROPERTY(QString statusLine READ statusLine NOTIFY frameChanged)
    Q_PROPERTY(bool statusVisible READ statusVisible NOTIFY frameChanged)
    Q_PROPERTY(SyncFault syncFault READ syncFault NOTIFY frameChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit FrameViewModel(QObject *parent);

    static FrameViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    using CreateAttach = void (*)(FrameViewModel *);
    static void setCreateAttach(CreateAttach fn);

    /// Non-owning. The only data seam. Null leaves an empty frame.
    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    /// Kelby 2026-09-22: one trip is still a button so create/select stay reachable.
    Q_INVOKABLE void setTripCount(int count);
    /// The inbox seam. Nothing pushes it yet, so the bell is silent.
    void setUnreadCount(int count);

    QString tripLine() const { return m_row.tripLine; }
    bool tripIsButton() const { return m_row.tripIsButton; }
    QString scopeLabel() const { return m_row.scopeLabel; }
    bool scopeLocked() const { return m_row.scopeLocked; }
    QString badgeText() const { return m_row.badgeText; }
    QString statusLine() const { return m_row.statusLine; }
    bool statusVisible() const { return m_row.statusVisible; }
    SyncFault syncFault() const;

    Q_INVOKABLE void refresh();

signals:
    void frameChanged();
    void scopeLabelChanged();

private:
    void applySnapshot();

    ITripRepository *m_trips{nullptr};
    int m_tripCount{1};
    int m_unreadCount{0};
    FrameChromeRow m_row;
};
