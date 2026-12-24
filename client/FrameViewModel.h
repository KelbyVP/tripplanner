#pragma once

#include "FrameChrome.h"
#include "ITripRepository.h"

#include <QColor>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <QVector>

#include <functional>

/// TDD 01 6.4.13, step 3.10, gap S22. The QML singleton `Chrome`, owner of the
/// app-spec 4.2 chrome: the trip line, the scope chip, the bell, and the status
/// strip. Navigation is the fourth part and the shell already draws it.
class FrameViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Chrome)
    QML_SINGLETON

public:
    enum SyncFault { NoSyncFault, OfflineSyncFault, FailedSyncFault };
    Q_ENUM(SyncFault)

    struct WriteScopeOption {
        QString id;
        QString label;
        QColor accentColor;
    };

    Q_PROPERTY(QString tripLine READ tripLine NOTIFY frameChanged)
    Q_PROPERTY(bool tripIsButton READ tripIsButton NOTIFY frameChanged)
    Q_PROPERTY(QString scopeLabel READ scopeLabel NOTIFY scopeLabelChanged)
    Q_PROPERTY(bool scopeLocked READ scopeLocked NOTIFY frameChanged)
    Q_PROPERTY(QString badgeText READ badgeText NOTIFY frameChanged)
    Q_PROPERTY(QString statusLine READ statusLine NOTIFY frameChanged)
    Q_PROPERTY(bool statusVisible READ statusVisible NOTIFY frameChanged)
    Q_PROPERTY(SyncFault syncFault READ syncFault NOTIFY frameChanged)

    Q_PROPERTY(QVariantList scopes READ scopes NOTIFY writeScopeChanged)
    Q_PROPERTY(QString activeWriteScopeId READ activeWriteScopeId NOTIFY writeScopeChanged)
    Q_PROPERTY(QString scopeConfirmationLine READ scopeConfirmationLine NOTIFY writeScopeChanged)
    Q_PROPERTY(QColor scopeAccentColor READ scopeAccentColor NOTIFY writeScopeChanged)
    Q_PROPERTY(bool hasScopeChoice READ hasScopeChoice NOTIFY writeScopeChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit FrameViewModel(QObject *parent);

    static FrameViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    static QColor defaultScopeAccent(int index);

    /// AppServices/SessionAttach installs the transport flush behind Ctrl+S.
    /// A null hook leaves the signal only, which is the test seam.
    using SyncFlushHook = std::function<void()>;
    static void setSyncFlushHook(SyncFlushHook hook);

    /// Non-owning. The only data seam. Null leaves an empty frame.
    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    /// Kelby 2026-09-22: one trip is still a button so create/select stay reachable.
    Q_INVOKABLE void setTripCount(int count);
    /// The inbox seam.
    void setUnreadCount(int count);

    QString tripLine() const { return m_row.tripLine; }
    bool tripIsButton() const { return m_row.tripIsButton; }
    QString scopeLabel() const { return m_row.scopeLabel; }
    bool scopeLocked() const { return m_row.scopeLocked; }
    QString badgeText() const { return m_row.badgeText; }
    QString statusLine() const { return m_row.statusLine; }
    bool statusVisible() const { return m_row.statusVisible; }
    SyncFault syncFault() const;

    QVariantList scopes() const;
    QString activeWriteScopeId() const { return m_activeWriteScopeId; }
    QString scopeConfirmationLine() const;
    QColor scopeAccentColor() const;
    bool hasScopeChoice() const { return m_scopes.size() > 1; }

    Q_INVOKABLE void setAvailableScopes(const QVariantList &scopes);
    Q_INVOKABLE bool selectWriteScope(const QString &scopeId);
    Q_INVOKABLE QString cycleWriteScope();
    Q_INVOKABLE void refresh();
    /// Ctrl+S when no dirty form is open: ask the sync channel to flush now.
    Q_INVOKABLE void requestSyncFlush();

signals:
    void frameChanged();
    void scopeLabelChanged();
    void writeScopeChanged();
    void writeScopeSelected(const QString &scopeId);
    void syncFlushRequested();

private:
    void applySnapshot();
    int activeScopeIndex() const;

    ITripRepository *m_trips{nullptr};
    int m_tripCount{1};
    int m_unreadCount{0};
    FrameChromeRow m_row;
    QVector<WriteScopeOption> m_scopes;
    QString m_activeWriteScopeId;
};
