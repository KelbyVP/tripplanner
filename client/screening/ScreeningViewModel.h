#pragma once

#include "media/ICaptureCatalog.h"
#include "screening/IScreenMediaSource.h"
#include "media/ScreenVerdict.h"
#include "screening/ScreeningService.h"

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

#include <functional>

/// One item in one of the two groups, finished. QML paints these fields and
/// composes nothing: there is no percentage here (Brief 18 K29) and no category
/// token either - `reasonLine` is the sentence the traveler reads.
struct ProposedRowView {
    QString id;
    QString kindLabel;
    QString caption;
    QString poster;
    QString dayDate;
    /// Empty whenever the app has nothing more to say. See
    /// ScreeningViewModel::reasonLineFor for when that is, and why.
    QString reasonLine;
    bool overridden{false};
    int flaggedMs{-1};
    QString flaggedTimeLabel;
    QString flaggedPoster;
    bool shared{false};
};

class ProposedListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        KindLabelRole,
        CaptionRole,
        PosterRole,
        DayDateRole,
        ReasonLineRole,
        OverriddenRole,
        FlaggedMsRole,
        FlaggedTimeLabelRole,
        FlaggedPosterRole,
        SharedRole
    };
    explicit ProposedListModel(QObject *parent = nullptr);
    void setRows(const QVector<ProposedRowView> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<ProposedRowView> m_rows;
};

/// Brief 19 PR 5. The proposed-share gallery (product-spec 10.7): `Proposed`
/// on one side, `Held back` with a reason on the other, and an override the
/// traveler may take on one held-back item at a time.
///
/// K11. Screening runs here, when the traveler opens this gallery, over the set
/// being promoted. It is never on the capture path, and this class never
/// touches a capture as it is taken.
///
/// K10. It is a reader. It computes verdicts, holds them for as long as the
/// gallery is open, and writes none of them - not to the index, not to the
/// wire. A label is as sensitive as the photo it describes.
///
/// K3 and K7 decide what this screen looks like on the build that ships:
/// `NullScreenBackend` is installed, `ready()` is false, every item is held
/// back and `Proposed` is empty. That is not a degraded mode to apologise for;
/// it is the honest report of an app that cannot yet classify anything.
class ScreeningViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Screening)
    QML_SINGLETON

    Q_PROPERTY(QAbstractItemModel *proposed READ proposed NOTIFY groupsChanged)
    Q_PROPERTY(QAbstractItemModel *heldBack READ heldBack NOTIFY groupsChanged)
    Q_PROPERTY(int proposedCount READ proposedCount NOTIFY groupsChanged)
    Q_PROPERTY(int heldBackCount READ heldBackCount NOTIFY groupsChanged)
    Q_PROPERTY(bool hasItems READ hasItems NOTIFY groupsChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY groupsChanged)
    Q_PROPERTY(QString pageTitle READ pageTitle CONSTANT)
    Q_PROPERTY(QString proposedTitle READ proposedTitle CONSTANT)
    Q_PROPERTY(QString heldBackTitle READ heldBackTitle CONSTANT)
    Q_PROPERTY(QString proposedEmptyLine READ proposedEmptyLine CONSTANT)
    Q_PROPERTY(QString heldBackEmptyLine READ heldBackEmptyLine CONSTANT)
    Q_PROPERTY(QString overrideLabel READ overrideLabel CONSTANT)
    Q_PROPERTY(QString undoLabel READ undoLabel CONSTANT)
    Q_PROPERTY(QString overriddenLabel READ overriddenLabel CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)
    Q_PROPERTY(QString notReadyLine READ notReadyLine NOTIFY groupsChanged)
    Q_PROPERTY(QString proposedTabLabel READ proposedTabLabel NOTIFY groupsChanged)
    Q_PROPERTY(QString heldBackTabLabel READ heldBackTabLabel NOTIFY groupsChanged)
    Q_PROPERTY(QString targetScope READ targetScope WRITE setTargetScope NOTIFY targetScopeChanged)
    Q_PROPERTY(QString audienceLine READ audienceLine NOTIFY targetScopeChanged)
    Q_PROPERTY(bool showFirstNotice READ showFirstNotice NOTIFY noticeChanged)
    Q_PROPERTY(QString firstNoticeLine READ firstNoticeLine CONSTANT)
    Q_PROPERTY(QString dismissNoticeLabel READ dismissNoticeLabel CONSTANT)
    Q_PROPERTY(QString approveLabel READ approveLabel NOTIFY groupsChanged)
    Q_PROPERTY(QString revokeLabel READ revokeLabel CONSTANT)
    Q_PROPERTY(QString previewItemId READ previewItemId NOTIFY previewChanged)
    Q_PROPERTY(QString previewPoster READ previewPoster NOTIFY previewChanged)
    Q_PROPERTY(QString previewTimeLine READ previewTimeLine NOTIFY previewChanged)
    Q_PROPERTY(QStringList lastApprovedIds READ lastApprovedIds NOTIFY groupsChanged)

public:
    using SharePersistHook = std::function<bool(ICaptureCatalog *, const QString &id,
                                                const QString &targetScope, bool shared)>;

    explicit ScreeningViewModel(QObject *parent);

    static ScreeningViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    static void setSharePersistHook(SharePersistHook hook);

    /// The parts the production composition root owns: the service (backend
    /// plus Tier 0) and the decode seam. Installed once in `app/main.cpp` and
    /// applied by `create`, matching CaptureController::setProductionMedia.
    static void setProductionParts(ScreeningService *service, const IScreenMediaSource *media);

    void setIndex(ICaptureCatalog *index);
    ICaptureCatalog *index() const { return m_index; }
    void setService(ScreeningService *service);
    void setMedia(const IScreenMediaSource *media);

    QAbstractItemModel *proposed() const;
    QAbstractItemModel *heldBack() const;
    int proposedCount() const;
    int heldBackCount() const;
    bool hasItems() const;
    /// Mirrors the service, which mirrors the backend. Tier 0 cannot move it
    /// (K7), and this brief never flips it by hand.
    bool ready() const;
    QString pageTitle() const;
    QString proposedTitle() const;
    QString heldBackTitle() const;
    QString proposedEmptyLine() const;
    QString heldBackEmptyLine() const;
    QString overrideLabel() const;
    QString undoLabel() const;
    QString overriddenLabel() const;
    /// Brief 19 PR 6. The way out. The gallery is opened from Memories now, so
    /// it needs one; `--page screening` never did, which is why there was none.
    QString backLabel() const;
    /// The page-level reason, said once at the top while the app cannot
    /// classify. Empty when it can.
    QString notReadyLine() const;
    /// The line for one category. Human copy, not the disk token: the tokens in
    /// ScreenVerdict.h are for index.json and are deliberately not UI text.
    QString reasonLineFor(ScreenCategory category) const;
    /// The line for an item the app is ready to judge and could not read.
    QString unreadableLine() const;

    QString proposedTabLabel() const;
    QString heldBackTabLabel() const;
    QString targetScope() const { return m_targetScope; }
    void setTargetScope(const QString &scope);
    QString audienceLine() const;
    bool showFirstNotice() const;
    QString firstNoticeLine() const;
    QString dismissNoticeLabel() const;
    QString approveLabel() const;
    QString revokeLabel() const;
    QString previewItemId() const { return m_previewItemId; }
    QString previewPoster() const { return m_previewPoster; }
    QString previewTimeLine() const { return m_previewTimeLine; }
    QStringList lastApprovedIds() const { return m_lastApprovedIds; }

    /// K11. Screen the set the traveler is promoting, now. A verdict already on
    /// the row is reused only when the live backend names the same model, the
    /// same weights and the same prompt table; anything else is screened again.
    /// `screenDay` is what `Share this day with the trip` opens; `screenAll` is
    /// the `--page screening` developer route.
    Q_INVOKABLE void screenAll();
    Q_INVOKABLE void screenDay(const QString &dayDate);
    /// Leaving the gallery. The verdicts and the overrides go with it.
    Q_INVOKABLE void clear();

    /// 10.7. One held-back item, named, becomes shareable. There is no bulk
    /// form of this on purpose (Brief 19 risk table), and no confirmation step:
    /// the app already said its piece in the held-back group.
    Q_INVOKABLE void overrideHeldBack(const QString &id);
    /// The traveler asking again, which is not the app arguing again.
    Q_INVOKABLE void undoOverride(const QString &id);

    Q_INVOKABLE void dismissNotice();
    Q_INVOKABLE void jumpToFlaggedFrame(const QString &id);
    Q_INVOKABLE void closeFlaggedPreview();
    Q_INVOKABLE int approveProposed();
    Q_INVOKABLE bool revokeShared(const QString &memoryId);

signals:
    void groupsChanged();
    void targetScopeChanged();
    void noticeChanged();
    void previewChanged();
    /// `memoryIds` is a QVariant holding a QStringList so QML receives an array
    /// and C++ unpacks via `.toStringList()` without exposing a bulk List type
    /// on QMetaMethod signatures pinned by TstScreeningChrome.
    void shareApproved(const QVariant &memoryIds, const QString &targetScope);
    void sharedRevoked(const QString &memoryId);
    void videoJumpRequested(const QString &memoryId, int timestampMs);

private:
    struct ScreenedItem {
        CaptureRecord row;
        ScreenVerdict verdict;
        int flaggedMs{-1};
        QString flaggedPoster;
    };

    void screenSet(const QString &dayDate, bool everyDay);
    ScreenedItem evaluateRow(const CaptureRecord &row) const;
    ScreenVerdict screenRow(const CaptureRecord &row) const;
    void rebuild();
    QString absolutePathOf(const QString &relative) const;
    QString posterUrlOf(const CaptureRecord &row) const;
    QString kindLabelOf(const QString &kind) const;
    QString reasonLineOf(const ScreenVerdict &verdict) const;
    static QString formatFlaggedMs(int ms);

    ICaptureCatalog *m_index{nullptr};
    ScreeningService *m_service{nullptr};
    const IScreenMediaSource *m_media{nullptr};
    QVector<ScreenedItem> m_items;
    QSet<QString> m_overridden;
    QSet<QString> m_approvedIds;
    QStringList m_lastApprovedIds;
    QString m_targetScope{QStringLiteral("Trip")};
    QString m_previewItemId;
    QString m_previewPoster;
    QString m_previewTimeLine;
    ProposedListModel m_proposed;
    ProposedListModel m_heldBack;
};
